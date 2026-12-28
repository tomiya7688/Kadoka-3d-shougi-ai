#!/usr/bin/env bash
# 作業単位（ラウンド）の clone・main 取り込み・検証・push・PR 作成・squash マージをまとめるスクリプトです。
#
# 使い方:
#   tools/work_unit.sh new <name>
#   tools/work_unit.sh verify <name>
#   tools/work_unit.sh ship <name> <title> <body-file>
#   tools/work_unit.sh status
#
# 終了コード:
#   0 成功、1 引数不足・失敗、2 verify で main との競合、3 ship で PR のマージ競合
#
# 注意: 強制 push・ブランチ削除・履歴の書き換えは行いません。コミットも行いません。

set -euo pipefail

readonly REPO_URL="https://github.com/tomiya7688/Kadoka-3d-shougi-ai"
readonly REPO_SLUG="tomiya7688/Kadoka-3d-shougi-ai"
readonly ROUND_ROOT="/tmp/claude-0/wt-round"
readonly VERIFY_ROOT="/tmp/claude-0"

# 目的: 使い方を標準エラーに表示する。
# 引数: なし。
# 戻り値: なし（呼び出し側で終了コードを決める）。
usage() {
  cat >&2 <<'EOF'
使い方:
  tools/work_unit.sh new <name>                    clone を作り、ブランチ <name> を作る
  tools/work_unit.sh verify <name>                 main を取り込み、競合確認後に Debug で build と ctest を行う
  tools/work_unit.sh ship <name> <title> <body-file>  push、PR 作成（base=main）、squash マージ
  tools/work_unit.sh status                        各 clone の名前・ブランチ・未コミット変更を表示する
EOF
}

# 目的: <name> が clone のディレクトリ名・ブランチ名として安全か確認する。
# 引数: $1 名前。
# 戻り値: 正しければ 0、不正なら 1 を返し、理由を標準エラーに出す。
check_name() {
  local name="$1"
  if [[ ! "$name" =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ ]]; then
    echo "名前が不正です（英数字で始まり、英数字 . _ - のみ可。スラッシュは不可）: $name" >&2
    return 1
  fi
}

# 目的: clone ディレクトリを決める。
# 引数: $1 名前。
# 戻り値: 標準出力に clone のパスを出す。
clone_dir() {
  printf '%s/%s\n' "$ROUND_ROOT" "$1"
}

# 目的: 指定の clone を作り、ブランチ <name> を作る。既にあれば何もせず場所を表示する。
# 引数: $1 名前。
# 戻り値: 0 成功、1 失敗。
cmd_new() {
  local name="$1" dir
  check_name "$name"
  dir="$(clone_dir "$name")"
  if [[ -d "$dir/.git" ]]; then
    echo "既存の clone を使います: $dir"
    return 0
  fi
  mkdir -p "$ROUND_ROOT"
  git clone --quiet "$REPO_URL" "$dir"
  git -C "$dir" checkout --quiet -b "$name"
  echo "作成しました: $dir（ブランチ: $name）"
}

# 目的: main（FETCH_HEAD）を取り込み、競合が無いことを確認してから Debug で cmake・build・ctest を実行する。
# 引数: $1 名前。
# 戻り値: 0 成功、1 失敗、2 main との競合。
# 副作用: /tmp/claude-0/verify-<name> に build 成果物とログを作る。ログは失敗時のみ末尾を表示する。
cmd_verify() {
  local name="$1" dir vdir logf
  check_name "$name"
  dir="$(clone_dir "$name")"
  if [[ ! -d "$dir/.git" ]]; then
    echo "clone がありません。先に new を実行してください: $dir" >&2
    return 1
  fi
  vdir="$VERIFY_ROOT/verify-$name"
  logf="$vdir.log"
  mkdir -p "$vdir"

  git -C "$dir" fetch --quiet "$REPO_URL" main
  if ! git -C "$dir" merge --no-edit --quiet FETCH_HEAD >"$logf" 2>&1; then
    if [[ -n "$(git -C "$dir" diff --name-only --diff-filter=U)" ]]; then
      git -C "$dir" merge --abort
      echo "main との競合があります。自動では解決しません: $dir" >&2
      return 2
    fi
    tail -n 20 "$logf" >&2
    echo "main の取り込みに失敗しました。" >&2
    return 1
  fi
  echo "main を取り込みました（競合なし）。"

  if ! cmake -S "$dir" -B "$vdir/build" -DCMAKE_BUILD_TYPE=Debug >"$logf" 2>&1; then
    tail -n 30 "$logf" >&2
    echo "cmake に失敗しました。ログ: $logf" >&2
    return 1
  fi
  if ! cmake --build "$vdir/build" --parallel >"$logf" 2>&1; then
    tail -n 30 "$logf" >&2
    echo "build に失敗しました。ログ: $logf" >&2
    return 1
  fi
  if ! (cd "$vdir/build" && ctest --output-on-failure) >"$logf" 2>&1; then
    tail -n 30 "$logf" >&2
    echo "ctest に失敗しました。ログ: $logf" >&2
    return 1
  fi
  grep 'tests passed' "$logf" | tail -n 1 || true
}

# 目的: 指定の PR を squash マージする。Base branch was modified（405）は 4 秒待って最大 5 回再試行する。
# 引数: $1 PR 番号。
# 戻り値: 0 成功、1 失敗、3 マージ競合（自動で解決しない）。
merge_pr() {
  local num="$1" attempt=0 out
  while :; do
    if out=$(gh api -X PUT "repos/$REPO_SLUG/pulls/$num/merge" -f merge_method=squash \
        --jq '"merged=\(.merged) sha=\(.sha)"' 2>&1); then
      echo "マージ結果: $out"
      return 0
    fi
    if [[ "$out" == *"Base branch was modified"* ]] && (( attempt < 5 )); then
      attempt=$((attempt + 1))
      echo "base が更新されたため再試行します ($attempt/5)" >&2
      sleep 4
      continue
    fi
    if [[ "$out" == *"merge conflicts"* || "$out" == *"not mergeable"* ]]; then
      echo "マージ競合のため中止しました（自動では解決しません）: PR #$num" >&2
      return 3
    fi
    echo "$out" | tail -n 5 >&2
    echo "マージに失敗しました: PR #$num" >&2
    return 1
  done
}

# 目的: 現在のブランチを push し、PR を作成（base=main）して squash マージする。
# 引数: $1 名前, $2 PR タイトル, $3 PR 本文ファイル。
# 戻り値: 0 成功、1 失敗、3 マージ競合。
# 副作用: GitHub のリモートブランチと PR を作る。PR は squash マージされる。
cmd_ship() {
  local name="$1" title="$2" body_file="$3" dir cur num rc=0
  check_name "$name"
  dir="$(clone_dir "$name")"
  if [[ ! -d "$dir/.git" ]]; then
    echo "clone がありません: $dir" >&2
    return 1
  fi
  if [[ ! -f "$body_file" ]]; then
    echo "PR 本文ファイルがありません: $body_file" >&2
    return 1
  fi
  cur="$(git -C "$dir" rev-parse --abbrev-ref HEAD)"
  if [[ "$cur" != "$name" ]]; then
    echo "現在のブランチが $cur です。$name を checkout してから実行してください。" >&2
    return 1
  fi
  if [[ -n "$(git -C "$dir" status --porcelain)" ]]; then
    echo "未コミットの変更があります。コミットしてから実行してください: $dir" >&2
    return 1
  fi

  git -C "$dir" push --quiet "$REPO_URL" "HEAD:refs/heads/$name"
  num="$(gh api -X POST "repos/$REPO_SLUG/pulls" \
    -f title="$title" -f head="$name" -f base=main -F body=@"$body_file" \
    --jq '.number')"
  echo "PR を作成しました: #$num"
  merge_pr "$num" || rc=$?
  return "$rc"
}

# 目的: /tmp/claude-0/wt-round 配下の各 clone について、名前・ブランチ・未コミット変更の有無を 1 行ずつ表示する。
# 引数: なし。
# 戻り値: 0（clone が無くても 0）。
cmd_status() {
  local d name branch dirty found=0
  shopt -s nullglob
  for d in "$ROUND_ROOT"/*/; do
    d="${d%/}"
    [[ -d "$d/.git" ]] || continue
    found=1
    name="$(basename "$d")"
    branch="$(git -C "$d" rev-parse --abbrev-ref HEAD 2>/dev/null || echo '?')"
    dirty="no"
    [[ -n "$(git -C "$d" status --porcelain 2>/dev/null)" ]] && dirty="yes"
    echo "$name branch=$branch dirty=$dirty"
  done
  shopt -u nullglob
  if (( found == 0 )); then
    echo "clone はありません: $ROUND_ROOT"
  fi
  return 0
}

# 目的: サブコマンドを振り分けて実行する。
# 引数: 全コマンドライン引数。
# 戻り値: 各サブコマンドの終了コード。引数不足・不明なサブコマンドは 1。
main() {
  local sub="${1:-}"
  case "$sub" in
    new)
      [[ $# -ge 2 ]] || { usage; exit 1; }
      cmd_new "$2"
      ;;
    verify)
      [[ $# -ge 2 ]] || { usage; exit 1; }
      cmd_verify "$2"
      ;;
    ship)
      [[ $# -ge 4 ]] || { usage; exit 1; }
      cmd_ship "$2" "$3" "$4"
      ;;
    status)
      cmd_status
      ;;
    *)
      usage
      exit 1
      ;;
  esac
}

main "$@"

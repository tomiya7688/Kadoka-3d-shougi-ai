"""release_manifest.py の検査（標準ライブラリのみ・一時ディレクトリで実行）。

使い方: python3 -I tools/release_manifest_check.py
検査:
  (a) 3ファイルの目録が正しい（sha256 を hashlib で再計算して一致、bytes・path・昇順・メタ情報）
  (b) 存在しないファイルがあれば終了コード 2 で、MANIFEST.json を書かない
  (c) 既存の MANIFEST.json があれば終了コード 3 で、既存の内容を変えない
終了コード: 0=全て通過 / 1=検査に失敗
"""

import hashlib
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "release_manifest.py")
MANIFEST_NAME = "MANIFEST.json"


# {"責務":{"run_generator":"release_manifest.py を python3 -I で子プロセスとして実行する"},
#  "処理":["python3 -I と対象スクリプトのパスを組み立てる","引数を付けて実行し、終了コードと出力を返す"],
#  "引数":{"args":"release_manifest.py に渡す引数の並び"},
#  "戻り値":{"(code, output)":"終了コードと標準出力・標準エラーを連結した文字列"},
#  "副作用":{"子プロセス":"release_manifest.py を1回実行する"}}
def run_generator(args):
    proc = subprocess.run(
        [sys.executable, "-I", TARGET, *args],
        capture_output=True,
        text=True,
        encoding="utf-8",
    )
    return proc.returncode, proc.stdout + proc.stderr


# {"責務":{"make_file":"検査用のファイルを一時ディレクトリに作る"},
#  "処理":["親ディレクトリが無ければ作る","UTF-8 で内容を書く"],
#  "引数":{"path":"作るファイルの絶対パス","content":"書く文字列"},
#  "戻り値":{"path":"作ったファイルの絶対パス"},
#  "副作用":{"ファイル":"指定パスに新規作成する"}}
def make_file(path, content):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(content)
    return path


# {"責務":{"sha256_of":"検査用に hashlib で独立に SHA-256 を再計算する"},
#  "処理":["ファイルをバイナリで読む","hashlib.sha256 で16進文字列にする"],
#  "引数":{"path":"ハッシュを求めるファイルの絶対パス"},
#  "戻り値":{"digest":"64桁の小文字16進"},
#  "副作用":{"ファイル":"読み取りのみ"}}
def sha256_of(path):
    with open(path, "rb") as handle:
        return hashlib.sha256(handle.read()).hexdigest()


# {"責務":{"check_manifest_content":"生成された MANIFEST.json が仕様どおりかを検査する"},
#  "処理":["JSON を読む","メタ情報（schema・version・author・license・signing）を確かめる","files が path 昇順で、sha256 と bytes が再計算値と一致するか確かめる"],
#  "引数":{"manifest_path":"検査する MANIFEST.json の絶対パス","expected":"{path: 絶対パス} の辞書（期待するファイル）"},
#  "戻り値":{"errors":"不一致の説明の配列（空なら合格）"},
#  "副作用":{"ファイル":"読み取りのみ"}}
def check_manifest_content(manifest_path, expected):
    errors = []
    with open(manifest_path, "r", encoding="utf-8") as handle:
        data = json.load(handle)
    meta = {
        "schema": "kadoka.3d.release_manifest",
        "version": 1,
        "author": "Tomiya",
        "license": "Apache-2.0",
        "signing": "unsigned（鍵の準備後に署名する）",
    }
    for key, value in meta.items():
        if data.get(key) != value:
            errors.append(f"メタ情報 {key} が違います: {data.get(key)!r}")
    files = data.get("files", [])
    paths = [item.get("path") for item in files]
    # path は昇順で、重複がない必要がある
    if paths != sorted(paths) or len(set(paths)) != len(paths):
        errors.append(f"files が path 昇順・重複なしではありません: {paths}")
    if sorted(paths) != sorted(expected):
        errors.append(f"目録の path が期待と違います: {paths}")
    for item in files:
        rel = item.get("path")
        if rel not in expected:
            continue
        real = expected[rel]
        if item.get("sha256") != sha256_of(real):
            errors.append(f"sha256 が一致しません: {rel}")
        if item.get("bytes") != os.path.getsize(real):
            errors.append(f"bytes が一致しません: {rel}")
    return errors


# {"責務":{"check_success":"(a) 3ファイルの目録が正しく作られることを検査する"},
#  "処理":["一時ディレクトリに3ファイルを作る","release_manifest.py を実行し終了コード 0 を確かめる","MANIFEST.json の内容を再計算値と照合する"],
#  "引数":{"work":"作業用の一時ディレクトリの絶対パス"},
#  "戻り値":{"ok":"合格なら True"},
#  "副作用":{"ファイル":"work 配下に検査用ファイルと出力先を作る"}}
def check_success(work):
    base = os.path.join(work, "a")
    expected = {}
    for name, body in (("bin/app.txt", "実行物の代わり\n"), ("docs/readme.md", "# 説明\n"), ("LICENSE.txt", "Apache License\n")):
        expected[name] = make_file(os.path.join(base, name), body)
    out_dir = os.path.join(work, "a_out")
    code, output = run_generator(["--base", base, "--out-dir", out_dir, *expected.values()])
    if code != 0:
        print(f"NG (a): 終了コードが 0 ではありません: {code} {output.strip()}")
        return False
    errors = check_manifest_content(os.path.join(out_dir, MANIFEST_NAME), {k: v for k, v in expected.items()})
    if errors:
        for line in errors:
            print(f"NG (a): {line}")
        return False
    print("OK (a): 3ファイルの目録（sha256・bytes・path 昇順・メタ情報）が正しい")
    return True


# {"責務":{"check_missing":"(b) 存在しないファイルがあると終了コード 2 で、MANIFEST を書かないことを検査する"},
#  "処理":["存在するファイルと存在しないパスを並べて実行する","終了コード 2 を確かめる","MANIFEST.json が作られていないことを確かめる"],
#  "引数":{"work":"作業用の一時ディレクトリの絶対パス"},
#  "戻り値":{"ok":"合格なら True"},
#  "副作用":{"ファイル":"work 配下に検査用ファイルと出力先を作る"}}
def check_missing(work):
    base = os.path.join(work, "b")
    present = make_file(os.path.join(base, "present.txt"), "あり\n")
    absent = os.path.join(base, "absent.txt")
    out_dir = os.path.join(work, "b_out")
    code, output = run_generator(["--base", base, "--out-dir", out_dir, present, absent])
    if code != 2:
        print(f"NG (b): 終了コードが 2 ではありません: {code} {output.strip()}")
        return False
    if os.path.exists(os.path.join(out_dir, MANIFEST_NAME)):
        print("NG (b): 入力エラーなのに MANIFEST.json が作られています")
        return False
    print("OK (b): 存在しないファイルで終了コード 2、MANIFEST.json は作られない")
    return True


# {"責務":{"check_existing":"(c) 既存の MANIFEST.json があると終了コード 3 で、内容を変えないことを検査する"},
#  "処理":["既存の MANIFEST.json に固定の内容を書く","ファイルを指定して実行し終了コード 3 を確かめる","既存の内容が変わっていないことを確かめる"],
#  "引数":{"work":"作業用の一時ディレクトリの絶対パス"},
#  "戻り値":{"ok":"合格なら True"},
#  "副作用":{"ファイル":"work 配下に検査用ファイルと出力先を作る"}}
def check_existing(work):
    base = os.path.join(work, "c")
    target = make_file(os.path.join(base, "target.txt"), "対象\n")
    out_dir = os.path.join(work, "c_out")
    sentinel = "既存の内容\n"
    make_file(os.path.join(out_dir, MANIFEST_NAME), sentinel)
    code, output = run_generator(["--base", base, "--out-dir", out_dir, target])
    if code != 3:
        print(f"NG (c): 終了コードが 3 ではありません: {code} {output.strip()}")
        return False
    with open(os.path.join(out_dir, MANIFEST_NAME), "r", encoding="utf-8") as handle:
        if handle.read() != sentinel:
            print("NG (c): 既存の MANIFEST.json が上書きされています")
            return False
    print("OK (c): 既存の MANIFEST.json で終了コード 3、内容は変わらない")
    return True


# {"責務":{"main":"(a)(b)(c) の検査を順に実行し、全て通れば 0 を返す"},
#  "処理":["一時ディレクトリを作る","各検査を実行する（途中で落ちても残りを続けて報告する）","全て合格なら 0、1つでも失敗なら 1"],
#  "引数":{"argv":"引数の並び（使わない、互換のため受け取る）"},
#  "戻り値":{"code":"0=全て通過、1=検査に失敗"},
#  "副作用":{"一時ディレクトリ":"検査の後に削除する","標準出力":"各検査の結果を出す"}}
def main(argv=None):
    results = []
    with tempfile.TemporaryDirectory(prefix="release_manifest_check_") as work:
        results.append(check_success(work))
        results.append(check_missing(work))
        results.append(check_existing(work))
    if all(results):
        print("結果: 全て通過")
        return 0
    print("結果: 失敗あり")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

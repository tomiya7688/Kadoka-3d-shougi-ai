"""配布物の目録（MANIFEST.json）を生成する（標準ライブラリのみ・暗号署名はしない）。

使い方: python3 -I tools/release_manifest.py [--out-dir DIR] [--base DIR] FILE [FILE ...]
  --out-dir 既定は dist/。MANIFEST.json をこのディレクトリに書く。
  --base    既定はカレントディレクトリ。FILE の相対パス（path）の基準にする。
終了コード: 0=成功 / 2=入力エラー（存在しないファイル、基準の外のファイル、引数の誤り）/ 3=MANIFEST.json が既に存在
鍵・トークン・署名は扱わない。署名は鍵の準備後の別作業（doc/roadmap/RELEASE_SIGNING.md）。
"""

import argparse
import hashlib
import json
import os
import sys

# 定数: 目録の形式とメタ情報。署名は「未署名」と明記する。
SCHEMA = "kadoka.3d.release_manifest"
VERSION = 1
AUTHOR = "Tomiya"
LICENSE = "Apache-2.0"
SIGNING = "unsigned（鍵の準備後に署名する）"
MANIFEST_NAME = "MANIFEST.json"
DEFAULT_OUT_DIR = "dist"
CHUNK_SIZE = 1024 * 1024
EXIT_OK = 0
EXIT_INPUT_ERROR = 2
EXIT_MANIFEST_EXISTS = 3


# {"責務":{"InputError":"目録を作れない入力（存在しないファイル、基準の外のファイル）を表す例外"},
#  "補足":["main で捕捉し、終了コード 2 に変換する"]}
class InputError(Exception):
    pass


# {"責務":{"hash_file":"ファイルの SHA-256 と大きさを、チャンク単位で読んで求める"},
#  "処理":["ファイルをバイナリで開く","CHUNK_SIZE ずつ読んで sha256 に流し込む","小文字16進の桁列とサイズを返す"],
#  "引数":{"path":"ハッシュを求めるファイルの絶対パス（存在するファイル）"},
#  "戻り値":{"(sha256, size)":"sha256 は64桁の小文字16進、size はバイト数"},
#  "副作用":{"ファイル":"読み取りのみ"},
#  "補足":["ファイル全体をメモリに載せない"]}
def hash_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        # チャンクごとに読み、大きいファイルでもメモリを使い切らないようにする
        while True:
            chunk = handle.read(CHUNK_SIZE)
            if not chunk:
                break
            digest.update(chunk)
    return digest.hexdigest(), os.path.getsize(path)


# {"責務":{"relative_posix_path":"絶対パスを基準ディレクトリからの相対パス（/区切り）に直す"},
#  "処理":["基準からの相対パスを求める","基準の外（..始まり）なら InputError にする","区切りを / に統一する"],
#  "引数":{"abs_path":"対象ファイルの絶対パス","base":"基準ディレクトリの絶対パス"},
#  "戻り値":{"path":"/区切りの相対パス"},
#  "エラー":{"InputError":"ファイルが基準ディレクトリの外にある"}}
def relative_posix_path(abs_path, base):
    rel = os.path.relpath(abs_path, base)
    parts = rel.split(os.sep)
    # 基準の外、または別ドライブ（Windows）の場合は目録の path にできない
    if os.path.isabs(rel) or parts[0] == os.pardir:
        raise InputError(f"基準ディレクトリの外にあります: {abs_path}")
    return "/".join(parts)


# {"責務":{"build_entries":"入力ファイルから目録の files 配列を作る（path 昇順・重複なし）"},
#  "処理":["各ファイルが通常のファイルか確認し、無ければ InputError","基準からの相対パスを求める","同じ path は1件にまとめる","SHA-256 とサイズを求める","path で昇順に並べる"],
#  "引数":{"files":"入力ファイルのパスの並び","base":"基準ディレクトリ"},
#  "戻り値":{"entries":"{path, sha256, bytes} の辞書の配列（path 昇順）"},
#  "エラー":{"InputError":"存在しないファイル、またはディレクトリ、または基準の外のファイルがある"},
#  "副作用":{"ファイル":"読み取りのみ"}}
def build_entries(files, base):
    by_path = {}
    # 1件でも不備があれば、以降の処理に進まず例外で止める（MANIFEST を書かないため）
    for name in files:
        abs_path = os.path.abspath(name)
        if not os.path.isfile(abs_path):
            raise InputError(f"存在しないファイルです: {name}")
        rel = relative_posix_path(abs_path, base)
        if rel in by_path:
            continue
        sha256, size = hash_file(abs_path)
        by_path[rel] = {"path": rel, "sha256": sha256, "bytes": size}
    return [by_path[key] for key in sorted(by_path)]


# {"責務":{"build_manifest":"目録の全体（schema・version・作者・ライセンス・署名状態・files）を辞書にする"},
#  "処理":["固定のメタ情報を並べる","files を渡された配列のまま入れる"],
#  "引数":{"entries":"build_entries が返した files 配列"},
#  "戻り値":{"manifest":"MANIFEST.json に書く辞書"}}
def build_manifest(entries):
    return {
        "schema": SCHEMA,
        "version": VERSION,
        "author": AUTHOR,
        "license": LICENSE,
        "signing": SIGNING,
        "files": entries,
    }


# {"責務":{"write_manifest":"目録を MANIFEST.json として新規に書く（既存は上書きしない）"},
#  "処理":["出力先ディレクトリが無ければ作る","既存の MANIFEST.json があれば FileExistsError にする","排他モード（x）で UTF-8 の JSON を書く"],
#  "引数":{"out_dir":"出力先ディレクトリ","manifest":"build_manifest が返した辞書"},
#  "戻り値":{"path":"書いた MANIFEST.json の絶対パス"},
#  "副作用":{"出力先":"ディレクトリと MANIFEST.json を新規作成する"},
#  "エラー":{"FileExistsError":"MANIFEST.json が既に存在する"},
#  "補足":["鍵・トークンには触れない"]}
def write_manifest(out_dir, manifest):
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(os.path.abspath(out_dir), MANIFEST_NAME)
    # 排他モード "x" で開くため、確認と作成の間に作られたファイルも上書きしない
    with open(path, "x", encoding="utf-8") as handle:
        json.dump(manifest, handle, ensure_ascii=False, indent=2)
        handle.write("\n")
    return path


# {"責務":{"parse_args":"コマンドライン引数を読む"},
#  "処理":["出力先（既定 dist/）、基準（既定はカレント）、ファイル一覧を定義する","引数の誤りは argparse に任せる（終了コード 2）"],
#  "引数":{"argv":"引数の並び（None なら sys.argv）"},
#  "戻り値":{"args":"解析結果の Namespace"}}
def parse_args(argv):
    parser = argparse.ArgumentParser(description="配布物の目録（SHA-256）を MANIFEST.json に書く（署名はしない）")
    parser.add_argument("--out-dir", default=DEFAULT_OUT_DIR, help="出力先ディレクトリ（既定 dist/）")
    parser.add_argument("--base", default=os.getcwd(), help="path の基準ディレクトリ（既定はカレント）")
    parser.add_argument("files", nargs="+", help="目録に入れるファイル（複数可）")
    return parser.parse_args(argv)


# {"責務":{"main":"目録生成の全体手順を実行し、終了コードを返す"},
#  "処理":["引数を読む","入力ファイルを検証して目録を作る（不備なら終了コード 2）","既存の MANIFEST.json があれば終了コード 3","MANIFEST.json を新規に書く"],
#  "引数":{"argv":"引数の並び（None なら sys.argv[1:]）"},
#  "戻り値":{"code":"0=成功、2=入力エラー、3=既存の MANIFEST.json あり"},
#  "副作用":{"出力先":"成功時のみ MANIFEST.json を作る","標準出力":"成功時に書いたパスを出す","標準エラー":"失敗理由を出す"},
#  "エラー":{"終了コード2":"存在しないファイル、基準の外のファイル、引数の誤り","終了コード3":"MANIFEST.json が既に存在する"}}
def main(argv=None):
    args = parse_args(sys.argv[1:] if argv is None else argv)
    base = os.path.abspath(args.base)
    out_dir = os.path.abspath(args.out_dir)
    try:
        entries = build_entries(args.files, base)
    except InputError as error:
        # 入力に不備があれば MANIFEST を書かない
        print(f"エラー: {error}", file=sys.stderr)
        return EXIT_INPUT_ERROR
    # 既存の MANIFEST.json は上書きせず、終了コード 3 で止める
    if os.path.exists(os.path.join(out_dir, MANIFEST_NAME)):
        print(f"エラー: {MANIFEST_NAME} が既に存在します（上書きしません）: {out_dir}", file=sys.stderr)
        return EXIT_MANIFEST_EXISTS
    try:
        written = write_manifest(out_dir, build_manifest(entries))
    except FileExistsError:
        print(f"エラー: {MANIFEST_NAME} が既に存在します（上書きしません）: {out_dir}", file=sys.stderr)
        return EXIT_MANIFEST_EXISTS
    print(written)
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())

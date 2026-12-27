// 学習 Pipeline の最小版（tools/pipeline_main.cpp）の煙テストです。
// 小さい入力（局数 2、手数上限 4）で run_pipeline を呼び、3つの出力ファイルと要約の内容を確かめます。
// プロセスは起動せず、標準ライブラリと既存のリーグ読み戻しだけを使い、失敗が1件でもあれば非0で終了します。

#define KADOKA_PIPELINE_NO_MAIN
#include "../tools/pipeline_main.cpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using kadoka::pipeline::PipelineOptions;
using kadoka::pipeline::PipelineSummary;

// 失敗件数を数えるカウンタです。
int g_failures = 0;

// {
//   "責務": {"check": "条件が真であることを確認し、偽なら失敗として記録する"},
//   "処理": ["cond が false なら g_failures を増やし、メッセージを標準エラーへ出す"],
//   "引数": {"cond": "確認する条件", "message": "失敗時に表示する説明"},
//   "戻り値": {"ok": "条件が真なら true"},
//   "副作用": "失敗時に g_failures を増やし、標準エラーへ出力する"
// }
bool check(bool cond, const char* message) {
    if (!cond) {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
    return cond;
}

// {
//   "責務": {"read_file": "ファイル全体を文字列として読む"},
//   "処理": ["バイナリモードで開き、全文を1つの文字列へ読み込む"],
//   "引数": {"path": "読むファイルのパス"},
//   "戻り値": {"text": "ファイルの内容。開けない場合は空文字"},
//   "副作用": "なし",
//   "補足": "開けなかった場合は呼び出し側の check で存在を確かめる"
// }
std::string read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// {
//   "責務": {"count_lines": "文字列の中の空でない行の数を数える"},
//   "処理": ["改行で区切り、長さ0の行を除いて数える"],
//   "引数": {"text": "数える文字列"},
//   "戻り値": {"count": "空でない行の数"},
//   "副作用": "なし"
// }
std::size_t count_lines(const std::string& text) {
    std::size_t count = 0;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        if (end > start) {
            ++count;
        }
        start = end + 1;
    }
    return count;
}

// {
//   "責務": {"run_smoke": "小さい入力で Pipeline を1回実行し、出力と要約を検査する"},
//   "処理": [
//     "一時ディレクトリを作り直し、局数 2・seed 1・手数上限 4 で run_pipeline を呼ぶ",
//     "3つの出力ファイルが存在することと、リーグの局数が 2 × 局数（周回数）になることを確かめる",
//     "league_games.jsonl の各行が parse_league_game_line で読めることと、summary.json の内容を確かめる",
//     "最後に一時ディレクトリを削除する"
//   ],
//   "引数": {"dir": "作業用の一時ディレクトリのパス"},
//   "戻り値": {"result": "戻り値は無し。失敗は check で記録する"},
//   "副作用": "dir を作り、最後に削除する",
//   "補足": "総手数は 0 以上 局数 × 手数上限 以下であることを確かめる"
// }
void run_smoke(const std::filesystem::path& dir) {
    std::filesystem::remove_all(dir);
    PipelineOptions options;
    options.games = 2;
    options.seed = 1;
    options.max_plies = 4;
    options.out_dir = dir.string();

    const PipelineSummary summary = kadoka::pipeline::run_pipeline(options);

    check(std::filesystem::exists(dir / "selfplay.jsonl"), "selfplay.jsonl が無い");
    check(std::filesystem::exists(dir / "league_games.jsonl"), "league_games.jsonl が無い");
    check(std::filesystem::exists(dir / "summary.json"), "summary.json が無い");

    check(summary.selfplay_games == 2, "自己対局の局数が 2 ではない");
    check(summary.total_plies >= 0 && summary.total_plies <= 2 * 4, "総手数が範囲外");
    check(summary.league_games == 4, "リーグの局数が 2 参加者 × 2 周回の 4 ではない");
    check(summary.strengths.size() == 2, "強さの個数が参加者数の 2 ではない");

    // 自己対局の行数は、局ごとのヘッダと局面行を含むため 1 以上である。
    const std::string selfplay = read_file(dir / "selfplay.jsonl");
    check(count_lines(selfplay) >= 2, "自己対局の JSONL の行数が少なすぎる");
    check(kadoka::pipeline::sum_selfplay_plies(selfplay) == summary.total_plies,
          "ヘッダから数えた総手数が要約と一致しない");

    // リーグの各行は league_games の読み戻しで検証できる必要がある。
    const std::string league = read_file(dir / "league_games.jsonl");
    std::size_t parsed = 0;
    std::size_t start = 0;
    while (start < league.size()) {
        std::size_t end = league.find('\n', start);
        if (end == std::string::npos) {
            end = league.size();
        }
        const std::string line = league.substr(start, end - start);
        start = end + 1;
        if (line.empty()) {
            continue;
        }
        if (kadoka::shogi3d::parse_league_game_line(line, nullptr).has_value()) {
            ++parsed;
        }
    }
    check(parsed == 4, "league_games.jsonl の行を読み戻せない");

    const std::string summary_text = read_file(dir / "summary.json");
    check(summary_text.rfind("{\"kind\":\"kadoka.3d.pipeline.summary.draft\"", 0) == 0,
          "summary.json の kind が正しくない");
    check(summary_text.find("\"games\":2") != std::string::npos, "summary.json に局数が無い");
    check(summary_text.find("\"strengths\":[") != std::string::npos, "summary.json に強さが無い");

    std::filesystem::remove_all(dir);
}

// {
//   "責務": {"check_bad_args": "不正な引数が拒否されることを確かめる"},
//   "処理": [
//     "局数 0・手数上限 0・数字以外の seed・引数の個数の誤りを parse_args へ渡す",
//     "どれも false になり、理由が空でないことを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"result": "戻り値は無し。失敗は check で記録する"},
//   "副作用": "なし"
// }
void check_bad_args() {
    PipelineOptions options;
    std::string error;
    char prog[] = "pipeline";
    char games0[] = "0";
    char seed1[] = "1";
    char plies4[] = "4";
    char dir[] = "out";
    char seed_bad[] = "x1";
    char* ok_argv[] = {prog, games0, seed1, plies4, dir};
    check(!kadoka::pipeline::parse_args(5, ok_argv, options, error) && !error.empty(), "局数 0 を拒否しない");

    char games2[] = "2";
    char* bad_seed_argv[] = {prog, games2, seed_bad, plies4, dir};
    check(!kadoka::pipeline::parse_args(5, bad_seed_argv, options, error), "数字以外の seed を拒否しない");

    char plies0[] = "0";
    char* bad_plies_argv[] = {prog, games2, seed1, plies0, dir};
    check(!kadoka::pipeline::parse_args(5, bad_plies_argv, options, error), "手数上限 0 を拒否しない");

    char* short_argv[] = {prog, games2, seed1};
    check(!kadoka::pipeline::parse_args(3, short_argv, options, error), "引数の不足を拒否しない");

    char* good_argv[] = {prog, games2, seed1, plies4, dir};
    check(kadoka::pipeline::parse_args(5, good_argv, options, error) && options.games == 2 &&
              options.seed == 1 && options.max_plies == 4 && options.out_dir == "out",
          "正しい引数を読めない");
}

}  // namespace

// {
//   "責務": {"main": "煙テストと引数検査を実行し、失敗があれば非0で終了する"},
//   "処理": [
//     "一時ディレクトリで run_smoke を実行する",
//     "不正な引数の検査 check_bad_args を実行する",
//     "失敗件数が 0 なら 0、1件以上なら 1 で終了する"
//   ],
//   "引数": {},
//   "戻り値": {"status": "終了コード（0 は全件合格）"},
//   "副作用": "一時ディレクトリを作り、終わったら削除する",
//   "補足": "一時ディレクトリは temp_directory_path 直下の固定名を使う"
// }
int main() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "kadoka_pipeline_smoke_test";
    run_smoke(dir);
    check_bad_args();
    if (g_failures != 0) {
        std::fprintf(stderr, "失敗: %d 件\n", g_failures);
        return 1;
    }
    std::printf("pipeline_smoke_test: 全件合格\n");
    return 0;
}

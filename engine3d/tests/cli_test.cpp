// kadoka/shogi3d/cli.hpp の run_cli を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 検査は (a) show が盤を含む、(b) 初期局面の moves が424行、(c) 不正な move は失敗行を出し局面を変えない、
// (d) 合法手1手の後に手番が変わる、(e) resign は終了コード0、未知のコマンドは失敗行、の5点です。

#include "kadoka/shogi3d/cli.hpp"

#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace {

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["cond が false なら式と行番号を標準エラーへ出す", "失敗件数を1増やす"],
//   "引数": {"cond": "検査する条件", "expr": "条件の文字列", "line": "検査した行番号"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

// 条件式をそのまま検査へ渡すマクロです。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"run": "入力文字列を run_cli に与え、出力と終了コードを得る"},
//   "処理": ["入力を istringstream にして run_cli を呼ぶ", "出力を文字列にして返す"],
//   "引数": {
//     "input": "1行1コマンドの入力文字列",
//     "exit_code": "run_cli の終了コードを書き込む先"
//   },
//   "戻り値": {"output": "標準出力に相当する出力文字列"},
//   "副作用": "exit_code へ終了コードを書く",
//   "補足": "実際の標準入出力には触れない"
// }
std::string run(const std::string& input, int* exit_code) {
    std::istringstream in(input);
    std::ostringstream out;
    *exit_code = kadoka::shogi3d::run_cli(in, out);
    return out.str();
}

// {
//   "責務": {"split_lines": "改行で区切られた文字列を行の配列にする"},
//   "処理": ["改行の位置で分け、各行を順に集める"],
//   "引数": {"text": "分割する文字列"},
//   "戻り値": {"lines": "行の配列（末尾の改行による空行は含まない）"},
//   "副作用": "なし"
// }
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    for (const char c : text) {
        if (c == '\n') {
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

// {
//   "責務": {"first_legal_move": "moves の出力から先頭の合法手の記法を取り出す"},
//   "処理": ["出力の先頭行を返す。行が無ければ空文字列を返す"],
//   "引数": {"moves_output": "moves コマンドの出力"},
//   "戻り値": {"move": "先頭の合法手の記法"},
//   "副作用": "なし"
// }
std::string first_legal_move(const std::string& moves_output) {
    const std::vector<std::string> lines = split_lines(moves_output);
    return lines.empty() ? std::string() : lines.front();
}

}  // namespace

// {
//   "責務": {"main": "CLI の各検査を実行し、失敗件数に応じた終了コードを返す"},
//   "処理": [
//     "(a) show の出力が盤の表示と手番を含むことを検査する",
//     "(b) 初期局面の moves の行数が 424 であることを検査する",
//     "(c) 不正な move の後の show が、move 前の show と同じであることを検査する",
//     "(d) 合法手1手を指した後に手番が変わり、moves の出力が変わることを検査する",
//     "(e) resign の終了コードが 0、未知のコマンドが失敗行を出すことを検査する",
//     "(f) quit の終了コードが 0 であることを検査する",
//     "(g) help が 7 つのコマンド名をすべて含むことを検査する"
//   ],
//   "引数": {"なし": "引数は使わない"},
//   "戻り値": {"exit_code": "失敗が無ければ 0、あれば 1"},
//   "副作用": "失敗時は標準エラーへ場所を書く",
//   "エラー": "検査の失敗は件数として数え、例外は使わない"
// }
int main() {
    int code = -1;

    // (a) show が盤を含むこと。盤の表示は層の見出しと、先手の玉の文字 K を含みます。
    const std::string show_out = run("show\n", &code);
    CHECK(code == 0);
    CHECK(show_out.find("手番: 先手") != std::string::npos);
    CHECK(show_out.find('K') != std::string::npos);

    // (b) 初期局面の合法手は 424 手です。
    const std::string moves_out = run("moves\n", &code);
    CHECK(code == 0);
    CHECK(split_lines(moves_out).size() == 424);

    // (c) 不正な move は失敗行を出し、局面（show の出力）を変えません。
    // 「1,1,1-1,1,1」は移動元と移動先が同じ不正な手として扱われるため、合法手にはなりません。
    const std::string illegal_out = run("move 1,1,1-1,1,1\nshow\n", &code);
    CHECK(code == 0);
    const std::vector<std::string> illegal_lines = split_lines(illegal_out);
    CHECK(!illegal_lines.empty());
    CHECK(!illegal_lines.empty() && illegal_lines.front().rfind("エラー: ", 0) == 0);
    CHECK(illegal_out.size() > show_out.size());
    CHECK(illegal_out.compare(illegal_out.size() - show_out.size(), show_out.size(), show_out) == 0);

    // 形式の誤りも失敗行を出し、局面を変えません。
    const std::string malformed_out = run("move 9,9,9-9,9,10\nshow\n", &code);
    CHECK(code == 0);
    CHECK(malformed_out.rfind("エラー: ", 0) == 0);
    CHECK(malformed_out.size() > show_out.size());
    CHECK(malformed_out.compare(malformed_out.size() - show_out.size(), show_out.size(), show_out) == 0);

    // (d) 合法手1手の後、手番が変わり、moves の出力も変わります。
    const std::string first_move = first_legal_move(moves_out);
    CHECK(!first_move.empty());
    const std::string shown_after = run("move " + first_move + "\nshow\n", &code);
    CHECK(code == 0);
    CHECK(shown_after.find("着手: " + first_move) != std::string::npos);
    CHECK(shown_after.find("手番: 後手") != std::string::npos);
    CHECK(shown_after.find("手番: 先手") == std::string::npos);
    const std::string moves_after = run("move " + first_move + "\nmoves\n", &code);
    CHECK(code == 0);
    // 着手の結果行を除いた合法手の一覧が、着手前と異なることを確かめます。
    const std::vector<std::string> after_lines = split_lines(moves_after);
    CHECK(!after_lines.empty());
    const std::string moves_after_only = moves_after.substr(moves_after.find('\n') + 1);
    CHECK(moves_after_only != moves_out);

    // (e) resign は終了コード 0 で終わり、以降の入力を読みません。
    const std::string resign_out = run("resign\n", &code);
    CHECK(code == 0);
    CHECK(resign_out.find("投了") != std::string::npos);
    const std::string resign_then = run("resign\nshow\n", &code);
    CHECK(code == 0);
    CHECK(resign_then.find("手番:") == std::string::npos);

    // 未知のコマンドは失敗行を出し、終了コードは 0 のまま読み続けます。
    const std::string unknown_out = run("foo\nshow\n", &code);
    CHECK(code == 0);
    CHECK(unknown_out.rfind("エラー: ", 0) == 0);
    CHECK(unknown_out.find("手番: 先手") != std::string::npos);

    // (f) quit は終了コード 0 で終わり、以降の入力を読みません。
    const std::string quit_out = run("quit\nshow\n", &code);
    CHECK(code == 0);
    CHECK(quit_out.find("手番:") == std::string::npos);

    // (g) help は利用できる7つのコマンド名をすべて含みます。
    const std::string help_out = run("help\n", &code);
    CHECK(code == 0);
    const char* const kCommands[] = {"show", "moves", "move", "resign", "save", "quit", "help"};
    for (const char* name : kCommands) {
        CHECK(help_out.find(name) != std::string::npos);
    }

    if (g_failures == 0) {
        std::printf("cli_test: 全件合格\n");
        return 0;
    }
    std::fprintf(stderr, "cli_test: 失敗 %d 件\n", g_failures);
    return 1;
}

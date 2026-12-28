// 生成器（generate_selfplay）の終局判定順が、headless_game の play_out と一致することを検査するテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 生成器は初期局面からしか始められないため、検査は初期局面を開始局面とする短い局面に限ります。
// 手の選択は生成器が seed 付きの乱数、play_out が先頭の合法手なので、結果が手に依存しない手数上限だけを比べます。

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/selfplay.hpp"

namespace {

using kadoka::shogi3d::GameResult;
using kadoka::shogi3d::PlayResult;
using kadoka::shogi3d::generate_selfplay;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::play_out;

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
//   "責務": {"split_lines": "改行区切りの文字列を行の列へ分ける（末尾の改行で空行を作らない）"},
//   "処理": ["LF の位置で切り、最後の LF の後ろに文字が無ければ空行を加えない"],
//   "引数": {"text": "分ける文字列"},
//   "戻り値": {"lines": "改行を除いた各行"},
//   "副作用": "なし"
// }
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

// {
//   "責務": {"is_header": "行が局のヘッダ行かを判定する"},
//   "処理": ["kind の接頭辞を持つ行をヘッダとみなす"],
//   "引数": {"line": "判定する1行"},
//   "戻り値": {"header": "ヘッダ行なら true"},
//   "副作用": "なし"
// }
bool is_header(const std::string& line) {
    return line.substr(0, 8) == "{\"kind\":";
}

// {
//   "責務": {"read_int_after": "行の中で key の直後にある非負の整数を読む"},
//   "処理": ["key を探し、その後ろの数字を読む。見つからなければ -1 を返す"],
//   "引数": {"line": "ヘッダ行", "key": "直前に置かれたキー（例: \"plies\":）"},
//   "戻り値": {"value": "読み取った整数。見つからなければ -1"},
//   "副作用": "なし"
// }
int read_int_after(const std::string& line, const std::string& key) {
    const std::size_t pos = line.find(key);
    if (pos == std::string::npos) {
        return -1;
    }
    int value = 0;
    for (std::size_t i = pos + key.size(); i < line.size() && line[i] >= '0' && line[i] <= '9'; ++i) {
        value = value * 10 + (line[i] - '0');
    }
    return value;
}

// {
//   "責務": {"read_result_name": "ヘッダ行の result の値（英字の名前）を読む"},
//   "処理": ["\"result\":\" の後ろから次の引用符までを取り出す。見つからなければ空文字を返す"],
//   "引数": {"line": "ヘッダ行"},
//   "戻り値": {"name": "終局理由の英字の名前"},
//   "副作用": "なし"
// }
std::string read_result_name(const std::string& line) {
    const std::string key = "\"result\":\"";
    const std::size_t pos = line.find(key);
    if (pos == std::string::npos) {
        return std::string();
    }
    const std::size_t begin = pos + key.size();
    const std::size_t end = line.find('"', begin);
    if (end == std::string::npos) {
        return std::string();
    }
    return line.substr(begin, end - begin);
}

// {
//   "責務": {"result_name": "GameResult を生成器の出力と同じ英字の名前へ変換する"},
//   "処理": ["生成器の result_name と同じ対応（BlackWins・WhiteWins・Draw・MaxPlyReached）を返す"],
//   "引数": {"result": "終局理由"},
//   "戻り値": {"name": "英字の名前"},
//   "副作用": "なし"
// }
std::string result_name(GameResult result) {
    switch (result) {
        case GameResult::BlackWins:
            return "BlackWins";
        case GameResult::WhiteWins:
            return "WhiteWins";
        case GameResult::Draw:
            return "Draw";
        case GameResult::MaxPlyReached:
            return "MaxPlyReached";
    }
    return "Unknown";
}

// {
//   "責務": {"test_judge_order_at_max_plies": "初期局面を開始局面とし、手数上限で止まる局の終局判定が play_out と一致することを検査する"},
//   "処理": [
//     "play_out を初期局面と max_plies で呼び、期待する終局理由と手数を得る",
//     "generate_selfplay を seed 1、1局、同じ max_plies で呼び、出力を行に分ける",
//     "先頭行がヘッダ1つだけであることを確かめる",
//     "ヘッダの plies と result が play_out の結果と一致することを確かめる",
//     "局面行数が 1 + 手数 + 1（開始局面を含む履歴）と一致することを確かめる"
//   ],
//   "引数": {"max_plies": "1局の手数上限（短い局面に限るため 2 以下を使う）"},
//   "戻り値": {"void": "戻り値は無し"},
//   "副作用": "g_failures を変更する場合がある"
// }
void test_judge_order_at_max_plies(int max_plies) {
    const PlayResult expected = play_out(make_initial_position(), max_plies);
    const std::string expected_name = result_name(expected.result);

    std::string out;
    generate_selfplay(1u, 1, max_plies, out);
    const std::vector<std::string> lines = split_lines(out);

    if (!check(!lines.empty(), "終局判定: 生成器の出力が空になった")) {
        return;
    }
    check(is_header(lines[0]), "終局判定: 先頭行がヘッダではない");

    std::size_t header_count = 0;
    for (const std::string& line : lines) {
        if (is_header(line)) {
            ++header_count;
        }
    }
    check(header_count == 1, "終局判定: 1局の出力にヘッダが1つだけになっていない");

    check(read_int_after(lines[0], "\"plies\":") == expected.plies,
          "終局判定: 生成器の手数が play_out の手数と一致しない");
    check(read_result_name(lines[0]) == expected_name,
          "終局判定: 生成器の終局理由が play_out の終局理由と一致しない");

    // 開始局面を含む履歴の局面行数は 手数 + 1 になる。
    const std::size_t expected_lines = 1 + static_cast<std::size_t>(expected.plies) + 1;
    check(lines.size() == expected_lines, "終局判定: 行数が 1 + 手数 + 1 と一致しない");
}

}  // namespace

// {
//   "責務": {"main": "判定順の検査を実行し、失敗が無ければ0で終了する"},
//   "処理": [
//     "手数上限 0 と 2 の初期局面で、生成器と play_out の終局判定を比べる",
//     "失敗が1件でもあれば非0を返す"
//   ],
//   "戻り値": {"exit_code": "全件合格なら 0、失敗があれば 1"},
//   "副作用": "標準出力・標準エラーへ結果を出力する"
// }
int main() {
    // 手数上限 0 は、合法手の有無の判定の後に手数上限で止まる場合を確かめる。
    test_judge_order_at_max_plies(0);
    // 手数上限 2 は、初期局面から2手進んで手数上限で止まる場合を確かめる。
    test_judge_order_at_max_plies(2);

    if (g_failures != 0) {
        std::fprintf(stderr, "selfplay_judge_order_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("selfplay_judge_order_test: 全件合格\n");
    return 0;
}

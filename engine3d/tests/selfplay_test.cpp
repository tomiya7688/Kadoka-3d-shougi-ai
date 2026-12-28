// 三次元将棋の seed 付き自己対局生成（generate_selfplay）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 検査は同じ seed での完全一致、行数、各行の JSONL 形式（改行を含まない）です。

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_jsonl.hpp"
#include "kadoka/shogi3d/selfplay.hpp"

namespace {

using kadoka::shogi3d::append_jsonl_line;
using kadoka::shogi3d::generate_selfplay;
using kadoka::shogi3d::parse_jsonl_line;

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
bool is_header(std::string_view line) {
    return line.substr(0, 8) == "{\"kind\":";
}

// {
//   "責務": {"header_plies": "ヘッダ行から手数の値を取り出す"},
//   "処理": ["\"plies\":" の後ろの数字を読む。見つからなければ -1 を返す"],
//   "引数": {"line": "ヘッダ行"},
//   "戻り値": {"plies": "手数。取り出せなければ -1"},
//   "副作用": "なし"
// }
int header_plies(const std::string& line) {
    const std::string key = "\"plies\":";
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
//   "責務": {"test_same_seed_is_identical": "同じ seed と引数で2回生成した出力が完全に一致することを検査する"},
//   "処理": [
//     "seed 7、1局、手数上限 2 で2回生成する（Debug では合法手生成が1回1秒超のため数手に絞る）",
//     "2つの文字列が完全に一致することを確かめる",
//     "空でないことを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_same_seed_is_identical() {
    std::string first;
    std::string second;
    generate_selfplay(7u, 1, 2, first);
    generate_selfplay(7u, 1, 2, second);
    check(!first.empty(), "同じ seed: 出力が空になった");
    check(first == second, "同じ seed: 2回の出力が一致しない");
}

// {
//   "責務": {"test_line_count_and_format": "1局の行数と各行の JSONL 形式を検査する"},
//   "処理": [
//     "seed 3、1局、手数上限 2 で生成する",
//     "先頭行がヘッダであることと、手数を読み取れることを確かめる",
//     "行数が 1 + 手数 以上であることを確かめる",
//     "ヘッダ以外の各行を parse_jsonl_line で読み、append_jsonl_line で同じ文字列へ戻ることを確かめる",
//     "全行に改行文字（CR）が無いことを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_line_count_and_format() {
    std::string out;
    generate_selfplay(3u, 1, 2, out);
    const std::vector<std::string> lines = split_lines(out);
    check(!lines.empty(), "1局: 行が1つも無い");
    if (lines.empty()) {
        return;
    }

    check(is_header(lines[0]), "1局: 先頭行がヘッダではない");
    const int plies = header_plies(lines[0]);
    check(plies >= 0, "1局: ヘッダから手数を読めない");
    check(static_cast<int>(lines.size()) >= 1 + plies, "1局: 行数が 1 + 手数 に届かない");

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        check(line.find('\r') == std::string::npos, "1局: 行に CR が含まれる");
        if (is_header(line)) {
            check(line.find("\"generator_version\":1") != std::string::npos,
                  "1局: ヘッダに生成器の版が無い");
            continue;
        }
        std::string error;
        const auto pos = parse_jsonl_line(line, &error);
        if (!check(pos.has_value(), "1局: 局面行が parse_jsonl_line で読めない")) {
            continue;
        }
        std::string again;
        append_jsonl_line(again, *pos);
        check(again == line + "\n", "1局: 局面行が append_jsonl_line の形式と一致しない");
    }
}

}  // namespace

int main() {
    test_same_seed_is_identical();
    test_line_count_and_format();

    if (g_failures != 0) {
        std::fprintf(stderr, "selfplay_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("selfplay_test: all passed\n");
    return 0;
}

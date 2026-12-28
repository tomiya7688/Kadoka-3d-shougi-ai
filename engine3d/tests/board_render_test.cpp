// board_render.hpp の render_board_text を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 検査は (a) 先手の玉の文字、(b) 層の数、(c) 同じ局面は同じ出力、(d) 持ち駒の行の変化、の4点です。

#include "kadoka/shogi3d/board_render.hpp"

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::render_board_text;
using kadoka::shogi3d::Square3D;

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
//   "責務": {"split_lines": "改行で区切られた文字列を行の配列にする"},
//   "処理": ["改行の位置で分け、空でない区間を順に集める"],
//   "引数": {"text": "分割する文字列"},
//   "戻り値": {"lines": "行の配列"}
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
//   "責務": {"count_layers": "出力中の層の見出し（z=）の数を数える"},
//   "処理": ["文字列中の「z=」の出現回数を数える"],
//   "引数": {"text": "検査する出力"},
//   "戻り値": {"count": "層の見出しの数"}
// }
int count_layers(const std::string& text) {
    int count = 0;
    std::size_t pos = 0;
    while ((pos = text.find("z=", pos)) != std::string::npos) {
        ++count;
        pos += 2;
    }
    return count;
}

// {
//   "責務": {"hand_line": "出力中の持ち駒の行を取り出す"},
//   "処理": ["「持ち駒」を含む行を先頭から探して返す", "見つからなければ空文字列を返す"],
//   "引数": {"text": "検査する出力"},
//   "戻り値": {"line": "持ち駒の行。無ければ空"}
// }
std::string hand_line(const std::string& text) {
    for (const std::string& line : split_lines(text)) {
        if (line.find("持ち駒") != std::string::npos) {
            return line;
        }
    }
    return "";
}

// {
//   "責務": {"black_king_cell": "先手の玉（5,9,5）が描かれる行の、該当マスの文字を取り出す"},
//   "処理": [
//     "z=4..6 の中段の断面は、3行目の見出しの後の列番号行から9行目（y=9）にあたる",
//     "断面の幅は 22 文字、断面どうしの間隔は 2 文字で、z=5 は中央の断面",
//     "x=5 のマスは断面内で 3 + (x-1)*2 + 1 文字目にある"
//   ],
//   "引数": {"text": "検査する出力"},
//   "戻り値": {"cell": "マスの2文字。行が見つからなければ空文字列"}
// }
std::string black_king_cell(const std::string& text) {
    const std::vector<std::string> lines = split_lines(text);
    // 上段は 見出し・列番号・9行・空行の計12行です。中段の見出しは 0 始まりで 12 行目、列番号は 13 行目です。
    // 中段の y=9 は見出しの 10 行後（12 + 2 + 8 = 22）になります。
    constexpr std::size_t kMiddleTitleIndex = 12;
    constexpr std::size_t kRowY9Index = kMiddleTitleIndex + 2 + 8;
    if (lines.size() <= kRowY9Index) {
        return "";
    }
    const std::string& row = lines[kRowY9Index];
    constexpr std::size_t kBoardStride = 22 + 2;
    constexpr std::size_t kMiddleBoardOffset = kBoardStride;
    const std::size_t cell_pos = kMiddleBoardOffset + 3 + (5 - 1) * 2;
    if (row.size() < cell_pos + 2) {
        return "";
    }
    return row.substr(cell_pos, 2);
}

}  // namespace

int main() {
    // (a) 初期局面の出力に、先手の玉（5,9,5）の文字が含まれます。
    const Position3D initial = make_initial_position();
    const std::string initial_text = render_board_text(initial);
    CHECK(initial_text.find('K') != std::string::npos);
    CHECK(black_king_cell(initial_text) == " K");

    // (b) 層の数は 9 です。
    CHECK(count_layers(initial_text) == 9);

    // (c) 同じ局面からは同じ出力になります（別に作った同じ局面も含む）。
    CHECK(render_board_text(initial) == initial_text);
    CHECK(render_board_text(make_initial_position()) == initial_text);

    // (d) 持ち駒を1枚持たせると、持ち駒の行が変わります。
    Position3D with_hand = make_initial_position();
    CHECK(with_hand.add_hand(Color::Black, PieceType::Pawn));
    const std::string hand_text = render_board_text(with_hand);
    CHECK(hand_text != initial_text);
    CHECK(hand_line(hand_text) != hand_line(initial_text));
    CHECK(hand_line(hand_text).find("P1") != std::string::npos);

    // 盤の描画そのものは、持ち駒の行を除けば変わりません。
    const auto strip_hand = [](const std::string& text) {
        std::string out;
        for (const std::string& line : split_lines(text)) {
            if (line.find("持ち駒") == std::string::npos) {
                out += line + '\n';
            }
        }
        return out;
    };
    CHECK(strip_hand(hand_text) == strip_hand(initial_text));

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    std::printf("board_render_test: 全件合格\n");
    return 0;
}

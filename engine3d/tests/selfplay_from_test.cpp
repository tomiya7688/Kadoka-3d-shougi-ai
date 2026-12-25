// 三次元将棋の自己対局生成（generate_selfplay_from と generate_selfplay）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 検査は開始局面に詰みを置いたときの終局理由、初期局面との一致（既存の出力の維持）、引数の検証です。
// 千日手の検査は、乱数で手を選ぶため同じ局面を4回出す局を確実に作れず、Debug で時間もかかるので省きます。

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_jsonl.hpp"
#include "kadoka/shogi3d/selfplay.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::generate_selfplay;
using kadoka::shogi3d::generate_selfplay_from;
using kadoka::shogi3d::legal_moves;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::parse_jsonl_line;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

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
//   "責務": {"place": "指定マスに駒を置き、置けたかを返す"},
//   "処理": ["Position3D::set_piece で駒を置く"],
//   "引数": {
//     "pos": "駒を置く局面",
//     "x": "筋 1..9",
//     "y": "段 1..9",
//     "z": "層 1..9",
//     "type": "駒の種類",
//     "color": "駒の手番"
//   },
//   "戻り値": {"ok": "置けたら true"},
//   "副作用": "pos の盤面を変更する"
// }
bool place(Position3D& pos, std::uint8_t x, std::uint8_t y, std::uint8_t z, PieceType type, Color color) {
    return pos.set_piece(Square3D{x, y, z}, Piece{type, color});
}

// {
//   "責務": {"make_mate_position": "先手王(1,1,1)が3枚の後手飛車で詰んでいる局面を作る"},
//   "処理": [
//     "空の局面に先手王(1,1,1)と後手飛車(3,1,1)・(9,1,1)・(1,9,2)を置く（legal_moves_test の詰み局面と同じ）",
//     "手番は先手（Position3D::empty の既定）"
//   ],
//   "戻り値": {"pos": "先手番で合法手が無い局面"},
//   "副作用": "なし"
// }
Position3D make_mate_position() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::White);
    place(pos, 9, 1, 1, PieceType::Rook, Color::White);
    place(pos, 1, 9, 2, PieceType::Rook, Color::White);
    return pos;
}

// {
//   "責務": {"test_mate_start_ends_without_moves": "詰みの局面から始めると、手数0で手番側の負けとして終局することを検査する"},
//   "処理": [
//     "詰みの局面に合法手が無いことを確かめる（前提）",
//     "generate_selfplay_from に詰みを渡し、seed 1、1局、手数上限 2 で生成する",
//     "出力は局のヘッダ1行と開始局面の1行の計2行であることを確かめる",
//     "ヘッダの手数が 0、結果が先手の負けを表す WhiteWins であることを確かめる",
//     "局面行が parse_jsonl_line で読め、開始局面と同じ手番であることを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_mate_start_ends_without_moves() {
    const Position3D mate = make_mate_position();
    check(legal_moves(mate).empty(), "詰み: 前提の局面に合法手があってはならない");

    std::string out;
    generate_selfplay_from(mate, 1u, 1, 2, out);
    const std::vector<std::string> lines = split_lines(out);
    if (!check(lines.size() == 2, "詰み: 出力は局のヘッダと開始局面の2行であるはず")) {
        return;
    }

    const std::string& header = lines[0];
    check(header.find("\"plies\":0") != std::string::npos, "詰み: 手数が 0 ではない");
    check(header.find("\"result\":\"WhiteWins\"") != std::string::npos,
          "詰み: 先手番で合法手が無いので後手の勝ち（WhiteWins）のはず");

    std::string error;
    const auto pos = parse_jsonl_line(lines[1], &error);
    if (check(pos.has_value(), "詰み: 開始局面の行が parse_jsonl_line で読めない")) {
        check(pos->side_to_move() == Color::Black, "詰み: 局面行の手番が先手ではない");
    }
}

// {
//   "責務": {"test_invalid_arguments": "generate_selfplay_from が負の games と max_plies を拒否することを検査する"},
//   "処理": [
//     "games が負なら std::invalid_argument が投げられることを確かめる",
//     "max_plies が負なら std::invalid_argument が投げられることを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_invalid_arguments() {
    const Position3D mate = make_mate_position();
    std::string out;
    bool threw_games = false;
    try {
        generate_selfplay_from(mate, 1u, -1, 2, out);
    } catch (const std::invalid_argument&) {
        threw_games = true;
    }
    check(threw_games, "引数: games が負のとき invalid_argument が投げられない");

    bool threw_plies = false;
    try {
        generate_selfplay_from(mate, 1u, 1, -1, out);
    } catch (const std::invalid_argument&) {
        threw_plies = true;
    }
    check(threw_plies, "引数: max_plies が負のとき invalid_argument が投げられない");
    check(out.empty(), "引数: 拒否した場合は out を変えないはず");
}

// {
//   "責務": {"test_wrapper_matches_initial_start": "generate_selfplay が make_initial_position を開始局面にした generate_selfplay_from と一致することを検査する"},
//   "処理": [
//     "seed 5、1局、手数上限 2 で generate_selfplay の出力を得る",
//     "同じ引数で generate_selfplay_from に make_initial_position() を渡した出力を得る",
//     "2つの出力が完全に一致し、空でないことを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_wrapper_matches_initial_start() {
    std::string direct;
    std::string via_from;
    generate_selfplay(5u, 1, 2, direct);
    generate_selfplay_from(make_initial_position(), 5u, 1, 2, via_from);
    check(!direct.empty(), "既存出力: generate_selfplay の出力が空になった");
    check(direct == via_from, "既存出力: generate_selfplay と初期局面の generate_selfplay_from が一致しない");
}

}  // namespace

int main() {
    test_mate_start_ends_without_moves();
    test_invalid_arguments();
    test_wrapper_matches_initial_start();

    if (g_failures != 0) {
        std::fprintf(stderr, "selfplay_from_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("selfplay_from_test: all passed\n");
    return 0;
}

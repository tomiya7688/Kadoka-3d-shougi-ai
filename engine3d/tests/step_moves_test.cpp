// 飛び駒以外の移動先候補（step_destinations）と香の移動先候補（lance_destinations）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "kadoka/shogi3d/step_moves.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Board3D;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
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
        std::fprintf(stderr, "FAILED: %s\n", message);
    }
    return cond;
}

// {
//   "責務": {"contains": "候補一覧に指定マスが含まれるかを調べる"},
//   "処理": ["一覧を先頭から比較し、一致するものがあれば true を返す"],
//   "引数": {"list": "候補一覧", "sq": "探す座標"},
//   "戻り値": {"found": "含まれていれば true"}
// }
bool contains(const std::vector<Square3D>& list, Square3D sq) {
    return std::find(list.begin(), list.end(), sq) != list.end();
}

// {
//   "責務": {"all_valid": "候補一覧の全座標が盤内にあるかを調べる"},
//   "処理": ["各要素の valid() を確認する"],
//   "引数": {"list": "候補一覧"},
//   "戻り値": {"ok": "全て盤内なら true"}
// }
bool all_valid(const std::vector<Square3D>& list) {
    return std::all_of(list.begin(), list.end(), [](Square3D sq) { return sq.valid(); });
}

// {
//   "責務": {"make_board": "全マスが空の盤面を作る"},
//   "処理": ["値初期化した Board3D を返す（各 Piece は None）"],
//   "戻り値": {"board": "空の盤面"}
// }
Board3D make_board() {
    return Board3D{};
}

// {
//   "責務": {"place": "盤面の指定マスに駒を置く"},
//   "処理": ["添字を square_index で求め、そこへ駒を書き込む"],
//   "引数": {"board": "書き込む盤面", "sq": "置くマス", "type": "駒種", "color": "手番"},
//   "副作用": "board を変更する"
// }
void place(Board3D& board, Square3D sq, PieceType type, Color color) {
    board[kadoka::shogi3d::square_index(sq)] = Piece{type, color};
}

// {
//   "責務": {"test_counts_at_center": "盤中央での駒種ごとの候補数を検査する"},
//   "処理": [
//     "先手の King=26、Gold=18、Silver=13、Knight=4、Pawn=1 を確認する",
//     "Lance・Bishop・Rook は step_destinations で 0 件であることを確認する"
//   ],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_counts_at_center() {
    const Square3D c{5, 5, 5};
    using kadoka::shogi3d::step_destinations;
    check(step_destinations(PieceType::King, Color::Black, c).size() == 26, "中央の先手King は 26");
    check(step_destinations(PieceType::Gold, Color::Black, c).size() == 18, "中央の先手Gold は 18");
    check(step_destinations(PieceType::Silver, Color::Black, c).size() == 13, "中央の先手Silver は 13");
    check(step_destinations(PieceType::Knight, Color::Black, c).size() == 4, "中央の先手Knight は 4");
    check(step_destinations(PieceType::Pawn, Color::Black, c).size() == 1, "中央の先手Pawn は 1");
    check(step_destinations(PieceType::Lance, Color::Black, c).empty(), "Lance は step_destinations で空");
    check(step_destinations(PieceType::Bishop, Color::Black, c).empty(), "Bishop は step_destinations で空");
    check(step_destinations(PieceType::Rook, Color::Black, c).empty(), "Rook は step_destinations で空");
    check(step_destinations(PieceType::None, Color::Black, c).empty(), "None は空");
}

// {
//   "責務": {"test_corner_king": "頂点（1,1,1）の先手Kingが盤内の7マスだけを候補にすることを検査する"},
//   "処理": ["候補数が 7 であり、全て盤内であることを確認する"],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_corner_king() {
    const auto moves = kadoka::shogi3d::step_destinations(PieceType::King, Color::Black, Square3D{1, 1, 1});
    check(moves.size() == 7, "頂点(1,1,1)の先手King は 7");
    check(all_valid(moves), "頂点のKing候補は全て盤内");
}

// {
//   "責務": {"test_pawn_direction": "歩の前方向が手番ごとに正しいことを検査する"},
//   "処理": ["後手Pawnは (5,6,5) のみ、先手Pawnは (5,4,5) のみであることを確認する"],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_pawn_direction() {
    const auto white = kadoka::shogi3d::step_destinations(PieceType::Pawn, Color::White, Square3D{5, 5, 5});
    check(white.size() == 1 && white[0] == (Square3D{5, 6, 5}), "後手Pawnは (5,6,5) のみ");
    const auto black = kadoka::shogi3d::step_destinations(PieceType::Pawn, Color::Black, Square3D{5, 5, 5});
    check(black.size() == 1 && black[0] == (Square3D{5, 4, 5}), "先手Pawnは (5,4,5) のみ");
}

// {
//   "責務": {"test_gold_excludes_back": "先手Goldが後方の斜めと上下層の後方3マスを含まないことを検査する"},
//   "処理": [
//     "後方（y=6）の除外対象 (4,6,5),(6,6,5) と (4..6,6,4),(4..6,6,6) を含まないことを確認する",
//     "前方 (5,4,5) と後方中央 (5,6,5) は含むことを確認する"
//   ],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_gold_excludes_back() {
    const auto gold = kadoka::shogi3d::step_destinations(PieceType::Gold, Color::Black, Square3D{5, 5, 5});
    check(!contains(gold, Square3D{4, 6, 5}), "Goldは後方の(4,6,5)を含まない");
    check(!contains(gold, Square3D{6, 6, 5}), "Goldは後方の(6,6,5)を含まない");
    check(!contains(gold, Square3D{4, 6, 4}), "Goldは後方上下層の(4,6,4)を含まない");
    check(!contains(gold, Square3D{5, 6, 4}), "Goldは後方上下層の(5,6,4)を含まない");
    check(!contains(gold, Square3D{6, 6, 4}), "Goldは後方上下層の(6,6,4)を含まない");
    check(!contains(gold, Square3D{4, 6, 6}), "Goldは後方上下層の(4,6,6)を含まない");
    check(!contains(gold, Square3D{5, 6, 6}), "Goldは後方上下層の(5,6,6)を含まない");
    check(!contains(gold, Square3D{6, 6, 6}), "Goldは後方上下層の(6,6,6)を含まない");
    check(contains(gold, Square3D{5, 4, 5}), "Goldは前方(5,4,5)を含む");
    check(contains(gold, Square3D{5, 6, 5}), "Goldは後方中央(5,6,5)を含む");
}

// {
//   "責務": {"test_silver_and_knight": "銀と桂の具体的な候補マスを検査する"},
//   "処理": [
//     "銀は後方斜め (4,6,4),(6,6,4),(4,6,6),(6,6,6) を含み、後方中央 (5,6,5) を含まないことを確認する",
//     "桂は (4,3,4),(6,3,4),(4,3,6),(6,3,6) の4マスであることを確認する"
//   ],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_silver_and_knight() {
    const auto silver = kadoka::shogi3d::step_destinations(PieceType::Silver, Color::Black, Square3D{5, 5, 5});
    check(contains(silver, Square3D{4, 6, 4}), "Silverは後方斜め(4,6,4)を含む");
    check(contains(silver, Square3D{6, 6, 6}), "Silverは後方斜め(6,6,6)を含む");
    check(!contains(silver, Square3D{5, 6, 5}), "Silverは後方中央(5,6,5)を含まない");
    const auto knight = kadoka::shogi3d::step_destinations(PieceType::Knight, Color::Black, Square3D{5, 5, 5});
    check(knight.size() == 4, "Knightは4マス");
    check(contains(knight, Square3D{4, 3, 4}) && contains(knight, Square3D{6, 3, 6}), "Knightは前方2段の左右上下");
}

// {
//   "責務": {"test_lance_empty_board": "空盤の先手Lanceが前方へ盤端まで候補を出すことを検査する"},
//   "処理": ["(5,4,5)..(5,1,5) の4マスだけが候補になることを確認する"],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_lance_empty_board() {
    const Board3D board = make_board();
    const auto moves = kadoka::shogi3d::lance_destinations(board, Color::Black, Square3D{5, 5, 5});
    check(moves.size() == 4, "空盤の先手Lanceは4マス");
    for (int y = 1; y <= 4; ++y) {
        check(contains(moves, Square3D{5, static_cast<std::uint8_t>(y), 5}), "空盤の先手Lanceは (5,y,5) を含む");
    }
    check(all_valid(moves), "空盤の先手Lanceは全て盤内");
}

// {
//   "責務": {"test_lance_blocked": "味方と敵による停止と捕獲の扱いを検査する"},
//   "処理": [
//     "味方が (5,3,5) にいれば候補は (5,4,5) のみ",
//     "敵が (5,3,5) にいれば候補は (5,4,5) と (5,3,5)"
//   ],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_lance_blocked() {
    Board3D friendly = make_board();
    place(friendly, Square3D{5, 3, 5}, PieceType::Pawn, Color::Black);
    const auto own = kadoka::shogi3d::lance_destinations(friendly, Color::Black, Square3D{5, 5, 5});
    check(own.size() == 1 && own[0] == (Square3D{5, 4, 5}), "味方で止まる時は(5,4,5)のみ");

    Board3D enemy = make_board();
    place(enemy, Square3D{5, 3, 5}, PieceType::Pawn, Color::White);
    const auto capture = kadoka::shogi3d::lance_destinations(enemy, Color::Black, Square3D{5, 5, 5});
    check(capture.size() == 2, "敵で止まる時は2マス（捕獲マスを含む）");
    check(contains(capture, Square3D{5, 3, 5}), "敵の駒のマスは捕獲候補に含む");
    check(!contains(capture, Square3D{5, 2, 5}), "敵の先は候補に含まない");
}

// {
//   "責務": {"test_lance_white_direction": "後手Lanceが y 増加方向へ進むことを検査する"},
//   "処理": ["空盤の後手Lance (5,5,5) は (5,6,5)..(5,9,5) の4マスになることを確認する"],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_lance_white_direction() {
    const Board3D board = make_board();
    const auto moves = kadoka::shogi3d::lance_destinations(board, Color::White, Square3D{5, 5, 5});
    check(moves.size() == 4, "空盤の後手Lanceは4マス");
    check(contains(moves, Square3D{5, 9, 5}), "後手Lanceは (5,9,5) まで進む");
}

}  // namespace

// {
//   "責務": {"main": "step_moves の検査をすべて実行し、結果を終了コードで返す"},
//   "処理": ["各テスト関数を呼ぶ", "失敗が0件なら 0、1件以上なら 1 を返す"],
//   "戻り値": {"code": "0 なら全て成功、1 なら失敗あり"},
//   "副作用": "失敗内容を標準エラーへ出力する"
// }
int main() {
    test_counts_at_center();
    test_corner_king();
    test_pawn_direction();
    test_gold_excludes_back();
    test_silver_and_knight();
    test_lance_empty_board();
    test_lance_blocked();
    test_lance_white_direction();
    if (g_failures != 0) {
        std::fprintf(stderr, "失敗: %d 件\n", g_failures);
        return 1;
    }
    std::printf("step_moves_test: all passed\n");
    return 0;
}

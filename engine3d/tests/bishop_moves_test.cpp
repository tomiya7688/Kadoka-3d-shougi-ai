// bishop_moves.hpp の角行の移動先候補を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/bishop_moves.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace {

using kadoka::shogi3d::Board3D;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Square3D;
using kadoka::shogi3d::bishop_destinations;
using kadoka::shogi3d::square_index;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["cond が false なら式と行番号を標準エラーへ出す", "失敗件数を1増やす"],
//   "引数": {"cond": "検査する条件", "expr": "条件の文字列", "line": "検査した行番号"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": {"g_failures": "失敗時に増える"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"contains": "候補列に指定座標が含まれるかを調べる"},
//   "処理": ["候補列を先頭から走査し、一致する座標があれば true を返す"],
//   "引数": {"list": "候補の座標列", "sq": "探す座標"},
//   "戻り値": {"found": "含まれていれば true"}
// }
bool contains(const std::vector<Square3D>& list, Square3D sq) {
    return std::find(list.begin(), list.end(), sq) != list.end();
}

// {
//   "責務": {"put": "盤面の指定マスに駒を置く"},
//   "処理": ["添字を求めて Piece を代入する"],
//   "引数": {"board": "書き込む盤面", "sq": "置くマス", "type": "駒種", "color": "手番"},
//   "副作用": {"board": "指定マスの内容が変わる"}
// }
void put(Board3D& board, Square3D sq, PieceType type, Color color) {
    board[square_index(sq)] = Piece{type, color};
}

// {
//   "責務": {"test_empty_board_count": "空盤の中央からの角行候補数が 224 であることを検査する"},
//   "処理": ["空盤を作り (5,5,5) から候補を求める", "件数が 224 であることを検査する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_empty_board_count() {
    Board3D board{};
    const auto moves = bishop_destinations(board, Color::Black, Square3D{5, 5, 5});
    CHECK(moves.size() == 224);
}

// {
//   "責務": {"test_geometry": "幾何条件の許容・不許容を検査する"},
//   "処理": [
//     "(7,7,5) 差(2,2,0) は候補であることを確認する",
//     "(7,6,5) 差(2,1,0) は候補でないことを確認する",
//     "(7,7,7) 差(2,2,2) は候補であることを確認する"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_geometry() {
    Board3D board{};
    const auto moves = bishop_destinations(board, Color::Black, Square3D{5, 5, 5});
    CHECK(contains(moves, Square3D{7, 7, 5}));
    CHECK(!contains(moves, Square3D{7, 6, 5}));
    CHECK(contains(moves, Square3D{7, 7, 7}));
}

// {
//   "責務": {"test_blocking": "直方体の内部の駒による遮蔽と、外部の駒が遮蔽しないことを検査する"},
//   "処理": [
//     "(6,6,5) に駒があると (7,7,5) へは不可になることを確認する",
//     "直方体の外の (8,8,5) の駒は (7,7,5) への移動を遮らないことを確認する"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_blocking() {
    Board3D blocked{};
    put(blocked, Square3D{6, 6, 5}, PieceType::Pawn, Color::White);
    const auto moves_blocked = bishop_destinations(blocked, Color::Black, Square3D{5, 5, 5});
    CHECK(!contains(moves_blocked, Square3D{7, 7, 5}));

    Board3D outside{};
    put(outside, Square3D{8, 8, 5}, PieceType::Pawn, Color::White);
    const auto moves_outside = bishop_destinations(outside, Color::Black, Square3D{5, 5, 5});
    CHECK(contains(moves_outside, Square3D{7, 7, 5}));
}

// {
//   "責務": {"test_capture_and_friend": "終点の敵駒は候補に含まれ、味方駒は除外されることを検査する"},
//   "処理": [
//     "(7,7,5) に後手の駒を置くと候補に含まれることを確認する",
//     "(7,7,5) に先手の駒を置くと候補から除かれることを確認する"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_capture_and_friend() {
    Board3D enemy{};
    put(enemy, Square3D{7, 7, 5}, PieceType::Pawn, Color::White);
    const auto moves_enemy = bishop_destinations(enemy, Color::Black, Square3D{5, 5, 5});
    CHECK(contains(moves_enemy, Square3D{7, 7, 5}));

    Board3D friend_board{};
    put(friend_board, Square3D{7, 7, 5}, PieceType::Pawn, Color::Black);
    const auto moves_friend = bishop_destinations(friend_board, Color::Black, Square3D{5, 5, 5});
    CHECK(!contains(moves_friend, Square3D{7, 7, 5}));
}

// {
//   "責務": {"test_invalid_from": "盤外の始点では候補が空になることを検査する"},
//   "処理": ["x が 0 の始点で候補を求め、空であることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_invalid_from() {
    Board3D board{};
    const auto moves = bishop_destinations(board, Color::Black, Square3D{0, 5, 5});
    CHECK(moves.empty());
}

}  // namespace

// {
//   "責務": {"main": "角行候補のテストを順に実行し、結果を終了コードで返す"},
//   "処理": ["各検査関数を呼ぶ", "失敗が1件でもあれば 1 を返す"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"code": "全件成功なら 0、失敗ありなら 1"}
// }
int main() {
    test_empty_board_count();
    test_geometry();
    test_blocking();
    test_capture_and_friend();
    test_invalid_from();

    if (g_failures != 0) {
        std::fprintf(stderr, "角行テスト失敗: %d 件\n", g_failures);
        return 1;
    }
    std::printf("角行テスト: すべて成功\n");
    return 0;
}

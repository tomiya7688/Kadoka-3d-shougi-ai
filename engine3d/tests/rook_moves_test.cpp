// rook_moves.hpp の rook_destinations を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 遮蔽規則は暫定（Issue #4〜#10で確定）のため、暫定規則に基づく期待値です。

#include "kadoka/shogi3d/rook_moves.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace {

using kadoka::shogi3d::Board3D;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::rook_destinations;
using kadoka::shogi3d::Square3D;
using kadoka::shogi3d::square_index;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["condition が false なら行番号と説明を標準エラーへ出力する", "失敗時は g_failures を1増やす"],
//   "引数": {"condition": "検査する条件", "label": "失敗時に表示する説明", "line": "呼び出し元の行番号"},
//   "副作用": "失敗時に標準エラーへ出力し、g_failures を変更する"
// }
void check(bool condition, const char* label, int line) {
    if (!condition) {
        std::fprintf(stderr, "失敗: %s (line %d)\n", label, line);
        ++g_failures;
    }
}

// {
//   "責務": {"make_square": "成分の int から Square3D を作る"},
//   "処理": ["各成分を std::uint8_t にキャストして Square3D を返す"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "作成した座標"}
// }
Square3D make_square(int x, int y, int z) {
    return Square3D{
        static_cast<std::uint8_t>(x),
        static_cast<std::uint8_t>(y),
        static_cast<std::uint8_t>(z),
    };
}

// {
//   "責務": {"place": "盤上の指定マスに駒を置く"},
//   "処理": ["square_index で添字を求め、盤の該当要素へ駒を代入する"],
//   "引数": {"board": "書き込む盤面", "sq": "置くマス", "type": "駒種", "color": "駒の手番"},
//   "副作用": "board を変更する"
// }
void place(Board3D& board, Square3D sq, PieceType type, Color color) {
    board[square_index(sq)] = Piece{type, color};
}

// {
//   "責務": {"contains": "候補列に指定座標が含まれるかを判定する"},
//   "処理": ["std::find で一致する要素を探す"],
//   "引数": {"list": "候補列", "sq": "探す座標"},
//   "戻り値": {"found": "含まれれば true"}
// }
bool contains(const std::vector<Square3D>& list, Square3D sq) {
    return std::find(list.begin(), list.end(), sq) != list.end();
}

// {
//   "責務": {"test_empty_center_and_corner": "空盤で中央と角の候補数が216になることを検査する"},
//   "処理": [
//     "(5,5,5) の候補数を検査する",
//     "(1,1,1) の候補数を検査する",
//     "候補に始点自身が含まれないことと、全候補が1座標を共有することを検査する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_empty_center_and_corner() {
    const Board3D empty_board{};

    const auto center = rook_destinations(empty_board, Color::Black, make_square(5, 5, 5));
    check(center.size() == 216, "中央(5,5,5)の空盤候補は216", __LINE__);
    check(!contains(center, make_square(5, 5, 5)), "始点自身は候補に含まれない", __LINE__);

    bool all_share = true;
    for (const auto& sq : center) {
        all_share = all_share && (sq.x == 5 || sq.y == 5 || sq.z == 5);
    }
    check(all_share, "中央の候補は全て1座標を共有する", __LINE__);

    const auto corner = rook_destinations(empty_board, Color::Black, make_square(1, 1, 1));
    check(corner.size() == 216, "角(1,1,1)の空盤候補は216", __LINE__);
}

// {
//   "責務": {"test_invalid_from": "盤外の始点では候補が空になることを検査する"},
//   "処理": ["(0,1,1) を始点として候補が0件であることを検査する"],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_invalid_from() {
    const Board3D empty_board{};
    const auto result = rook_destinations(empty_board, Color::Black, make_square(0, 1, 1));
    check(result.empty(), "盤外の始点は候補0件", __LINE__);
}

// {
//   "責務": {"test_friendly_blocks_line": "同一直線上の味方駒で遮られ、手前までは移動できることを検査する"},
//   "処理": [
//     "始点(5,5,5)の z 方向に味方の歩を(5,5,7)へ置く",
//     "(5,5,6) は候補、(5,5,7) は味方のため除外、(5,5,8)(5,5,9) は遮蔽で除外されることを確認する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_friendly_blocks_line() {
    Board3D board{};
    place(board, make_square(5, 5, 7), PieceType::Pawn, Color::Black);
    const auto result = rook_destinations(board, Color::Black, make_square(5, 5, 5));
    check(contains(result, make_square(5, 5, 6)), "味方の手前(5,5,6)は候補", __LINE__);
    check(!contains(result, make_square(5, 5, 7)), "味方駒の地点(5,5,7)は除外", __LINE__);
    check(!contains(result, make_square(5, 5, 8)), "味方の奥(5,5,8)は遮蔽で除外", __LINE__);
    check(!contains(result, make_square(5, 5, 9)), "味方の奥(5,5,9)は遮蔽で除外", __LINE__);
    check(contains(result, make_square(5, 5, 1)), "反対側の(5,5,1)は候補", __LINE__);
}

// {
//   "責務": {"test_enemy_capture_stops_line": "敵駒の地点は捕獲として候補に含み、その先は不可となることを検査する"},
//   "処理": [
//     "始点(5,5,5)の z 方向に敵の歩を(5,5,7)へ置く",
//     "(5,5,7) は候補、(5,5,8)(5,5,9) は除外されることを確認する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_enemy_capture_stops_line() {
    Board3D board{};
    place(board, make_square(5, 5, 7), PieceType::Pawn, Color::White);
    const auto result = rook_destinations(board, Color::Black, make_square(5, 5, 5));
    check(contains(result, make_square(5, 5, 6)), "敵の手前(5,5,6)は候補", __LINE__);
    check(contains(result, make_square(5, 5, 7)), "敵駒の地点(5,5,7)は捕獲として候補", __LINE__);
    check(!contains(result, make_square(5, 5, 8)), "敵の奥(5,5,8)は遮蔽で除外", __LINE__);
    check(!contains(result, make_square(5, 5, 9)), "敵の奥(5,5,9)は遮蔽で除外", __LINE__);
}

// {
//   "責務": {"test_box_interior_blocks": "直方体の内部に別軸の駒があれば遮蔽されることを検査する"},
//   "処理": [
//     "始点(5,5,5)から(5,8,8)への直方体（x=5, y=5..8, z=5..8）の内部(5,6,6)に味方駒を置く",
//     "(5,8,8) は遮蔽で除外、直方体の外の (5,5,8) は候補のままであることを確認する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_box_interior_blocks() {
    Board3D board{};
    place(board, make_square(5, 6, 6), PieceType::Pawn, Color::Black);
    const auto result = rook_destinations(board, Color::Black, make_square(5, 5, 5));
    check(!contains(result, make_square(5, 8, 8)), "直方体内部の駒で(5,8,8)は遮蔽", __LINE__);
    check(contains(result, make_square(5, 5, 8)), "直方体外の(5,5,8)は候補のまま", __LINE__);
    check(contains(result, make_square(5, 6, 5)), "直方体内の終点(5,6,5)は候補のまま", __LINE__);
}

// {
//   "責務": {"test_box_boundary_blocks": "直方体の境界面上の駒が遮蔽することを検査する"},
//   "処理": [
//     "始点(5,5,5)の x=5 面の境界上(5,7,5)に敵駒を置く",
//     "(5,8,5) への移動は境界面上の駒で遮蔽されて除外されることを確認する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_box_boundary_blocks() {
    Board3D board{};
    place(board, make_square(5, 7, 5), PieceType::Pawn, Color::White);
    const auto result = rook_destinations(board, Color::Black, make_square(5, 5, 5));
    check(contains(result, make_square(5, 7, 5)), "境界上の敵駒(5,7,5)は捕獲として候補", __LINE__);
    check(!contains(result, make_square(5, 8, 5)), "境界上の駒の奥(5,8,5)は遮蔽で除外", __LINE__);
}

// {
//   "責務": {"test_friendly_target_excluded": "終点が味方駒なら候補から除くことを検査する"},
//   "処理": ["始点(5,5,5)の x 方向に味方駒を(1,5,5)へ置き、(1,5,5)が候補から除かれることを確認する"],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_friendly_target_excluded() {
    Board3D board{};
    place(board, make_square(1, 5, 5), PieceType::Gold, Color::Black);
    const auto result = rook_destinations(board, Color::Black, make_square(5, 5, 5));
    check(!contains(result, make_square(1, 5, 5)), "終点が味方駒なら候補から除く", __LINE__);
    check(contains(result, make_square(2, 5, 5)), "味方の手前(2,5,5)は候補", __LINE__);
}

}  // namespace

// {
//   "責務": {"main": "飛車の移動先候補の検査をすべて実行し、結果の終了コードを返す"},
//   "処理": ["各検査関数を呼び出す", "失敗が1件でもあれば 1、なければ 0 を返す"],
//   "戻り値": {"exit_code": "成功なら 0、失敗があれば 1"}
// }
int main() {
    test_empty_center_and_corner();
    test_invalid_from();
    test_friendly_blocks_line();
    test_enemy_capture_stops_line();
    test_box_interior_blocks();
    test_box_boundary_blocks();
    test_friendly_target_excluded();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    std::puts("rook_moves_test: すべて成功");
    return 0;
}

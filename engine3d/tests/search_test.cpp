// search.hpp の深さ制限付き αβ 探索（choose_move）を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/search.hpp"

#include <cstdio>
#include <optional>
#include <type_traits>
#include <utility>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::choose_move;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

// 根の戻り値型が深さによらず同じ型であることを、コンパイル時に検査します。
static_assert(std::is_same_v<decltype(choose_move(std::declval<const Position3D&>(), 0)),
                             decltype(choose_move(std::declval<const Position3D&>(), 1))>);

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

// 検査マクロです。式の文字列と行番号を check へ渡します。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"same_move": "2つの指し手が同じ内容かを比較する"},
//   "処理": ["移動元の有無と座標、移動先、打つ駒、成りの有無を順に比較する"],
//   "引数": {"lhs": "比較元の指し手", "rhs": "比較先の指し手"},
//   "戻り値": {"same": "全項目が一致すれば true"},
//   "副作用": "なし"
// }
bool same_move(const Move3D& lhs, const Move3D& rhs) {
    if (lhs.from.has_value() != rhs.from.has_value()) {
        return false;
    }
    if (lhs.from.has_value() && !(*lhs.from == *rhs.from)) {
        return false;
    }
    return lhs.to == rhs.to && lhs.drop_piece == rhs.drop_piece && lhs.promote == rhs.promote;
}

// {
//   "責務": {"make_capture_position": "先手の飛が後手の飛を1マス離れた直線上で取れる局面を作る"},
//   "処理": [
//     "空の盤に両玉を遠いマスへ置く（先手玉 (1,9,9)、後手玉 (9,1,9)）",
//     "先手の飛を (1,1,1)、後手の飛を (1,5,1) に置く（間の (1,2,1)〜(1,4,1) は空）",
//     "手番を先手にする"
//   ],
//   "引数": {},
//   "戻り値": {"pos": "先手が飛で後手の飛を取れる局面"},
//   "副作用": "なし"
// }
Position3D make_capture_position() {
    Position3D pos;
    pos.set_piece(Square3D{1, 9, 9}, Piece{PieceType::King, Color::Black});
    pos.set_piece(Square3D{9, 1, 9}, Piece{PieceType::King, Color::White});
    pos.set_piece(Square3D{1, 1, 1}, Piece{PieceType::Rook, Color::Black});
    pos.set_piece(Square3D{1, 5, 1}, Piece{PieceType::Rook, Color::White});
    pos.set_side_to_move(Color::Black);
    return pos;
}

// {
//   "責務": {"test_depth1_takes_rook": "深さ1で、相手の飛を取る手が選ばれることを検査する"},
//   "処理": [
//     "飛を取れる局面で choose_move(pos, 1) を呼ぶ",
//     "選ばれた手の移動元が (1,1,1)、移動先が (1,5,1) で、打ちや成りでないことを確認する"
//   ],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_depth1_takes_rook() {
    const Position3D pos = make_capture_position();
    const std::optional<Move3D> move = choose_move(pos, 1);
    CHECK(move.has_value());
    if (move.has_value()) {
        CHECK(move->from.has_value());
        CHECK(move->from.has_value() && *move->from == (Square3D{1, 1, 1}));
        CHECK(move->to == (Square3D{1, 5, 1}));
        CHECK(!move->is_drop());
        CHECK(!move->promote);
    }
}

// {
//   "責務": {"test_depth0_and_depth1_both_choose": "深さ0と深さ1のどちらでも手が返ることを検査する"},
//   "処理": [
//     "同じ局面で choose_move(pos, 0) と choose_move(pos, 1) を呼ぶ",
//     "どちらも値を持つことを確認する（戻り値の型は static_assert で同一と検査済み）"
//   ],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_depth0_and_depth1_both_choose() {
    const Position3D pos = make_capture_position();
    const std::optional<Move3D> shallow = choose_move(pos, 0);
    const std::optional<Move3D> deep = choose_move(pos, 1);
    CHECK(shallow.has_value());
    CHECK(deep.has_value());
}

// {
//   "責務": {"test_deterministic": "同じ入力から同じ手が返ることを検査する"},
//   "処理": [
//     "同じ局面と深さ（0, 1, 2）で choose_move を2回ずつ呼ぶ",
//     "各組の指し手が同じ内容であることを確認する"
//   ],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_deterministic() {
    const Position3D pos = make_capture_position();
    for (int depth = 0; depth <= 2; ++depth) {
        const std::optional<Move3D> first = choose_move(pos, depth);
        const std::optional<Move3D> second = choose_move(pos, depth);
        CHECK(first.has_value() && second.has_value());
        if (first.has_value() && second.has_value()) {
            CHECK(same_move(*first, *second));
        }
    }
}

// {
//   "責務": {"test_no_moves_returns_nullopt": "合法手が無い局面で nullopt が返ることを検査する"},
//   "処理": ["駒が1つも無い空の局面（合法手が無い）で choose_move を呼び、値が無いことを確認する"],
//   "副作用": {"g_failures": "値が返れば増える"}
// }
void test_no_moves_returns_nullopt() {
    const Position3D pos;
    CHECK(!choose_move(pos, 1).has_value());
}

}  // namespace

// {
//   "責務": {"main": "探索の検査を順に実行し、結果を終了コードで返す"},
//   "処理": ["各検査関数を呼び出す", "失敗が1件でもあれば非0を返す"],
//   "戻り値": {"code": "全件成功なら 0、失敗があれば 1"}
// }
int main() {
    test_depth1_takes_rook();
    test_depth0_and_depth1_both_choose();
    test_deterministic();
    test_no_moves_returns_nullopt();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    std::printf("search_test: すべて成功\n");
    return 0;
}

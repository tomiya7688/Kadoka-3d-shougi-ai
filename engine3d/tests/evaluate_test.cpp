// evaluate.hpp の静的評価（駒割）を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/evaluate.hpp"

#include <cstdio>

#include "kadoka/shogi3d/initial_position.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::evaluate_material;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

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
//   "責務": {"test_initial_is_zero": "初期配置の駒割が 0 になることを検査する"},
//   "処理": ["make_initial_position の局面を評価し、結果が 0 であることを確認する"],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_initial_is_zero() {
    const Position3D pos = make_initial_position();
    CHECK(evaluate_material(pos) == 0);
}

// {
//   "責務": {"test_black_rook_in_hand": "先手が飛を持ち駒に加えると +10 になることを検査する"},
//   "処理": [
//     "初期配置に先手の飛を1枚持ち駒として加える",
//     "評価値が 0 から +10 になることを確認する"
//   ],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_black_rook_in_hand() {
    Position3D pos = make_initial_position();
    CHECK(pos.add_hand(Color::Black, PieceType::Rook));
    CHECK(evaluate_material(pos) == 10);
}

// {
//   "責務": {"test_white_pawn_removed": "後手の盤上の歩を除くと先手が +1 になることを検査する"},
//   "処理": [
//     "初期配置で (x=1, y=3, z=1) が後手の歩であることを確認する",
//     "そのマスを空にし、評価値が +1 になることを確認する"
//   ],
//   "副作用": {"g_failures": "不一致なら増える"}
// }
void test_white_pawn_removed() {
    Position3D pos = make_initial_position();
    const Square3D sq{1, 3, 1};

    const auto before = pos.piece_at(sq);
    CHECK(before.has_value());
    CHECK(before.has_value() && before->type == PieceType::Pawn);
    CHECK(before.has_value() && before->color == Color::White);

    CHECK(pos.set_piece(sq, Piece{PieceType::None, Color::Black}));
    CHECK(evaluate_material(pos) == 1);
}

}  // namespace

// {
//   "責務": {"main": "評価関数の検査を順に実行し、結果を終了コードで返す"},
//   "処理": ["各検査関数を呼び出す", "失敗が1件でもあれば非0を返す"],
//   "戻り値": {"code": "全件成功なら 0、失敗があれば 1"}
// }
int main() {
    test_initial_is_zero();
    test_black_rook_in_hand();
    test_white_pawn_removed();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    std::printf("evaluate_test: すべて成功\n");
    return 0;
}

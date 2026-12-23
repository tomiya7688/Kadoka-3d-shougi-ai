// 三次元将棋（9x9x9）の初期配置を作る関数の実装です。
// 玉・金・銀・桂・香、歩、角・飛を公式サイトの座標どおりに盤へ置きます。

#include "kadoka/shogi3d/initial_position.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"place": "指定マスに駒を置く（初期配置用の内部ヘルパー）"},
//   "処理": ["set_piece で駒を書き込む", "座標は呼び出し側の定数で範囲内が保証される"],
//   "引数": {
//     "pos": "書き込み先の局面",
//     "x": "筋 1..9",
//     "y": "段 1..9",
//     "z": "層 1..9",
//     "color": "駒の手番",
//     "type": "駒の種類"
//   },
//   "副作用": "pos の盤面を変更する"
// }
void place(Position3D& pos, int x, int y, int z, Color color, PieceType type) {
    // 座標は定数で与えられ範囲内のため、set_piece の戻り値は常に true になる。
    pos.set_piece(Square3D{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y),
                           static_cast<std::uint8_t>(z)},
                  Piece{type, color});
}

// {
//   "責務": {"back_rank_type": "背面四角形の層 i から駒種を決める"},
//   "処理": ["i=0 なら King、1 なら Gold、2 なら Silver、3 なら Knight、4 なら Lance を返す"],
//   "引数": {"ring": "中心からの距離 i（0..4）"},
//   "戻り値": {"type": "その位置に置く駒種"}
// }
PieceType back_rank_type(int ring) {
    switch (ring) {
        case 0:
            return PieceType::King;
        case 1:
            return PieceType::Gold;
        case 2:
            return PieceType::Silver;
        case 3:
            return PieceType::Knight;
        default:
            return PieceType::Lance;
    }
}

// {
//   "責務": {"place_back_ranks": "玉・金・銀・桂・香を両側の背面に置く"},
//   "処理": [
//     "x,z を 1..9 で走査する",
//     "i = max(|x-5|, |z-5|) で駒種を決める",
//     "White は y=1、Black は y=9 の位置に置く"
//   ],
//   "引数": {"pos": "書き込み先の局面"},
//   "副作用": "pos の盤面を変更する"
// }
void place_back_ranks(Position3D& pos) {
    for (int x = 1; x <= 9; ++x) {
        for (int z = 1; z <= 9; ++z) {
            const int ring = std::max(std::abs(x - 5), std::abs(z - 5));
            const PieceType type = back_rank_type(ring);
            place(pos, x, 1, z, Color::White, type);
            place(pos, x, 9, z, Color::Black, type);
        }
    }
}

// {
//   "責務": {"place_pawns": "歩を両側の全81マスに置く"},
//   "処理": ["White は y=3、Black は y=7 の x,z 全マスに歩を置く"],
//   "引数": {"pos": "書き込み先の局面"},
//   "副作用": "pos の盤面を変更する"
// }
void place_pawns(Position3D& pos) {
    for (int x = 1; x <= 9; ++x) {
        for (int z = 1; z <= 9; ++z) {
            place(pos, x, 3, z, Color::White, PieceType::Pawn);
            place(pos, x, 7, z, Color::Black, PieceType::Pawn);
        }
    }
}

// {
//   "責務": {"place_bishops_and_rooks": "角と飛を各側12枚ずつ置く"},
//   "処理": [
//     "White 角: (2,2,z) z=2..8 と (x,2,2) x=3..7",
//     "White 飛: (8,2,z) z=2..8 と (x,2,8) x=3..7",
//     "Black 飛: (2,8,z) z=2..8 と (x,8,2) x=3..7",
//     "Black 角: (8,8,z) z=2..8 と (x,8,8) x=3..7",
//     "各集合は互いに重ならないため、二重配置は起きない"
//   ],
//   "引数": {"pos": "書き込み先の局面"},
//   "副作用": "pos の盤面を変更する"
// }
void place_bishops_and_rooks(Position3D& pos) {
    for (int k = 2; k <= 8; ++k) {
        place(pos, 2, 2, k, Color::White, PieceType::Bishop);
        place(pos, 8, 2, k, Color::White, PieceType::Rook);
        place(pos, 2, 8, k, Color::Black, PieceType::Rook);
        place(pos, 8, 8, k, Color::Black, PieceType::Bishop);
    }
    for (int x = 3; x <= 7; ++x) {
        place(pos, x, 2, 2, Color::White, PieceType::Bishop);
        place(pos, x, 2, 8, Color::White, PieceType::Rook);
        place(pos, x, 8, 2, Color::Black, PieceType::Rook);
        place(pos, x, 8, 8, Color::Black, PieceType::Bishop);
    }
}

}  // namespace

// {
//   "責務": {"make_initial_position": "公式サイトの初期配置を持つ Position3D を作る"},
//   "処理": [
//     "空の局面（手番 Black、手数 0、持ち駒なし）を作る",
//     "玉・金・銀・桂・香を背面に置く",
//     "歩を y=3 と y=7 の全マスに置く",
//     "角と飛を各側12枚ずつ置く"
//   ],
//   "戻り値": {"position": "総数372枚（各側186枚）の初期局面"},
//   "補足": {"根拠": "公式サイトのJSバンドル由来。座標の対応は公式の読み込み処理で確認済み"}
// }
Position3D make_initial_position() {
    Position3D pos = Position3D::empty();
    place_back_ranks(pos);
    place_pawns(pos);
    place_bishops_and_rooks(pos);
    return pos;
}

}  // namespace kadoka::shogi3d

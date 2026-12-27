#ifndef KADOKA_SHOGI3D_POSITION_HASH_HPP
#define KADOKA_SHOGI3D_POSITION_HASH_HPP

// 三次元将棋の局面の位置ハッシュ（Zobrist 方式）を提供するヘッダです。
// 盤面・持ち駒・手番から決まる 64 ビット値を作り、同一局面の数え上げ（千日手判定など）に使います。
// 乱数の表は固定の seed から決定的に作るため、どの実行でも同じ局面は同じ値になります。

#include <cstdint>

#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"position_hash": "局面の盤面・持ち駒・手番から 64 ビットの位置ハッシュを求める"},
//   "処理": [
//     "盤の各マスについて、駒があれば（マス・手番・駒種）に対応する乱数を XOR する",
//     "持ち駒は手番ごと・駒種ごとに、枚数 1..n の乱数を順に XOR する（枚数 n に応じた値になる）",
//     "手番が White なら手番用の乱数を XOR する（Black の時は XOR しない）",
//     "乱数は固定 seed から決定的に生成する"
//   ],
//   "引数": {"pos": "ハッシュを求める局面"},
//   "戻り値": {"hash": "局面の 64 ビット位置ハッシュ"},
//   "補足": {
//     "含まないもの": "手数（ply）は含めない。同一局面の判定に手数を使わないため",
//     "決定性": "同じ盤面・持ち駒・手番の局面は、実行や呼び出し順によらず同じ値になる"
//   }
// }
std::uint64_t position_hash(const Position3D& pos);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_POSITION_HASH_HPP

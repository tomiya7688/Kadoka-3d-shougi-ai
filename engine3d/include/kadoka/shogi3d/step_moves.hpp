#ifndef KADOKA_SHOGI3D_STEP_MOVES_HPP
#define KADOKA_SHOGI3D_STEP_MOVES_HPP

// 三次元将棋（9x9x9）の飛び駒以外の駒について、移動先候補を求めるヘッダです。
// 盤の外を除いた候補の形だけを返し、味方駒への移動や捕獲の可否を判定する責務は含みません。

#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"step_destinations": "飛び駒以外の駒が1手で動ける候補マスを返す"},
//   "処理": [
//     "前方 f = forward_y(color)、後方 back = -f とする",
//     "King・Horse・Dragon は 26 近傍（全0を除く）を候補とする",
//     "Gold と成駒（ProPawn・ProLance・ProKnight・ProSilver）は 26 近傍から後方の 8 マスを除いた 18 マスを候補とする",
//     "Silver は前方 9 マスと後方斜め 4 マスの計 13 マスを候補とする",
//     "Knight は前方2段の左右上下 4 マスを候補とする",
//     "Pawn は前方 1 マスを候補とする",
//     "Lance・Bishop・Rook・None は空を返す（Lance は lance_destinations で扱う）",
//     "盤の外（各成分 1..9 の範囲外）の候補は除外する"
//   ],
//   "引数": {
//     "type": "駒の種類",
//     "color": "駒の手番（前方向の決定に使う）",
//     "from": "移動元の座標（候補には含めない）"
//   },
//   "戻り値": {"destinations": "移動先候補の一覧。候補がなければ空"},
//   "副作用": "なし",
//   "補足": {"暫定": "規則の細部は暫定（Issue #4〜#10で確定）"}
// }
std::vector<Square3D> step_destinations(PieceType type, Color color, Square3D from);

// {
//   "責務": {"lance_destinations": "香（Lance）が前方へ進める候補マスを返す"},
//   "処理": [
//     "前方 f = forward_y(color) の方向へ、同じ x と z のまま 1 マスずつ進む",
//     "盤の外に出たら止まる",
//     "駒があるマスに着いたら止まる。その駒が敵なら、そのマスを候補に含める",
//     "味方の駒があるマスは候補に含めない"
//   ],
//   "引数": {
//     "board": "盤面（駒配置）",
//     "color": "香の手番（前方向の決定に使う）",
//     "from": "香の座標（候補には含めない）"
//   },
//   "戻り値": {"destinations": "移動先候補の一覧。from が盤外なら空"},
//   "副作用": "なし",
//   "補足": {"前提": "盤面の添字は square_index で求める"}
// }
std::vector<Square3D> lance_destinations(const Board3D& board, Color color, Square3D from);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_STEP_MOVES_HPP

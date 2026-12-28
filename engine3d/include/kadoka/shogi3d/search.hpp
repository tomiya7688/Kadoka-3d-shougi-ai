#ifndef KADOKA_SHOGI3D_SEARCH_HPP
#define KADOKA_SHOGI3D_SEARCH_HPP

// 三次元将棋（9x9x9）の深さ制限付き αβ 探索で指し手を選ぶ機能を宣言するヘッダです。
// 評価は evaluate_material（先手視点の駒割）を手番の符号で反転して使う negamax 形式です。

#include <optional>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"choose_move": "深さ制限付きの αβ 探索で、手番側の最善の合法手を1つ選ぶ"},
//   "処理": [
//     "legal_moves で根の合法手を生成順のまま並べる",
//     "各手を apply_move で適用し、子局面を negamax（深さ depth − 1、窓は根の α/β）で評価する",
//     "子の評価を符号反転した値が現在の最善を厳密に上回る手だけを採用する（同点は先に生成された手を残す）",
//     "合法手が無ければ nullopt を返す"
//   ],
//   "引数": {
//     "pos": "手番と盤面を持つ局面（変更しない）",
//     "depth": "探索の深さ（手数）。子局面は depth − 1 の静的評価で打ち切る。0 以下なら子局面を静的評価して選ぶ"
//   },
//   "戻り値": {"move": "選ばれた指し手。合法手が無ければ nullopt"},
//   "副作用": "なし（pos は変更しない）",
//   "補足": {
//     "詰み": "手が無い局面は手番側の負けとして大きな負の値（kMateScore の反転）を返す。深さ 0 の局面は静的評価のみで詰みを見ない",
//     "決定性": "同じ入力には常に同じ手を返す（乱数・時刻を使わず、手の順序は合法手の生成順のまま）",
//     "暫定": "持将棋・千日手・反復の扱いは行わない。手の並べ替えや置換表は持たない（最小の探索）"
//   }
// }
std::optional<Move3D> choose_move(const Position3D& pos, int depth);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_SEARCH_HPP

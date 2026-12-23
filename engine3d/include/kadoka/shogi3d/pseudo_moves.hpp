#ifndef KADOKA_SHOGI3D_PSEUDO_MOVES_HPP
#define KADOKA_SHOGI3D_PSEUDO_MOVES_HPP

// 三次元将棋（9x9x9）の手番側の擬似合法手を生成するヘッダです。
// 王手放置・自玉の安全性は見ず、盤上の駒の移動（成り・成らずを含む）と持ち駒の打ちを列挙します。
// 成りエリアの段の範囲と成れる駒種は暫定（Issue #4〜#10で確定）です。公式変種166に行き所のない駒の制約が無いため、強制成りはありません。

#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"generate_pseudo_legal_moves": "手番側の擬似合法手（盤上の移動と持ち駒の打ち）をすべて列挙する"},
//   "処理": [
//     "盤を添字の小さい順に走査し、手番の駒ごとに移動先候補を求める",
//     "候補は味方駒のないマスに限り、同じ手の重複は除く",
//     "Dragon は rook_destinations に step_destinations(King) を加え、Horse は bishop_destinations に step_destinations(King) を加える（暫定）",
//     "移動元か移動先が成りエリアで、駒種が成れる（Pawn・Lance・Knight・Silver・Bishop・Rook）なら成る手と成らない手の両方を生成する",
//     "持ち駒の各種について、盤内の全マスのうち can_drop が true のマスへの打つ手を生成する"
//   ],
//   "引数": {"pos": "手番と盤面を持つ局面（変更しない）"},
//   "戻り値": {"moves": "擬似合法手の一覧。盤上の手を先に、打つ手を後に並べる（順序は生成順）"},
//   "副作用": "なし",
//   "補足": {
//     "非対象": "王手放置・自玉の安全性は判定しない",
//     "暫定（Issue #4〜#10で確定）": "成りエリアは先手 y∈{1,2,3}、後手 y∈{7,8,9}。Dragon・Horse の王近傍は 26 近傍（step の King）を使う。行き所のない駒の制約（強制成り・歩香桂の打ち禁止）は公式変種166に無いため入れない"
//   }
// }
std::vector<Move3D> generate_pseudo_legal_moves(const Position3D& pos);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_PSEUDO_MOVES_HPP

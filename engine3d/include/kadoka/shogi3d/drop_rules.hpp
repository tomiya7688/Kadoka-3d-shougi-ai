#ifndef KADOKA_SHOGI3D_DROP_RULES_HPP
#define KADOKA_SHOGI3D_DROP_RULES_HPP

// 三次元将棋の駒打ち判定を提供するヘッダです。
// 持ち駒を盤上の空きマスへ打てるかを、二歩の判定を含めて検査します。
// 暫定（Issue #4〜#10で確定）: 歩・香の最奥段、桂の最奥2段への打ち禁止は暫定の既定値で、打ち歩詰めは未実装です。

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"can_drop": "指定手番が持ち駒の駒種を指定マスへ打てるかを判定する"},
//   "処理": [
//     "to が盤内でなければ false を返す",
//     "to が空きマスでなければ false を返す",
//     "type が Pawn..Rook（Gold を含む）以外（None・King・成駒）なら false を返す",
//     "持ち駒に type が1枚も無ければ false を返す",
//     "type が Pawn の時は同じ z 層・同じ x 筋に color の Pawn があれば false を返す（二歩）",
//     "type が Pawn・Lance で to が手番の最奥段（先手 y=1、後手 y=9）、または Knight で最奥2段（先手 y∈{1,2}、後手 y∈{8,9}）なら false を返す（暫定）",
//     "すべて満たす時のみ true を返す"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "color": "打つ手番",
//     "type": "打つ駒の種類",
//     "to": "打つマスの座標"
//   },
//   "戻り値": {"ok": "打てる時は true、打てない時は false"},
//   "副作用": "なし",
//   "補足": {
//     "暫定（Issue #4〜#10で確定）": "行き所のない段（歩・香は最奥段、桂は最奥2段）の打ち禁止は暫定の既定値。打ち歩詰めは未実装",
//     "二歩": "同じ層(z)と同じ筋(x)の判定。他の層の同じ筋は別扱い"
//   }
// }
bool can_drop(const Position3D& pos, Color color, PieceType type, Square3D to);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_DROP_RULES_HPP

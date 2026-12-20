#ifndef KADOKA_SHOGI3D_APPLY_MOVE_HPP
#define KADOKA_SHOGI3D_APPLY_MOVE_HPP

// 三次元将棋の指し手を局面へ適用するヘッダです。
// 盤上移動と駒打ちを検証し、適用後の新しい局面を返します。元の局面は変更しません。
// 注意: 駒の移動形状（飛び駒の遮蔽など）は検証しません。形状の検証は別の合法手生成が行います。

#include <optional>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"apply_move": "手番側の指し手を検証して適用し、新しい局面を返す"},
//   "処理": [
//     "to が盤内か検証する",
//     "打ちなら promote が false であることと can_drop を確認し、持ち駒を1枚減らして配置する",
//     "盤上移動なら from に手番側の駒があり、to が味方駒でないことを確認する",
//     "to に敵の王があれば失敗する",
//     "捕獲した駒は取った側の持ち駒へ加える（成駒は基本駒へ戻す）",
//     "盤上移動で歩・香が最奥段、桂が最奥2段へ動く時は promote が必須（強制成り・暫定）。promote が false なら失敗する",
//     "promote が true なら、成れる駒種で移動元か移動先の段が成りエリアにある時だけ成駒へ変える",
//     "手番を反転し、手数を1増やす"
//   ],
//   "引数": {
//     "pos": "適用前の局面（変更しない）",
//     "move": "適用する指し手"
//   },
//   "戻り値": {"next": "適用後の新しい局面。違法な手なら nullopt"},
//   "副作用": "なし（pos は変更しない）",
//   "エラー": "盤外・味方への移動・王の捕獲・成れない駒の成り・成りエリア外の成り・強制成りの不成・不正な打ちは nullopt",
//   "補足": {
//     "成りエリア（暫定（Issue #4〜#10で確定））": "先手は y∈{1,2,3}、後手は y∈{7,8,9}",
//     "強制成り（暫定（Issue #4〜#10で確定））": "歩・香は先手 y=1・後手 y=9、桂は先手 y∈{1,2}・後手 y∈{8,9} への移動で promote が必須",
//     "形状検証": "駒の移動形状（飛び駒の遮蔽など）は検証しない。形状の検証は別の合法手生成が行う"
//   }
// }
std::optional<Position3D> apply_move(const Position3D& pos, const Move3D& move);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_APPLY_MOVE_HPP

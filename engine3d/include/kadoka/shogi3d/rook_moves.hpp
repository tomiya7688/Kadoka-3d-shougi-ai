#ifndef KADOKA_SHOGI3D_ROOK_MOVES_HPP
#define KADOKA_SHOGI3D_ROOK_MOVES_HPP

// 三次元将棋（9x9x9）の飛車の移動先候補を求めるヘッダです。
// 始点と x,y,z のいずれか1座標を共有する盤内の地点を候補とし、遮蔽と味方駒による除外を適用します。
// 遮蔽の規則は暫定であり、確定は Issue #4〜#10 で行います。

#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"rook_destinations": "指定手番の飛車が始点から到達できる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外なら空の候補を返す",
//     "盤内の全マスを z,y,x の順に走査し、from と x,y,z のいずれか1座標を共有する地点（from 自身を除く）を対象にする",
//     "対象マスに味方駒があれば候補から除く",
//     "始点と終点を対角とする境界面を含む軸平行直方体の中に、始点・終点以外の駒が1つでもあれば候補から除く（暫定）",
//     "残った地点を候補とする（空マス、または終点の敵駒＝捕獲）"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "飛車を動かす手番",
//     "from": "飛車の始点"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。走査順（z,y,x の昇順）で並ぶ"},
//   "補足": {
//     "暫定": "遮蔽の判定は直方体内の全マスを見る。確定は Issue #4〜#10 で行う",
//     "非対象": "王手放置・自玉の安全性・成りの扱いは含めない"
//   }
// }
std::vector<Square3D> rook_destinations(const Board3D& board, Color mover, Square3D from);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_ROOK_MOVES_HPP

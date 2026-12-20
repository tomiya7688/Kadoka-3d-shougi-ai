#ifndef KADOKA_SHOGI3D_BISHOP_MOVES_HPP
#define KADOKA_SHOGI3D_BISHOP_MOVES_HPP

// 三次元将棋の角行（Bishop）の移動先候補を求めるヘッダです。
// 候補は「絶対座標差の最大値が少なくとも2成分で同値」の盤内地点で、遮蔽は暫定の直方体判定を使います。

#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"bishop_destinations": "角行が from から到達しうる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外、または board の添字が範囲外なら空を返す",
//     "盤内の全地点を走査し、始点自身を除外する",
//     "差 (dx,dy,dz) の絶対値の最大値が少なくとも2成分で同値の地点だけを候補とする",
//     "【暫定】始点と終点を対角とする境界面を含む軸平行直方体の内部（始点・終点を除く）に駒が1つでもあれば不可とする",
//     "終点に味方駒があれば候補から除き、敵駒があれば捕獲として候補に含める"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "角行を動かす手番",
//     "from": "角行の移動元（盤内であること）"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。順序は添字の昇順"},
//   "補足": {
//     "暫定": "遮蔽は仕様書の『45度長方形方式』ではなく軸平行直方体判定。正確な規則は Issue #4〜#10で確定する",
//     "空盤の値": "(5,5,5) を起点とする空盤では 224 件になる"
//   }
// }
std::vector<Square3D> bishop_destinations(const Board3D& board, Color mover, Square3D from);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_BISHOP_MOVES_HPP

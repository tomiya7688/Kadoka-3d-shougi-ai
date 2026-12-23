#ifndef KADOKA_SHOGI3D_BISHOP_MOVES_HPP
#define KADOKA_SHOGI3D_BISHOP_MOVES_HPP

// 三次元将棋の角行（Bishop）の移動先候補を求めるヘッダです。
// 候補は「絶対座標差の最大値が少なくとも2成分で同値」の盤内地点で、遮蔽は公式サイトの現行仕様の遮蔽集合を使います。

#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"bishop_blocking_squares": "角行の移動 from→to で遮蔽に使われるマスの集合を公式仕様（関数 Oi）どおりに求める"},
//   "処理": [
//     "各軸の差の絶対値の最大 n を求め、n が 0 なら空集合を返す",
//     "平面ペア (x,y,z)、(x,z,y)、(y,z,x) のうち、2軸の差の絶対値が n に等しいものを順に処理する",
//     "l = 1..n と c 軸の値を走査して遮蔽候補マスを集める。終点と盤外は除き、重複は除く"
//   ],
//   "引数": {
//     "from": "角行の移動元（盤内であること）",
//     "to": "角行の移動先（盤内であること）"
//   },
//   "戻り値": {"squares": "遮蔽集合。始点と終点を含まず、重複がない。順序は未規定"},
//   "補足": {"由来": "公式サイトの現行仕様の関数 Oi の移植。遮蔽の判定は、この集合のいずれかに駒があれば不可とする"}
// }
std::vector<Square3D> bishop_blocking_squares(Square3D from, Square3D to);

// {
//   "責務": {"bishop_destinations": "角行が from から到達しうる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外、または board の添字が範囲外なら空を返す",
//     "盤内の全地点を走査し、始点自身を除外する",
//     "差 (dx,dy,dz) の絶対値の最大値が少なくとも2成分で同値の地点だけを候補とする",
//     "bishop_blocking_squares の遮蔽集合のいずれかに駒があれば不可とする",
//     "終点に味方駒があれば候補から除き、敵駒があれば捕獲として候補に含める"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "角行を動かす手番",
//     "from": "角行の移動元（盤内であること）"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。順序は添字の昇順"},
//   "補足": {
//     "遮蔽": "遮蔽は公式サイトの現行仕様の遮蔽集合による（Issue #4〜#10）",
//     "空盤の値": "(5,5,5) を起点とする空盤では 224 件になる"
//   }
// }
std::vector<Square3D> bishop_destinations(const Board3D& board, Color mover, Square3D from);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_BISHOP_MOVES_HPP

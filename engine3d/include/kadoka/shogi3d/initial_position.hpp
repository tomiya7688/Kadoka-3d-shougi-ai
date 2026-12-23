#ifndef KADOKA_SHOGI3D_INITIAL_POSITION_HPP
#define KADOKA_SHOGI3D_INITIAL_POSITION_HPP

// 三次元将棋（9x9x9）の初期配置を作る機能を宣言するヘッダです。
// 公式サイトの初期配置（JSバンドル由来、公式の読み込み処理で座標の対応を確認済み）を再現します。

#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"make_initial_position": "公式サイトの初期配置を持つ Position3D を作る"},
//   "処理": [
//     "玉・金・銀・桂・香を各側の背面に同心四角形で置く（i = max(|x-5|, |z-5|) で種類を決める）",
//     "歩を y=3（White）と y=7（Black）の全81マスに置く",
//     "角と飛を各側12枚ずつ、y=2（White）と y=8（Black）の座標集合に置く",
//     "手番は Black、手数は 0、持ち駒は無しとする"
//   ],
//   "戻り値": {"position": "総数372枚（各側186枚）の初期局面"},
//   "補足": {
//     "座標": "x は筋、y は段、z は層（いずれも 1..9）",
//     "前進": "Black は y 減少、White は y 増加が前進方向",
//     "内訳": "各側 玉1、金8、銀16、桂24、香32、歩81、角12、飛12"
//   }
// }
Position3D make_initial_position();

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_INITIAL_POSITION_HPP

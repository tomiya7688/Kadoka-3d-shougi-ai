// 三次元将棋の基本型ライブラリの翻訳単位です。
// 型と関数は types.hpp にインラインで定義しているため、ここでは配置の前提を静的検査します。

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// 盤面の総マス数が 9 x 9 x 9 と一致することを確認する。
static_assert(kSquareCount == 9 * 9 * 9, "盤面のマス数は 729 である必要があります");

// 手番の反転と前進方向の対応を確認する。
static_assert(opposite(Color::Black) == Color::White, "反対側の手番の定義が不正です");
static_assert(forward_y(Color::Black) == -1, "先手の前進方向は y 減少である必要があります");
static_assert(forward_y(Color::White) == 1, "後手の前進方向は y 増加である必要があります");

}  // namespace kadoka::shogi3d

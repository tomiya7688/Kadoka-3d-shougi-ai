#ifndef KADOKA_SHOGI3D_BOARD_RENDER_HPP
#define KADOKA_SHOGI3D_BOARD_RENDER_HPP

// 9層の3D盤を文字列で表示するヘッダです。
// 層 z=1..9 を 3×3 の並びで 2D 断面として描き、盤の下に先後別の持ち駒を1行で添えます（設計は doc/roadmap/UI_3D_HUMAN.md の案A）。

#include <string>

#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"render_board_text": "局面を9層の2D断面の文字列へ変換する"},
//   "処理": [
//     "層 z=1..9 を上段（1,2,3）・中段（4,5,6）・下段（7,8,9）の3×3に並べる",
//     "各断面に z の見出しと x=1..9 の列番号、y=1..9 の行番号を付ける",
//     "駒は基本駒の1文字記号（P,L,N,S,G,B,R,K）で表し、先手は大文字、後手は小文字にする",
//     "成駒は '+' と基本駒の記号で表す（2文字）。空マスは '.' で表す",
//     "盤の下に先手・後手の持ち駒を1行で並べる（持ち駒がなければ「なし」）"
//   ],
//   "引数": {"pos": "表示する局面"},
//   "戻り値": {"text": "改行で区切った盤の表示文字列（末尾は改行で終わる）"},
//   "補足": {
//     "列": "x は左から右へ 1..9 の順に並ぶ",
//     "行": "y は上から下へ 1..9 の順に並ぶ",
//     "決定性": "同じ局面からは常に同じ文字列を返す"
//   }
// }
std::string render_board_text(const Position3D& pos);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_BOARD_RENDER_HPP

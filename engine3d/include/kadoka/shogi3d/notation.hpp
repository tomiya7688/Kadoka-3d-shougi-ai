#ifndef KADOKA_SHOGI3D_NOTATION_HPP
#define KADOKA_SHOGI3D_NOTATION_HPP

// 三次元将棋の着手記法（移動・成り・打ち）を文字列と Move3D の間で変換するヘッダです。
// 移動は「x1,y1,z1-x2,y2,z2」、成りは末尾の「+」、打ちは「駒記号*x,y,z」（例 "P*5,5,5"）です。

#include <optional>
#include <string>
#include <string_view>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"format_move": "Move3D を着手記法の文字列へ変換する"},
//   "処理": [
//     "駒打ちなら「駒記号*x,y,z」を作る",
//     "移動なら「x1,y1,z1-x2,y2,z2」を作り、成る手なら末尾に「+」を付ける"
//   ],
//   "引数": {"move": "変換する指し手。座標は valid() であること"},
//   "戻り値": {"text": "着手記法の文字列。駒記号に変換できない駒打ちの場合は空文字列"},
//   "補足": {"往復": "parse_move の結果を渡すと、正しい形式の入力文字列と一致する"}
// }
std::string format_move(const Move3D& move);

// {
//   "責務": {"parse_move": "着手記法の文字列を Move3D へ変換する"},
//   "処理": [
//     "末尾の「+」で成りを判定し、打ちなら「*」で駒記号と座標を分ける",
//     "移動なら「-」で移動元と移動先を分け、各座標を 1..9 の範囲で検査する",
//     "不正な入力は例外を使わず nullopt を返す"
//   ],
//   "引数": {
//     "text": "検査する着手記法の文字列",
//     "error": "失敗時の日本語の理由を書き込む先。null でもよい"
//   },
//   "戻り値": {"move": "変換できた指し手。不正な入力は nullopt"},
//   "副作用": "error が null でなく失敗した場合に、理由の文字列を error へ代入する",
//   "エラー": {
//     "区切りの誤り": "「-」「*」「,」の個数や位置が規則と違う",
//     "範囲外": "座標が 1..9 の外、または先頭に 0 が付いている",
//     "未知の駒記号": "P,L,N,S,G,B,R 以外の文字を駒打ちに使った",
//     "成りの誤り": "打ちの手に「+」を付けた"
//   },
//   "補足": "成駒の記号は扱わない（未知の駒記号として拒否する）"
// }
std::optional<Move3D> parse_move(std::string_view text, std::string* error);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_NOTATION_HPP

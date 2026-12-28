#ifndef KADOKA_SHOGI3D_OBSERVATION_PARSE_HPP
#define KADOKA_SHOGI3D_OBSERVATION_PARSE_HPP

// 観測JSON（to_json の出力）を読み戻して PlayerObservation を作る機能を宣言するヘッダです。
// 不正な入力は例外を使わず、nullopt と日本語の理由で返します。
// 読み戻しは to_json の逆変換であり、to_json → parse の往復で元の観測と一致します。

#include <optional>
#include <string>
#include <string_view>

#include "kadoka/shogi3d/player_observation.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"parse_observation_json": "観測JSON文字列を厳格に検証して PlayerObservation を作る"},
//   "処理": [
//     "JSON として閉じており、末尾に余分な文字が無いことを確かめる",
//     "最上位のキーは schema, version, side_to_move, ply, hands, pieces の過不足なしとし、重複を許さない",
//     "schema は kObservationSchema、version は kObservationVersion と一致しなければ nullopt とする",
//     "手番は black か white、手数は0以上の整数とする",
//     "持ち駒は black と white の過不足なしのオブジェクトで、駒名は持ち駒にできる7種に限り、枚数は1以上の整数とする",
//     "盤上の駒は x,y,z が 1..9 の整数、piece は既知の駒名、color は手番、同じ座標の重複を許さない"
//   ],
//   "引数": {
//     "text": "観測JSON文字列（to_json の出力と同じ形式）",
//     "error": "失敗時の理由（日本語）の出力先。nullptr なら書かない"
//   },
//   "戻り値": {"observation": "検証に通った観測。検証に通らなければ nullopt"},
//   "副作用": "失敗時に error が nullptr でなければ理由を書き込む。成功時は error に触れない",
//   "エラー": [
//     "閉じていない JSON、構文の誤り、末尾の余分な文字は構文エラーとして nullopt",
//     "座標が 1..9 の外、未知の駒名、同じ座標の駒の重複、持ち駒にできない駒は nullopt"
//   ],
//   "補足": {"往復": "to_json の出力を読むと、元の観測と同じ手番・手数・持ち駒の並び・駒の並びになる"}
// }
std::optional<PlayerObservation> parse_observation_json(std::string_view text, std::string* error);

} // namespace kadoka::shogi3d

#endif // KADOKA_SHOGI3D_OBSERVATION_PARSE_HPP

#ifndef KADOKA_SHOGI3D_POSITION_JSON_HPP
#define KADOKA_SHOGI3D_POSITION_JSON_HPP

// 三次元将棋の局面を暫定JSON（schema:
// kadoka.3d.position.draft）へ変換する機能を宣言するヘッダです。
// 外部ライブラリを使わず標準ライブラリだけで、書き出しと厳格な読み込みを行います。

#include <optional>
#include <string>
#include <string_view>

#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"kPositionJsonSchema": "暫定局面JSONの schema 名を表す"},
//   "補足": {"状態": "暫定（draft）。公開契約として確定していない"}
// }
inline constexpr std::string_view kPositionJsonSchema =
    "kadoka.3d.position.draft";

// {
//   "責務": {"to_json": "Position3D を暫定JSON文字列へ変換する"},
//   "処理": [
//     "キーの順序を固定した1行のJSON文字列を組み立てる",
//     "pieces は z,y,x の昇順で、空マスは出さない",
//     "hands は枚数が1以上の持ち駒だけを書く",
//     "成駒は pro_pawn などの名前で書く"
//   ],
//   "引数": {"pos": "変換する局面"},
//   "戻り値": {"json": "暫定局面JSONの文字列"},
//   "副作用": "pos を変更しない"
// }
std::string to_json(const Position3D& pos);

// {
//   "責務": {"from_json": "暫定局面JSON文字列を厳格に検証して Position3D を作る"},
//   "処理": [
//     "小さなパーサで JSON 構文を読み、未対応の構文は拒否する",
//     "schema・board_size・座標・駒名・色・手番・持ち駒・ply を検証する",
//     "座標の重複、未知のキー、King や成駒の持ち駒を拒否する"
//   ],
//   "引数": {
//     "text": "読み込む JSON 文字列",
//     "error": "失敗時に日本語の理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"pos": "検証に通った局面。失敗時は nullopt"},
//   "エラー": "検証に失敗した場合は nullopt を返し、error に理由を入れる",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
std::optional<Position3D> from_json(std::string_view text, std::string* error);

} // namespace kadoka::shogi3d

#endif // KADOKA_SHOGI3D_POSITION_JSON_HPP

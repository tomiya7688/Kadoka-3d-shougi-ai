// 三次元将棋の局面を1行1局面の JSONL として書き出し・読み込む実装です。
// 書き出しは position_json の to_json を使い、読み込みは from_json（build_position による検証）へ委ねます。

#include "kadoka/shogi3d/position_jsonl.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_json.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"append_jsonl_line": "局面を1行のJSONとして出力へ追記する"},
//   "処理": [
//     "to_json で1行の局面JSONを作る",
//     "その末尾に改行文字を1つ付けて out へ追記する"
//   ],
//   "引数": {
//     "out": "追記先の文字列。既存の内容は消さない",
//     "pos": "書き出す局面"
//   },
//   "戻り値": {"appended": "追記した文字数"},
//   "副作用": "out に1行分の文字列を追記する",
//   "補足": "JSON 本体に改行は含まれないため、1行が1局面と一致する"
// }
std::size_t append_jsonl_line(std::string& out, const Position3D& pos) {
  // to_json は改行を含まないので、末尾の LF だけが行の区切りになる
  const std::string line = to_json(pos);
  const std::size_t before = out.size();
  out += line;
  out += '\n';
  return out.size() - before;
}

// {
//   "責務": {"parse_jsonl_line": "1行の JSON 文字列を検証して局面を作る"},
//   "処理": [
//     "改行文字（LF・CR）を含む入力は構文不正として拒否する",
//     "from_json で構文と局面の検証を行う（build_position を通る）",
//     "不正な行は例外を投げず、理由を error へ入れて nullopt を返す"
//   ],
//   "引数": {
//     "line": "読み込む1行の文字列（末尾の改行を含まない）",
//     "error": "失敗時に日本語の理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"pos": "検証に通った局面。失敗時は nullopt"},
//   "エラー": "検証に失敗した場合は nullopt を返し、error に理由を入れる",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
std::optional<Position3D> parse_jsonl_line(std::string_view line,
                                           std::string* error) {
  // 1行に改行が残っていると行の区切りが崩れるため、構文の前に拒否する
  if (line.find_first_of("\r\n") != std::string_view::npos) {
    if (error != nullptr) {
      *error = "1行に改行文字を含めることはできません";
    }
    return std::nullopt;
  }
  // 構文と局面の検証は from_json に任せる（例外は使わず戻り値で失敗を返す）
  return from_json(line, error);
}

} // namespace kadoka::shogi3d

// 三次元将棋の対局の補助情報（GameAux）を1行の JSON として作る実装です。
// 着手の文字列は notation の format_move に委ね、盤面の JSON（position_json）には依存しません。

#include "kadoka/shogi3d/game_aux.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

#include "kadoka/shogi3d/notation.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"json_quote": "文字列を JSON の文字列リテラル（両端の引用符を含む）へ変換する"},
//   "処理": [
//     "引用符と逆斜線を二文字のエスケープにする",
//     "改行などの制御文字（0x20 未満）を \\u00XX の形にする",
//     "それ以外の文字はそのまま写す"
//   ],
//   "引数": {"text": "変換する文字列"},
//   "戻り値": {"quoted": "両端に引用符を付けた JSON 文字列"},
//   "副作用": "なし"
// }
std::string json_quote(const std::string& text) {
  std::string quoted = "\"";
  for (const char c : text) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '"') {
      quoted += "\\\"";
    } else if (c == '\\') {
      quoted += "\\\\";
    } else if (uc < 0x20) {
      // 制御文字は改行を含めないよう \u00XX の形にする
      char buf[8];
      std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(uc));
      quoted += buf;
    } else {
      quoted += c;
    }
  }
  quoted += '"';
  return quoted;
}

// {
//   "責務": {"event_type_name": "出来事の種類を JSON の値の文字列へ変換する"},
//   "処理": ["Move は \"move\" を返す"],
//   "引数": {"type": "変換する出来事の種類"},
//   "戻り値": {"name": "JSON の値の文字列"},
//   "副作用": "なし"
// }
const char* event_type_name(GameAuxEventType type) {
  switch (type) {
    case GameAuxEventType::Move:
      return "move";
  }
  return "move";
}

// {
//   "責務": {"result_name": "結果を JSON の値の文字列へ変換する"},
//   "処理": [
//     "Accepted は \"accepted\" を返す",
//     "Illegal は \"illegal\" を返す"
//   ],
//   "引数": {"result": "変換する結果"},
//   "戻り値": {"name": "JSON の値の文字列"},
//   "副作用": "なし"
// }
const char* result_name(GameAuxResult result) {
  switch (result) {
    case GameAuxResult::Accepted:
      return "accepted";
    case GameAuxResult::Illegal:
      return "illegal";
  }
  return "illegal";
}

// {
//   "責務": {"color_name": "手番を JSON の値の文字列へ変換する"},
//   "処理": [
//     "Black は \"black\" を返す",
//     "White は \"white\" を返す"
//   ],
//   "引数": {"color": "変換する手番"},
//   "戻り値": {"name": "JSON の値の文字列"},
//   "副作用": "なし"
// }
const char* color_name(Color color) {
  return color == Color::Black ? "black" : "white";
}

}  // namespace

// {
//   "責務": {"to_json_line": "GameAuxEvent を改行を含まない1行の JSON 文字列へ変換する"},
//   "処理": [
//     "キーの順に game_id・ply・event_index・event_type・actor・action・result・clock を書く",
//     "action は format_move で着手記法の文字列にして書く",
//     "clock は {\"black_ms\":..,\"white_ms\":..} の形で書く",
//     "文字列はJSONの規則に従ってエスケープし、改行は含めない"
//   ],
//   "引数": {"event": "変換する補助情報"},
//   "戻り値": {"line": "改行を含まない1行の JSON 文字列"},
//   "副作用": "なし",
//   "補足": {"キー": "必須項目は全て常に含める。schema 名は含めない"}
// }
std::string to_json_line(const GameAuxEvent& event) {
  std::string line = "{";
  line += "\"game_id\":" + json_quote(event.game_id);
  line += ",\"ply\":" + std::to_string(event.ply);
  line += ",\"event_index\":" + std::to_string(event.event_index);
  line += ",\"event_type\":\"" + std::string(event_type_name(event.event_type)) + "\"";
  line += ",\"actor\":\"" + std::string(color_name(event.actor)) + "\"";
  line += ",\"action\":" + json_quote(format_move(event.action));
  line += ",\"result\":\"" + std::string(result_name(event.result)) + "\"";
  line += ",\"clock\":{\"black_ms\":" + std::to_string(event.black_ms);
  line += ",\"white_ms\":" + std::to_string(event.white_ms) + "}";
  line += "}";
  return line;
}

}  // namespace kadoka::shogi3d

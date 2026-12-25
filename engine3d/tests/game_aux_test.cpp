// GameAux（対局の補助情報）の1行 JSON について、改行なし・必須項目の存在・action と format_move の一致を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <iostream>
#include <optional>
#include <string>

#include "kadoka/shogi3d/game_aux.hpp"
#include "kadoka/shogi3d/notation.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::format_move;
using kadoka::shogi3d::GameAuxEvent;
using kadoka::shogi3d::GameAuxEventType;
using kadoka::shogi3d::GameAuxResult;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Square3D;
using kadoka::shogi3d::to_json_line;

// 失敗した検査の件数です。
int g_failures = 0;

// {
//   "責務": {"expect": "条件を検査し、偽なら失敗として記録する"},
//   "処理": ["condition が偽なら失敗件数を増やし、label を標準エラーへ出す"],
//   "引数": {"condition": "検査する条件", "label": "検査の名前"},
//   "副作用": "g_failures と標準エラー出力を変更する"
// }
void expect(bool condition, const std::string& label) {
  if (!condition) {
    ++g_failures;
    std::cerr << "失敗: " << label << "\n";
  }
}

// {
//   "責務": {"sample_event": "検査に使う補助情報の値を作る"},
//   "処理": [
//     "移動の手（5,5,5 から 5,5,6 へ成る）を action に入れる",
//     "先手・後手の残り時間と手数を固定値で入れる"
//   ],
//   "戻り値": {"event": "検査用の補助情報"},
//   "副作用": "なし"
// }
GameAuxEvent sample_event() {
  GameAuxEvent event;
  event.game_id = "game-1";
  event.ply = 12;
  event.event_index = 11;
  event.event_type = GameAuxEventType::Move;
  event.actor = kadoka::shogi3d::Color::White;
  Move3D move;
  move.from = Square3D{5, 5, 5};
  move.to = Square3D{5, 5, 6};
  move.promote = true;
  event.action = move;
  event.result = GameAuxResult::Accepted;
  event.black_ms = 600000;
  event.white_ms = 591234;
  return event;
}

// {
//   "責務": {"check_no_newline": "1行の JSON に改行文字が含まれないことを検査する"},
//   "処理": ["LF と CR のどちらも含まないことを確かめる"],
//   "引数": {"line": "検査する1行の文字列"},
//   "戻り値": {"ok": "改行を含まなければ true"},
//   "副作用": "なし"
// }
bool check_no_newline(const std::string& line) {
  return line.find('\n') == std::string::npos &&
         line.find('\r') == std::string::npos;
}

// {
//   "責務": {"test_required_keys": "必須項目が全て1行に含まれることを検査する"},
//   "処理": [
//     "各キーを \"キー\": の形で探す",
//     "clock の内側の black_ms・white_ms も探す",
//     "schema 名のキーが含まれないことを確かめる"
//   ],
//   "引数": {"line": "検査する1行の文字列"},
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_required_keys(const std::string& line) {
  const char* keys[] = {"\"game_id\":", "\"ply\":", "\"event_index\":",
                        "\"event_type\":", "\"actor\":", "\"action\":",
                        "\"result\":", "\"clock\":", "\"black_ms\":",
                        "\"white_ms\":"};
  for (const char* key : keys) {
    expect(line.find(key) != std::string::npos,
           std::string("必須項目が含まれる: ") + key);
  }
  expect(line.find("schema") == std::string::npos,
         "未確定の schema 名は含まれない");
}

// {
//   "責務": {"test_line_shape": "代表的な補助情報の1行 JSON の形と値を検査する"},
//   "処理": [
//     "改行が無いことを確かめる",
//     "必須項目を確かめる",
//     "action が format_move の結果と一致することを確かめる",
//     "手番・結果・時計の値が入っていることを確かめる"
//   ],
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_line_shape() {
  const GameAuxEvent event = sample_event();
  const std::string line = to_json_line(event);

  expect(check_no_newline(line), "1行に改行が無い");
  test_required_keys(line);

  const std::string action = format_move(event.action);
  expect(action == "5,5,5-5,5,6+", "format_move の結果が想定どおり");
  expect(line.find("\"action\":\"" + action + "\"") != std::string::npos,
         "action が format_move の結果と一致する");

  expect(line.find("\"actor\":\"white\"") != std::string::npos,
         "actor は後手を white と書く");
  expect(line.find("\"result\":\"accepted\"") != std::string::npos,
         "result は accepted と書く");
  expect(line.find("\"clock\":{\"black_ms\":600000,\"white_ms\":591234}") !=
             std::string::npos,
         "clock は先手・後手の残り時間を書く");
  expect(line.find("\"game_id\":\"game-1\"") != std::string::npos,
         "game_id を書く");
}

// {
//   "責務": {"test_drop_and_escape": "打つ手と特殊文字を含む game_id を検査する"},
//   "処理": [
//     "打つ手の action が format_move の結果と一致することを確かめる",
//     "引用符・改行を含む game_id が改行無しの1行にエスケープされることを確かめる",
//     "result が illegal のとき illegal と書かれることを確かめる"
//   ],
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_drop_and_escape() {
  GameAuxEvent event = sample_event();
  Move3D drop;
  drop.from = std::nullopt;
  drop.to = Square3D{5, 5, 5};
  drop.drop_piece = PieceType::Pawn;
  event.action = drop;
  event.result = GameAuxResult::Illegal;
  event.game_id = "a\"b\nc";

  const std::string line = to_json_line(event);
  const std::string action = format_move(drop);
  expect(action == "P*5,5,5", "打つ手の format_move が想定どおり");
  expect(line.find("\"action\":\"" + action + "\"") != std::string::npos,
         "打つ手の action が format_move の結果と一致する");
  expect(line.find("\"result\":\"illegal\"") != std::string::npos,
         "result は illegal と書く");
  expect(check_no_newline(line), "制御文字を含む game_id でも1行である");
  expect(line.find("\"game_id\":\"a\\\"b\\u000ac\"") != std::string::npos,
         "game_id の引用符と改行がエスケープされる");
}

}  // namespace

int main() {
  test_line_shape();
  test_drop_and_escape();

  if (g_failures != 0) {
    std::cerr << "game_aux_test: 失敗 " << g_failures << " 件\n";
    return 1;
  }
  std::cout << "game_aux_test: すべて成功\n";
  return 0;
}

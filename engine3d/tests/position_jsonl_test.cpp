// 局面 JSONL（1行1局面）の往復・改行なし・不正行の拒否を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <iostream>
#include <optional>
#include <string>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_jsonl.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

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
//   "責務": {"same_position": "2つの局面の盤・持ち駒・手番・手数が一致するかを判定する"},
//   "処理": [
//     "盤の全マスについて駒種と手番を比べる",
//     "両手番の持ち駒枚数を駒種ごとに比べる",
//     "手番と手数を比べる"
//   ],
//   "引数": {"a": "比較する局面", "b": "比較する局面"},
//   "戻り値": {"same": "一致すれば true"}
// }
bool same_position(const kadoka::shogi3d::Position3D& a,
                   const kadoka::shogi3d::Position3D& b) {
  for (std::size_t i = 0; i < kadoka::shogi3d::kSquareCount; ++i) {
    const kadoka::shogi3d::Piece& pa = a.board()[i];
    const kadoka::shogi3d::Piece& pb = b.board()[i];
    if (pa.type != pb.type || pa.color != pb.color) {
      return false;
    }
  }
  const kadoka::shogi3d::PieceType types[] = {
      kadoka::shogi3d::PieceType::Pawn,   kadoka::shogi3d::PieceType::Lance,
      kadoka::shogi3d::PieceType::Knight, kadoka::shogi3d::PieceType::Silver,
      kadoka::shogi3d::PieceType::Gold,   kadoka::shogi3d::PieceType::Bishop,
      kadoka::shogi3d::PieceType::Rook};
  const kadoka::shogi3d::Color colors[] = {kadoka::shogi3d::Color::Black,
                                           kadoka::shogi3d::Color::White};
  for (kadoka::shogi3d::Color color : colors) {
    for (kadoka::shogi3d::PieceType type : types) {
      if (a.hand_count(color, type) != b.hand_count(color, type)) {
        return false;
      }
    }
  }
  return a.side_to_move() == b.side_to_move() && a.ply() == b.ply();
}

// {
//   "責務": {"test_initial_round_trip": "初期配置を1行に書き、読み直して元と一致することを検査する"},
//   "処理": [
//     "初期配置を append_jsonl_line で書き出す",
//     "改行は末尾の1つだけであることを確かめる",
//     "parse_jsonl_line で読み直し、盤・持ち駒・手番・手数の一致を検査する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_initial_round_trip() {
  const kadoka::shogi3d::Position3D initial =
      kadoka::shogi3d::make_initial_position();
  std::string text;
  const std::size_t appended =
      kadoka::shogi3d::append_jsonl_line(text, initial);
  expect(appended == text.size(), "初期配置: 追記文字数が出力長と一致すること");
  expect(!text.empty() && text.back() == '\n',
         "初期配置: 行末に改行が1つ付くこと");

  // 改行は末尾の1つだけで、本体に含まれないこと
  const std::string body = text.substr(0, text.size() - 1);
  expect(body.find('\n') == std::string::npos,
         "初期配置: 1行の本体に改行を含まないこと");
  expect(body.find('\r') == std::string::npos,
         "初期配置: 1行の本体に CR を含まないこと");

  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> back =
      kadoka::shogi3d::parse_jsonl_line(body, &error);
  expect(back.has_value(), "初期配置: 読み直しに成功すること（" + error + "）");
  if (back.has_value()) {
    expect(same_position(initial, *back), "初期配置: 読み直した局面が元と一致すること");
  }
}

// {
//   "責務": {"test_hand_side_ply_round_trip": "持ち駒・後手番・手数を含む局面の往復を検査する"},
//   "処理": [
//     "初期配置に先手の持ち駒と手数を加え、手番を後手にする",
//     "1行に書いて読み直し、一致を検査する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_hand_side_ply_round_trip() {
  kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  expect(pos.add_hand(kadoka::shogi3d::Color::Black,
                      kadoka::shogi3d::PieceType::Pawn),
         "持ち駒: 先手に歩を加えられること");
  pos.set_side_to_move(kadoka::shogi3d::Color::White);
  pos.set_ply(37);

  std::string text;
  kadoka::shogi3d::append_jsonl_line(text, pos);
  const std::string body = text.substr(0, text.size() - 1);
  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> back =
      kadoka::shogi3d::parse_jsonl_line(body, &error);
  expect(back.has_value(), "持ち駒・手番・手数: 読み直しに成功すること（" + error + "）");
  if (back.has_value()) {
    expect(same_position(pos, *back), "持ち駒・手番・手数: 読み直した局面が元と一致すること");
  }
}

// {
//   "責務": {"test_rejects_invalid_lines": "閉じていない JSON や改行入りの行が失敗を返すことを検査する"},
//   "処理": [
//     "閉じ括弧のない JSON を読ませ、nullopt と空でない error を確認する",
//     "改行を含む行を読ませ、nullopt と空でない error を確認する"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_rejects_invalid_lines() {
  const std::string unclosed =
      "{\"schema\":\"kadoka.3d.position.draft\",\"board_size\":[9,9,9]";
  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> pos =
      kadoka::shogi3d::parse_jsonl_line(unclosed, &error);
  expect(!pos.has_value(), "閉じていない JSON: 拒否されること");
  expect(!error.empty(), "閉じていない JSON: error が空でないこと");

  std::string with_newline;
  kadoka::shogi3d::append_jsonl_line(with_newline,
                                     kadoka::shogi3d::make_initial_position());
  error.clear();
  const std::optional<kadoka::shogi3d::Position3D> multi =
      kadoka::shogi3d::parse_jsonl_line(with_newline, &error);
  expect(!multi.has_value(), "改行を含む行: 拒否されること");
  expect(!error.empty(), "改行を含む行: error が空でないこと");
}

} // namespace

int main() {
  test_initial_round_trip();
  test_hand_side_ply_round_trip();
  test_rejects_invalid_lines();

  if (g_failures != 0) {
    std::cerr << "position_jsonl_test: 失敗 " << g_failures << " 件\n";
    return 1;
  }
  std::cout << "position_jsonl_test: すべて成功\n";
  return 0;
}

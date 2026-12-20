// 局面JSON（暫定 schema）の往復と不正入力の拒否を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <iostream>
#include <optional>
#include <string>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_json.hpp"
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
//   "責務": {"expect_rejected": "不正な JSON が nullopt で拒否され、errorが空でないことを検査する"}, "処理": ["from_json を error付きで呼び、拒否と理由の非空を確認する"], "引数": {"text": "検査する JSON文字列", "label": "検査の名前"}, "副作用": "g_failuresを変更する場合がある"
// }
void expect_rejected(const std::string& text, const std::string& label) {
  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> pos =
      kadoka::shogi3d::from_json(text, &error);
  expect(!pos.has_value(), label + ": 拒否されること");
  expect(!error.empty(), label + ": error が空でないこと");
}

// {
//   "責務": {"build_text": "検査用の局面JSON文字列を部品から組み立てる"},
//   "処理": ["各部品を所定の順序で連結する"],
//   "引数": {
//     "board_size": "board_size の値（配列の文字列表現）",
//     "pieces": "pieces の値（配列の文字列表現）",
//     "hands": "hands の値（オブジェクトの文字列表現）",
//     "side": "side_to_move の値（引用符なし）",
//     "ply": "ply の値（数値の文字列表現）",
//     "schema": "schema の値（引用符なし）"
//   },
//   "戻り値": {"text": "組み立てた JSON 文字列"}
// }
std::string build_text(const std::string& board_size, const std::string& pieces,
                       const std::string& hands, const std::string& side,
                       const std::string& ply,
                       const std::string& schema = "kadoka.3d.position.draft") {
  return "{\"schema\":\"" + schema + "\",\"board_size\":" + board_size +
         ",\"pieces\":" + pieces + ",\"hands\":" + hands +
         ",\"side_to_move\":\"" + side + "\",\"ply\":" + ply + "}";
}

// {
//   "責務": {"make_sample":
//     "往復検査用の、王・歩・成駒・持ち駒を含む局面を作る"}, "処理": [
//     "両王・歩・と・馬・龍・成桂を盤の端と中央に置く",
//     "先手に歩2枚と飛1枚、後手に金1枚と角3枚を持たせる",
//     "手番を後手、手数を17にする"
//   ],
//   "戻り値": {"pos": "検査用の局面"}
// }
kadoka::shogi3d::Position3D make_sample() {
  using kadoka::shogi3d::Color;
  using kadoka::shogi3d::Piece;
  using kadoka::shogi3d::PieceType;
  using kadoka::shogi3d::Position3D;
  using kadoka::shogi3d::Square3D;

  Position3D pos = Position3D::empty();
  pos.set_piece(Square3D{5, 5, 5}, Piece{PieceType::King, Color::Black});
  pos.set_piece(Square3D{5, 5, 9}, Piece{PieceType::King, Color::White});
  pos.set_piece(Square3D{1, 1, 1}, Piece{PieceType::Pawn, Color::White});
  pos.set_piece(Square3D{9, 9, 9}, Piece{PieceType::ProPawn, Color::Black});
  pos.set_piece(Square3D{2, 3, 4}, Piece{PieceType::Horse, Color::White});
  pos.set_piece(Square3D{1, 9, 1}, Piece{PieceType::Dragon, Color::Black});
  pos.set_piece(Square3D{7, 7, 2}, Piece{PieceType::ProKnight, Color::White});
  pos.add_hand(Color::Black, PieceType::Pawn);
  pos.add_hand(Color::Black, PieceType::Pawn);
  pos.add_hand(Color::Black, PieceType::Rook);
  pos.add_hand(Color::White, PieceType::Gold);
  pos.add_hand(Color::White, PieceType::Bishop);
  pos.add_hand(Color::White, PieceType::Bishop);
  pos.add_hand(Color::White, PieceType::Bishop);
  pos.set_side_to_move(Color::White);
  pos.set_ply(17);
  return pos;
}

// {
//   "責務": {"same_position":
//     "2つの局面の盤・持ち駒・手番・手数が一致するかを判定する"}, "処理": [
//     "729マスの駒種と手番（空マスは駒種のみ）を比較する",
//     "持ち駒は全駒種・両手番の枚数を比較する",
//     "手番と手数を比較する"
//   ],
//   "引数": {"a": "比較元", "b": "比較先"},
//   "戻り値": {"same": "一致すれば true"}
// }
bool same_position(const kadoka::shogi3d::Position3D& a,
                   const kadoka::shogi3d::Position3D& b) {
  using kadoka::shogi3d::Color;
  using kadoka::shogi3d::PieceType;

  for (std::size_t i = 0; i < kadoka::shogi3d::kSquareCount; ++i) {
    const kadoka::shogi3d::Piece& pa = a.board()[i];
    const kadoka::shogi3d::Piece& pb = b.board()[i];
    if (pa.type != pb.type) {
      return false;
    }
    if (!pa.empty() && pa.color != pb.color) {
      return false;
    }
  }
  const PieceType holdable[] = {
      PieceType::Pawn, PieceType::Lance, PieceType::Knight, PieceType::Silver,
      PieceType::Gold, PieceType::Bishop, PieceType::Rook};
  for (Color color : {Color::Black, Color::White}) {
    for (PieceType type : holdable) {
      if (a.hand_count(color, type) != b.hand_count(color, type)) {
        return false;
      }
    }
  }
  return a.side_to_move() == b.side_to_move() && a.ply() == b.ply();
}

// {
//   "責務": {"test_round_trip": "局面を to_json → from_jsonで往復し、内容が一致することを検査する"}, "処理":
//   ["サンプル局面を書き出して読み直し、盤・持ち駒・手番・手数を比べる"],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_round_trip() {
  const kadoka::shogi3d::Position3D original = make_sample();
  const std::string json = kadoka::shogi3d::to_json(original);

  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> restored =
      kadoka::shogi3d::from_json(json, &error);
  expect(restored.has_value(),
         "往復: 書き出した JSON が読めること（" + error + "）");
  if (restored.has_value()) {
    expect(same_position(original, *restored),
           "往復: 盤・持ち駒・手番・手数が一致すること");
    expect(kadoka::shogi3d::to_json(*restored) == json,
           "往復: 再書き出しが同一文字列になること");
  }
}

// {
//   "責務": {"test_exact_output":
//     "最小局面の書き出し結果が固定の文字列と一致することを検査する"}, "処理":
//   ["王1枚だけの局面を書き出し、期待する文字列と比べる"], "副作用":
//   "g_failures を変更する場合がある"
// }
void test_exact_output() {
  kadoka::shogi3d::Position3D pos = kadoka::shogi3d::Position3D::empty();
  pos.set_piece(kadoka::shogi3d::Square3D{5, 5, 5},
                kadoka::shogi3d::Piece{kadoka::shogi3d::PieceType::King,
                                       kadoka::shogi3d::Color::Black});
  const std::string expected =
      R"({"schema":"kadoka.3d.position.draft","board_size":[9,9,9],"pieces":[{"x":5,"y":5,"z":5,"piece":"king","color":"black"}],"hands":{"black":{},"white":{}},"side_to_move":"black","ply":0})";
  expect(kadoka::shogi3d::to_json(pos) == expected,
         "固定出力: 王1枚の局面の書き出しが一致すること");
}

// {
//   "責務": {"test_accepts_whitespace": "空白と改行を含む正しい JSONを受理することを検査する"}, "処理": ["整形された JSONを読み、成功することを確認する"], "副作用": "g_failuresを変更する場合がある"
// }
void test_accepts_whitespace() {
  const std::string text = R"({
  "schema": "kadoka.3d.position.draft",
  "board_size": [ 9, 9, 9 ],
  "pieces": [
    { "x": 1, "y": 9, "z": 9, "piece": "pro_pawn", "color": "white" }
  ],
  "hands": { "black": { "rook": 2 }, "white": {} },
  "side_to_move": "black",
  "ply": 0
}
)";
  std::string error;
  const std::optional<kadoka::shogi3d::Position3D> pos =
      kadoka::shogi3d::from_json(text, &error);
  expect(pos.has_value(),
         "空白許容: 整形された JSON が読めること（" + error + "）");
  if (pos.has_value()) {
    expect(pos->hand_count(kadoka::shogi3d::Color::Black,
                           kadoka::shogi3d::PieceType::Rook) == 2,
           "空白許容: 持ち駒の枚数が2であること");
  }
}

// {
//   "責務": {"test_rejects_invalid":
//     "不正な入力がそれぞれ拒否され、理由が入ることを検査する"}, "処理":
//   ["schema・board_size・座標・重複・駒名・持ち駒・構文・plyなどの不正例を順に読ませる"], "副作用": "g_failures を変更する場合がある"
// }
void test_rejects_invalid() {
  const std::string king =
      R"({"x":5,"y":5,"z":5,"piece":"king","color":"black"})";
  const std::string no_hands = R"({"black":{},"white":{}})";

  // 基準となる正しい入力は読めること
  expect(kadoka::shogi3d::from_json(
             build_text("[9,9,9]", "[" + king + "]", no_hands, "black", "0"),
             nullptr)
             .has_value(),
         "基準入力: 正しい JSON が読めること");

  expect_rejected(build_text("[9,9,9]", "[" + king + "]", no_hands, "black",
                             "0", "kadoka.3d.position.v2"),
                  "schema違い");
  expect_rejected(
      build_text("[9,9,8]", "[" + king + "]", no_hands, "black", "0"),
      "board_size違い（8）");
  expect_rejected(build_text("[9,9]", "[" + king + "]", no_hands, "black", "0"),
                  "board_size違い（要素数2）");
  expect_rejected(
      build_text("[9,9,9]",
                 R"([{"x":0,"y":5,"z":5,"piece":"king","color":"black"}])",
                 no_hands, "black", "0"),
      "座標0");
  expect_rejected(
      build_text("[9,9,9]",
                 R"([{"x":10,"y":5,"z":5,"piece":"king","color":"black"}])",
                 no_hands, "black", "0"),
      "座標10");
  expect_rejected(
      build_text("[9,9,9]",
                 R"([{"x":5,"y":5,"z":0,"piece":"king","color":"black"}])",
                 no_hands, "black", "0"),
      "z座標0");
  expect_rejected(build_text("[9,9,9]", "[" + king + "," + king + "]", no_hands,
                             "black", "0"),
                  "重複座標");
  expect_rejected(
      build_text("[9,9,9]",
                 R"([{"x":1,"y":1,"z":1,"piece":"queen","color":"black"}])",
                 no_hands, "black", "0"),
      "未知の駒名");
  expect_rejected(
      build_text("[9,9,9]",
                 R"([{"x":1,"y":1,"z":1,"piece":"king","color":"red"}])",
                 no_hands, "black", "0"),
      "未知の色");
  expect_rejected(
      build_text("[9,9,9]", "[" + king + "]", no_hands, "green", "0"),
      "未知の手番");
  expect_rejected(
      build_text("[9,9,9]", "[" + king + "]", no_hands, "black", "-1"),
      "ply が負");
  expect_rejected(
      build_text("[9,9,9]", "[" + king + "]", no_hands, "black", "1.5"),
      "ply が小数");
  expect_rejected(build_text("[9,9,9]", "[" + king + "]",
                             R"({"black":{"king":1},"white":{}})", "black",
                             "0"),
                  "King の持ち駒");
  expect_rejected(build_text("[9,9,9]", "[" + king + "]",
                             R"({"black":{"pro_pawn":1},"white":{}})", "black",
                             "0"),
                  "成駒の持ち駒");
  expect_rejected(build_text("[9,9,9]", "[" + king + "]",
                             R"({"black":{"queen":1},"white":{}})", "black",
                             "0"),
                  "持ち駒の未知の駒名");

  // 構文エラー
  expect_rejected(
      build_text("[9,9,9]", "[" + king + "]", no_hands, "black", "0") + "x",
      "末尾の余分な文字");
  expect_rejected(R"({"schema":"kadoka.3d.position.draft")", "閉じ括弧なし");
  expect_rejected(
      build_text("[9,9,9]", "[" + king + ",]", no_hands, "black", "0"),
      "配列の末尾カンマ");
  expect_rejected(R"({"schema":"kadoka\u0033"})", "未対応の \\u エスケープ");
  expect_rejected("", "空文字列");
}

// {
//   "責務": {"test_null_error_pointer": "error が nullptrでも不正入力で落ちないことを検査する"}, "処理": ["nullptrを渡して不正入力と正しい入力を読ませ、戻り値だけを確認する"], "副作用":
//   "g_failures を変更する場合がある"
// }
void test_null_error_pointer() {
  const std::optional<kadoka::shogi3d::Position3D> bad =
      kadoka::shogi3d::from_json("{", nullptr);
  expect(!bad.has_value(), "nullptr error: 不正入力が nullopt になること");

  const std::optional<kadoka::shogi3d::Position3D> good =
      kadoka::shogi3d::from_json(
          R"({"schema":"kadoka.3d.position.draft","board_size":[9,9,9],"pieces":[],"hands":{"black":{},"white":{}},"side_to_move":"white","ply":3})",
          nullptr);
  expect(good.has_value(), "nullptr error: 正しい入力が読めること");
  if (good.has_value()) {
    expect(good->side_to_move() == kadoka::shogi3d::Color::White,
           "nullptr error: 手番が white であること");
    expect(good->ply() == 3, "nullptr error: 手数が3であること");
  }
}

} // namespace

int main() {
  test_round_trip();
  test_exact_output();
  test_accepts_whitespace();
  test_rejects_invalid();
  test_null_error_pointer();

  if (g_failures != 0) {
    std::cerr << "position_json_test: 失敗 " << g_failures << " 件\n";
    return 1;
  }
  std::cout << "position_json_test: すべて成功\n";
  return 0;
}

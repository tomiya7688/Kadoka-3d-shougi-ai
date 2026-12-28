// 観測JSONの読み戻し（observation_parse）を検査するテストです。
// 初期配置と持ち駒ありの観測の往復一致と、不正な入力4種の拒否を確かめます。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/observation_parse.hpp"
#include "kadoka/shogi3d/player_observation.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

// 失敗した検査の件数です。
int g_failures = 0;

// 正しい観測JSONの最小例です。拒否の検査は、この例を1か所だけ壊して作ります。
const std::string kValidJson =
    R"({"schema":"kadoka.3d.player_observation","version":1,"side_to_move":"black","ply":0,)"
    R"("hands":{"black":{},"white":{}},)"
    R"("pieces":[{"x":1,"y":1,"z":1,"piece":"pawn","color":"black"}]})";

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
//   "責務": {"same_observation": "2つの観測が手番・手数・持ち駒・駒の並びまで一致するかを判定する"},
//   "処理": [
//     "手番と手数を比べる",
//     "先手・後手の持ち駒を、件数と並び順を含めて比べる",
//     "駒の一覧を、件数と並び順を含めて座標・駒種・手番で比べる"
//   ],
//   "引数": {
//     "a": "比べる観測",
//     "b": "比べる観測"
//   },
//   "戻り値": {"same": "すべて一致すれば true"}
// }
bool same_observation(const kadoka::shogi3d::PlayerObservation& a,
                      const kadoka::shogi3d::PlayerObservation& b) {
  if (a.side_to_move != b.side_to_move || a.ply != b.ply) {
    return false;
  }
  if (a.black_hand.size() != b.black_hand.size() || a.white_hand.size() != b.white_hand.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.black_hand.size(); ++i) {
    if (a.black_hand[i].piece != b.black_hand[i].piece || a.black_hand[i].count != b.black_hand[i].count) {
      return false;
    }
  }
  for (std::size_t i = 0; i < a.white_hand.size(); ++i) {
    if (a.white_hand[i].piece != b.white_hand[i].piece || a.white_hand[i].count != b.white_hand[i].count) {
      return false;
    }
  }
  if (a.pieces.size() != b.pieces.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.pieces.size(); ++i) {
    const kadoka::shogi3d::ObservedPiece& p = a.pieces[i];
    const kadoka::shogi3d::ObservedPiece& q = b.pieces[i];
    if (p.x != q.x || p.y != q.y || p.z != q.z || p.piece != q.piece || p.color != q.color) {
      return false;
    }
  }
  return true;
}

// {
//   "責務": {"test_roundtrip_initial": "初期配置の観測が to_json → parse で元の観測と一致することを検査する"},
//   "処理": [
//     "初期配置から観測を作り、JSON にして読み戻す",
//     "読み戻した観測が元の観測と一致し、再出力したJSONが元のJSONと一致することを確かめる",
//     "読み戻した駒数が初期配置の372であることを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_roundtrip_initial() {
  const kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  const kadoka::shogi3d::PlayerObservation obs = kadoka::shogi3d::make_observation(pos);
  const std::string json = kadoka::shogi3d::to_json(obs);

  std::string err;
  const std::optional<kadoka::shogi3d::PlayerObservation> parsed =
      kadoka::shogi3d::parse_observation_json(json, &err);
  expect(parsed.has_value(), "初期配置の観測JSONを読み戻せる（理由: " + err + "）");
  if (!parsed.has_value()) {
    return;
  }
  expect(same_observation(obs, *parsed), "初期配置の観測が往復で一致する");
  expect(kadoka::shogi3d::to_json(*parsed) == json, "読み戻した観測を再出力するとJSONが一致する");
  expect(parsed->pieces.size() == 372, "読み戻した駒数は初期配置の372");
}

// {
//   "責務": {"test_roundtrip_with_hand": "持ち駒がある観測が往復で一致することを検査する"},
//   "処理": [
//     "初期配置に先手の飛と後手の歩を持ち駒として足す",
//     "観測を JSON にして読み戻し、元の観測と一致することを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_roundtrip_with_hand() {
  using kadoka::shogi3d::Color;
  using kadoka::shogi3d::PieceType;

  kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  expect(pos.add_hand(Color::Black, PieceType::Rook), "飛を先手の持ち駒に足せること");
  expect(pos.add_hand(Color::White, PieceType::Pawn), "歩を後手の持ち駒に足せること");
  const kadoka::shogi3d::PlayerObservation obs = kadoka::shogi3d::make_observation(pos);

  std::string err;
  const std::optional<kadoka::shogi3d::PlayerObservation> parsed =
      kadoka::shogi3d::parse_observation_json(kadoka::shogi3d::to_json(obs), &err);
  expect(parsed.has_value(), "持ち駒ありの観測JSONを読み戻せる（理由: " + err + "）");
  if (parsed.has_value()) {
    expect(same_observation(obs, *parsed), "持ち駒ありの観測が往復で一致する");
  }
}

// {
//   "責務": {"expect_rejected": "不正な観測JSONが nullopt で拒否され、理由が入ることを検査する"},
//   "処理": [
//     "parse_observation_json に入力を渡す",
//     "結果が nullopt であり、error に理由が入っていることを確かめる"
//   ],
//   "引数": {
//     "json": "不正な観測JSON",
//     "label": "検査の名前"
//   },
//   "副作用": "g_failures を変更する場合がある"
// }
void expect_rejected(const std::string& json, const std::string& label) {
  std::string err;
  const std::optional<kadoka::shogi3d::PlayerObservation> parsed =
      kadoka::shogi3d::parse_observation_json(json, &err);
  expect(!parsed.has_value(), label + ": nullopt で拒否される");
  expect(!err.empty(), label + ": 理由（error）が入る");
}

// {
//   "責務": {"test_rejects_invalid": "不正な入力4種（閉じていない・座標範囲外・未知の駒・座標の重複）を拒否することを検査する"},
//   "処理": [
//     "正しい最小例が読めることを先に確かめる",
//     "閉じていない JSON、x が範囲外、未知の駒名、同じ座標の重複の4種を拒否させる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_rejects_invalid() {
  std::string err;
  expect(kadoka::shogi3d::parse_observation_json(kValidJson, &err).has_value(),
         "検査の基準となる最小の観測JSONは読める（理由: " + err + "）");

  // 閉じ忘れ: 最後の '}' を欠く。
  expect_rejected(kValidJson.substr(0, kValidJson.size() - 1), "閉じていないJSON");

  // 座標範囲外: x が 10（有効範囲は 1..9）。
  expect_rejected(
      R"({"schema":"kadoka.3d.player_observation","version":1,"side_to_move":"black","ply":0,"hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":10,"y":1,"z":1,"piece":"pawn","color":"black"}]})",
      "座標の範囲外");

  // 未知の駒: unicorn は駒名の対応表に無い。
  expect_rejected(
      R"({"schema":"kadoka.3d.player_observation","version":1,"side_to_move":"black","ply":0,"hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":1,"y":1,"z":1,"piece":"unicorn","color":"black"}]})",
      "未知の駒");

  // 同じ座標の重複: (1,1,1) に駒が2つ。
  expect_rejected(
      R"({"schema":"kadoka.3d.player_observation","version":1,"side_to_move":"black","ply":0,"hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":1,"y":1,"z":1,"piece":"pawn","color":"black"},)"
      R"({"x":1,"y":1,"z":1,"piece":"lance","color":"white"}]})",
      "同じ座標に駒が重複");
}

// {
//   "責務": {"test_rejects_schema": "schema と version が違う観測JSONを拒否し、理由を返すことを検査する"},
//   "処理": [
//     "正しい最小例の schema を別の値に変えたものを拒否させる",
//     "version を 2 に変えたものを拒否させる",
//     "schema を欠くものを拒否させる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_rejects_schema() {
  // 違う schema: 別の観測の名前。
  expect_rejected(
      R"({"schema":"kadoka.player_observation","version":1,"side_to_move":"black","ply":0,)"
      R"("hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":1,"y":1,"z":1,"piece":"pawn","color":"black"}]})",
      "違う schema");

  // 違う version: 現行は 1 のみ受け付ける。
  expect_rejected(
      R"({"schema":"kadoka.3d.player_observation","version":2,"side_to_move":"black","ply":0,)"
      R"("hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":1,"y":1,"z":1,"piece":"pawn","color":"black"}]})",
      "違う version");

  // schema の欠落: 必須キーが無いので拒否される。
  expect_rejected(
      R"({"version":1,"side_to_move":"black","ply":0,"hands":{"black":{},"white":{}},)"
      R"("pieces":[{"x":1,"y":1,"z":1,"piece":"pawn","color":"black"}]})",
      "schema の欠落");

  // 違う schema の理由には schema の語が入る。
  std::string err;
  expect(!kadoka::shogi3d::parse_observation_json(
              R"({"schema":"x","version":1,"side_to_move":"black","ply":0,"hands":{"black":{},"white":{}},"pieces":[]})",
              &err)
              .has_value(),
         "違う schema は拒否される（理由の検査用）");
  expect(err.find("schema") != std::string::npos, "違う schema の理由に schema の語が入る");
}

} // namespace

int main() {
  test_roundtrip_initial();
  test_roundtrip_with_hand();
  test_rejects_invalid();
  test_rejects_schema();

  if (g_failures != 0) {
    std::cerr << "失敗件数: " << g_failures << "\n";
    return 1;
  }
  std::cout << "observation_parse_test: すべて合格\n";
  return 0;
}

// AI 向け観測（player_observation）の作成と JSON 変換を検査するテストです。
// 初期配置の駒数、盤の駒との1対1の一致、持ち駒の反映を確かめます。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/player_observation.hpp"
#include "kadoka/shogi3d/position.hpp"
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
//   "責務": {"count_hand": "観測の持ち駒一覧から指定駒種の枚数を取り出す"},
//   "処理": ["一覧を走査し、駒種が一致する要素の枚数を返す", "一致しなければ0を返す"],
//   "引数": {"hand": "検査する持ち駒一覧", "piece": "数える駒種"},
//   "戻り値": {"count": "枚数。無ければ0"}
// }
int count_hand(const std::vector<kadoka::shogi3d::HandCount>& hand,
               kadoka::shogi3d::PieceType piece) {
  for (const kadoka::shogi3d::HandCount& entry : hand) {
    if (entry.piece == piece) {
      return entry.count;
    }
  }
  return 0;
}

// {
//   "責務": {"board_index_set": "局面の盤上の駒のあるマスを添字の集合にする"},
//   "処理": ["盤の729マスを走査し、駒が空でないマスの添字を集める"],
//   "引数": {"pos": "対象の局面"},
//   "戻り値": {"indices": "駒のあるマスの添字の集合"}
// }
std::set<int> board_index_set(const kadoka::shogi3d::Position3D& pos) {
  std::set<int> indices;
  for (std::size_t i = 0; i < kadoka::shogi3d::kSquareCount; ++i) {
    if (!pos.board()[i].empty()) {
      indices.insert(static_cast<int>(i));
    }
  }
  return indices;
}

// {
//   "責務": {"observation_index_set": "観測の駒一覧を添字の集合にする"},
//   "処理": ["各駒の座標から square_index で添字を求め、集合に入れる"],
//   "引数": {"obs": "対象の観測"},
//   "戻り値": {"indices": "観測に含まれる駒のマスの添字の集合"}
// }
std::set<int> observation_index_set(const kadoka::shogi3d::PlayerObservation& obs) {
  std::set<int> indices;
  for (const kadoka::shogi3d::ObservedPiece& p : obs.pieces) {
    const kadoka::shogi3d::Square3D sq{static_cast<std::uint8_t>(p.x),
                                       static_cast<std::uint8_t>(p.y),
                                       static_cast<std::uint8_t>(p.z)};
    indices.insert(static_cast<int>(kadoka::shogi3d::square_index(sq)));
  }
  return indices;
}

// {
//   "責務": {"check_initial_counts": "初期配置の観測の駒数と手番ごとの駒数を検査する"},
//   "処理": [
//     "総数が372であることを確かめる",
//     "先手・後手がそれぞれ186であることを確かめる"
//   ],
//   "引数": {"obs": "初期配置の観測"},
//   "副作用": "g_failures を変更する場合がある"
// }
void check_initial_counts(const kadoka::shogi3d::PlayerObservation& obs) {
  using kadoka::shogi3d::Color;

  expect(obs.pieces.size() == 372, "初期配置の駒数は372");
  int black = 0;
  int white = 0;
  for (const kadoka::shogi3d::ObservedPiece& p : obs.pieces) {
    if (p.color == Color::Black) {
      ++black;
    } else {
      ++white;
    }
  }
  expect(black == 186, "初期配置の先手の駒数は186");
  expect(white == 186, "初期配置の後手の駒数は186");
}

// {
//   "責務": {"check_board_match": "観測の駒リストが盤の駒と件数・座標・駒種・手番で1対1に一致することを検査する"},
//   "処理": [
//     "盤の駒のあるマスの集合と観測の座標集合を比べる",
//     "件数が一致し、同じ座標の駒種と手番が盤と一致することを確かめる"
//   ],
//   "引数": {"pos": "元の局面", "obs": "その局面の観測"},
//   "副作用": "g_failures を変更する場合がある"
// }
void check_board_match(const kadoka::shogi3d::Position3D& pos,
                       const kadoka::shogi3d::PlayerObservation& obs) {
  const std::set<int> board_set = board_index_set(pos);
  const std::set<int> obs_set = observation_index_set(obs);
  expect(board_set.size() == obs.pieces.size(), "観測の件数は盤の駒数と一致する");
  expect(board_set == obs_set, "観測の座標集合は盤の駒の座標集合と一致する");

  for (const kadoka::shogi3d::ObservedPiece& p : obs.pieces) {
    const kadoka::shogi3d::Square3D sq{static_cast<std::uint8_t>(p.x),
                                       static_cast<std::uint8_t>(p.y),
                                       static_cast<std::uint8_t>(p.z)};
    const std::optional<kadoka::shogi3d::Piece> piece = pos.piece_at(sq);
    const bool same = piece.has_value() && piece->type == p.piece &&
                      piece->color == p.color;
    expect(same, "観測の駒種と手番は盤の駒と一致する");
  }
}

// {
//   "責務": {"test_initial": "初期配置の観測の駒数と盤との一致を検査する"},
//   "処理": ["初期配置を作って観測に変換し、駒数と盤との一致を検査する"],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_initial() {
  const kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  const kadoka::shogi3d::PlayerObservation obs = kadoka::shogi3d::make_observation(pos);
  check_initial_counts(obs);
  check_board_match(pos, obs);
}

// {
//   "責務": {"test_hand_added": "持ち駒の飛を1枚足すと観測の持ち駒に反映されることを検査する"},
//   "処理": [
//     "初期配置の複製に先手の飛を1枚足す",
//     "観測の先手の持ち駒に飛が1枚、件数が1増えたことを確かめる",
//     "盤の駒との一致が崩れないことを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_hand_added() {
  using kadoka::shogi3d::Color;
  using kadoka::shogi3d::PieceType;

  kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  const kadoka::shogi3d::PlayerObservation before = kadoka::shogi3d::make_observation(pos);

  expect(pos.add_hand(Color::Black, PieceType::Rook), "飛を先手の持ち駒に足せること");
  const kadoka::shogi3d::PlayerObservation after = kadoka::shogi3d::make_observation(pos);

  expect(count_hand(before.black_hand, PieceType::Rook) == 0,
         "足す前の先手の持ち駒に飛は無い");
  expect(count_hand(after.black_hand, PieceType::Rook) == 1,
         "足した後の先手の持ち駒に飛が1枚ある");
  expect(after.black_hand.size() == before.black_hand.size() + 1,
         "先手の持ち駒の件数が1増える");
  expect(after.white_hand.size() == before.white_hand.size(),
         "後手の持ち駒の件数は変わらない");
  check_board_match(pos, after);
}

// {
//   "責務": {"test_json_fields": "観測のJSONに主要なキーと初期の駒数が含まれることを検査する"},
//   "処理": [
//     "初期配置の観測を JSON にし、手番・手数・持ち駒・駒の配列のキーがあることを確かめる",
//     "pieces の要素数に相当する piece のキーの出現回数が372であることを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_json_fields() {
  const kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  const std::string json =
      kadoka::shogi3d::to_json(kadoka::shogi3d::make_observation(pos));

  expect(json.find("\"side_to_move\":\"black\"") != std::string::npos,
         "JSON に手番のキーがある");
  expect(json.find("\"ply\":0") != std::string::npos, "JSON に手数のキーがある");
  expect(json.find("\"hands\":{\"black\":{},\"white\":{}}") != std::string::npos,
         "初期配置の持ち駒は空のオブジェクトとして書かれる");
  expect(json.find("\"pieces\":[{\"x\":1,\"y\":1,\"z\":1,") != std::string::npos,
         "pieces は z,y,x の昇順で、x,y,z のキー順で書かれる");

  std::size_t count = 0;
  std::size_t at = 0;
  const std::string key = "\"piece\":";
  while ((at = json.find(key, at)) != std::string::npos) {
    ++count;
    at += key.size();
  }
  expect(count == 372, "JSON の駒の要素数は372");
}

// {
//   "責務": {"test_schema_fields": "観測のJSONが schema と version を先頭に持つことを検査する"},
//   "処理": [
//     "初期配置の観測を JSON にする",
//     "schema が kadoka.3d.player_observation で、version が 1 であることを確かめる",
//     "先頭が schema と version の順であり、既存の side_to_move が続くことを確かめる"
//   ],
//   "副作用": "g_failures を変更する場合がある"
// }
void test_schema_fields() {
  const kadoka::shogi3d::Position3D pos = kadoka::shogi3d::make_initial_position();
  const std::string json =
      kadoka::shogi3d::to_json(kadoka::shogi3d::make_observation(pos));

  expect(json.find("\"schema\":\"kadoka.3d.player_observation\"") != std::string::npos,
         "JSON に schema が kadoka.3d.player_observation として入る");
  expect(json.find("\"version\":1") != std::string::npos, "JSON に version が1として入る");
  expect(json.rfind("{\"schema\":\"kadoka.3d.player_observation\",\"version\":1,"
                    "\"side_to_move\":\"black\"", 0) == 0,
         "schema と version は先頭に並び、既存の side_to_move が続く");
}

} // namespace

int main() {
  test_initial();
  test_hand_added();
  test_json_fields();
  test_schema_fields();

  if (g_failures != 0) {
    std::cerr << "失敗件数: " << g_failures << "\n";
    return 1;
  }
  std::cout << "player_observation_test: すべて合格\n";
  return 0;
}

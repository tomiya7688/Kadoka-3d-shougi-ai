// 三次元将棋の局面から AI 向けの観測を作る実装です。
// 観測の作成は盤と持ち駒を読むだけで、JSON の書き出しは固定順のキーで組み立てます。

#include "kadoka/shogi3d/player_observation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// 駒の名前と駒種の対応表です。局面JSON（position_json）と同じ表記を使います。
struct PieceName {
  PieceType type;        // 駒種
  std::string_view name; // JSON 上の駒名
};

// 駒種と JSON 上の駒名の対応表です。
constexpr std::array<PieceName, 14> kPieceNames{{
    {PieceType::Pawn, "pawn"},
    {PieceType::Lance, "lance"},
    {PieceType::Knight, "knight"},
    {PieceType::Silver, "silver"},
    {PieceType::Gold, "gold"},
    {PieceType::Bishop, "bishop"},
    {PieceType::Rook, "rook"},
    {PieceType::King, "king"},
    {PieceType::ProPawn, "pro_pawn"},
    {PieceType::ProLance, "pro_lance"},
    {PieceType::ProKnight, "pro_knight"},
    {PieceType::ProSilver, "pro_silver"},
    {PieceType::Horse, "horse"},
    {PieceType::Dragon, "dragon"},
}};

// 持ち駒として数える駒種の固定順です。JSON のキー順と観測の並びに使います。
constexpr std::array<PieceType, 7> kHoldableOrder{
    PieceType::Pawn,
    PieceType::Lance,
    PieceType::Knight,
    PieceType::Silver,
    PieceType::Gold,
    PieceType::Bishop,
    PieceType::Rook,
};

// {
//   "責務": {"piece_name": "駒種を JSON 上の駒名へ変換する"},
//   "処理": ["対応表から駒種に一致する名前を返す", "一致しなければ空の文字列を返す"],
//   "引数": {"type": "変換する駒種"},
//   "戻り値": {"name": "駒名。対応がなければ空"}
// }
std::string_view piece_name(PieceType type) {
  for (const PieceName& entry : kPieceNames) {
    if (entry.type == type) {
      return entry.name;
    }
  }
  return {};
}

// {
//   "責務": {"color_name": "手番を JSON 上の文字列へ変換する"},
//   "処理": ["Black は black、White は white を返す"],
//   "引数": {"color": "変換する手番"},
//   "戻り値": {"name": "手番の文字列"}
// }
std::string_view color_name(Color color) {
  return color == Color::Black ? "black" : "white";
}

// {
//   "責務": {"collect_hand": "指定手番の持ち駒を、枚数が1以上の駒種だけ固定順で集める"},
//   "処理": [
//     "持てる駒種を固定順に走査する",
//     "枚数が1以上の駒種を HandCount として追加する"
//   ],
//   "引数": {
//     "pos": "局面",
//     "color": "対象の手番",
//     "out": "追加先の持ち駒一覧"
//   },
//   "副作用": "out に要素を追加する"
// }
void collect_hand(const Position3D& pos, Color color, std::vector<HandCount>& out) {
  for (PieceType type : kHoldableOrder) {
    const int count = pos.hand_count(color, type);
    if (count >= 1) {
      out.push_back(HandCount{type, count});
    }
  }
}

// {
//   "責務": {"append_hand_json": "持ち駒一覧を JSON オブジェクトとして出力へ追加する"},
//   "処理": [
//     "{ を書く",
//     "一覧の順に『駒名』:枚数 を、区切りのカンマ付きで書く",
//     "} を書く"
//   ],
//   "引数": {
//     "out": "追加先の文字列",
//     "hand": "出力する持ち駒一覧"
//   },
//   "副作用": "out に文字列を追記する"
// }
void append_hand_json(std::string& out, const std::vector<HandCount>& hand) {
  out += '{';
  bool first = true;
  for (const HandCount& entry : hand) {
    if (!first) {
      out += ',';
    }
    first = false;
    out += '"';
    out += piece_name(entry.piece);
    out += "\":";
    out += std::to_string(entry.count);
  }
  out += '}';
}

} // namespace

// {
//   "責務": {"make_observation": "Position3D から AI 向けの観測を作る"},
//   "処理": [
//     "手番と手数を写す",
//     "先手・後手の持ち駒を固定順で枚数が1以上のものだけ集める",
//     "盤を z,y,x の昇順に走査し、駒が空でないマスだけを pieces に加える"
//   ],
//   "引数": {"pos": "観測の元になる局面"},
//   "戻り値": {"observation": "手番・手数・持ち駒・駒のある座標を持つ観測"},
//   "副作用": "pos を変更しない"
// }
PlayerObservation make_observation(const Position3D& pos) {
  PlayerObservation obs;
  obs.side_to_move = pos.side_to_move();
  obs.ply = pos.ply();
  collect_hand(pos, Color::Black, obs.black_hand);
  collect_hand(pos, Color::White, obs.white_hand);

  // 盤の添字は (z-1)*81 + (y-1)*9 + (x-1) なので、z,y,x の順に回すと添字の昇順と一致する。
  for (int z = 1; z <= 9; ++z) {
    for (int y = 1; y <= 9; ++y) {
      for (int x = 1; x <= 9; ++x) {
        const std::optional<Piece> piece =
            pos.piece_at(Square3D{static_cast<std::uint8_t>(x),
                                  static_cast<std::uint8_t>(y),
                                  static_cast<std::uint8_t>(z)});
        // 範囲内の座標なので値は必ず得られる。空マスは観測に含めない。
        if (!piece.has_value() || piece->empty()) {
          continue;
        }
        obs.pieces.push_back(ObservedPiece{x, y, z, piece->type, piece->color});
      }
    }
  }
  return obs;
}

// {
//   "責務": {"to_json": "PlayerObservation を観測の JSON 文字列へ変換する"},
//   "処理": [
//     "キーの順序を固定した1行のJSON文字列を組み立てる",
//     "キーは schema, version, side_to_move, ply, hands, pieces の順に書く",
//     "schema は kObservationSchema、version は kObservationVersion の値にする",
//     "hands は black・white の順に、枚数が1以上の駒だけを書く",
//     "pieces は x,y,z,piece,color の順で、z,y,x の昇順の配列として書く"
//   ],
//   "引数": {"obs": "変換する観測"},
//   "戻り値": {"json": "観測JSONの文字列"},
//   "副作用": "obs を変更しない"
// }
std::string to_json(const PlayerObservation& obs) {
  std::string out;
  // 観測の種類と版を先頭に書き、読み戻し側が形式を判別できるようにする。
  out += "{\"schema\":\"";
  out += kObservationSchema;
  out += "\",\"version\":";
  out += std::to_string(kObservationVersion);
  out += ",\"side_to_move\":\"";
  out += color_name(obs.side_to_move);
  out += "\",\"ply\":";
  out += std::to_string(obs.ply);
  out += ",\"hands\":{\"black\":";
  append_hand_json(out, obs.black_hand);
  out += ",\"white\":";
  append_hand_json(out, obs.white_hand);
  out += "},\"pieces\":[";
  bool first = true;
  for (const ObservedPiece& p : obs.pieces) {
    if (!first) {
      out += ',';
    }
    first = false;
    out += "{\"x\":" + std::to_string(p.x);
    out += ",\"y\":" + std::to_string(p.y);
    out += ",\"z\":" + std::to_string(p.z);
    out += ",\"piece\":\"";
    out += piece_name(p.piece);
    out += "\",\"color\":\"";
    out += color_name(p.color);
    out += "\"}";
  }
  out += "]}";
  return out;
}

} // namespace kadoka::shogi3d

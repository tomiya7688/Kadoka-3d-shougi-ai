#ifndef KADOKA_SHOGI3D_PLAYER_OBSERVATION_HPP
#define KADOKA_SHOGI3D_PLAYER_OBSERVATION_HPP

// 三次元将棋の局面から、AI に渡す観測（駒のある座標だけを並べた構造化データ）を作る機能を宣言するヘッダです。
// 観測は Position3D の手番・手数・持ち駒・盤上の駒に1対1で対応し、空マスは含めません（設計: POSITION_AND_MOVE.md の採用案B）。

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"kObservationSchema": "観測JSONの schema 名を表す（Issue #11 の採用案）"},
//   "補足": {"版": "観測の形を変えるときは kObservationVersion を上げる"}
// }
inline constexpr std::string_view kObservationSchema = "kadoka.3d.player_observation";

// {
//   "責務": {"kObservationVersion": "観測JSONの version（現行は1）を表す"}
// }
inline constexpr int kObservationVersion = 1;

// {
//   "責務": {"ObservedPiece": "観測に含まれる盤上の1駒（座標・駒種・手番）を表す"},
//   "フィールド": {
//     "x": "筋。1..9",
//     "y": "段。1..9",
//     "z": "層。1..9",
//     "piece": "駒の種類。空マスは含めない",
//     "color": "駒の所属する手番"
//   },
//   "補足": {"並び": "pieces は z,y,x の昇順で並ぶ"}
// }
struct ObservedPiece {
    int x{1};                         // 筋 1..9
    int y{1};                         // 段 1..9
    int z{1};                         // 層 1..9
    PieceType piece{PieceType::None}; // 駒の種類
    Color color{Color::Black};        // 駒の手番
};

// {
//   "責務": {"HandCount": "持ち駒の1種類（駒種と枚数）を表す"},
//   "フィールド": {
//     "piece": "持ち駒の駒種（Pawn..Rook のいずれか）",
//     "count": "枚数。1以上"
//   },
//   "補足": {"並び": "同じ手番の持ち駒は駒種の固定順（歩・香・桂・銀・金・角・飛）で並ぶ"}
// }
struct HandCount {
    PieceType piece{PieceType::None}; // 駒種
    int count{0};                     // 枚数（1以上）
};

// {
//   "責務": {"PlayerObservation": "AI に渡す局面の観測（手番・手数・持ち駒・駒のある座標）を保持する"},
//   "フィールド": {
//     "side_to_move": "現在の手番",
//     "ply": "現在の手数",
//     "black_hand": "先手の持ち駒。枚数が1以上の駒種だけを持つ",
//     "white_hand": "後手の持ち駒。枚数が1以上の駒種だけを持つ",
//     "pieces": "盤上の駒のある座標の一覧。空マスは含まない"
//   },
//   "副作用": "なし（値の集まりであり、局面を変更しない）",
//   "補足": {"件数": "pieces の件数は Position3D の盤上の駒数と一致する"}
// }
struct PlayerObservation {
    Color side_to_move{Color::Black};   // 現在の手番
    int ply{0};                         // 現在の手数
    std::vector<HandCount> black_hand;  // 先手の持ち駒
    std::vector<HandCount> white_hand;  // 後手の持ち駒
    std::vector<ObservedPiece> pieces;  // 盤上の駒のある座標
};

// {
//   "責務": {"make_observation": "Position3D から AI 向けの観測を作る"},
//   "処理": [
//     "手番と手数を写す",
//     "持ち駒を先手・後手それぞれについて、駒種の固定順で枚数が1以上のものだけ集める",
//     "盤を z,y,x の昇順に走査し、駒が空でないマスだけを pieces に加える"
//   ],
//   "引数": {"pos": "観測の元になる局面"},
//   "戻り値": {"observation": "手番・手数・持ち駒・駒のある座標を持つ観測"},
//   "副作用": "pos を変更しない"
// }
PlayerObservation make_observation(const Position3D& pos);

// {
//   "責務": {"to_json": "PlayerObservation を観測の JSON 文字列へ変換する"},
//   "処理": [
//     "キーの順序を固定した1行のJSON文字列を組み立てる",
//     "キーは schema, version, side_to_move, ply, hands, pieces の順に書く",
//     "schema は kObservationSchema、version は kObservationVersion の値にする",
//     "hands は {\"black\":{...},\"white\":{...}} の形で、枚数が1以上の駒だけを書く",
//     "pieces は {\"x\",\"y\",\"z\",\"piece\",\"color\"} の配列で、既存の局面JSONと同じキー名を使う",
//     "駒名と手番の文字列は局面JSON（position_json）と同じ表記にする"
//   ],
//   "引数": {"obs": "変換する観測"},
//   "戻り値": {"json": "観測JSONの文字列"},
//   "副作用": "obs を変更しない"
// }
std::string to_json(const PlayerObservation& obs);

} // namespace kadoka::shogi3d

#endif // KADOKA_SHOGI3D_PLAYER_OBSERVATION_HPP

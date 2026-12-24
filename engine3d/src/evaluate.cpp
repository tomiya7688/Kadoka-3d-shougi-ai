// 三次元将棋（9x9x9）の静的評価（駒割）の実装です。
// 盤上の駒と持ち駒を数え、先手の合計から後手の合計を引いた値を返します。

#include "kadoka/shogi3d/evaluate.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"駒価値の定数": "駒種ごとの基本価値を明示する（単位は歩1枚分）"},
//   "根拠": "一般的な将棋の駒価値（歩1、香3、桂3、銀5、金6、角8、飛10）に合わせる",
//   "補足": {"玉": "玉は駒割の対象外のため価値は定義しない（0扱い）"}
// }
constexpr int kPawnValue = 1;    // 歩
constexpr int kLanceValue = 3;   // 香
constexpr int kKnightValue = 3;  // 桂
constexpr int kSilverValue = 5;  // 銀
constexpr int kGoldValue = 6;    // 金
constexpr int kBishopValue = 8;  // 角
constexpr int kRookValue = 10;   // 飛

// {
//   "責務": {"base_value": "駒種の基本価値を返す（成駒は元の駒の価値）"},
//   "処理": [
//     "成駒は対応する基本駒の価値へ読み替える（と→歩、成香→香、成桂→桂、成銀→銀、馬→角、龍→飛）",
//     "基本駒は各定数の価値を返す",
//     "None と玉は 0 を返す"
//   ],
//   "引数": {"type": "評価する駒種"},
//   "戻り値": {"value": "駒種の価値。加算しない駒種は 0"}
// }
int base_value(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
        case PieceType::ProPawn:
            return kPawnValue;
        case PieceType::Lance:
        case PieceType::ProLance:
            return kLanceValue;
        case PieceType::Knight:
        case PieceType::ProKnight:
            return kKnightValue;
        case PieceType::Silver:
        case PieceType::ProSilver:
            return kSilverValue;
        case PieceType::Gold:
            return kGoldValue;
        case PieceType::Bishop:
        case PieceType::Horse:
            return kBishopValue;
        case PieceType::Rook:
        case PieceType::Dragon:
            return kRookValue;
        case PieceType::None:
        case PieceType::King:
            return 0;
    }
    // 上の switch で全ての列挙値を扱っているため、ここには来ない想定の安全側の値。
    return 0;
}

// {
//   "責務": {"sign": "手番に応じた符号を返す（先手 +1、後手 -1）"},
//   "処理": ["Black なら +1 を返す", "White なら -1 を返す"],
//   "引数": {"color": "対象の手番"},
//   "戻り値": {"sign": "先手なら +1、後手なら -1"}
// }
int sign(Color color) {
    return color == Color::Black ? 1 : -1;
}

}  // namespace

// {
//   "責務": {"evaluate_material": "先手から見た駒割（先手の合計 − 後手の合計）を返す"},
//   "処理": [
//     "盤上の729マスを走査し、駒がある場合は base_value と手番の符号を掛けて加算する",
//     "持ち駒は歩から飛までの駒種ごとに枚数と base_value の積を手番の符号を掛けて加算する"
//   ],
//   "引数": {"pos": "評価する局面（読むだけで変更しない）"},
//   "戻り値": {"score": "先手の駒割から後手の駒割を引いた値"},
//   "副作用": "なし"
// }
int evaluate_material(const Position3D& pos) {
    int score = 0;

    // 盤上の駒を加算する。空マスは base_value が 0 のため自然に無視される。
    for (const Piece& piece : pos.board()) {
        score += sign(piece.color) * base_value(piece.type);
    }

    // 持ち駒を加算する。Pawn から Rook までの連続した駒種を対象にする。
    constexpr PieceType kHandTypes[] = {
        PieceType::Pawn,   PieceType::Lance, PieceType::Knight, PieceType::Silver,
        PieceType::Gold,   PieceType::Bishop, PieceType::Rook,
    };
    for (const Color color : {Color::Black, Color::White}) {
        for (const PieceType type : kHandTypes) {
            score += sign(color) * pos.hand_count(color, type) * base_value(type);
        }
    }

    return score;
}

}  // namespace kadoka::shogi3d

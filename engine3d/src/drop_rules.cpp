#include "kadoka/shogi3d/drop_rules.hpp"

#include <cstdint>

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"is_droppable_type": "打ち駒にできる駒種（Pawn..Rook）かを判定する"},
//   "処理": ["Pawn・Lance・Knight・Silver・Gold・Bishop・Rook なら true", "None・King・成駒は false"],
//   "引数": {"type": "判定する駒種"},
//   "戻り値": {"ok": "打ち駒にできれば true"}
// }
bool is_droppable_type(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
        case PieceType::Lance:
        case PieceType::Knight:
        case PieceType::Silver:
        case PieceType::Gold:
        case PieceType::Bishop:
        case PieceType::Rook:
            return true;
        default:
            return false;
    }
}

// {
//   "責務": {"has_own_pawn_in_column": "同じ z 層・同じ x 筋に color の歩があるかを判定する（二歩の判定）"},
//   "処理": [
//     "to と同じ x・z を持ち、y が 1..9 の各マスを順に調べる",
//     "種類が Pawn（成っていない歩）で手番が color の駒があれば true を返す",
//     "最後まで見つからなければ false を返す"
//   ],
//   "引数": {
//     "pos": "調べる局面",
//     "color": "歩の所属手番",
//     "to": "打とうとするマス（x と z のみ使う）"
//   },
//   "戻り値": {"found": "同じ層・同じ筋に自分の歩があれば true"}
// }
bool has_own_pawn_in_column(const Position3D& pos, Color color, Square3D to) {
    for (std::uint8_t y = 1; y <= 9; ++y) {
        // 同じ x・z で y だけ変えたマスを調べる。
        const Square3D sq{to.x, y, to.z};
        const auto piece = pos.piece_at(sq);
        if (piece && piece->type == PieceType::Pawn && piece->color == color) {
            return true;
        }
    }
    return false;
}

}  // namespace

// {
//   "責務": {"can_drop": "指定手番が持ち駒の駒種を指定マスへ打てるかを判定する"},
//   "処理": [
//     "to が盤内でなければ false を返す",
//     "to が空きマスでなければ false を返す",
//     "type が打ち駒にできない駒種なら false を返す",
//     "持ち駒に type が無ければ false を返す",
//     "type が Pawn なら二歩を判定し、該当があれば false を返す",
//     "すべて満たせば true を返す"
//   ],
//   "引数": {"pos": "判定対象の局面", "color": "打つ手番", "type": "打つ駒の種類", "to": "打つマス"},
//   "戻り値": {"ok": "打てる時は true"},
//   "副作用": "なし",
//   "補足": {"行き所の制約": "公式変種166に行き所のない駒の制約が無いため、歩・香・桂の最奥段への打ちは禁止しない", "打ち歩詰め": "未実装"}
// }
bool can_drop(const Position3D& pos, Color color, PieceType type, Square3D to) {
    // 盤外の座標には打てない。
    if (!to.valid()) {
        return false;
    }

    // 空きマスでなければ打てない。
    const auto target = pos.piece_at(to);
    if (!target || !target->empty()) {
        return false;
    }

    // 王・成駒・None は持ち駒にできないので打てない。
    if (!is_droppable_type(type)) {
        return false;
    }

    // 持ち駒が無ければ打てない。
    if (pos.hand_count(color, type) < 1) {
        return false;
    }

    // 二歩: 同じ層・同じ筋に自分の歩があれば歩は打てない。
    if (type == PieceType::Pawn && has_own_pawn_in_column(pos, color, to)) {
        return false;
    }

    return true;
}

}  // namespace kadoka::shogi3d

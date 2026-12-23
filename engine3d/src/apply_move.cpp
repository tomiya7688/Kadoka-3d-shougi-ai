#include "kadoka/shogi3d/apply_move.hpp"

#include <cstdint>

#include "kadoka/shogi3d/drop_rules.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"base_type": "成駒を基本駒へ戻す（捕獲時に持ち駒へ入れる駒種を求める）"},
//   "処理": [
//     "ProPawn→Pawn、ProLance→Lance、ProKnight→Knight、ProSilver→Silver、Horse→Bishop、Dragon→Rook に変換する",
//     "それ以外の駒種はそのまま返す"
//   ],
//   "引数": {"type": "捕獲された駒の種類"},
//   "戻り値": {"base": "持ち駒へ入れる基本駒の種類"}
// }
PieceType base_type(PieceType type) {
    switch (type) {
        case PieceType::ProPawn:
            return PieceType::Pawn;
        case PieceType::ProLance:
            return PieceType::Lance;
        case PieceType::ProKnight:
            return PieceType::Knight;
        case PieceType::ProSilver:
            return PieceType::Silver;
        case PieceType::Horse:
            return PieceType::Bishop;
        case PieceType::Dragon:
            return PieceType::Rook;
        default:
            return type;
    }
}

// {
//   "責務": {"promoted_type": "成れる駒種の成後の駒種を求める"},
//   "処理": [
//     "Pawn→ProPawn、Lance→ProLance、Knight→ProKnight、Silver→ProSilver、Bishop→Horse、Rook→Dragon を返す",
//     "Gold・King・成駒・None など成れない駒種は nullopt を返す"
//   ],
//   "引数": {"type": "成る前の駒種"},
//   "戻り値": {"promoted": "成後の駒種。成れない駒種は nullopt"}
// }
std::optional<PieceType> promoted_type(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
            return PieceType::ProPawn;
        case PieceType::Lance:
            return PieceType::ProLance;
        case PieceType::Knight:
            return PieceType::ProKnight;
        case PieceType::Silver:
            return PieceType::ProSilver;
        case PieceType::Bishop:
            return PieceType::Horse;
        case PieceType::Rook:
            return PieceType::Dragon;
        default:
            return std::nullopt;
    }
}

// {
//   "責務": {"in_promotion_zone": "指定手番にとって、段 y が成りエリアに入るかを判定する"},
//   "処理": [
//     "暫定（Issue #4〜#10で確定）: 先手は y∈{1,2,3}、後手は y∈{7,8,9} を成りエリアとする",
//     "該当する段なら true を返す"
//   ],
//   "引数": {"color": "成る駒の手番", "y": "判定する段（移動元または移動先の段、1..9）"},
//   "戻り値": {"ok": "成りエリアなら true"}
// }
bool in_promotion_zone(Color color, std::uint8_t y) {
    if (color == Color::Black) {
        return y >= 1 && y <= 3;
    }
    return y >= 7 && y <= 9;
}

}  // namespace

// {
//   "責務": {"apply_move": "手番側の指し手を検証して適用し、新しい局面を返す"},
//   "処理": [
//     "to が盤内か検証する",
//     "打ちなら promote と drop 以外の指定を退け、can_drop で検証してから持ち駒を1枚減らして配置する",
//     "盤上移動なら from に手番側の駒があり、to が味方駒でなく、敵の王でないことを確認する",
//     "捕獲した駒は取った側の持ち駒へ加える（成駒は基本駒へ戻す）",
//     "promote が true なら成れる駒種かつ移動元か移動先が成りエリア内の時だけ成駒へ変える（打ちは対象外）",
//     "手番を反転し、手数を1増やす"
//   ],
//   "引数": {"pos": "適用前の局面（変更しない）", "move": "適用する指し手"},
//   "戻り値": {"next": "適用後の新しい局面。違法な手なら nullopt"},
//   "副作用": "なし（pos は変更しない）",
//   "補足": {"形状検証": "駒の移動形状（飛び駒の遮蔽など）は検証しない。別の合法手生成が行う"}
// }
std::optional<Position3D> apply_move(const Position3D& pos, const Move3D& move) {
    // 盤外への指し手は不正。
    if (!move.to.valid()) {
        return std::nullopt;
    }

    const Color side = pos.side_to_move();
    Position3D next = pos;

    if (move.is_drop()) {
        // 打つ手は成れない。打ちの検証は can_drop に任せる。
        if (move.promote) {
            return std::nullopt;
        }
        if (!can_drop(pos, side, move.drop_piece, move.to)) {
            return std::nullopt;
        }
        if (!next.remove_hand(side, move.drop_piece)) {
            return std::nullopt;
        }
        if (!next.set_piece(move.to, Piece{move.drop_piece, side})) {
            return std::nullopt;
        }
    } else {
        // 盤上移動では drop_piece を指定しない（指定があれば不正な手）。
        if (move.drop_piece != PieceType::None) {
            return std::nullopt;
        }

        const Square3D from = *move.from;
        if (!from.valid()) {
            return std::nullopt;
        }

        // 移動元には手番側の駒が必要。
        const auto mover_opt = pos.piece_at(from);
        if (!mover_opt || mover_opt->empty() || mover_opt->color != side) {
            return std::nullopt;
        }
        const Piece mover = *mover_opt;

        // 移動先は味方駒であってはならず、敵の王は捕獲できない。
        const auto target_opt = pos.piece_at(move.to);
        if (!target_opt) {
            return std::nullopt;
        }
        const Piece target = *target_opt;
        if (!target.empty()) {
            if (target.color == side || target.type == PieceType::King) {
                return std::nullopt;
            }
        }

        // 成りの判定。成駒は成れず、移動元と移動先がともに成りエリア外の成りも不可。
        // 成りエリア内から外への移動も、移動元が成りエリア内なら成れる。
        PieceType placed = mover.type;
        if (move.promote) {
            const auto promoted = promoted_type(mover.type);
            const bool in_zone = in_promotion_zone(side, from.y) || in_promotion_zone(side, move.to.y);
            if (!promoted || !in_zone) {
                return std::nullopt;
            }
            placed = *promoted;
        }

        // 捕獲した駒は基本駒として取った側の持ち駒へ入れる。
        if (!target.empty()) {
            if (!next.add_hand(side, base_type(target.type))) {
                return std::nullopt;
            }
        }

        // 移動元を空け、移動先へ駒を置く。
        if (!next.set_piece(from, Piece{})) {
            return std::nullopt;
        }
        if (!next.set_piece(move.to, Piece{placed, side})) {
            return std::nullopt;
        }
    }

    // 手番を反転し、手数を1増やす。
    next.set_side_to_move(opposite(side));
    next.set_ply(pos.ply() + 1);
    return next;
}

}  // namespace kadoka::shogi3d

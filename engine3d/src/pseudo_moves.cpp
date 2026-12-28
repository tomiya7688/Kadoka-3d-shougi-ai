// 三次元将棋の擬似合法手の生成（generate_pseudo_legal_moves）の実装です。
// 盤上の駒の移動先候補を駒種ごとに求め、成りと持ち駒の打ちを加えます。

#include "kadoka/shogi3d/pseudo_moves.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "kadoka/shogi3d/bishop_moves.hpp"
#include "kadoka/shogi3d/drop_rules.hpp"
#include "kadoka/shogi3d/rook_moves.hpp"
#include "kadoka/shogi3d/step_moves.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"is_promotion_zone": "指定段が手番の成りエリアに含まれるかを判定する"},
//   "処理": [
//     "先手（Black）は y が 1..3 なら成りエリア",
//     "後手（White）は y が 7..9 なら成りエリア",
//     "それ以外は成りエリアではない"
//   ],
//   "引数": {"color": "判定する手番", "y": "段 1..9"},
//   "戻り値": {"in_zone": "成りエリアなら true"},
//   "補足": {"暫定（Issue #4〜#10で確定）": "成りエリアの段の範囲は暫定"}
// }
bool is_promotion_zone(Color color, std::uint8_t y) {
    // 先手は y が小さい側（1..3）が敵陣。
    if (color == Color::Black) {
        return y >= 1 && y <= 3;
    }
    // 後手は y が大きい側（7..9）が敵陣。
    return y >= 7 && y <= 9;
}

// {
//   "責務": {"is_promotable_type": "成ることができる駒種かを判定する"},
//   "処理": ["Pawn・Lance・Knight・Silver・Bishop・Rook なら true", "それ以外（Gold・King・成駒など）は false"],
//   "引数": {"type": "判定する駒種"},
//   "戻り値": {"ok": "成れる駒種なら true"},
//   "補足": {"暫定（Issue #4〜#10で確定）": "成れる駒種の一覧は暫定"}
// }
bool is_promotable_type(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
        case PieceType::Lance:
        case PieceType::Knight:
        case PieceType::Silver:
        case PieceType::Bishop:
        case PieceType::Rook:
            return true;
        default:
            return false;
    }
}

// {
//   "責務": {"piece_destinations": "盤上の駒1枚の移動先候補を、味方駒を除き重複なしで返す"},
//   "処理": [
//     "Lance は lance_destinations、Bishop は bishop_destinations、Rook は rook_destinations を使う",
//     "Dragon は rook_destinations に step_destinations(King) を加える（暫定）",
//     "Horse は bishop_destinations に step_destinations(King) を加える（暫定）",
//     "King・Gold系・Silver・Knight・Pawn は step_destinations を使う",
//     "候補のうち味方駒があるマスを除き、同じマスは1回だけ残す"
//   ],
//   "引数": {
//     "board": "盤面（駒配置）",
//     "color": "駒の手番",
//     "type": "駒の種類",
//     "from": "駒の座標"
//   },
//   "戻り値": {"destinations": "移動先候補。味方駒のないマスのみ、重複なし"},
//   "副作用": "なし",
//   "補足": {"暫定（Issue #4〜#10で確定）": "Dragon・Horse の王近傍は 26 近傍（step の King）を使う"}
// }
std::vector<Square3D> piece_destinations(const Board3D& board, Color color, PieceType type, Square3D from) {
    // 候補を一度集めてから、味方駒と重複を取り除く。
    std::vector<Square3D> raw;
    switch (type) {
        case PieceType::Lance:
            raw = lance_destinations(board, color, from);
            break;
        case PieceType::Bishop:
            raw = bishop_destinations(board, color, from);
            break;
        case PieceType::Rook:
            raw = rook_destinations(board, color, from);
            break;
        case PieceType::Dragon: {
            raw = rook_destinations(board, color, from);
            const auto king_near = step_destinations(PieceType::King, color, from);
            raw.insert(raw.end(), king_near.begin(), king_near.end());
            break;
        }
        case PieceType::Horse: {
            raw = bishop_destinations(board, color, from);
            const auto king_near = step_destinations(PieceType::King, color, from);
            raw.insert(raw.end(), king_near.begin(), king_near.end());
            break;
        }
        default:
            raw = step_destinations(type, color, from);
            break;
    }

    // 同じ手の重複（Dragon・Horse の rook/bishop と step の重なり）と味方駒への移動を除く。
    std::vector<Square3D> out;
    std::array<bool, kSquareCount> seen{};
    for (const Square3D to : raw) {
        const auto index = try_square_index(to);
        if (!index) {
            continue;
        }
        const std::size_t i = *index;
        if (seen[i]) {
            continue;
        }
        seen[i] = true;

        // 味方駒がある移動先は擬似合法手にも含めない。
        const Piece& target = board[i];
        if (!target.empty() && target.color == color) {
            continue;
        }
        out.push_back(to);
    }
    return out;
}

}  // namespace

// {
//   "責務": {"generate_pseudo_legal_moves": "手番側の擬似合法手（盤上の移動と持ち駒の打ち）をすべて列挙する"},
//   "処理": [
//     "盤を添字の小さい順に走査し、手番の駒ごとに piece_destinations で移動先候補を求める",
//     "移動元か移動先が成りエリアで、駒種が成れるなら成る手と成らない手の両方を追加する",
//     "それ以外は成らない手だけを追加する",
//     "持ち駒の種類ごとに、盤内の全マスを走査して can_drop が true の手を追加する"
//   ],
//   "引数": {"pos": "手番と盤面を持つ局面（変更しない）"},
//   "戻り値": {"moves": "擬似合法手の一覧。盤上の手を先に、打つ手を後に並べる"},
//   "副作用": "なし",
//   "補足": {"非対象": "王手放置・自玉の安全性は判定しない"}
// }
std::vector<Move3D> generate_pseudo_legal_moves(const Position3D& pos) {
    std::vector<Move3D> moves;
    const Color color = pos.side_to_move();
    const Board3D& board = pos.board();

    // 盤上の駒の移動を生成する。
    for (std::size_t i = 0; i < kSquareCount; ++i) {
        const Piece& piece = board[i];
        if (piece.empty() || piece.color != color) {
            continue;
        }
        const Square3D from = square_from_index(static_cast<std::uint16_t>(i));
        const auto destinations = piece_destinations(board, color, piece.type, from);

        for (const Square3D to : destinations) {
            // 移動元か移動先が成りエリアなら、成れる駒種は成る手と成らない手の両方を出す。
            const bool in_zone = is_promotion_zone(color, from.y) || is_promotion_zone(color, to.y);
            if (in_zone && is_promotable_type(piece.type)) {
                moves.push_back(Move3D{from, to, PieceType::None, false});
                moves.push_back(Move3D{from, to, PieceType::None, true});
            } else {
                moves.push_back(Move3D{from, to, PieceType::None, false});
            }
        }
    }

    // 持ち駒の打ちを生成する。打てる駒種は Pawn..Rook（Gold を含む）のうち手番が持つもの。
    constexpr std::array<PieceType, 7> kDroppable = {
        PieceType::Pawn,
        PieceType::Lance,
        PieceType::Knight,
        PieceType::Silver,
        PieceType::Gold,
        PieceType::Bishop,
        PieceType::Rook,
    };
    for (const PieceType type : kDroppable) {
        // 持ち駒が無い駒種は打てないので飛ばす。
        if (pos.hand_count(color, type) <= 0) {
            continue;
        }
        for (std::size_t i = 0; i < kSquareCount; ++i) {
            const Square3D to = square_from_index(static_cast<std::uint16_t>(i));
            if (can_drop(pos, color, type, to)) {
                moves.push_back(Move3D{std::nullopt, to, type, false});
            }
        }
    }

    return moves;
}

// {
//   "責務": {"is_targeted_by_pieces": "指定手番の盤上の駒のいずれかが、指定マスを移動先として持つかを判定する（打ちは含めない）"},
//   "処理": [
//     "盤の添字の小さい順に走査し、by 側の盤上の駒を見つけたら piece_destinations で移動先候補を求める",
//     "候補に sq があれば true を返す",
//     "全駒を調べても無ければ false を返す"
//   ],
//   "引数": {
//     "pos": "盤面を持つ局面（変更しない。手番には依存しない）",
//     "sq": "攻撃されているかを調べるマス",
//     "by": "攻撃する側の手番"
//   },
//   "戻り値": {"targeted": "by の盤上の駒の移動先に sq があれば true"},
//   "副作用": "なし",
//   "補足": {"再利用": "移動先候補は generate_pseudo_legal_moves と同じ piece_destinations を使うため、利きの定義は一致する"}
// }
bool is_targeted_by_pieces(const Position3D& pos, Square3D sq, Color by) {
    const Board3D& board = pos.board();

    for (std::size_t i = 0; i < kSquareCount; ++i) {
        const Piece& piece = board[i];
        // 攻撃側の盤上の駒だけを調べる。
        if (piece.empty() || piece.color != by) {
            continue;
        }
        const Square3D from = square_from_index(static_cast<std::uint16_t>(i));
        const auto destinations = piece_destinations(board, by, piece.type, from);
        for (const Square3D to : destinations) {
            if (to == sq) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace kadoka::shogi3d

#include "kadoka/shogi3d/impasse.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

#include "kadoka/shogi3d/legal_moves.hpp"

namespace kadoka::shogi3d {

namespace {

// 持ち駒にできる駒種の一覧です（Pawn..Rook、Gold を含み、King と成駒は含まない）。
constexpr std::array<PieceType, 7> kHandTypes{
    PieceType::Pawn,
    PieceType::Lance,
    PieceType::Knight,
    PieceType::Silver,
    PieceType::Gold,
    PieceType::Bishop,
    PieceType::Rook,
};

// {
//   "責務": {"piece_points": "駒種ごとの持将棋の点数（暫定）を返す"},
//   "処理": [
//     "Rook・Dragon・Bishop・Horse は5点",
//     "Pawn・Lance・Knight・Silver・Gold と成駒（ProPawn・ProLance・ProKnight・ProSilver）は1点",
//     "King・None は0点"
//   ],
//   "引数": {"type": "点数を求める駒種"},
//   "戻り値": {"points": "駒種の点数（暫定・Issue #4〜#10で確定）"}
// }
int piece_points(PieceType type) {
    switch (type) {
        case PieceType::Rook:
        case PieceType::Dragon:
        case PieceType::Bishop:
        case PieceType::Horse:
            return 5;
        case PieceType::Pawn:
        case PieceType::Lance:
        case PieceType::Knight:
        case PieceType::Silver:
        case PieceType::Gold:
        case PieceType::ProPawn:
        case PieceType::ProLance:
        case PieceType::ProKnight:
        case PieceType::ProSilver:
            return 1;
        default:
            // King と None は点数0。
            return 0;
    }
}

// {
//   "責務": {"in_enemy_camp": "指定段が、指定手番から見た敵陣に入るかを判定する"},
//   "処理": [
//     "暫定（Issue #4〜#10で確定）: 先手（Black）は y∈{1,2,3}、後手（White）は y∈{7,8,9} を敵陣とする（成りエリア in_promotion_zone と同じ段の向き）",
//     "該当する段なら true を返す"
//   ],
//   "引数": {"color": "判定する駒の手番", "y": "判定する段（1..9）"},
//   "戻り値": {"ok": "敵陣なら true"}
// }
bool in_enemy_camp(Color color, std::uint8_t y) {
    // 先手は y を減らす方向に進むため、敵陣は y=1..3 になる。
    if (color == Color::Black) {
        return y >= 1 && y <= 3;
    }
    return y >= 7 && y <= 9;
}

}  // namespace

// {
//   "責務": {"analyze_impasse": "指定手番の持将棋用の点数を盤面と持ち駒から集計する"},
//   "処理": [
//     "盤の添字 0..728 を走査し、指定手番の駒だけを見る",
//     "玉は点数に加えず、敵陣にあれば king_in_enemy_camp を true にする",
//     "玉以外は点数を total_points に加え、敵陣なら declaration_points と enemy_camp_piece_count にも加える",
//     "持ち駒は駒種ごとの点数に枚数を掛けて、total_points と declaration_points に加える",
//     "in_check で王手の有無を求める"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "color": "点数を分析する手番"
//   },
//   "戻り値": {"analysis": "点数分析の結果"},
//   "副作用": "なし",
//   "エラー": "玉が盤上に無ければ king_in_enemy_camp と in_check は false となる",
//   "補足": {"持将棋の勝敗": "扱わない（未実装）"}
// }
ImpasseAnalysis analyze_impasse(const Position3D& pos, Color color) {
    ImpasseAnalysis result;

    // 盤上の駒を添字順に走査する（729マス）。
    const Board3D& board = pos.board();
    for (std::size_t index = 0; index < kSquareCount; ++index) {
        const Piece& piece = board[index];
        if (piece.empty() || piece.color != color) {
            continue;
        }

        // square_from_index は index < 729 の前提で安全に使える。
        const Square3D sq = square_from_index(static_cast<std::uint16_t>(index));
        const bool camp = in_enemy_camp(color, sq.y);

        // 玉は点数に含めず、敵陣にあるかだけを記録する。
        if (piece.type == PieceType::King) {
            result.king_in_enemy_camp = camp;
            continue;
        }

        const int points = piece_points(piece.type);
        result.total_points += points;
        if (camp) {
            result.declaration_points += points;
            ++result.enemy_camp_piece_count;
        }
    }

    // 持ち駒は成っていない基本駒として、枚数分の点数を加える。
    for (PieceType type : kHandTypes) {
        const int count = pos.hand_count(color, type);
        const int points = piece_points(type) * count;
        result.total_points += points;
        result.declaration_points += points;
    }

    // 王手の有無は合法手判定の in_check に任せる。
    result.in_check = in_check(pos, color);
    return result;
}

// {
//   "責務": {"adjudicate_entering_king_declaration": "入玉宣言の条件と宣言点から、暫定の勝敗（指し直しを含む）を判定する"},
//   "処理": [
//     "analyze_impasse で宣言側の点数分析を求め、各条件のフラグを設定する",
//     "a〜e（手番・手数・玉の敵陣・敵陣の駒数・非王手）のどれかを満たさなければ DeclarerLoses とし、点数は見ない",
//     "a〜e を満たす場合、宣言点が kEnteringKingWinPoints 以上なら DeclarerWins、kEnteringKingRematchPoints 以上なら Rematch、未満なら DeclarerLoses とする"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "declarer": "入玉を宣言する手番"
//   },
//   "戻り値": {"result": "判定結果と各条件の成否"},
//   "副作用": "なし",
//   "エラー": "玉が盤上に無ければ king_in_camp は false となり、DeclarerLoses を返す。例外は投げない",
//   "補足": {"暫定（Issue #4〜#10で確定）": "24・31・10・500 は暫定の閾値。2D版の条件を3D版の敵陣で流用している"}
// }
EnteringKingResult adjudicate_entering_king_declaration(const Position3D& pos, Color declarer) {
    EnteringKingResult result;

    // 盤面と持ち駒から宣言側の点数と玉の状態を求める。
    const ImpasseAnalysis analysis = analyze_impasse(pos, declarer);

    // 各条件の成否を、判定結果と合わせてそのまま記録する。
    result.declarer_to_move = pos.side_to_move() == declarer;
    result.ply_ok = pos.ply() <= kEnteringKingMaxPly;
    result.king_in_camp = analysis.king_in_enemy_camp;
    result.enough_pieces = analysis.enemy_camp_piece_count >= kEnteringKingMinEnemyCampPieces;
    result.not_in_check = !analysis.in_check;
    result.declaration_points = analysis.declaration_points;
    result.points_ok = analysis.declaration_points >= kEnteringKingRematchPoints;

    // 条件 a〜e のどれかを満たさなければ、点数を見ずに宣言側の負けとする。
    const bool conditions_ok = result.declarer_to_move && result.ply_ok && result.king_in_camp &&
                               result.enough_pieces && result.not_in_check;
    if (!conditions_ok) {
        result.outcome = EnteringKingOutcome::DeclarerLoses;
        return result;
    }

    // 条件を満たした場合は宣言点で勝ち・指し直し・負けを決める。
    if (analysis.declaration_points >= kEnteringKingWinPoints) {
        result.outcome = EnteringKingOutcome::DeclarerWins;
    } else if (analysis.declaration_points >= kEnteringKingRematchPoints) {
        result.outcome = EnteringKingOutcome::Rematch;
    } else {
        result.outcome = EnteringKingOutcome::DeclarerLoses;
    }
    return result;
}

}  // namespace kadoka::shogi3d

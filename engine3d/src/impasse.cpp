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

// {
//   "責務": {"count_nonking_pieces": "指定手番の玉以外の駒の総数（盤上＋持ち駒）を数える"},
//   "処理": [
//     "盤の添字 0..728 を走査し、指定手番の玉以外の駒を盤上の枚数に数える",
//     "持ち駒は駒種ごとの枚数を加える（kHandTypes の駒種のみ。玉は持ち駒にならない）"
//   ],
//   "引数": {
//     "pos": "数える局面（変更しない）",
//     "color": "数える手番"
//   },
//   "戻り値": {"count": "玉以外の駒の総数"},
//   "副作用": "なし",
//   "補足": {"用途": "入玉宣言の敵陣比率の分母（自分の非玉駒の総数）に使う。analyze_impasse は変えない"}
// }
int count_nonking_pieces(const Position3D& pos, Color color) {
    int count = 0;

    // 盤上の玉以外の駒を数える。
    const Board3D& board = pos.board();
    for (std::size_t index = 0; index < kSquareCount; ++index) {
        const Piece& piece = board[index];
        if (piece.empty() || piece.color != color || piece.type == PieceType::King) {
            continue;
        }
        ++count;
    }

    // 持ち駒の枚数を加える。
    for (PieceType type : kHandTypes) {
        count += pos.hand_count(color, type);
    }
    return count;
}

// {
//   "責務": {"at_least_ratio": "値が 分子/分母 × 総量 以上かを、整数の掛け算だけで判定する"},
//   "処理": ["value × denominator >= numerator × total を返す（浮動小数を使わない）"],
//   "引数": {
//     "value": "比べる値（宣言点・敵陣の駒数など）",
//     "numerator": "比率の分子",
//     "denominator": "比率の分母",
//     "total": "比率の基準になる総量"
//   },
//   "戻り値": {"ok": "比率以上なら true"},
//   "副作用": "なし",
//   "補足": {"オーバーフロー": "64bit で計算し、点数・枚数の範囲では溢れない"}
// }
bool at_least_ratio(std::int64_t value, std::int64_t numerator, std::int64_t denominator, std::int64_t total) {
    return value * denominator >= numerator * total;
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
//     "analyze_impasse で宣言側と相手側の点数分析を求め、総点数を両側の total_points の和とする",
//     "a〜e（手番・手数・玉の敵陣・敵陣の比率・非王手）を求める。敵陣の比率 d は、自分の非玉駒が 0 枚なら false（空の局面を満たしたとは扱わない）、1枚以上なら 敵陣の非玉駒 × 19 >= 自分の非玉駒の総数 × 10",
//     "a〜e のどれかを満たさなければ DeclarerLoses とし、点数は見ない",
//     "a〜e を満たす場合、総点数が 0 なら DeclarerLoses とする",
//     "総点数が 0 でなければ、宣言点 × 54 >= 31 × 総点数 なら DeclarerWins、宣言点 × 54 >= 24 × 総点数 なら Rematch、それ未満なら DeclarerLoses とする"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "declarer": "入玉を宣言する手番"
//   },
//   "戻り値": {"result": "判定結果と各条件の成否"},
//   "副作用": "なし",
//   "エラー": "玉が盤上に無ければ king_in_camp は false となり、DeclarerLoses を返す。例外は投げない",
//   "補足": {"暫定（Issue #4〜#10で確定）": "比率（10/19、31/54、24/54）は2D版（非玉駒19枚、総点数54）の導出。500 は手数の上限"}
// }
EnteringKingResult adjudicate_entering_king_declaration(const Position3D& pos, Color declarer) {
    EnteringKingResult result;

    // 宣言側と相手側の点数分析を求める。総点数は両側の total_points の和とする。
    const ImpasseAnalysis analysis = analyze_impasse(pos, declarer);
    const ImpasseAnalysis opp_analysis = analyze_impasse(pos, declarer == Color::Black ? Color::White : Color::Black);
    const int total = analysis.total_points + opp_analysis.total_points;
    const int own_nonking = count_nonking_pieces(pos, declarer);

    // 各条件の成否と点数を記録する。
    result.declarer_to_move = pos.side_to_move() == declarer;
    result.ply_ok = pos.ply() <= kEnteringKingMaxPly;
    result.king_in_camp = analysis.king_in_enemy_camp;
    // 敵陣の比率（条件 d）: 自分の非玉駒が 0 枚なら false とする。
    // 1枚以上なら 敵陣の非玉駒 × 19 >= 自分の非玉駒の総数 × 10（盤上＋持ち駒）で判定する。
    result.enough_pieces = own_nonking > 0 && at_least_ratio(analysis.enemy_camp_piece_count, kEnteringKingEnemyCampNumerator,
                                          kEnteringKingEnemyCampDenominator, own_nonking);
    result.not_in_check = !analysis.in_check;
    result.declaration_points = analysis.declaration_points;
    result.total_points = total;
    result.points_ok = at_least_ratio(analysis.declaration_points, kEnteringKingRematchPointsNumerator,
                                      kEnteringKingRematchPointsDenominator, total);

    // 条件 a〜e のどれかを満たさなければ、点数を見ずに宣言側の負けとする。
    const bool conditions_ok = result.declarer_to_move && result.ply_ok && result.king_in_camp &&
                               result.enough_pieces && result.not_in_check;
    if (!conditions_ok) {
        result.outcome = EnteringKingOutcome::DeclarerLoses;
        return result;
    }

    // 総点数が 0 の局面は、点数比率が 0 >= 0 で常に真になるため、判定せず宣言側の負けとする。
    if (total == 0) {
        result.outcome = EnteringKingOutcome::DeclarerLoses;
        return result;
    }

    // 条件を満たした場合は、宣言点の比率で勝ち・指し直し・負けを決める。
    if (at_least_ratio(analysis.declaration_points, kEnteringKingWinPointsNumerator,
                       kEnteringKingWinPointsDenominator, total)) {
        result.outcome = EnteringKingOutcome::DeclarerWins;
    } else if (result.points_ok) {
        result.outcome = EnteringKingOutcome::Rematch;
    } else {
        result.outcome = EnteringKingOutcome::DeclarerLoses;
    }
    return result;
}

}  // namespace kadoka::shogi3d

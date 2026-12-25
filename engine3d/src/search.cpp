// 三次元将棋（9x9x9）の深さ制限付き αβ 探索（negamax 形式）の実装です。
// 評価は evaluate_material の先手視点の値を、手番の符号で反転して使います。

#include "kadoka/shogi3d/search.hpp"

#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/evaluate.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"

namespace kadoka::shogi3d {

namespace {

// 詰み（手番側の負け）を表す大きな値です。駒割の範囲より十分大きく取ります。
constexpr int kMateScore = 1000000;

// 窓の初期値に使う無限大です。詰みの値の絶対値より大きく取ります。
constexpr int kInfinity = 2 * kMateScore;

// {
//   "責務": {"side_sign": "手番側の視点へ変換する符号を返す"},
//   "処理": ["先手番なら +1、後手番なら −1 を返す"],
//   "引数": {"color": "手番"},
//   "戻り値": {"sign": "先手視点の評価値に掛ける符号"},
//   "副作用": "なし",
//   "補足": {"根拠": "evaluate_material は先手の駒割から後手の駒割を引いた値を返すため"}
// }
int side_sign(Color color) {
    return color == Color::Black ? 1 : -1;
}

// {
//   "責務": {"negamax": "手番側から見た局面の評価値を、深さ制限付きの αβ 探索で求める"},
//   "処理": [
//     "depth が 0 以下なら、手番側の視点に変換した静的評価を返す（詰みは見ない）",
//     "合法手が無ければ手番側の負けとして −kMateScore を返す",
//     "各合法手を適用し、子局面を −negamax(子, depth − 1, −beta, −alpha) で評価する",
//     "子の評価が現在の最善を上回れば最善を更新し、alpha を上げる",
//     "alpha が beta 以上になったら残りの手を打ち切る（βカット）"
//   ],
//   "引数": {
//     "pos": "評価する局面（変更しない）",
//     "depth": "残りの探索の深さ（手数）",
//     "alpha": "手番側が既に保証された下限値",
//     "beta": "相手側が既に保証された上限値"
//   },
//   "戻り値": {"value": "手番側の視点での評価値（詰みは ±kMateScore 付近）"},
//   "副作用": "なし（pos は変更しない）",
//   "補足": {"手の順序": "合法手の生成順をそのまま使い、決定的に動く"}
// }
int negamax(const Position3D& pos, int depth, int alpha, int beta) {
    if (depth <= 0) {
        return side_sign(pos.side_to_move()) * evaluate_material(pos);
    }

    const std::vector<Move3D> moves = legal_moves(pos);
    if (moves.empty()) {
        return -kMateScore;
    }

    int best = -kInfinity;
    for (const Move3D& move : moves) {
        const std::optional<Position3D> child = apply_move(pos, move);
        if (!child.has_value()) {
            // legal_moves を通った手は適用できるはずのため、念のため飛ばす（安全側）。
            continue;
        }
        const int value = -negamax(*child, depth - 1, -beta, -alpha);
        if (value > best) {
            best = value;
        }
        if (best > alpha) {
            alpha = best;
        }
        if (alpha >= beta) {
            break;
        }
    }
    return best;
}

}  // namespace

// {
//   "責務": {"choose_move": "深さ制限付きの αβ 探索で、手番側の最善の合法手を1つ選ぶ"},
//   "処理": [
//     "legal_moves で根の合法手を生成順に求め、空なら nullopt を返す",
//     "各手を apply_move で適用し、子局面を negamax(子, depth − 1, −∞, −alpha) で評価する",
//     "評価が現在の最善を厳密に上回る手だけを採用する（同点は先に生成された手を残す）",
//     "最善を更新したら alpha を上げ、以降の子の探索窓を狭める"
//   ],
//   "引数": {
//     "pos": "手番と盤面を持つ局面（変更しない）",
//     "depth": "探索の深さ（手数）。0 以下なら子局面を静的評価して選ぶ"
//   },
//   "戻り値": {"move": "選ばれた指し手。合法手が無ければ nullopt"},
//   "副作用": "なし（pos は変更しない）",
//   "エラー": "合法手が無い場合は例外ではなく nullopt を返す"
// }
std::optional<Move3D> choose_move(const Position3D& pos, int depth) {
    const std::vector<Move3D> moves = legal_moves(pos);
    if (moves.empty()) {
        return std::nullopt;
    }

    std::optional<Move3D> best_move;
    int best_value = -kInfinity;
    int alpha = -kInfinity;
    const int beta = kInfinity;

    for (const Move3D& move : moves) {
        const std::optional<Position3D> child = apply_move(pos, move);
        if (!child.has_value()) {
            // legal_moves を通った手は適用できるはずのため、念のため飛ばす（安全側）。
            continue;
        }
        const int value = -negamax(*child, depth - 1, -beta, -alpha);
        if (!best_move.has_value() || value > best_value) {
            best_value = value;
            best_move = move;
        }
        if (best_value > alpha) {
            alpha = best_value;
        }
    }
    return best_move;
}

}  // namespace kadoka::shogi3d

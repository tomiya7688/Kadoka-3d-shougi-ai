// 三次元将棋のヘッドレス対局（play_out）の実装です。
// 合法手の先頭を順に適用し、終局・千日手・手数上限のいずれかで止めます。
// 千日手の既定値は暫定です（Issue #4〜#10で確定）。

#include "kadoka/shogi3d/headless_game.hpp"

#include <optional>
#include <stdexcept>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/repetition.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"play_out": "開始局面から先頭の合法手を指し続け、終局・千日手・手数上限のいずれかまで進める"},
//   "処理": [
//     "各手番で legal_moves を求める",
//     "合法手が無ければ手番側の負けとして、相手の勝ちを result に設定して終了する",
//     "履歴（start を含む）に対して adjudicate_repetition を呼び、None 以外なら千日手の結果で終了する",
//     "手数が max_plies に達していれば MaxPlyReached として終了する",
//     "先頭の合法手を apply_move で適用し、moves に積んで plies を1増やし、履歴にも積む",
//     "apply_move が nullopt を返したら std::logic_error を投げる（合法手に限って起きないはずの不整合）"
//   ],
//   "引数": {
//     "start": "開始局面（値で受け取り、内部で複製して進める）",
//     "max_plies": "進める手数の上限"
//   },
//   "戻り値": {"result": "終局理由・手数・指し手の列を含む結果"},
//   "副作用": "なし（start は呼び出し側の値を変更しない）",
//   "エラー": "apply_move が合法手に対して nullopt を返した場合は std::logic_error を投げる",
//   "補足": {
//     "判定順": "合法手の有無 → 千日手 → 手数上限の順に確認する",
//     "千日手の対応": "PerpetualCheckLossBlack は後手の勝ち（WhiteWins）、PerpetualCheckLossWhite は先手の勝ち（BlackWins）、Draw は Draw とする（暫定。Issue #4〜#10で確定）",
//     "手の選択": "AI は使わず、legal_moves の先頭を選ぶ決定的な進行とする"
//   }
// }
PlayResult play_out(Position3D start, int max_plies) {
    PlayResult out;
    Position3D current = start;

    // 千日手の判定に使う局面の履歴（start を含む）。history[i] は i 手目の局面。
    std::vector<Position3D> history;
    history.push_back(current);

    while (true) {
        // 手番側の合法手を求める。王手の有無は問わず、無ければ手番側の負けとする。
        const std::vector<Move3D> moves = legal_moves(current);
        if (moves.empty()) {
            out.result = current.side_to_move() == Color::Black ? GameResult::WhiteWins
                                                                : GameResult::BlackWins;
            return out;
        }

        // 千日手を判定する。暫定の既定値（Issue #4〜#10で確定）。
        const RepetitionResult repetition = adjudicate_repetition(history, out.moves);
        if (repetition.status != RepetitionStatus::None) {
            switch (repetition.status) {
                case RepetitionStatus::PerpetualCheckLossBlack:
                    // 先手が連続王手をかけ続けた場合は先手の負け。
                    out.result = GameResult::WhiteWins;
                    break;
                case RepetitionStatus::PerpetualCheckLossWhite:
                    // 後手が連続王手をかけ続けた場合は後手の負け。
                    out.result = GameResult::BlackWins;
                    break;
                case RepetitionStatus::Draw:
                case RepetitionStatus::None:
                    out.result = GameResult::Draw;
                    break;
            }
            return out;
        }

        // 手数上限に達したら打ち切る。
        if (out.plies >= max_plies) {
            out.result = GameResult::MaxPlyReached;
            return out;
        }

        // 先頭の合法手を適用する。合法手に対して失敗するのは実装の不整合なので例外にする。
        const std::optional<Position3D> next = apply_move(current, moves.front());
        if (!next) {
            throw std::logic_error("play_out: 合法手の適用に失敗した（実装の不整合）");
        }
        current = *next;
        out.moves.push_back(moves.front());
        history.push_back(current);
        ++out.plies;
    }
}

}  // namespace kadoka::shogi3d

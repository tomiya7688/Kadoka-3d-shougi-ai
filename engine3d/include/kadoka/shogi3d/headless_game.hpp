#ifndef KADOKA_SHOGI3D_HEADLESS_GAME_HPP
#define KADOKA_SHOGI3D_HEADLESS_GAME_HPP

// 三次元将棋の対局を、画面や AI なしで最後まで進めるヘッダです。
// 各手番で先頭の合法手を選ぶ決定的な進行を行い、終局理由と指し手の列を返します。
// 注意: 持将棋・千日手は扱いません（暫定。Issue #4〜#10で確定）。

#include <cstdint>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"GameResult": "対局の終局理由を表す"},
//   "処理": ["BlackWins は先手の勝ち", "WhiteWins は後手の勝ち", "MaxPlyReached は手数上限到達による打ち切り"],
//   "補足": {"引き分け": "将棋に stalemate による引き分けは無いため、値は用意しない（持将棋・千日手は暫定。Issue #4〜#10で確定）"}
// }
enum class GameResult : std::uint8_t {
    BlackWins,       // 先手の勝ち（後手に合法手が無い）
    WhiteWins,       // 後手の勝ち（先手に合法手が無い）
    MaxPlyReached,   // 手数上限に達して打ち切り
};

// {
//   "責務": {"PlayResult": "対局を最後まで進めた結果をまとめて保持する"},
//   "フィールド": {
//     "result": "終局理由",
//     "plies": "進めた手数（moves の長さと一致する）",
//     "moves": "進めた指し手の列（指した順）"
//   },
//   "補足": {"不変条件": "moves.size() == plies が常に成り立つ"}
// }
struct PlayResult {
    GameResult result{GameResult::MaxPlyReached};  // 終局理由
    int plies{0};                                  // 進めた手数
    std::vector<Move3D> moves;                     // 指した手の列
};

// {
//   "責務": {"play_out": "開始局面から先頭の合法手を指し続け、終局か手数上限まで進める"},
//   "処理": [
//     "各手番で legal_moves を求める",
//     "合法手が無ければ手番側の負けとして、相手の勝ちを result に設定して終了する",
//     "手数が max_plies に達していれば MaxPlyReached として終了する",
//     "先頭の合法手を apply_move で適用し、moves に積んで plies を1増やす",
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
//     "判定順": "合法手の有無を手数上限より先に確認する。上限到達時点で終局している局面は終局として扱う",
//     "手の選択": "AI は使わず、legal_moves の先頭を選ぶ決定的な進行とする"
//   }
// }
PlayResult play_out(Position3D start, int max_plies);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_HEADLESS_GAME_HPP

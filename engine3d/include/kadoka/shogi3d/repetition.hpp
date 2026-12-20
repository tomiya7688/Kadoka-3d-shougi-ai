#ifndef KADOKA_SHOGI3D_REPETITION_HPP
#define KADOKA_SHOGI3D_REPETITION_HPP

// 三次元将棋の千日手（同一局面4回）と連続王手の判定を提供するヘッダです。
// 千日手の既定値は暫定です（Issue #4〜#10で確定）。
// 暫定: 同一局面の4回目の出現で判定し、連続王手をかけ続けた側を負けとします。
// 注意: 持将棋・入玉宣言は扱いません（暫定。Issue #4〜#10で確定）。

#include <cstddef>
#include <cstdint>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"RepetitionStatus": "千日手の判定結果の種類を表す（暫定。Issue #4〜#10で確定）"},
//   "処理": [
//     "None は千日手ではない（4回未満の出現）",
//     "Draw は千日手による引き分け（指し直し扱い）",
//     "PerpetualCheckLossBlack は先手が連続王手をかけ続けたため先手の負け",
//     "PerpetualCheckLossWhite は後手が連続王手をかけ続けたため後手の負け"
//   ],
//   "補足": {"暫定": "連続王手の判定と引き分けの扱いは Issue #4〜#10 で確定する。現時点の既定値である"}
// }
enum class RepetitionStatus : std::uint8_t {
    None,                     // 千日手ではない
    Draw,                     // 千日手（引き分け、指し直し扱い）
    PerpetualCheckLossBlack,  // 先手が連続王手をかけ続けたため先手の負け
    PerpetualCheckLossWhite,  // 後手が連続王手をかけ続けたため後手の負け
};

// {
//   "責務": {"RepetitionResult": "千日手の判定結果と、関係する局面の添字をまとめて保持する"},
//   "フィールド": {
//     "status": "判定結果",
//     "first_occurrence": "最初に出現した局面の添字（None の時は 0）",
//     "fourth_occurrence": "4回目に出現した局面の添字（None の時は 0）"
//   },
//   "補足": {
//     "添字の意味": "history の添字で、history[first_occurrence] と history[fourth_occurrence] が同一局面",
//     "不変条件": "status が None なら両添字は 0"
//   }
// }
struct RepetitionResult {
    RepetitionStatus status{RepetitionStatus::None};  // 判定結果
    std::size_t first_occurrence{0};                  // 最初の出現の添字
    std::size_t fourth_occurrence{0};                 // 4回目の出現の添字
};

// {
//   "責務": {"adjudicate_repetition": "履歴の最新局面が4回目の出現かを判定し、千日手なら連続王手の有無で結果を決める（暫定）"},
//   "処理": [
//     "history が空なら None を返す",
//     "moves.size() が history.size()-1 と一致しなければ std::invalid_argument を投げる",
//     "同一局面（盤面・両者の持ち駒・手番が同じ。手数は含めない）の出現を history の先頭から数える",
//     "最新局面の出現が4回未満なら None を返す",
//     "4回目以降なら、区間 [first, fourth) の手を手番側ごとに見て、全ての手が王手かを調べる",
//     "片側だけ全手王手なら、その側の連続王手として負けにする。両側とも全手王手、または判定不能なら Draw とする",
//     "どちらの側も全手王手でなければ Draw とする"
//   ],
//   "引数": {
//     "history": "時系列の局面列。history[i] は i 手目の局面で、最新は history.back()",
//     "moves": "moves[i] は history[i] から history[i+1] への手（moves.size() == history.size()-1）"
//   },
//   "戻り値": {"result": "判定結果と、最初の出現・4回目の出現の添字"},
//   "副作用": "なし（history と moves は変更しない）",
//   "エラー": "moves.size() と history.size()-1 が一致しない場合は std::invalid_argument を投げる",
//   "補足": {
//     "同一局面の比較": "Position3D のコピーで set_ply(0) した上で to_json の文字列を比べる",
//     "4回目の添字": "fourth_occurrence は履歴を先頭から数えて4回目の出現の添字（最新が4回目なら最新の添字）",
//     "王手の判定": "history[i+1] で相手の王が in_check なら、moves[i] は王手とみなす",
//     "両側全手王手の扱い": "安全側の既定値として Draw とする。先に王手を始めた側を負けとする案は未採用（Issue #4〜#10で確定）",
//     "暫定": "千日手の既定値は暫定（Issue #4〜#10で確定）"
//   }
// }
RepetitionResult adjudicate_repetition(const std::vector<Position3D>& history,
                                       const std::vector<Move3D>& moves);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_REPETITION_HPP

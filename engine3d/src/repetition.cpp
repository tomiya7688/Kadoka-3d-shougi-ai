// 三次元将棋の千日手と連続王手の判定（adjudicate_repetition）の実装です。
// 両側連続王手は公式JSの挙動（Ul/Gl）に合わせ、最後に指した側の反則負けとします（確定）。

#include "kadoka/shogi3d/repetition.hpp"

#include <stdexcept>
#include <string>
#include <vector>

#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_json.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// 千日手の出現回数を数える基準の回数です（暫定。Issue #4〜#10で確定）。
constexpr std::size_t kRepetitionCount = 4;

// {
//   "責務": {"position_key": "手数を除いた同一局面の比較キーを作る"},
//   "処理": [
//     "pos をコピーし、コピーの手数を 0 にする",
//     "to_json で文字列化する（盤面・持ち駒・手番が同じなら同じ文字列になる）"
//   ],
//   "引数": {"pos": "比較キーを作る局面（変更しない）"},
//   "戻り値": {"key": "手数を除いた局面の JSON 文字列"},
//   "副作用": "なし"
// }
std::string position_key(const Position3D& pos) {
    Position3D copy = pos;
    copy.set_ply(0);
    return to_json(copy);
}

}  // namespace

// {
//   "責務": {"adjudicate_repetition": "履歴の最新局面が4回目の出現かを判定し、千日手なら連続王手の有無で結果を決める"},
//   "処理": [
//     "history が空なら None を返す",
//     "moves.size() が history.size()-1 と一致しなければ std::invalid_argument を投げる",
//     "全局面の比較キーを求め、最新局面と一致する添字を先頭から集める",
//     "出現が4回未満なら None を返す",
//     "区間 [first, fourth) の各手について、手番側の手が王手（history[i+1] で相手の王が in_check）かを記録する",
//     "片側の全手が王手で、その側に手があれば、その側を連続王手の負けとする",
//     "両側が全手王手なら、4回目の出現を作った側（区間の最後の手を指した側）を反則負けとする",
//     "どちらも全手王手でなければ Draw とする"
//   ],
//   "引数": {
//     "history": "時系列の局面列。history[i] は i 手目の局面で、最新は history.back()",
//     "moves": "moves[i] は history[i] から history[i+1] への手（moves.size() == history.size()-1）"
//   },
//   "戻り値": {"result": "判定結果と、最初の出現・4回目の出現の添字"},
//   "副作用": "なし（history と moves は変更しない）",
//   "エラー": "moves.size() と history.size()-1 が一致しない場合は std::invalid_argument を投げる",
//   "補足": {
//     "同一局面の比較": "盤面・両者の持ち駒・手番が同じ局面とみなし、手数は比較に含めない",
//     "4回目の添字": "履歴を先頭から数えて4回目の出現の添字を fourth_occurrence とする（通常の対局では最新の添字と一致する）",
//     "両側全手王手の扱い": "公式JSの Ul/Gl に合わせ、最後に指した側（4回目の出現を作った側）を反則負けとする。先に王手を始めた側を負けにする案は採らない",
//     "根拠": "3D_RULES.md の千日手節（公式JSの読み取り、確定）"
//   }
// }
RepetitionResult adjudicate_repetition(const std::vector<Position3D>& history,
                                       const std::vector<Move3D>& moves) {
    RepetitionResult result;
    if (history.empty()) {
        if (!moves.empty()) {
            throw std::invalid_argument("adjudicate_repetition: 局面が空なのに手がある");
        }
        return result;
    }
    if (moves.size() + 1 != history.size()) {
        throw std::invalid_argument("adjudicate_repetition: moves.size() は history.size()-1 と一致する必要がある");
    }

    // 全局面の比較キーを求め、最新局面と同じ添字を先頭から集める。
    std::vector<std::string> keys;
    keys.reserve(history.size());
    for (const Position3D& pos : history) {
        keys.push_back(position_key(pos));
    }
    const std::string& latest = keys.back();

    std::vector<std::size_t> occurrences;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (keys[i] == latest) {
            occurrences.push_back(i);
        }
    }

    // 4回未満なら千日手ではない。
    if (occurrences.size() < kRepetitionCount) {
        return result;
    }

    const std::size_t first = occurrences[0];
    const std::size_t fourth = occurrences[kRepetitionCount - 1];

    // 区間 [first, fourth) の手について、手番側ごとに「手が1つ以上ある」「全手が王手でない」を記録する。
    bool has_move[2] = {false, false};
    bool has_quiet[2] = {false, false};
    for (std::size_t i = first; i < fourth; ++i) {
        const Color side = history[i].side_to_move();
        const std::size_t idx = side == Color::Black ? 0 : 1;
        has_move[idx] = true;
        // 適用後の局面で相手の王が王手されていれば、その手は王手とみなす。
        if (!in_check(history[i + 1], opposite(side))) {
            has_quiet[idx] = true;
        }
    }

    const bool black_perpetual = has_move[0] && !has_quiet[0];
    const bool white_perpetual = has_move[1] && !has_quiet[1];

    result.first_occurrence = first;
    result.fourth_occurrence = fourth;
    if (black_perpetual && white_perpetual) {
        // 両側とも全手王手の場合は、公式JSに合わせて最後に指した側を反則負けにする。
        // 区間の最後の手 history[fourth - 1] の手番側が、4回目の出現を作った側である。
        const Color last_mover = history[fourth - 1].side_to_move();
        result.status = last_mover == Color::Black ? RepetitionStatus::PerpetualCheckLossBlack
                                                   : RepetitionStatus::PerpetualCheckLossWhite;
    } else if (black_perpetual) {
        result.status = RepetitionStatus::PerpetualCheckLossBlack;
    } else if (white_perpetual) {
        result.status = RepetitionStatus::PerpetualCheckLossWhite;
    } else {
        result.status = RepetitionStatus::Draw;
    }
    return result;
}

}  // namespace kadoka::shogi3d

// 三次元将棋の対局の時計（持ち時間）の最小モデルの実装です。
// 整数演算のみを使い、浮動小数は使いません。

#include "kadoka/shogi3d/match_clock.hpp"

#include <cstddef>
#include <limits>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"index_of": "手番を remaining_ms_ の添字へ変換する"},
//   "処理": ["Color の値をそのまま添字として返す（Black=0, White=1）"],
//   "引数": {"side": "変換する手番"},
//   "戻り値": {"index": "remaining_ms_ の添字"},
//   "副作用": "なし"
// }
std::size_t index_of(Color side) {
    return static_cast<std::size_t>(side);
}

}  // namespace

// {
//   "責務": {"MatchClock": "初期の持ち時間を両者分受け取って時計を作る"},
//   "処理": ["black_ms を先手、white_ms を後手の残り時間として保持する"],
//   "引数": {
//     "black_ms": "先手の初期の持ち時間（ミリ秒）",
//     "white_ms": "後手の初期の持ち時間（ミリ秒）"
//   },
//   "副作用": "なし"
// }
MatchClock::MatchClock(std::int64_t black_ms, std::int64_t white_ms)
    : remaining_ms_{black_ms, white_ms} {}

// {
//   "責務": {"consume": "指定手番の残り時間から経過時間を引き、時間切れかを返す"},
//   "処理": [
//     "elapsed_ms < 0 なら残りを変えず Rejected を返す",
//     "残りが下限に近づく場合は下限で飽和させ、オーバーフローを避ける",
//     "引いた後の残りが 0 以下なら TimeUp、正なら Running を返す"
//   ],
//   "引数": {
//     "side": "消費する手番",
//     "elapsed_ms": "経過時間（ミリ秒）。負の値は拒否する"
//   },
//   "戻り値": {"status": "Running・TimeUp・Rejected のいずれか"},
//   "副作用": "指定手番の残り時間を変更する（Rejected の時は変更しない）"
// }
ClockConsumeStatus MatchClock::consume(Color side, std::int64_t elapsed_ms) {
    // 負の経過時間は不正な入力なので、残りを変えずに拒否します。
    if (elapsed_ms < 0) {
        return ClockConsumeStatus::Rejected;
    }

    std::int64_t& remaining = remaining_ms_[index_of(side)];
    // 減算が下限を下回る場合は下限で止め、符号付き整数のオーバーフローを避けます。
    if (remaining < std::numeric_limits<std::int64_t>::min() + elapsed_ms) {
        remaining = std::numeric_limits<std::int64_t>::min();
    } else {
        remaining -= elapsed_ms;
    }

    // 残りが 0 ちょうどでも時間切れとします。
    return remaining <= 0 ? ClockConsumeStatus::TimeUp : ClockConsumeStatus::Running;
}

// {
//   "責務": {"remaining": "指定手番の残り時間を返す"},
//   "処理": ["指定手番の残り時間（ミリ秒）をそのまま返す"],
//   "引数": {"side": "残りを知りたい手番"},
//   "戻り値": {"remaining_ms": "残り時間（ミリ秒）。時間切れ後は 0 以下"},
//   "副作用": "なし"
// }
std::int64_t MatchClock::remaining(Color side) const {
    return remaining_ms_[index_of(side)];
}

}  // namespace kadoka::shogi3d

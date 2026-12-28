#ifndef KADOKA_SHOGI3D_MATCH_CLOCK_HPP
#define KADOKA_SHOGI3D_MATCH_CLOCK_HPP

// 三次元将棋の対局の時計（持ち時間）の最小モデルを提供するヘッダです。
// 対局の進行（合法手・終局判定）は変更しません。時計は時間の残りと時間切れだけを扱います。
// 注意: 秒読み・加算時間・手番の自動切替は扱いません（最小モデル）。

#include <cstdint>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"ClockConsumeStatus": "時計の消費結果の種類を表す"},
//   "処理": [
//     "Running は消費後も残りが正であることを表す",
//     "TimeUp は消費後の残りが 0 以下になった（0 ちょうども時間切れ）ことを表す",
//     "Rejected は elapsed_ms が負のため消費を拒否したことを表す（残りは変化しない）"
//   ],
//   "補足": {"列挙の値": "例外は使わず、戻り値で成否と時間切れを伝える"}
// }
enum class ClockConsumeStatus : std::uint8_t {
    Running,   // 消費後も残りが正
    TimeUp,    // 消費後の残りが 0 以下（時間切れ）
    Rejected,  // 負の消費のため拒否（残りは変化しない）
};

// {
//   "責務": {"MatchClock": "先手・後手それぞれの残り時間（ミリ秒、整数）を保持し、消費と時間切れを判定する"},
//   "フィールド": {
//     "remaining_ms_": "手番ごとの残り時間（ミリ秒）。添字は Color の値（Black=0, White=1）"
//   },
//   "処理": [
//     "コンストラクタで両者の初期の持ち時間を受け取る",
//     "consume で指定手番の残りから経過時間を引き、0 以下なら時間切れを返す",
//     "remaining で指定手番の残りを返す",
//     "すべて整数演算で行い、浮動小数は使わない"
//   ],
//   "補足": {
//     "時間切れ": "残りが 0 以下になった時点で時間切れ（0 ちょうども時間切れ）",
//     "負の消費": "elapsed_ms < 0 は Rejected を返し、残りを変えない",
//     "オーバーフロー": "残りの減算は下限で飽和し、符号付き整数のオーバーフローを起こさない"
//   }
// }
class MatchClock {
public:
    // {
    //   "責務": {"MatchClock": "初期の持ち時間を両者分受け取って時計を作る"},
    //   "処理": ["black_ms を先手の残り、white_ms を後手の残りとして保持する"],
    //   "引数": {
    //     "black_ms": "先手の初期の持ち時間（ミリ秒）",
    //     "white_ms": "後手の初期の持ち時間（ミリ秒）"
    //   },
    //   "副作用": "なし",
    //   "補足": {"負の初期値": "負の値は受け付けるが、その手番は最初から時間切れ扱いになる"}
    // }
    MatchClock(std::int64_t black_ms, std::int64_t white_ms);

    // {
    //   "責務": {"consume": "指定手番の残り時間から経過時間を引き、時間切れかを返す"},
    //   "処理": [
    //     "elapsed_ms < 0 なら残りを変えず Rejected を返す",
    //     "残りから elapsed_ms を引く（下限で飽和）",
    //     "引いた後の残りが 0 以下なら TimeUp、正なら Running を返す"
    //   ],
    //   "引数": {
    //     "side": "消費する手番",
    //     "elapsed_ms": "経過時間（ミリ秒）。負の値は拒否する"
    //   },
    //   "戻り値": {"status": "Running・TimeUp・Rejected のいずれか"},
    //   "副作用": "指定手番の残り時間を変更する（Rejected の時は変更しない）",
    //   "補足": {"時間切れ後": "時間切れになった後も残りは負のまま保持され、再度の消費で更に減る"}
    // }
    ClockConsumeStatus consume(Color side, std::int64_t elapsed_ms);

    // {
    //   "責務": {"remaining": "指定手番の残り時間を返す"},
    //   "処理": ["指定手番の残り時間（ミリ秒）をそのまま返す"],
    //   "引数": {"side": "残りを知りたい手番"},
    //   "戻り値": {"remaining_ms": "残り時間（ミリ秒）。時間切れ後は 0 以下"},
    //   "副作用": "なし"
    // }
    std::int64_t remaining(Color side) const;

private:
    // 手番ごとの残り時間（ミリ秒）。添字は Color の値（Black=0, White=1）です。
    std::int64_t remaining_ms_[2];
};

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_MATCH_CLOCK_HPP

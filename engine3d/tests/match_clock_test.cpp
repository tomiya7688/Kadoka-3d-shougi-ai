// 三次元将棋の対局の時計（MatchClock）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 注意: 時計は対局の進行に関与しないため、局面やテストデータは使いません。

#include <cstdint>
#include <cstdio>

#include "kadoka/shogi3d/match_clock.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::ClockConsumeStatus;
using kadoka::shogi3d::MatchClock;

// 失敗件数を数えるカウンタです。
int g_failures = 0;

// {
//   "責務": {"check": "条件が真であることを確認し、偽なら失敗として記録する"},
//   "処理": ["cond が false なら g_failures を増やし、メッセージを標準エラーへ出す"],
//   "引数": {"cond": "確認する条件", "message": "失敗時に表示する説明"},
//   "戻り値": {"ok": "条件が真なら true"},
//   "副作用": "失敗時に g_failures を増やし、標準エラーへ出力する"
// }
bool check(bool cond, const char* message) {
    if (!cond) {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
    return cond;
}

// {
//   "責務": {"test_initial_remaining": "コンストラクタで渡した初期の持ち時間を取得できることを確認する"},
//   "処理": ["先手・後手それぞれの初期値を MatchClock から取得し、渡した値と一致するか確認する"],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_initial_remaining() {
    MatchClock clock(600000, 420000);
    check(clock.remaining(Color::Black) == 600000, "initial: 先手の初期残りは渡した値のはず");
    check(clock.remaining(Color::White) == 420000, "initial: 後手の初期残りは渡した値のはず");
}

// {
//   "責務": {"test_consume_reduces_remaining": "消費で指定手番の残りだけが減ることを確認する"},
//   "処理": [
//     "先手を 1000ms 消費し、先手の残りが減り、後手は変わらないことを確認する",
//     "消費の結果が Running であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_consume_reduces_remaining() {
    MatchClock clock(10000, 10000);
    const ClockConsumeStatus status = clock.consume(Color::Black, 1000);
    check(status == ClockConsumeStatus::Running, "consume: 残りが正のままなら Running のはず");
    check(clock.remaining(Color::Black) == 9000, "consume: 先手の残りは 9000 のはず");
    check(clock.remaining(Color::White) == 10000, "consume: 後手の残りは変わらないはず");
}

// {
//   "責務": {"test_zero_is_time_up": "残りがちょうど 0 になった時点で時間切れになることを確認する"},
//   "処理": [
//     "残り 1000ms の先手を 1000ms 消費すると TimeUp になり、残りが 0 であることを確認する",
//     "残り 1 ミリ秒を 1 ミリ秒消費した場合も同様に TimeUp になることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_zero_is_time_up() {
    MatchClock clock(1000, 5000);
    const ClockConsumeStatus status = clock.consume(Color::Black, 1000);
    check(status == ClockConsumeStatus::TimeUp, "zero: 残りがちょうど 0 なら TimeUp のはず");
    check(clock.remaining(Color::Black) == 0, "zero: 残りは 0 のはず");

    MatchClock one_ms(1, 5000);
    check(one_ms.consume(Color::Black, 1) == ClockConsumeStatus::TimeUp,
          "zero: 残り 1ms を 1ms 消費した場合も TimeUp のはず");
}

// {
//   "責務": {"test_over_consumption_is_time_up": "残りを超える消費は時間切れとして負の残りになることを確認する"},
//   "処理": ["残り 100ms の後手を 250ms 消費すると TimeUp になり、残りが -150 であることを確認する"],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_over_consumption_is_time_up() {
    MatchClock clock(5000, 100);
    check(clock.consume(Color::White, 250) == ClockConsumeStatus::TimeUp,
          "over: 残りを超える消費は TimeUp のはず");
    check(clock.remaining(Color::White) == -150, "over: 残りは -150 のはず");
}

// {
//   "責務": {"test_negative_elapsed_is_rejected": "負の経過時間は例外ではなく Rejected で拒否され、残りが変わらないことを確認する"},
//   "処理": [
//     "elapsed_ms が -1 の消費が Rejected を返し、例外を投げないことを確認する",
//     "拒否後も先手の残りが変わらないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_negative_elapsed_is_rejected() {
    MatchClock clock(3000, 3000);
    ClockConsumeStatus status = ClockConsumeStatus::Running;
    bool threw = false;
    try {
        status = clock.consume(Color::Black, -1);
    } catch (...) {
        threw = true;
    }
    check(!threw, "negative: 負の消費は例外にしないはず");
    check(status == ClockConsumeStatus::Rejected, "negative: 負の消費は Rejected のはず");
    check(clock.remaining(Color::Black) == 3000, "negative: 拒否後の残りは変わらないはず");
}

}  // namespace

int main() {
    test_initial_remaining();
    test_consume_reduces_remaining();
    test_zero_is_time_up();
    test_over_consumption_is_time_up();
    test_negative_elapsed_is_rejected();

    if (g_failures != 0) {
        std::fprintf(stderr, "match_clock_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("match_clock_test: all passed\n");
    return 0;
}

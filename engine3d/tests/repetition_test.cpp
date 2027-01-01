// 三次元将棋の千日手と連続王手の判定（adjudicate_repetition）のテストです。
// 両側連続王手は、最後に指した側の反則負けとして検査します（公式JSに合わせ確定）。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 注意: adjudicate_repetition は局面列の比較と王手判定だけを使うため、各手は局面の列から決まる
//       ダミーの Move3D を入れる。手の正しさは検査せず、手数の一致だけを検査する。

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/repetition.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::adjudicate_repetition;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::RepetitionResult;
using kadoka::shogi3d::RepetitionStatus;
using kadoka::shogi3d::Square3D;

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

// 局面の状態を表す駒の配置です。
// {
//   "責務": {"PieceSpec": "テスト用の局面に置く1駒の配置を表す"},
//   "フィールド": {"x": "筋", "y": "段", "z": "層", "type": "駒種", "color": "駒の色"}
// }
struct PieceSpec {
    std::uint8_t x;
    std::uint8_t y;
    std::uint8_t z;
    PieceType type;
    Color color;
};

// {
//   "責務": {"make_state": "手番と駒配置から局面を作る"},
//   "処理": [
//     "Position3D::empty で空の局面を作り、手番を設定する",
//     "各 PieceSpec を set_piece で配置する。失敗すれば失敗件数を増やす"
//   ],
//   "引数": {
//     "side": "手番",
//     "pieces": "配置する駒の一覧"
//   },
//   "戻り値": {"pos": "作った局面（手数は 0）"},
//   "副作用": "配置に失敗したら g_failures を増やす"
// }
Position3D make_state(Color side, const std::vector<PieceSpec>& pieces) {
    Position3D pos = Position3D::empty();
    pos.set_side_to_move(side);
    for (const PieceSpec& spec : pieces) {
        const bool ok = pos.set_piece(Square3D{spec.x, spec.y, spec.z}, Piece{spec.type, spec.color});
        check(ok, "局面の駒配置に失敗した");
    }
    return pos;
}

// {
//   "責務": {"build_cycle": "4局面の周期で繰り返す局面列を作る"},
//   "処理": [
//     "i 手目の局面は states[i % 4] を複製し、手数を i に設定する（手数だけが違う同一局面を作る）",
//     "moves は局面数 - 1 個のダミーの手で埋める"
//   ],
//   "引数": {
//     "states": "周期の4局面。states[0] の後に states[1] が続き、states[3] の後は states[0] に戻る",
//     "count": "作る局面の数（先頭を含む）"
//   },
//   "戻り値": {"history": "作った局面列"},
//   "副作用": "なし",
//   "補足": {"手の値": "adjudicate_repetition は局面列だけで判定するため、手の値は検査に使わない"}
// }
std::vector<Position3D> build_cycle(const std::array<Position3D, 4>& states, std::size_t count) {
    std::vector<Position3D> history;
    for (std::size_t i = 0; i < count; ++i) {
        Position3D pos = states[i % 4];
        pos.set_ply(static_cast<int>(i));
        history.push_back(pos);
    }
    return history;
}

// {
//   "責務": {"dummy_moves": "局面列に対応する数のダミーの手を作る"},
//   "処理": ["局面数 - 1 個の Move3D を既定値で作る"],
//   "引数": {"count": "局面の数（先頭を含む）"},
//   "戻り値": {"moves": "ダミーの手の列"},
//   "副作用": "なし"
// }
std::vector<Move3D> dummy_moves(std::size_t count) {
    return std::vector<Move3D>(count == 0 ? 0 : count - 1);
}

// {
//   "責務": {"test_draw_on_fourth_occurrence": "同一局面が4回目に出たら Draw、3回目までは None であることを確認する"},
//   "処理": [
//     "王だけの4局面の周期を用意する（連続王手にならないよう、双方の王は離れた位置で動く）",
//     "13局面（0,4,8,12 の4回）で Draw、first=0、fourth=12 であることを確認する",
//     "9局面（3回）では None で、添字が 0 のままであることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_draw_on_fourth_occurrence() {
    // 黒の王(5,5,5)と白の王(1,1,1)が、5,5,6 と 1,1,2 へ往復する周期。
    const std::array<Position3D, 4> kings = {
        make_state(Color::Black, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::Black, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
    };

    const std::vector<Position3D> four = build_cycle(kings, 13);
    const RepetitionResult r4 = adjudicate_repetition(four, dummy_moves(four.size()));
    check(r4.status == RepetitionStatus::Draw, "draw: 同一局面4回目は Draw のはず");
    check(r4.first_occurrence == 0, "draw: 最初の出現は添字0のはず");
    check(r4.fourth_occurrence == 12, "draw: 4回目の出現は添字12のはず");

    const std::vector<Position3D> three = build_cycle(kings, 9);
    const RepetitionResult r3 = adjudicate_repetition(three, dummy_moves(three.size()));
    check(r3.status == RepetitionStatus::None, "none: 同一局面3回では None のはず");
    check(r3.first_occurrence == 0 && r3.fourth_occurrence == 0, "none: None の時の添字は0のはず");
}

// {
//   "責務": {"test_ply_is_ignored": "手数だけが違う同一局面を同一として扱うことを確認する"},
//   "処理": [
//     "build_cycle は各局面の手数を別々に設定するため、同一局面の手数はすべて異なる",
//     "その履歴で Draw になることを確認する（手数の差で同一性が崩れないこと）"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_ply_is_ignored() {
    const std::array<Position3D, 4> kings = {
        make_state(Color::Black, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::Black, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
    };
    const std::vector<Position3D> history = build_cycle(kings, 13);
    check(history[0].ply() != history[4].ply(), "ply: 前提として手数が異なるはず");
    const RepetitionResult r = adjudicate_repetition(history, dummy_moves(history.size()));
    check(r.status == RepetitionStatus::Draw, "ply: 手数が違っても同一局面として Draw になるはず");
}

// {
//   "責務": {"test_black_perpetual_check": "先手だけが全手王手をかけ続けた千日手は先手の負けになることを確認する"},
//   "処理": [
//     "先手の飛車が白王(1,1,1)へ z/y 方向に王手を続け、白の飛車は王手にならない手を続ける周期を用意する",
//     "13局面の履歴で PerpetualCheckLossBlack になることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_black_perpetual_check() {
    // 注意: 3D の飛車は起点と1座標でも同じマスの利きに入るため、利きの無い位置を選ぶ。
    // 先手の飛車は (1,5,1) と (1,6,1) を往復し、どちらも白王(1,1,1)と x,z を共有して王手する。
    // 白の飛車は (8,1,5) と (8,1,6) を往復し、先手の王(9,9,9)と座標を共有しないので王手しない。
    const std::array<Position3D, 4> states = {
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 5, 1, PieceType::Rook, Color::Black}, {8, 1, 5, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 6, 1, PieceType::Rook, Color::Black}, {8, 1, 5, PieceType::Rook, Color::White}}),
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 6, 1, PieceType::Rook, Color::Black}, {8, 1, 6, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 5, 1, PieceType::Rook, Color::Black}, {8, 1, 6, PieceType::Rook, Color::White}}),
    };
    const std::vector<Position3D> history = build_cycle(states, 13);
    const RepetitionResult r = adjudicate_repetition(history, dummy_moves(history.size()));
    check(r.status == RepetitionStatus::PerpetualCheckLossBlack,
          "perpetual: 先手だけが全手王手なら先手の負け(PerpetualCheckLossBlack)のはず");
    check(r.first_occurrence == 0 && r.fourth_occurrence == 12, "perpetual: 添字は 0 と 12 のはず");
}

// {
//   "責務": {"test_white_perpetual_check": "後手だけが全手王手をかけ続けた千日手は後手の負けになることを確認する"},
//   "処理": [
//     "後手の飛車が先手王(9,9,9)へ y 方向に王手を続け、先手の飛車は王手にならない手を続ける周期を用意する",
//     "13局面の履歴で PerpetualCheckLossWhite になることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_white_perpetual_check() {
    // 後手の飛車は (9,1,9) と (9,2,9) を往復し、どちらも先手王(9,9,9)と x,z を共有して王手する。
    // 先手の飛車は (2,5,2) と (2,6,2) を往復し、後手王(1,1,1)と座標を共有しないので王手しない。
    const std::array<Position3D, 4> states = {
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {2, 5, 2, PieceType::Rook, Color::Black}, {9, 1, 9, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {2, 6, 2, PieceType::Rook, Color::Black}, {9, 1, 9, PieceType::Rook, Color::White}}),
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {2, 6, 2, PieceType::Rook, Color::Black}, {9, 2, 9, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {2, 5, 2, PieceType::Rook, Color::Black}, {9, 2, 9, PieceType::Rook, Color::White}}),
    };
    const std::vector<Position3D> history = build_cycle(states, 13);
    const RepetitionResult r = adjudicate_repetition(history, dummy_moves(history.size()));
    check(r.status == RepetitionStatus::PerpetualCheckLossWhite,
          "perpetual: 後手だけが全手王手なら後手の負け(PerpetualCheckLossWhite)のはず");
}

// {
//   "責務": {"test_both_perpetual_check_loses_last_mover": "両側が全手王手をかけ続けた千日手は、最後に指した側の反則負けになることを確認する"},
//   "処理": [
//     "先手の飛車が白王(1,1,1)を、後手の飛車が先手王(9,9,9)を交互に王手する4局面の周期を用意する",
//     "13局面の履歴（4回目の出現は添字12、最後の手は後手が指した）で PerpetualCheckLossWhite になることを確認する",
//     "14局面の履歴（4回目の出現は添字13、最後の手は先手が指した）で PerpetualCheckLossBlack になることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_both_perpetual_check_loses_last_mover() {
    // 先手の飛車は (1,5,1) と (1,6,1) を往復し、白王(1,1,1)と x,z を共有して王手する。
    // 後手の飛車は (9,1,9) と (9,2,9) を往復し、先手王(9,9,9)と x,z を共有して王手する。
    // 各手は指した側の王手になるため、区間内の全手が両側とも王手になる。
    const std::array<Position3D, 4> states = {
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 5, 1, PieceType::Rook, Color::Black}, {9, 1, 9, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 6, 1, PieceType::Rook, Color::Black}, {9, 1, 9, PieceType::Rook, Color::White}}),
        make_state(Color::Black, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 6, 1, PieceType::Rook, Color::Black}, {9, 2, 9, PieceType::Rook, Color::White}}),
        make_state(Color::White, {{9, 9, 9, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White},
                                  {1, 5, 1, PieceType::Rook, Color::Black}, {9, 2, 9, PieceType::Rook, Color::White}}),
    };

    // 13局面: 4回目の出現は添字12で、区間の最後の手（添字11）は後手が指した。
    const std::vector<Position3D> history13 = build_cycle(states, 13);
    const RepetitionResult r13 = adjudicate_repetition(history13, dummy_moves(history13.size()));
    check(r13.status == RepetitionStatus::PerpetualCheckLossWhite,
          "both: 両側連続王手で最後に指したのが後手なら後手の負け(PerpetualCheckLossWhite)のはず");
    check(r13.first_occurrence == 0 && r13.fourth_occurrence == 12, "both: 13局面の添字は 0 と 12 のはず");

    // 14局面: 最新は添字13（白手番の局面）で、4回目の出現は添字13、区間の最後の手（添字12）は先手が指した。
    const std::vector<Position3D> history14 = build_cycle(states, 14);
    const RepetitionResult r14 = adjudicate_repetition(history14, dummy_moves(history14.size()));
    check(r14.status == RepetitionStatus::PerpetualCheckLossBlack,
          "both: 両側連続王手で最後に指したのが先手なら先手の負け(PerpetualCheckLossBlack)のはず");
    check(r14.first_occurrence == 1 && r14.fourth_occurrence == 13, "both: 14局面の添字は 1 と 13 のはず");
}

// {
//   "責務": {"test_size_mismatch_throws": "moves の長さが不正なら例外になることを確認する"},
//   "処理": ["局面 13 個に対して手を 3 個だけ渡し、std::invalid_argument が投げられることを確認する"],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_size_mismatch_throws() {
    const std::array<Position3D, 4> kings = {
        make_state(Color::Black, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 1, PieceType::King, Color::White}}),
        make_state(Color::Black, {{5, 5, 6, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
        make_state(Color::White, {{5, 5, 5, PieceType::King, Color::Black}, {1, 1, 2, PieceType::King, Color::White}}),
    };
    const std::vector<Position3D> history = build_cycle(kings, 13);
    bool thrown = false;
    try {
        (void)adjudicate_repetition(history, std::vector<Move3D>(3));
    } catch (const std::invalid_argument&) {
        thrown = true;
    }
    check(thrown, "mismatch: moves の長さが不正なら std::invalid_argument のはず");
}

}  // namespace

int main() {
    test_draw_on_fourth_occurrence();
    test_ply_is_ignored();
    test_black_perpetual_check();
    test_white_perpetual_check();
    test_both_perpetual_check_loses_last_mover();
    test_size_mismatch_throws();

    if (g_failures != 0) {
        std::fprintf(stderr, "repetition_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("repetition_test: all passed\n");
    return 0;
}

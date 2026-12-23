// apply_move.hpp の apply_move を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/apply_move.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <utility>

namespace {

using kadoka::shogi3d::apply_move;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["cond が false なら式と行番号を標準エラーへ出す", "失敗件数を1増やす"],
//   "引数": {"cond": "検査する条件", "expr": "条件の文字列", "line": "検査した行番号"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"sq": "整数の座標から Square3D を作る"},
//   "処理": ["各成分を uint8_t に変換して Square3D を返す"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "作成した座標（範囲外の値も保持する）"}
// }
Square3D sq(int x, int y, int z) {
    return Square3D{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y),
                    static_cast<std::uint8_t>(z)};
}

// {
//   "責務": {"put": "指定マスに駒を直接置く（テスト用の局面作成）"},
//   "処理": ["set_piece で駒を置く"],
//   "引数": {"pos": "書き込み先の局面", "s": "置くマス", "type": "駒種", "color": "手番"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の盤面を変更する"
// }
void put(Position3D& pos, Square3D s, PieceType type, Color color) {
    pos.set_piece(s, Piece{type, color});
}

// {
//   "責務": {"at": "指定マスの駒を取得する（範囲外や取得不可なら空の駒）"},
//   "処理": ["piece_at の結果を取り出し、無ければ Piece{None} を返す"],
//   "引数": {"pos": "読み取る局面", "s": "読み取るマス"},
//   "戻り値": {"piece": "指定マスの駒"}
// }
Piece at(const Position3D& pos, Square3D s) {
    const auto p = pos.piece_at(s);
    return p ? *p : Piece{};
}

// {
//   "責務": {"drop_move": "打つ手を作る"},
//   "処理": ["from を nullopt にし、to・drop_piece を設定する"],
//   "引数": {"type": "打つ駒種", "to": "打つマス"},
//   "戻り値": {"move": "打つ指し手"}
// }
Move3D drop_move(PieceType type, Square3D to) {
    Move3D move;
    move.from = std::nullopt;
    move.to = to;
    move.drop_piece = type;
    move.promote = false;
    return move;
}

// {
//   "責務": {"move_of": "盤上移動の指し手を作る"},
//   "処理": ["from・to・promote を設定し、drop_piece は None にする"],
//   "引数": {"from": "移動元", "to": "移動先", "promote": "成るかどうか"},
//   "戻り値": {"move": "盤上移動の指し手"}
// }
Move3D move_of(Square3D from, Square3D to, bool promote = false) {
    Move3D move;
    move.from = from;
    move.to = to;
    move.drop_piece = PieceType::None;
    move.promote = promote;
    return move;
}

// {
//   "責務": {"check_drop_apply": "駒打ちの適用結果と元局面の不変性を検査する"},
//   "処理": [
//     "打ちが成功し、配置・持ち駒減少・手番反転・手数+1 を確かめる",
//     "元の局面が変わっていないことを確かめる",
//     "二歩や持ち駒0枚の打ちは nullopt になることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_drop_apply() {
    Position3D pos = Position3D::empty();
    pos.add_hand(Color::Black, PieceType::Pawn);
    const Position3D before = pos;

    const auto next = apply_move(pos, drop_move(PieceType::Pawn, sq(5, 5, 5)));
    CHECK(next.has_value());
    if (next) {
        CHECK(at(*next, sq(5, 5, 5)).type == PieceType::Pawn);
        CHECK(at(*next, sq(5, 5, 5)).color == Color::Black);
        CHECK(next->hand_count(Color::Black, PieceType::Pawn) == 0);
        CHECK(next->side_to_move() == Color::White);
        CHECK(next->ply() == 1);
    }
    // 元の局面は不変。
    CHECK(pos.hand_count(Color::Black, PieceType::Pawn) == before.hand_count(Color::Black, PieceType::Pawn));
    CHECK(pos.side_to_move() == Color::Black);
    CHECK(pos.ply() == 0);
    CHECK(at(pos, sq(5, 5, 5)).empty());

    // 持ち駒0枚の打ちは失敗。
    Position3D none = Position3D::empty();
    CHECK(!apply_move(none, drop_move(PieceType::Pawn, sq(5, 5, 5))).has_value());

    // 二歩の打ちは失敗。
    Position3D nifu = Position3D::empty();
    put(nifu, sq(3, 7, 2), PieceType::Pawn, Color::Black);
    nifu.add_hand(Color::Black, PieceType::Pawn);
    CHECK(!apply_move(nifu, drop_move(PieceType::Pawn, sq(3, 4, 2))).has_value());
    CHECK(apply_move(nifu, drop_move(PieceType::Pawn, sq(3, 4, 3))).has_value());

    // 盤上の空でないマスへの打ちは失敗。
    Position3D occupied = Position3D::empty();
    put(occupied, sq(5, 5, 5), PieceType::Gold, Color::White);
    occupied.add_hand(Color::Black, PieceType::Gold);
    CHECK(!apply_move(occupied, drop_move(PieceType::Gold, sq(5, 5, 5))).has_value());

    // 打つ手に成りを指定すると失敗。
    Position3D promo_drop = Position3D::empty();
    promo_drop.add_hand(Color::Black, PieceType::Pawn);
    Move3D bad = drop_move(PieceType::Pawn, sq(5, 3, 5));
    bad.promote = true;
    CHECK(!apply_move(promo_drop, bad).has_value());

    // 盤外への打ちは失敗。
    CHECK(!apply_move(promo_drop, drop_move(PieceType::Pawn, sq(10, 1, 1))).has_value());
}

// {
//   "責務": {"check_move_and_capture": "盤上移動と捕獲（成駒の基本駒化・王の捕獲失敗）を検査する"},
//   "処理": [
//     "通常の移動で駒が移り、手番と手数が進むことを確かめる",
//     "敵駒の捕獲で基本駒が持ち駒へ入ることを確かめる",
//     "王の捕獲・味方への移動・移動元に駒が無い・相手の駒の移動が失敗することを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_move_and_capture() {
    // 通常の移動で手番と手数が進み、元の局面は変わらない。
    Position3D pos = Position3D::empty();
    put(pos, sq(5, 6, 5), PieceType::Gold, Color::Black);
    const auto moved = apply_move(pos, move_of(sq(5, 6, 5), sq(5, 5, 5)));
    CHECK(moved.has_value());
    if (moved) {
        CHECK(at(*moved, sq(5, 5, 5)).type == PieceType::Gold);
        CHECK(at(*moved, sq(5, 5, 5)).color == Color::Black);
        CHECK(at(*moved, sq(5, 6, 5)).empty());
        CHECK(moved->side_to_move() == Color::White);
        CHECK(moved->ply() == 1);
    }
    CHECK(at(pos, sq(5, 6, 5)).type == PieceType::Gold);
    CHECK(at(pos, sq(5, 5, 5)).empty());
    CHECK(pos.side_to_move() == Color::Black);
    CHECK(pos.ply() == 0);

    // 敵の通常駒を捕獲すると、その駒が持ち駒へ入る。
    Position3D cap = Position3D::empty();
    put(cap, sq(5, 6, 5), PieceType::Silver, Color::Black);
    put(cap, sq(5, 5, 5), PieceType::Gold, Color::White);
    const auto captured = apply_move(cap, move_of(sq(5, 6, 5), sq(5, 5, 5)));
    CHECK(captured.has_value());
    if (captured) {
        CHECK(at(*captured, sq(5, 5, 5)).type == PieceType::Silver);
        CHECK(at(*captured, sq(5, 5, 5)).color == Color::Black);
        CHECK(captured->hand_count(Color::Black, PieceType::Gold) == 1);
    }

    // 敵の成駒は基本駒として持ち駒へ入る（組み合わせを順に検査する）。
    const std::pair<PieceType, PieceType> promoted_pairs[] = {
        {PieceType::ProPawn, PieceType::Pawn},
        {PieceType::ProLance, PieceType::Lance},
        {PieceType::ProKnight, PieceType::Knight},
        {PieceType::ProSilver, PieceType::Silver},
        {PieceType::Horse, PieceType::Bishop},
        {PieceType::Dragon, PieceType::Rook},
    };
    for (const auto& [promoted, base] : promoted_pairs) {
        Position3D p = Position3D::empty();
        put(p, sq(5, 6, 5), PieceType::Gold, Color::Black);
        put(p, sq(5, 5, 5), promoted, Color::White);
        const auto r = apply_move(p, move_of(sq(5, 6, 5), sq(5, 5, 5)));
        CHECK(r.has_value());
        if (r) {
            CHECK(r->hand_count(Color::Black, base) == 1);
            CHECK(r->hand_count(Color::Black, promoted) == 0);
        }
    }

    // 敵の王は捕獲できない。
    Position3D king = Position3D::empty();
    put(king, sq(5, 6, 5), PieceType::Gold, Color::Black);
    put(king, sq(5, 5, 5), PieceType::King, Color::White);
    CHECK(!apply_move(king, move_of(sq(5, 6, 5), sq(5, 5, 5))).has_value());

    // 味方の駒への移動は失敗（同じマスへの移動も含む）。
    Position3D friendly = Position3D::empty();
    put(friendly, sq(5, 6, 5), PieceType::Gold, Color::Black);
    put(friendly, sq(5, 5, 5), PieceType::Silver, Color::Black);
    CHECK(!apply_move(friendly, move_of(sq(5, 6, 5), sq(5, 5, 5))).has_value());
    CHECK(!apply_move(friendly, move_of(sq(5, 6, 5), sq(5, 6, 5))).has_value());

    // 移動元が空、または相手の駒なら失敗。
    Position3D empty_from = Position3D::empty();
    CHECK(!apply_move(empty_from, move_of(sq(5, 6, 5), sq(5, 5, 5))).has_value());
    Position3D enemy_from = Position3D::empty();
    put(enemy_from, sq(5, 6, 5), PieceType::Gold, Color::White);
    CHECK(!apply_move(enemy_from, move_of(sq(5, 6, 5), sq(5, 5, 5))).has_value());

    // 盤外の移動先は失敗。
    Position3D out = Position3D::empty();
    put(out, sq(5, 6, 5), PieceType::Gold, Color::Black);
    CHECK(!apply_move(out, move_of(sq(5, 6, 5), sq(10, 5, 5))).has_value());

    // drop_piece を指定した盤上移動は不正。
    Position3D with_drop = Position3D::empty();
    put(with_drop, sq(5, 6, 5), PieceType::Gold, Color::Black);
    Move3D mixed = move_of(sq(5, 6, 5), sq(5, 5, 5));
    mixed.drop_piece = PieceType::Gold;
    CHECK(!apply_move(with_drop, mixed).has_value());
}

// {
//   "責務": {"check_promotion": "成りの可否（成りエリア内外・成駒・成れない駒種）を検査する"},
//   "処理": [
//     "先手は y=1..3、後手は y=7..9 の成りエリア内で成れることを確かめる",
//     "成りエリア外や成駒、成れない駒種の成りは失敗することを確かめる",
//     "promote が false なら成らないことを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_promotion() {
    // 先手の成りエリア内で成れる（基本駒→成駒の対応を順に検査する）。
    const std::pair<PieceType, PieceType> promo_pairs[] = {
        {PieceType::Pawn, PieceType::ProPawn},
        {PieceType::Lance, PieceType::ProLance},
        {PieceType::Knight, PieceType::ProKnight},
        {PieceType::Silver, PieceType::ProSilver},
        {PieceType::Bishop, PieceType::Horse},
        {PieceType::Rook, PieceType::Dragon},
    };
    for (const auto& [base, promoted] : promo_pairs) {
        Position3D p = Position3D::empty();
        put(p, sq(5, 4, 5), base, Color::Black);
        const auto r = apply_move(p, move_of(sq(5, 4, 5), sq(5, 3, 5), true));
        CHECK(r.has_value());
        if (r) {
            CHECK(at(*r, sq(5, 3, 5)).type == promoted);
            CHECK(at(*r, sq(5, 3, 5)).color == Color::Black);
        }
    }

    // 後手の成りエリア内（y=7..9）で成れる。
    Position3D white = Position3D::empty();
    white.set_side_to_move(Color::White);
    put(white, sq(5, 6, 5), PieceType::Pawn, Color::White);
    const auto wr = apply_move(white, move_of(sq(5, 6, 5), sq(5, 7, 5), true));
    CHECK(wr.has_value());
    if (wr) {
        CHECK(at(*wr, sq(5, 7, 5)).type == PieceType::ProPawn);
        CHECK(at(*wr, sq(5, 7, 5)).color == Color::White);
        CHECK(wr->side_to_move() == Color::Black);
    }

    // 成りエリア外での成りは失敗（先手は y=4 からは成れない）。
    Position3D outside = Position3D::empty();
    put(outside, sq(5, 5, 5), PieceType::Pawn, Color::Black);
    CHECK(!apply_move(outside, move_of(sq(5, 5, 5), sq(5, 4, 5), true)).has_value());

    // 後手でも先手の成りエリア（y=1..3）では成れない。
    Position3D white_outside = Position3D::empty();
    put(white_outside, sq(5, 4, 5), PieceType::Pawn, Color::White);
    CHECK(!apply_move(white_outside, move_of(sq(5, 4, 5), sq(5, 3, 5), true)).has_value());

    // 成りエリア内から外へ動く成りは、移動元が成りエリア内なので成れる。
    Position3D leave_zone = Position3D::empty();
    put(leave_zone, sq(1, 3, 1), PieceType::Silver, Color::Black);
    const auto lz = apply_move(leave_zone, move_of(sq(1, 3, 1), sq(1, 4, 1), true));
    CHECK(lz.has_value());
    if (lz) {
        CHECK(at(*lz, sq(1, 4, 1)).type == PieceType::ProSilver);
        CHECK(at(*lz, sq(1, 4, 1)).color == Color::Black);
        CHECK(at(*lz, sq(1, 3, 1)).empty());
    }

    // 成りエリア内から外へ飛車が動く成りも、経路の遮蔽がない空盤なら成れる。
    Position3D rook_leave = Position3D::empty();
    put(rook_leave, sq(1, 3, 1), PieceType::Rook, Color::Black);
    const auto rl = apply_move(rook_leave, move_of(sq(1, 3, 1), sq(1, 5, 1), true));
    CHECK(rl.has_value());
    if (rl) {
        CHECK(at(*rl, sq(1, 5, 1)).type == PieceType::Dragon);
        CHECK(at(*rl, sq(1, 5, 1)).color == Color::Black);
    }

    // 移動元も移動先も成りエリア外（y=5→6）の成りは失敗。
    Position3D both_outside = Position3D::empty();
    put(both_outside, sq(1, 5, 1), PieceType::Silver, Color::Black);
    CHECK(!apply_move(both_outside, move_of(sq(1, 5, 1), sq(1, 6, 1), true)).has_value());

    // 成駒は成れない。
    Position3D promoted_piece = Position3D::empty();
    put(promoted_piece, sq(5, 4, 5), PieceType::ProPawn, Color::Black);
    CHECK(!apply_move(promoted_piece, move_of(sq(5, 4, 5), sq(5, 3, 5), true)).has_value());

    // 金・王は成れない。
    Position3D gold = Position3D::empty();
    put(gold, sq(5, 4, 5), PieceType::Gold, Color::Black);
    CHECK(!apply_move(gold, move_of(sq(5, 4, 5), sq(5, 3, 5), true)).has_value());

    // promote が false なら、成りエリア内（y=3）では成らずに残れる。
    Position3D no_promo = Position3D::empty();
    put(no_promo, sq(5, 4, 5), PieceType::Pawn, Color::Black);
    const auto np = apply_move(no_promo, move_of(sq(5, 4, 5), sq(5, 3, 5), false));
    CHECK(np.has_value());
    if (np) {
        CHECK(at(*np, sq(5, 3, 5)).type == PieceType::Pawn);
    }

    // 公式変種166に行き所制約が無いため、先手の歩が最奥段 y=1 へ成らずに動く手も成立し、成れば成駒になる。
    Position3D forced_pawn = Position3D::empty();
    put(forced_pawn, sq(5, 2, 5), PieceType::Pawn, Color::Black);
    const auto fp_stay = apply_move(forced_pawn, move_of(sq(5, 2, 5), sq(5, 1, 5), false));
    CHECK(fp_stay.has_value());
    if (fp_stay) {
        CHECK(at(*fp_stay, sq(5, 1, 5)).type == PieceType::Pawn);
    }
    const auto fp = apply_move(forced_pawn, move_of(sq(5, 2, 5), sq(5, 1, 5), true));
    CHECK(fp.has_value());
    if (fp) {
        CHECK(at(*fp, sq(5, 1, 5)).type == PieceType::ProPawn);
        CHECK(at(*fp, sq(5, 1, 5)).color == Color::Black);
    }

    // 公式変種166に行き所制約が無いため、後手の桂が最奥2段 y=8 へ成らずに動く手も成立する。
    Position3D forced_knight = Position3D::empty();
    forced_knight.set_side_to_move(Color::White);
    put(forced_knight, sq(5, 7, 5), PieceType::Knight, Color::White);
    const auto fk_stay = apply_move(forced_knight, move_of(sq(5, 7, 5), sq(5, 8, 5), false));
    CHECK(fk_stay.has_value());
    if (fk_stay) {
        CHECK(at(*fk_stay, sq(5, 8, 5)).type == PieceType::Knight);
    }
    const auto fk = apply_move(forced_knight, move_of(sq(5, 7, 5), sq(5, 8, 5), true));
    CHECK(fk.has_value());
    if (fk) {
        CHECK(at(*fk, sq(5, 8, 5)).type == PieceType::ProKnight);
        CHECK(at(*fk, sq(5, 8, 5)).color == Color::White);
    }
}

// {
//   "責務": {"check_turn_and_ply": "連続する手で手番と手数が正しく進むことを検査する"},
//   "処理": ["2手連続で指し、手番が Black に戻り ply が 2 になることを確かめる"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_turn_and_ply() {
    Position3D pos = Position3D::empty();
    put(pos, sq(5, 6, 5), PieceType::Gold, Color::Black);
    put(pos, sq(5, 4, 5), PieceType::Gold, Color::White);
    const auto first = apply_move(pos, move_of(sq(5, 6, 5), sq(5, 5, 5)));
    CHECK(first.has_value());
    if (!first) {
        return;
    }
    // 手番は White なので、Black の駒を動かす手は失敗する。
    CHECK(!apply_move(*first, move_of(sq(5, 5, 5), sq(5, 4, 5))).has_value());
    const auto second_ok = apply_move(*first, move_of(sq(5, 4, 5), sq(5, 3, 5)));
    CHECK(second_ok.has_value());
    if (second_ok) {
        CHECK(second_ok->side_to_move() == Color::Black);
        CHECK(second_ok->ply() == 2);
    }
}

}  // namespace

int main() {
    check_drop_apply();
    check_move_and_capture();
    check_promotion();
    check_turn_and_ply();

    if (g_failures != 0) {
        std::fprintf(stderr, "apply_move_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("apply_move_test: すべて成功\n");
    return 0;
}

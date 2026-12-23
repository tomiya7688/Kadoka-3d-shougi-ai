// drop_rules.hpp の can_drop を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/drop_rules.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using kadoka::shogi3d::can_drop;
using kadoka::shogi3d::Color;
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
//   "責務": {"check_pawn_drop_cases": "二歩の判定（同じ層・同じ筋・別層・別筋・相手の歩・成った歩）を検査する"},
//   "処理": [
//     "同じ層・同じ筋の自分の歩があれば打てないことを確かめる",
//     "別層・別筋なら打てることを確かめる",
//     "相手の歩や成った歩は二歩にならないことを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_pawn_drop_cases() {
    // 同じ層(z=2)・同じ筋(x=3)に自分の歩がある局面。
    Position3D pos = Position3D::empty();
    put(pos, sq(3, 7, 2), PieceType::Pawn, Color::Black);
    pos.add_hand(Color::Black, PieceType::Pawn);
    CHECK(!can_drop(pos, Color::Black, PieceType::Pawn, sq(3, 4, 2)));  // 同じ層・同じ筋は二歩
    CHECK(!can_drop(pos, Color::Black, PieceType::Pawn, sq(3, 1, 2)));  // 段が違っても同じ層・筋なら二歩
    CHECK(can_drop(pos, Color::Black, PieceType::Pawn, sq(3, 4, 3)));   // 別層は二歩にならない
    CHECK(can_drop(pos, Color::Black, PieceType::Pawn, sq(4, 4, 2)));   // 別筋は二歩にならない

    // 相手の歩は二歩の対象ではない。
    Position3D enemy = Position3D::empty();
    put(enemy, sq(3, 7, 2), PieceType::Pawn, Color::White);
    enemy.add_hand(Color::Black, PieceType::Pawn);
    CHECK(can_drop(enemy, Color::Black, PieceType::Pawn, sq(3, 4, 2)));

    // 成った歩（と金）は歩ではないので二歩にならない。
    Position3D promoted = Position3D::empty();
    put(promoted, sq(3, 7, 2), PieceType::ProPawn, Color::Black);
    promoted.add_hand(Color::Black, PieceType::Pawn);
    CHECK(can_drop(promoted, Color::Black, PieceType::Pawn, sq(3, 4, 2)));
}

// {
//   "責務": {"check_last_rank_drop_cases": "歩・香・桂を最奥段・最奥2段へ打てることを先手・後手の両方で検査する"},
//   "処理": [
//     "先手の歩・香は (5,1,5) に打てることを確かめる",
//     "先手の桂は (5,1,5)・(5,2,5) に打てることを確かめる",
//     "後手の歩は (5,9,5) に打てることを確かめる",
//     "後手の桂は (5,8,5)・(5,9,5) に打てることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"},
//   "補足": {"公式変種166": "行き所のない駒の制約が無いため、最奥段・最奥2段への打ちは禁止されない"}
// }
void check_last_rank_drop_cases() {
    // 公式変種166に行き所制約が無いため、先手の歩・香は最奥段 y=1 にも打てる。
    Position3D black = Position3D::empty();
    black.add_hand(Color::Black, PieceType::Pawn);
    black.add_hand(Color::Black, PieceType::Lance);
    CHECK(can_drop(black, Color::Black, PieceType::Pawn, sq(5, 1, 5)));
    CHECK(can_drop(black, Color::Black, PieceType::Lance, sq(5, 1, 5)));
    CHECK(can_drop(black, Color::Black, PieceType::Pawn, sq(5, 2, 5)));
    CHECK(can_drop(black, Color::Black, PieceType::Lance, sq(5, 2, 5)));

    // 先手の桂は最奥2段 y=1..2 にも打てる。
    Position3D knight = Position3D::empty();
    knight.add_hand(Color::Black, PieceType::Knight);
    CHECK(can_drop(knight, Color::Black, PieceType::Knight, sq(5, 1, 5)));
    CHECK(can_drop(knight, Color::Black, PieceType::Knight, sq(5, 2, 5)));
    CHECK(can_drop(knight, Color::Black, PieceType::Knight, sq(5, 3, 5)));

    // 後手の歩は最奥段 y=9 にも打てる。後手の桂は最奥2段 y=8..9 にも打てる。
    Position3D white = Position3D::empty();
    white.add_hand(Color::White, PieceType::Pawn);
    white.add_hand(Color::White, PieceType::Knight);
    CHECK(can_drop(white, Color::White, PieceType::Pawn, sq(5, 9, 5)));
    CHECK(can_drop(white, Color::White, PieceType::Pawn, sq(5, 8, 5)));
    CHECK(can_drop(white, Color::White, PieceType::Knight, sq(5, 8, 5)));
    CHECK(can_drop(white, Color::White, PieceType::Knight, sq(5, 9, 5)));
    CHECK(can_drop(white, Color::White, PieceType::Knight, sq(5, 7, 5)));

    // 銀・金・角・飛は最奥段にも打てる。
    Position3D others = Position3D::empty();
    others.add_hand(Color::Black, PieceType::Silver);
    others.add_hand(Color::Black, PieceType::Gold);
    others.add_hand(Color::Black, PieceType::Bishop);
    others.add_hand(Color::Black, PieceType::Rook);
    CHECK(can_drop(others, Color::Black, PieceType::Silver, sq(5, 1, 5)));
    CHECK(can_drop(others, Color::Black, PieceType::Gold, sq(5, 1, 5)));
    CHECK(can_drop(others, Color::Black, PieceType::Bishop, sq(5, 1, 5)));
    CHECK(can_drop(others, Color::Black, PieceType::Rook, sq(5, 1, 5)));
}

}  // namespace

int main() {
    // 基本の打ち: 持ち駒があり空きマスで、二歩でない。
    {
        Position3D pos = Position3D::empty();
        pos.add_hand(Color::Black, PieceType::Pawn);
        CHECK(can_drop(pos, Color::Black, PieceType::Pawn, sq(5, 5, 5)));
    }

    // 持ち駒0枚は打てない。
    {
        Position3D pos = Position3D::empty();
        CHECK(!can_drop(pos, Color::Black, PieceType::Pawn, sq(5, 5, 5)));
    }

    // 持ち駒が別手番のものだけなら打てない。
    {
        Position3D pos = Position3D::empty();
        pos.add_hand(Color::White, PieceType::Gold);
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::White, PieceType::Gold, sq(5, 5, 5)));
    }

    // 盤上の空でないマスへは打てない。
    {
        Position3D pos = Position3D::empty();
        pos.add_hand(Color::Black, PieceType::Gold);
        put(pos, sq(5, 5, 5), PieceType::Gold, Color::White);
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(5, 5, 5)));
    }

    // 盤外の座標には打てない。
    {
        Position3D pos = Position3D::empty();
        pos.add_hand(Color::Black, PieceType::Gold);
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(0, 1, 1)));
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(10, 1, 1)));
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(1, 1, 0)));
        CHECK(!can_drop(pos, Color::Black, PieceType::Gold, sq(1, 10, 1)));
    }

    // 王・成駒・None は打てない。
    {
        Position3D pos = Position3D::empty();
        CHECK(!can_drop(pos, Color::Black, PieceType::King, sq(5, 5, 5)));
        CHECK(!can_drop(pos, Color::Black, PieceType::None, sq(5, 5, 5)));
        CHECK(!can_drop(pos, Color::Black, PieceType::ProPawn, sq(5, 5, 5)));
        CHECK(!can_drop(pos, Color::Black, PieceType::Dragon, sq(5, 5, 5)));
        // 持ち駒に入らない種類を強制的に持たせられないことも併せて確かめる。
        CHECK(!pos.add_hand(Color::Black, PieceType::King));
        CHECK(!pos.add_hand(Color::Black, PieceType::ProPawn));
        CHECK(!can_drop(pos, Color::Black, PieceType::King, sq(5, 5, 5)));
        CHECK(!can_drop(pos, Color::Black, PieceType::ProPawn, sq(5, 5, 5)));
    }

    // 香・桂・銀・金・角・飛は打てる（持ち駒があれば）。
    {
        Position3D pos = Position3D::empty();
        pos.add_hand(Color::Black, PieceType::Lance);
        pos.add_hand(Color::Black, PieceType::Knight);
        pos.add_hand(Color::Black, PieceType::Silver);
        pos.add_hand(Color::Black, PieceType::Gold);
        pos.add_hand(Color::Black, PieceType::Bishop);
        pos.add_hand(Color::Black, PieceType::Rook);
        CHECK(can_drop(pos, Color::Black, PieceType::Lance, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::Black, PieceType::Knight, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::Black, PieceType::Silver, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::Black, PieceType::Gold, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::Black, PieceType::Bishop, sq(5, 5, 5)));
        CHECK(can_drop(pos, Color::Black, PieceType::Rook, sq(5, 5, 5)));
    }

    // 二歩の判定。
    check_pawn_drop_cases();

    // 最奥段・最奥2段への打ち（行き所制約なし）。
    check_last_rank_drop_cases();

    if (g_failures != 0) {
        std::fprintf(stderr, "drop_rules_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("drop_rules_test: すべて成功\n");
    return 0;
}

// position.hpp の Position3D を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/position.hpp"

#include <cstdio>

namespace {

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

// 条件式をそのまま検査へ渡すマクロです。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"test_empty": "empty() の初期状態を検査する"},
//   "処理": ["手番 Black、手数0、持ち駒0、盤が空であることを確認する"],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_empty() {
    const Position3D pos = Position3D::empty();
    CHECK(pos.side_to_move() == Color::Black);
    CHECK(pos.ply() == 0);
    CHECK(pos.hand_count(Color::Black, PieceType::Pawn) == 0);
    CHECK(pos.hand_count(Color::White, PieceType::Rook) == 0);
    CHECK(pos.find_king(Color::Black) == std::nullopt);
    const Square3D corner{1, 1, 1};
    const auto p = pos.piece_at(corner);
    CHECK(p.has_value());
    CHECK(p.has_value() && p->type == PieceType::None);
}

// {
//   "責務": {"test_piece_access": "piece_at・set_piece の読み書きと範囲外の扱いを検査する"},
//   "処理": [
//     "範囲外の set_piece が false を返すことを確認する",
//     "範囲外の piece_at が nullopt を返すことを確認する",
//     "置いた駒が同じ駒として取得できることを確認する",
//     "type None で空に戻せることを確認する"
//   ],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_piece_access() {
    Position3D pos = Position3D::empty();
    const Square3D outside{0, 1, 1};
    CHECK(!pos.set_piece(outside, Piece{PieceType::Pawn, Color::Black}));
    CHECK(!pos.piece_at(outside).has_value());
    CHECK(!pos.piece_at(Square3D{10, 9, 9}).has_value());

    const Square3D target{5, 5, 5};
    const Piece rook{PieceType::Rook, Color::White};
    CHECK(pos.set_piece(target, rook));
    const auto got = pos.piece_at(target);
    CHECK(got.has_value());
    CHECK(got.has_value() && got->type == PieceType::Rook);
    CHECK(got.has_value() && got->color == Color::White);
    CHECK(pos.board()[kadoka::shogi3d::square_index(target)].type == PieceType::Rook);

    CHECK(pos.set_piece(target, Piece{PieceType::None, Color::Black}));
    const auto cleared = pos.piece_at(target);
    CHECK(cleared.has_value() && cleared->empty());
}

// {
//   "責務": {"test_find_king": "find_king の有無と複数存在時の挙動を検査する"},
//   "処理": [
//     "王将が無いときは nullopt を返すことを確認する",
//     "1枚置いたら位置を返すことを確認する",
//     "同じ手番に2枚あるときは最初の1つを返すことを確認する",
//     "手番が違う王将は対象外であることを確認する"
//   ],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_find_king() {
    Position3D pos = Position3D::empty();
    CHECK(!pos.find_king(Color::Black).has_value());

    const Square3D first{2, 3, 4};
    const Square3D second{7, 7, 7};
    pos.set_piece(second, Piece{PieceType::King, Color::Black});
    const auto one = pos.find_king(Color::Black);
    CHECK(one.has_value() && *one == second);

    pos.set_piece(first, Piece{PieceType::King, Color::Black});
    const auto both = pos.find_king(Color::Black);
    // 添字の小さい方（z が小さい方）が先に見つかる。
    CHECK(both.has_value() && *both == first);
    CHECK(!pos.find_king(Color::White).has_value());
}

// {
//   "責務": {"test_hand": "持ち駒の add・remove と上限0での失敗を検査する"},
//   "処理": [
//     "歩を2枚追加して枚数が2になることを確認する",
//     "2回取り除けること、3回目は false になることを確認する",
//     "手番ごとに独立していることを確認する"
//   ],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_hand() {
    Position3D pos = Position3D::empty();
    CHECK(!pos.remove_hand(Color::Black, PieceType::Pawn));
    CHECK(pos.add_hand(Color::Black, PieceType::Pawn));
    CHECK(pos.add_hand(Color::Black, PieceType::Pawn));
    CHECK(pos.hand_count(Color::Black, PieceType::Pawn) == 2);
    CHECK(pos.hand_count(Color::White, PieceType::Pawn) == 0);
    CHECK(pos.remove_hand(Color::Black, PieceType::Pawn));
    CHECK(pos.remove_hand(Color::Black, PieceType::Pawn));
    CHECK(!pos.remove_hand(Color::Black, PieceType::Pawn));
    CHECK(pos.hand_count(Color::Black, PieceType::Pawn) == 0);

    // 金と飛車も持ち駒にできる。
    CHECK(pos.add_hand(Color::White, PieceType::Gold));
    CHECK(pos.add_hand(Color::White, PieceType::Rook));
    CHECK(pos.hand_count(Color::White, PieceType::Gold) == 1);
    CHECK(pos.hand_count(Color::White, PieceType::Rook) == 1);
}

// {
//   "責務": {"test_hand_restrictions": "持ち駒にできない駒種の扱いを検査する"},
//   "処理": [
//     "King の add_hand が false で枚数が0のままであることを確認する",
//     "成駒の add_hand が false で枚数が0のままであることを確認する",
//     "None の add_hand が false であることを確認する"
//   ],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_hand_restrictions() {
    Position3D pos = Position3D::empty();
    CHECK(!pos.add_hand(Color::Black, PieceType::King));
    CHECK(pos.hand_count(Color::Black, PieceType::King) == 0);
    CHECK(!pos.add_hand(Color::Black, PieceType::ProPawn));
    CHECK(!pos.add_hand(Color::Black, PieceType::Dragon));
    CHECK(pos.hand_count(Color::Black, PieceType::ProPawn) == 0);
    CHECK(pos.hand_count(Color::Black, PieceType::Dragon) == 0);
    CHECK(!pos.add_hand(Color::Black, PieceType::None));
    CHECK(!pos.remove_hand(Color::Black, PieceType::King));
}

// {
//   "責務": {"test_turn_and_ply": "手番と手数の設定を検査する"},
//   "処理": ["手番を White に設定して読み出せることを確認する", "手数を設定して読み出せることを確認する"],
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_turn_and_ply() {
    Position3D pos = Position3D::empty();
    pos.set_side_to_move(Color::White);
    CHECK(pos.side_to_move() == Color::White);
    pos.set_ply(42);
    CHECK(pos.ply() == 42);
}

}  // namespace

// {
//   "責務": {"main": "Position3D の検査を実行し、失敗があれば非0で終了する"},
//   "処理": ["各検査関数を順に呼ぶ", "失敗件数が0なら成功、1件以上なら失敗を返す"],
//   "戻り値": {"code": "成功なら 0、失敗があれば 1"}
// }
int main() {
    test_empty();
    test_piece_access();
    test_find_king();
    test_hand();
    test_hand_restrictions();
    test_turn_and_ply();

    if (g_failures != 0) {
        std::fprintf(stderr, "position_test: %d 件失敗しました\n", g_failures);
        return 1;
    }
    std::printf("position_test: すべて成功しました\n");
    return 0;
}

#undef CHECK

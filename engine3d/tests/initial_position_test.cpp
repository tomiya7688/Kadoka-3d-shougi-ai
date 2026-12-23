// initial_position.hpp の make_initial_position を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/initial_position.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::make_initial_position;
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
//   "責務": {"is_piece": "指定マスに、指定の手番と駒種の駒があるかを判定する"},
//   "処理": ["piece_at で駒を取得する", "手番と駒種が一致すれば true を返す"],
//   "引数": {"pos": "検査する局面", "sq": "検査するマス", "color": "期待する手番", "type": "期待する駒種"},
//   "戻り値": {"ok": "一致すれば true"}
// }
bool is_piece(const Position3D& pos, Square3D sq, Color color, PieceType type) {
    const auto p = pos.piece_at(sq);
    return p.has_value() && p->type == type && p->color == color;
}

// {
//   "責務": {"test_totals": "盤上の総数と手番ごとの総数を検査する"},
//   "処理": ["盤を走査して駒数を数える", "総数 372、先手 186、後手 186 を確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_totals(const Position3D& pos) {
    int total = 0;
    int black = 0;
    int white = 0;
    for (const Piece& p : pos.board()) {
        if (p.empty()) {
            continue;
        }
        ++total;
        if (p.color == Color::Black) {
            ++black;
        } else {
            ++white;
        }
    }
    CHECK(total == 372);
    CHECK(black == 186);
    CHECK(white == 186);
}

// {
//   "責務": {"test_counts_by_type": "手番ごとの駒種別の枚数を検査する"},
//   "処理": [
//     "盤を走査して [手番][駒種] の枚数を数える",
//     "各側の内訳（玉1、金8、銀16、桂24、香32、歩81、角12、飛12）を確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_counts_by_type(const Position3D& pos) {
    int counts[2][16] = {};
    for (const Piece& p : pos.board()) {
        if (!p.empty()) {
            ++counts[static_cast<int>(p.color)][static_cast<int>(p.type)];
        }
    }
    for (int c = 0; c < 2; ++c) {
        CHECK(counts[c][static_cast<int>(PieceType::King)] == 1);
        CHECK(counts[c][static_cast<int>(PieceType::Gold)] == 8);
        CHECK(counts[c][static_cast<int>(PieceType::Silver)] == 16);
        CHECK(counts[c][static_cast<int>(PieceType::Knight)] == 24);
        CHECK(counts[c][static_cast<int>(PieceType::Lance)] == 32);
        CHECK(counts[c][static_cast<int>(PieceType::Pawn)] == 81);
        CHECK(counts[c][static_cast<int>(PieceType::Bishop)] == 12);
        CHECK(counts[c][static_cast<int>(PieceType::Rook)] == 12);
    }
}

// {
//   "責務": {"test_kings": "両玉の位置を検査する"},
//   "処理": ["(5,1,5) が White 玉、(5,9,5) が Black 玉であることを確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_kings(const Position3D& pos) {
    CHECK(is_piece(pos, Square3D{5, 1, 5}, Color::White, PieceType::King));
    CHECK(is_piece(pos, Square3D{5, 9, 5}, Color::Black, PieceType::King));
}

// {
//   "責務": {"test_pawns": "歩の配置を検査する"},
//   "処理": [
//     "y=3 の81マスすべてが White 歩であることを確認する",
//     "y=7 の81マスすべてが Black 歩であることを確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_pawns(const Position3D& pos) {
    for (int x = 1; x <= 9; ++x) {
        for (int z = 1; z <= 9; ++z) {
            CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 3, static_cast<std::uint8_t>(z)},
                           Color::White, PieceType::Pawn));
            CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 7, static_cast<std::uint8_t>(z)},
                           Color::Black, PieceType::Pawn));
        }
    }
}

// {
//   "責務": {"test_bishops_and_rooks": "角と飛の4集合の配置を検査する"},
//   "処理": [
//     "White 角、White 飛、Black 飛、Black 角の各座標集合（各12マス）に該当する駒があるか確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_bishops_and_rooks(const Position3D& pos) {
    for (int k = 2; k <= 8; ++k) {
        CHECK(is_piece(pos, Square3D{2, 2, static_cast<std::uint8_t>(k)}, Color::White, PieceType::Bishop));
        CHECK(is_piece(pos, Square3D{8, 2, static_cast<std::uint8_t>(k)}, Color::White, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{2, 8, static_cast<std::uint8_t>(k)}, Color::Black, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{8, 8, static_cast<std::uint8_t>(k)}, Color::Black, PieceType::Bishop));
    }
    for (int x = 3; x <= 7; ++x) {
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 2, 2}, Color::White, PieceType::Bishop));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 2, 8}, Color::White, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 8, 2}, Color::Black, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 8, 8}, Color::Black, PieceType::Bishop));
    }
}

// {
//   "責務": {"test_turn_hands_ply": "手番・手数・持ち駒の初期値を検査する"},
//   "処理": ["手番が Black、手数が 0、全駒種の持ち駒が 0 であることを確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_turn_hands_ply(const Position3D& pos) {
    CHECK(pos.side_to_move() == Color::Black);
    CHECK(pos.ply() == 0);
    for (int c = 0; c < 2; ++c) {
        for (int t = 0; t < 16; ++t) {
            const auto color = static_cast<Color>(c);
            const auto type = static_cast<PieceType>(t);
            CHECK(pos.hand_count(color, type) == 0);
        }
    }
}

}  // namespace

// {
//   "責務": {"main": "初期配置の検査を実行し、失敗があれば非0で終了する"},
//   "処理": ["初期配置を作り、各検査関数を順に呼ぶ", "失敗件数が0なら成功、1件以上なら失敗を返す"],
//   "戻り値": {"code": "成功なら 0、失敗があれば 1"}
// }
int main() {
    const Position3D pos = make_initial_position();
    test_totals(pos);
    test_counts_by_type(pos);
    test_kings(pos);
    test_pawns(pos);
    test_bishops_and_rooks(pos);
    test_turn_hands_ply(pos);

    if (g_failures != 0) {
        std::fprintf(stderr, "initial_position_test: %d 件失敗しました\n", g_failures);
        return 1;
    }
    std::printf("initial_position_test: すべて成功しました\n");
    return 0;
}

#undef CHECK

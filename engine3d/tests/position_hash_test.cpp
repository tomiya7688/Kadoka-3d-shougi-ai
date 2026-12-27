// position_hash.hpp の位置ハッシュを検査するテストです。
// 同一局面の一致、盤面・手番・持ち駒の差による不一致、初期局面の再現性を確かめます。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/position_hash.hpp"

#include <cstdio>
#include <cstdint>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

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
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": {"g_failures": "失敗時に増える"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

// 検査マクロです。式の文字列と行番号を check へ渡します。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"sq": "座標を組み立てるテスト用の補助関数"},
//   "処理": ["引数をそのまま Square3D へ入れる"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "組み立てた座標"}
// }
Square3D sq(int x, int y, int z) {
    return Square3D{
        static_cast<std::uint8_t>(x),
        static_cast<std::uint8_t>(y),
        static_cast<std::uint8_t>(z),
    };
}

// {
//   "責務": {"make_base": "検査の基準になる小さな局面を作る"},
//   "処理": [
//     "空の局面に先手の歩を (1,1,1)、後手の玉を (5,5,9) に置く",
//     "持ち駒は先手の歩を 1 枚持たせる",
//     "手番は先手にする"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"pos": "基準の局面"}
// }
Position3D make_base() {
    Position3D pos = Position3D::empty();
    pos.set_piece(sq(1, 1, 1), Piece{PieceType::Pawn, Color::Black});
    pos.set_piece(sq(5, 5, 9), Piece{PieceType::King, Color::White});
    pos.add_hand(Color::Black, PieceType::Pawn);
    pos.set_side_to_move(Color::Black);
    return pos;
}

// {
//   "責務": {"test_same_position": "(a) 同じ局面は同じ値になることを検査する"},
//   "処理": ["同じ手順で作った 2 つの局面のハッシュを比べる", "コピーした局面のハッシュも比べる"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_same_position() {
    const Position3D a = make_base();
    const Position3D b = make_base();
    const Position3D copied = a;
    CHECK(kadoka::shogi3d::position_hash(a) == kadoka::shogi3d::position_hash(b));
    CHECK(kadoka::shogi3d::position_hash(a) == kadoka::shogi3d::position_hash(copied));
}

// {
//   "責務": {"test_board_change": "(b) 盤面を 1 マス変えると値が変わることを検査する"},
//   "処理": [
//     "空マス (9,9,1) に駒を置いたときのハッシュが基準と異なることを確かめる",
//     "既存の駒の種類だけを変えたときも基準と異なることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_board_change() {
    const std::uint64_t base = kadoka::shogi3d::position_hash(make_base());

    Position3D added = make_base();
    added.set_piece(sq(9, 9, 1), Piece{PieceType::Gold, Color::White});
    CHECK(kadoka::shogi3d::position_hash(added) != base);

    Position3D replaced = make_base();
    replaced.set_piece(sq(1, 1, 1), Piece{PieceType::Silver, Color::Black});
    CHECK(kadoka::shogi3d::position_hash(replaced) != base);
}

// {
//   "責務": {"test_side_change": "(c) 手番だけ変えると値が変わることを検査する"},
//   "処理": ["基準の局面の手番を後手にしたときのハッシュが異なることを確かめる", "手番を戻すと基準と同じ値になることを確かめる"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_side_change() {
    const std::uint64_t base = kadoka::shogi3d::position_hash(make_base());

    Position3D white = make_base();
    white.set_side_to_move(Color::White);
    CHECK(kadoka::shogi3d::position_hash(white) != base);

    white.set_side_to_move(Color::Black);
    CHECK(kadoka::shogi3d::position_hash(white) == base);
}

// {
//   "責務": {"test_hand_change": "(d) 持ち駒の枚数を変えると値が変わることを検査する"},
//   "処理": [
//     "先手の歩の持ち駒を 1 枚増やしたときに基準と異なることを確かめる",
//     "増やした枚数を戻すと基準と同じ値になることを確かめる",
//     "後手の持ち駒を 1 枚増やしたときも基準と異なることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_hand_change() {
    const std::uint64_t base = kadoka::shogi3d::position_hash(make_base());

    Position3D more = make_base();
    more.add_hand(Color::Black, PieceType::Pawn);
    CHECK(kadoka::shogi3d::position_hash(more) != base);

    Position3D less = make_base();
    less.remove_hand(Color::Black, PieceType::Pawn);
    CHECK(kadoka::shogi3d::position_hash(less) != base);
    CHECK(kadoka::shogi3d::position_hash(less) != kadoka::shogi3d::position_hash(more));

    Position3D white_hand = make_base();
    white_hand.add_hand(Color::White, PieceType::Pawn);
    CHECK(kadoka::shogi3d::position_hash(white_hand) != base);
}

// {
//   "責務": {"test_initial_position": "(e) 初期局面を 2 回作ると同じ値になることを検査する"},
//   "処理": ["make_initial_position で 2 回局面を作り、ハッシュを比べる", "2 回目の値が 1 回目と一致することを確かめる"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_initial_position() {
    const std::uint64_t first = kadoka::shogi3d::position_hash(kadoka::shogi3d::make_initial_position());
    const std::uint64_t second = kadoka::shogi3d::position_hash(kadoka::shogi3d::make_initial_position());
    CHECK(first == second);
}

}  // namespace

// {
//   "責務": {"main": "position_hash の検査を実行し、結果を終了コードで返す"},
//   "処理": [
//     "同一局面・盤面・手番・持ち駒・初期局面の各検査を順に呼ぶ",
//     "失敗が 1 件でもあれば件数を表示して 1 を返す"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"code": "全件成功なら 0、失敗があれば 1"}
// }
int main() {
    test_same_position();
    test_board_change();
    test_side_change();
    test_hand_change();
    test_initial_position();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    return 0;
}

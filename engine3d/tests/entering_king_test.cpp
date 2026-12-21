// impasse.hpp の入玉宣言の暫定判定（adjudicate_entering_king_declaration）を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 期待値はすべて手で数えた値です（閾値は暫定。Issue #4〜#10で確定）。
// 閾値: 手数上限 500、敵陣の玉以外の駒 10 枚以上、宣言点 31 以上で勝ち、24 以上 31 未満で指し直し。

#include "kadoka/shogi3d/impasse.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using kadoka::shogi3d::adjudicate_entering_king_declaration;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::EnteringKingOutcome;
using kadoka::shogi3d::EnteringKingResult;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"sq": "整数の座標から Square3D を作る"},
//   "処理": ["各成分を uint8_t に変換して Square3D を返す"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "作成した座標"}
// }
Square3D sq(int x, int y, int z) {
    return Square3D{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), static_cast<std::uint8_t>(z)};
}

// {
//   "責務": {"place": "指定マスに指定の駒を置く"},
//   "処理": ["Piece を作って Position3D::set_piece で置く"],
//   "引数": {"pos": "置く先の局面", "x": "筋", "y": "段", "z": "層", "type": "駒種", "color": "手番"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の盤面を変更する"
// }
void place(Position3D& pos, int x, int y, int z, PieceType type, Color color) {
    pos.set_piece(sq(x, y, z), Piece{type, color});
}

// {
//   "責務": {"Expected": "入玉宣言の判定結果の期待値をまとめて保持する"},
//   "フィールド": {
//     "outcome": "期待する判定結果",
//     "declarer_to_move": "期待する declarer_to_move",
//     "ply_ok": "期待する ply_ok",
//     "king_in_camp": "期待する king_in_camp",
//     "enough_pieces": "期待する enough_pieces",
//     "not_in_check": "期待する not_in_check",
//     "points_ok": "期待する points_ok",
//     "declaration_points": "期待する declaration_points"
//   }
// }
struct Expected {
    EnteringKingOutcome outcome;
    bool declarer_to_move;
    bool ply_ok;
    bool king_in_camp;
    bool enough_pieces;
    bool not_in_check;
    bool points_ok;
    int declaration_points;
};

// {
//   "責務": {"expect_judgement": "判定結果を期待値と比べ、違うフィールドを表示する"},
//   "処理": ["判定結果と各フィールドを期待値と比べ、違えば行番号付きで表示し件数を増やす"],
//   "引数": {
//     "r": "判定結果",
//     "e": "期待値",
//     "line": "呼び出し元の行番号"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void expect_judgement(const EnteringKingResult& r, const Expected& e, int line) {
    if (r.outcome != e.outcome) {
        std::fprintf(stderr, "失敗: outcome=%d 期待=%d (行 %d)\n", static_cast<int>(r.outcome),
                     static_cast<int>(e.outcome), line);
        ++g_failures;
    }
    if (r.declarer_to_move != e.declarer_to_move) {
        std::fprintf(stderr, "失敗: declarer_to_move の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.ply_ok != e.ply_ok) {
        std::fprintf(stderr, "失敗: ply_ok の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.king_in_camp != e.king_in_camp) {
        std::fprintf(stderr, "失敗: king_in_camp の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.enough_pieces != e.enough_pieces) {
        std::fprintf(stderr, "失敗: enough_pieces の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.not_in_check != e.not_in_check) {
        std::fprintf(stderr, "失敗: not_in_check の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.points_ok != e.points_ok) {
        std::fprintf(stderr, "失敗: points_ok の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (r.declaration_points != e.declaration_points) {
        std::fprintf(stderr, "失敗: declaration_points=%d 期待=%d (行 %d)\n", r.declaration_points,
                     e.declaration_points, line);
        ++g_failures;
    }
}

#define EXPECT_JUDGEMENT(r, e) expect_judgement((r), (e), __LINE__)

// {
//   "責務": {"setup_win_pieces": "先手の勝ち局面用の駒（玉以外）と後手玉を置く"},
//   "処理": [
//     "先手飛を (1,1,1)(2,1,1)(3,1,1)(4,1,1)(6,1,1) の5枚置く。敵陣・5点で計25点",
//     "先手歩を (1,3,1)(2,3,1)(3,3,1)(4,3,1)(5,3,1) の5枚置く。敵陣・1点で計5点",
//     "先手金を (6,3,1) に置く。敵陣・1点",
//     "後手玉を (9,9,9) に置く（先手の玉には利かない位置）"
//   ],
//   "引数": {"pos": "駒を置く局面（先手玉は置かない）"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の盤面を変更する"
// }
void setup_win_pieces(Position3D& pos) {
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 4, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 6, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 1, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 2, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 3, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 4, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 5, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 6, 3, 1, PieceType::Gold, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
}

// {
//   "責務": {"test_declarer_wins": "全条件を満たし宣言点31点で DeclarerWins になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)、setup_win_pieces の駒を置き、手番は先手、手数は上限の 500",
//     "敵陣の玉以外の駒は 5飛 + 5歩 + 1金 = 11枚。宣言点は 25 + 5 + 1 = 31、王手なし",
//     "手数 500 は上限以下なので条件 b を満たし、31 以上なので DeclarerWins"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_declarer_wins() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(500);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerWins, true, true, true, true, true, true, 31}));
}

// {
//   "責務": {"test_rematch": "宣言点25点（24〜30）で Rematch になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)、先手飛を (1,1,1)(2,1,1)(3,1,1) の3枚（敵陣・15点）",
//     "先手歩を (1..9,3,1) の9枚と (1,3,2) の1枚、計10枚（敵陣・10点）",
//     "敵陣の玉以外の駒は 3 + 10 = 13枚。宣言点は 15 + 10 = 25 で、24 以上 31 未満なので Rematch"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_rematch() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 3, 2, PieceType::Pawn, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 25}));
}

// {
//   "責務": {"test_points_boundary": "宣言点の境界（24 は指し直し、23 は負け）を検査する"},
//   "処理": [
//     "test_rematch と同じ玉と飛3枚（15点）を置き、歩は (1..8,3,1) の8枚（8点）にする。宣言点 23、敵陣の駒 11枚",
//     "この局面は点数 23 で DeclarerLoses（points_ok は false）",
//     "歩を (1..9,3,1) の9枚（9点）にすると宣言点 24、敵陣の駒 12枚。24 以上なので Rematch"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_points_boundary() {
    Position3D below = Position3D::empty();
    place(below, 5, 2, 1, PieceType::King, Color::Black);
    place(below, 1, 1, 1, PieceType::Rook, Color::Black);
    place(below, 2, 1, 1, PieceType::Rook, Color::Black);
    place(below, 3, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 8; ++x) {
        place(below, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(below, 9, 9, 9, PieceType::King, Color::White);
    below.set_side_to_move(Color::Black);
    below.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(below, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, true, true, false, 23}));

    Position3D at = Position3D::empty();
    place(at, 5, 2, 1, PieceType::King, Color::Black);
    place(at, 1, 1, 1, PieceType::Rook, Color::Black);
    place(at, 2, 1, 1, PieceType::Rook, Color::Black);
    place(at, 3, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(at, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(at, 9, 9, 9, PieceType::King, Color::White);
    at.set_side_to_move(Color::Black);
    at.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(at, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 24}));
}

// {
//   "責務": {"test_wrong_turn": "宣言側が手番でなければ DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面（宣言点31）と同じ駒を置き、手番を後手にする",
//     "declarer_to_move だけが false、他の条件と点数は満たすので宣言点は 31 のまま"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_wrong_turn() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    pos.set_side_to_move(Color::White);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, false, true, true, true, true, true, 31}));
}

// {
//   "責務": {"test_ply_limit": "手数が501なら DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面と同じ駒を置き、手番は先手、手数は 501（上限 500 の1つ先）",
//     "ply_ok だけが false。宣言点は 31"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_ply_limit() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(501);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, false, true, true, true, true, 31}));
}

// {
//   "責務": {"test_king_not_in_camp": "玉が敵陣に無ければ DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉を (5,5,1)（y=5 は敵陣の外）に置き、他は勝ち局面と同じ",
//     "king_in_camp だけが false。玉は点数に入らないので宣言点は 31、敵陣の玉以外の駒は 11枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_king_not_in_camp() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, false, true, true, true, 31}));
}

// {
//   "責務": {"test_too_few_pieces": "敵陣の玉以外の駒が9枚なら DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)、先手飛を (1,1,1)(2,1,1)(3,1,1)(4,1,1)(6,1,1) の5枚（25点）",
//     "先手歩を (1,3,1)(2,3,1)(3,3,1)(4,3,1) の4枚（4点）。敵陣の玉以外の駒は 9枚",
//     "宣言点は 25 + 4 = 29。点数は 31 未満だが 24 以上なので、枚数の不足だけで負けになることを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_too_few_pieces() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 4, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 6, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 1, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 2, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 3, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 4, 3, 1, PieceType::Pawn, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, false, true, true, 29}));
}

// {
//   "責務": {"test_in_check": "宣言側の玉が王手されていれば DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面と同じ駒を置き、後手飛を (9,2,1) に置く",
//     "後手飛から (8,2,1)(7,2,1)(6,2,1) が空いているので、先手玉(5,2,1)に利く（王手）",
//     "not_in_check だけが false。宣言点は 31"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_in_check() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    place(pos, 9, 2, 1, PieceType::Rook, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, true, false, true, 31}));
}

// {
//   "責務": {"test_king_missing": "宣言側の玉が盤上に無ければ例外なく DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉を置かず、勝ち局面の駒だけを置く（宣言点は 31）",
//     "king_in_camp は false。王手は無いので not_in_check は true"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_king_missing() {
    Position3D pos = Position3D::empty();
    setup_win_pieces(pos);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, false, true, true, true, 31}));
}

}  // namespace

// {
//   "責務": {"main": "入玉宣言の暫定判定テストを順に実行し、結果を終了コードで返す"},
//   "処理": ["各テスト関数を呼び出す", "失敗が1件でもあれば 1 を返す"],
//   "戻り値": {"code": "成功なら 0、失敗なら 1"}
// }
int main() {
    test_declarer_wins();
    test_rematch();
    test_points_boundary();
    test_wrong_turn();
    test_ply_limit();
    test_king_not_in_camp();
    test_too_few_pieces();
    test_in_check();
    test_king_missing();

    if (g_failures != 0) {
        std::fprintf(stderr, "entering_king_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("entering_king_test: すべて成功\n");
    return 0;
}

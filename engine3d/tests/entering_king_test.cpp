// impasse.hpp の入玉宣言の暫定判定（adjudicate_entering_king_declaration）を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 期待値はすべて手で数えた値です（閾値は暫定。Issue #4〜#10で確定）。
// 判定式（比率）: 敵陣の非玉駒 × 19 >= 自分の非玉駒の総数 × 10、宣言点 × 54 >= 31 × 総点数 で勝ち、宣言点 × 54 >= 24 × 総点数 で指し直し。手数は 500 以下。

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
//   "責務": {"place_hand": "指定手番の持ち駒を指定枚数増やす"},
//   "処理": ["add_hand を count 回呼ぶ"],
//   "引数": {"pos": "持ち駒を増やす局面", "color": "手番", "type": "駒種", "count": "増やす枚数"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の持ち駒を変更する"
// }
void place_hand(Position3D& pos, Color color, PieceType type, int count) {
    for (int i = 0; i < count; ++i) {
        pos.add_hand(color, type);
    }
}

// {
//   "責務": {"Expected": "入玉宣言の判定結果の期待値をまとめて保持する"},
//   "フィールド": {
//     "outcome": "期待する判定結果",
//     "declarer_to_move": "期待する declarer_to_move",
//     "ply_ok": "期待する ply_ok",
//     "king_in_camp": "期待する king_in_camp",
//     "enough_pieces": "期待する enough_pieces（敵陣の比率）",
//     "not_in_check": "期待する not_in_check",
//     "points_ok": "期待する points_ok（指し直しの点数比率）",
//     "declaration_points": "期待する declaration_points",
//     "total_points": "期待する total_points（両者の総点数）"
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
    int total_points;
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
    if (r.total_points != e.total_points) {
        std::fprintf(stderr, "失敗: total_points=%d 期待=%d (行 %d)\n", r.total_points, e.total_points, line);
        ++g_failures;
    }
}

#define EXPECT_JUDGEMENT(r, e) expect_judgement((r), (e), __LINE__)

// {
//   "責務": {"setup_win_pieces": "先手の勝ち局面用の駒（玉以外）と後手玉を置く"},
//   "処理": [
//     "先手飛を (1,1,1)(2,1,1)(3,1,1)(4,1,1)(6,1,1) の5枚置く。敵陣・5点で計25点",
//     "先手歩を (1,3,1)(2,3,1)(3,3,1)(4,3,1)(5,3,1) の5枚置く。敵陣・1点で計5点",
//     "先手金を (6,3,1) に置く。敵陣・1点。敵陣の非玉駒は計11枚（盤上のみ、持ち駒なし）",
//     "後手玉を (9,9,9) に置く（先手の玉には利かない位置）"
//   ],
//   "引数": {"pos": "駒を置く局面（先手玉は置かない）"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の盤面を変更する",
//   "補足": {"点数": "先手の宣言点（＝総点数）は 25 + 5 + 1 = 31"}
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
//   "責務": {"place_white_fillers": "後手の点数を増やすための駒（1点の歩と5点の飛）を後手側の段 y=9 に置く"},
//   "処理": [
//     "飛を (1,9,9) から順に rook_count 枚置く（1点の5倍の点数）",
//     "続けて歩を pawn_count 枚置く（1点）",
//     "段 y=9・層 z=9 は先手玉・先手の駒の利きに入らない位置として使う"
//   ],
//   "引数": {
//     "pos": "駒を置く局面",
//     "rook_count": "置く飛の枚数",
//     "pawn_count": "置く歩の枚数"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos の盤面を変更する",
//   "補足": {"座標": "x は 1..8 の範囲を使い、後手玉の (9,9,9) とは重ならない"}
// }
void place_white_fillers(Position3D& pos, int rook_count, int pawn_count) {
    int x = 1;
    for (int i = 0; i < rook_count; ++i, ++x) {
        place(pos, x, 9, 9, PieceType::Rook, Color::White);
    }
    for (int i = 0; i < pawn_count; ++i, ++x) {
        place(pos, x, 9, 9, PieceType::Pawn, Color::White);
    }
}

// {
//   "責務": {"test_declarer_wins": "点数比率ちょうど（31/54）で DeclarerWins になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)、setup_win_pieces の駒（宣言点 31）",
//     "後手に飛4枚（20点）と歩3枚（3点）を置き、後手の総点数は 23。両者の総点数は 31 + 23 = 54",
//     "判定は 31 × 54 = 1674 <= 宣言点 × 54 = 31 × 54 = 1674 なので等しく、DeclarerWins（比率ちょうど）",
//     "敵陣の比率は 11 × 19 = 209 >= 11 × 10 = 110 で満たす。王手なし、手数 500 は上限以下"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_declarer_wins() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    setup_win_pieces(pos);
    place_white_fillers(pos, 4, 3);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(500);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerWins, true, true, true, true, true, true, 31, 54}));
}

// {
//   "責務": {"test_win_one_less": "点数比率が勝ちに1点届かない（30/54）と Rematch になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手は飛5枚（25点）と歩5枚（5点）を敵陣に置き、宣言点 30、敵陣の非玉駒 10枚",
//     "後手に飛4枚（20点）と歩4枚（4点）を置き、後手の総点数は 24。総点数は 30 + 24 = 54",
//     "勝ちは 30 × 54 = 1620 >= 31 × 54 = 1674 を満たさず、指し直しは 1620 >= 24 × 54 = 1296 を満たすので Rematch",
//     "敵陣の比率は 10 × 19 = 190 >= 10 × 10 = 100 で満たす"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_win_one_less() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 4, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 6, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 5; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place_white_fillers(pos, 4, 4);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 30, 54}));
}

// {
//   "責務": {"test_rematch_exact": "点数比率ちょうど（24/54）で Rematch になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手は飛3枚（15点）と歩9枚（9点）を敵陣に置き、宣言点 24、敵陣の非玉駒 12枚",
//     "後手に飛6枚（30点）を置き、後手の総点数は 30。総点数は 24 + 30 = 54",
//     "24 × 54 = 1296 >= 24 × 54 = 1296 で指し直しの比率ちょうど。勝ちは 1296 >= 1674 を満たさないので Rematch",
//     "敵陣の比率は 12 × 19 = 228 >= 12 × 10 = 120 で満たす"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_rematch_exact() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place_white_fillers(pos, 6, 0);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 24, 54}));
}

// {
//   "責務": {"test_rematch_one_less": "点数比率が指し直しに1点届かない（23/54）と DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手は飛3枚（15点）と歩8枚（8点）を敵陣に置き、宣言点 23、敵陣の非玉駒 11枚",
//     "後手に飛6枚（30点）と歩1枚（1点）を置き、後手の総点数は 31。総点数は 23 + 31 = 54",
//     "23 × 54 = 1242 < 24 × 54 = 1296 なので指し直しに届かず、DeclarerLoses（points_ok は false）",
//     "敵陣の比率は 11 × 19 = 209 >= 11 × 10 = 110 で満たす"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_rematch_one_less() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    for (int x = 1; x <= 8; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place_white_fillers(pos, 6, 1);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, true, true, false, 23, 54}));
}

// {
//   "責務": {"test_enemy_camp_ratio_exact": "敵陣の比率ちょうど（10/19）で比率条件を通ることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手の歩を敵陣に10枚 (1..9,3,1)(1,3,2) 置く。宣言点 10",
//     "先手の歩を敵陣の外に9枚 (1..9,5,1) 置く。自分の非玉駒は 10 + 9 = 19 枚",
//     "敵陣の比率は 10 × 19 = 190 >= 19 × 10 = 190 でちょうど満たす（条件 d を通る）",
//     "総点数は 19（後手は玉のみ）。宣言点 10 × 54 = 540 < 31 × 19 = 589 なので勝ちにはならず、24 × 19 = 456 <= 540 で Rematch"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_enemy_camp_ratio_exact() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
        place(pos, x, 5, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 3, 2, PieceType::Pawn, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 10, 19}));
}

// {
//   "責務": {"test_enemy_camp_ratio_one_less": "敵陣の比率が10/19に1枚届かない（9/19）と DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手の歩を敵陣に9枚 (1..9,3,1) 置く",
//     "先手の歩を敵陣の外に10枚 (1..9,5,1)(1,5,2) 置く。自分の非玉駒は 9 + 10 = 19 枚",
//     "敵陣の比率は 9 × 19 = 171 < 19 × 10 = 190 で満たさず、点数を見ずに DeclarerLoses",
//     "宣言点 9、総点数 19。点数の比率（9 × 54 = 486 >= 24 × 19 = 456）だけは満たす（points_ok は true）"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_enemy_camp_ratio_one_less() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
        place(pos, x, 5, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 5, 2, PieceType::Pawn, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, false, true, true, 9, 19}));
}

// {
//   "責務": {"test_zero_total": "両側に玉以外の駒が無い（総点数 0）と DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)と後手玉(9,9,9)だけを置く。条件 a・b・c・e は満たす",
//     "自分の非玉駒が 0 枚のため、敵陣の比率（条件 d）は false（enough_pieces は false）",
//     "総点数 0 は判定せず DeclarerLoses とする",
//     "points_ok は 0 × 54 >= 24 × 0 で true（式どおりの値。結果は総点数 0 のガードで決まる）"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす",
//   "補足": {"期待値の変更": "own_nonking == 0 で enough_pieces を false にする仕様変更に合わせ、enough_pieces の期待値を true から false に改めた（結果は DeclarerLoses のまま）"}
// }
void test_zero_total() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, false, true, true, 0, 0}));
}

// {
//   "責務": {"test_hand_enemy_camp_ratio_exact": "宣言側の持ち駒を分母に入れ、敵陣の比率ちょうど（10/19）で通ることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手の歩を敵陣に10枚 (1..9,3,1)(1,3,2) 置く（盤上の敵陣の駒は分子）",
//     "先手の歩を持ち駒に9枚置く（分母のみ。分子には入らない）。自分の非玉駒は 10 + 9 = 19 枚",
//     "敵陣の比率は 10 × 19 = 190 >= 19 × 10 = 190 でちょうど満たす（条件 d を通る）",
//     "宣言点は 盤上の敵陣10 + 持ち駒9 = 19、総点数は 19（後手は玉のみ）。19 × 54 = 1026 >= 31 × 19 = 589 なので DeclarerWins"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_hand_enemy_camp_ratio_exact() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 3, 2, PieceType::Pawn, Color::Black);
    place_hand(pos, Color::Black, PieceType::Pawn, 9);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerWins, true, true, true, true, true, true, 19, 19}));
}

// {
//   "責務": {"test_hand_enemy_camp_ratio_one_less": "持ち駒を分母に入れた上で敵陣の比率が 9/19 なら DeclarerLoses になり、持ち駒が分子に入らないことを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手の歩を敵陣に9枚 (1..9,3,1) 置く（分子は 9）",
//     "先手の歩を敵陣の外 (1,5,1) に1枚置き、持ち駒に9枚置く。自分の非玉駒は 9 + 1 + 9 = 19 枚（分母は前ケースと同じ 19）",
//     "敵陣の比率は 9 × 19 = 171 < 19 × 10 = 190 で満たさず、DeclarerLoses（enough_pieces は false）",
//     "持ち駒を分子に入れると 18 × 19 = 342 >= 190 となり誤って通るため、この失敗で分子に入らないことを確かめる",
//     "宣言点は 9 + 9 = 18、総点数は 9 + 1 + 9 = 19。18 × 54 = 972 >= 24 × 19 = 456 で points_ok は true"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_hand_enemy_camp_ratio_one_less() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 5, 1, PieceType::Pawn, Color::Black);
    place_hand(pos, Color::Black, PieceType::Pawn, 9);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, false, true, true, 18, 19}));
}

// {
//   "責務": {"test_hand_points_rematch": "持ち駒が宣言点と総点数に入り、指し直しの比率（25/55）で Rematch になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)。先手の歩を敵陣に10枚 (1..9,3,1)(1,3,2) 置く（盤上の敵陣の駒 10）",
//     "先手の飛を持ち駒に3枚置く。自分の非玉駒は 10 + 3 = 13 枚で、敵陣の比率は 10 × 19 = 190 >= 13 × 10 = 130 で満たす",
//     "後手の飛を (1..6,9,9) に6枚置く（後手の総点数は 6 × 5 = 30）",
//     "宣言点は 盤上の歩 10 + 持ち駒の飛 3 × 5 = 15 で 25。総点数は 25 + 30 = 55",
//     "勝ちは 25 × 54 = 1350 >= 31 × 55 = 1705 を満たさず、指し直しは 1350 >= 24 × 55 = 1320 を満たすので Rematch"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_hand_points_rematch() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    for (int x = 1; x <= 9; ++x) {
        place(pos, x, 3, 1, PieceType::Pawn, Color::Black);
    }
    place(pos, 1, 3, 2, PieceType::Pawn, Color::Black);
    place_hand(pos, Color::Black, PieceType::Rook, 3);
    place_white_fillers(pos, 6, 0);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::Rematch, true, true, true, true, true, true, 25, 55}));
}

// {
//   "責務": {"test_own_nonking_zero": "宣言側の非玉駒が盤上にも持ち駒にも無いと、相手に駒があっても enough_pieces が false になることを検査する"},
//   "処理": [
//     "先手玉(5,2,1)だけを置き、先手の非玉駒は 0 枚（own_nonking == 0）",
//     "後手の歩を (1..6,9,9) に6枚置き、後手の総点数は 6（総点数は 0 ではない）。歩は (x,9,9) から玉(5,2,1)に利かない",
//     "enough_pieces は false（own_nonking == 0 のため）。結果は DeclarerLoses",
//     "宣言点は 0、総点数は 6。points_ok は 0 × 54 >= 24 × 6 で false",
//     "補足: 後手の飛を使うと (5,9,9) の飛が (5,2,1) に利き、王手で not_in_check が false になるため歩に変えた"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_own_nonking_zero() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place_white_fillers(pos, 0, 6);
    place(pos, 9, 9, 9, PieceType::King, Color::White);
    pos.set_side_to_move(Color::Black);
    pos.set_ply(100);
    EXPECT_JUDGEMENT(adjudicate_entering_king_declaration(pos, Color::Black),
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, false, true, false, 0, 6}));
}

// {
//   "責務": {"test_wrong_turn": "宣言側が手番でなければ DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面（宣言点31、総点数31）と同じ駒を置き、手番を後手にする",
//     "declarer_to_move だけが false。他の条件と比率は満たす"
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
                     (Expected{EnteringKingOutcome::DeclarerLoses, false, true, true, true, true, true, 31, 31}));
}

// {
//   "責務": {"test_ply_limit": "手数が501なら DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面と同じ駒を置き、手番は先手、手数は 501（上限 500 の1つ先）",
//     "ply_ok だけが false。宣言点 31、総点数 31"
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
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, false, true, true, true, true, 31, 31}));
}

// {
//   "責務": {"test_king_not_in_camp": "玉が敵陣に無ければ DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉を (5,5,1)（y=5 は敵陣の外）に置き、他は勝ち局面と同じ",
//     "king_in_camp だけが false。玉は点数に入らないので宣言点 31、総点数 31。敵陣の比率は 11 / 11 で満たす"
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
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, false, true, true, true, 31, 31}));
}

// {
//   "責務": {"test_in_check": "宣言側の玉が王手されていれば DeclarerLoses になることを検査する"},
//   "処理": [
//     "勝ち局面と同じ駒を置き、後手飛を (9,2,1) に置く",
//     "後手飛から (8,2,1)(7,2,1)(6,2,1) が空いているので、先手玉(5,2,1)に利く（王手）",
//     "not_in_check だけが false。宣言点 31、後手飛の 5点を加えて総点数は 36"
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
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, true, true, false, true, 31, 36}));
}

// {
//   "責務": {"test_king_missing": "宣言側の玉が盤上に無ければ例外なく DeclarerLoses になることを検査する"},
//   "処理": [
//     "先手玉を置かず、勝ち局面の駒だけを置く（宣言点は 31、総点数も 31）",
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
                     (Expected{EnteringKingOutcome::DeclarerLoses, true, true, false, true, true, true, 31, 31}));
}

}  // namespace

// {
//   "責務": {"main": "入玉宣言の暫定判定テストを順に実行し、結果を終了コードで返す"},
//   "処理": ["各テスト関数を呼び出す", "失敗が1件でもあれば 1 を返す"],
//   "戻り値": {"code": "成功なら 0、失敗なら 1"}
// }
int main() {
    test_declarer_wins();
    test_win_one_less();
    test_rematch_exact();
    test_rematch_one_less();
    test_enemy_camp_ratio_exact();
    test_enemy_camp_ratio_one_less();
    test_zero_total();
    test_hand_enemy_camp_ratio_exact();
    test_hand_enemy_camp_ratio_one_less();
    test_hand_points_rematch();
    test_own_nonking_zero();
    test_wrong_turn();
    test_ply_limit();
    test_king_not_in_camp();
    test_in_check();
    test_king_missing();

    if (g_failures != 0) {
        std::fprintf(stderr, "entering_king_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("entering_king_test: すべて成功\n");
    return 0;
}

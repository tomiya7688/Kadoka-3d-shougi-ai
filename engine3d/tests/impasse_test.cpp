// impasse.hpp の点数分析（analyze_impasse）を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 期待値はすべて手で数えた値です（点数は暫定。Issue #4〜#10で確定）。

#include "kadoka/shogi3d/impasse.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using kadoka::shogi3d::analyze_impasse;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::ImpasseAnalysis;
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
//   "責務": {"expect": "点数分析の結果を期待値と比べ、違うフィールドを表示する"},
//   "処理": ["5つのフィールドをそれぞれ期待値と比べ、違えば行番号付きで表示し件数を増やす"],
//   "引数": {
//     "a": "分析結果",
//     "total": "期待する total_points",
//     "decl": "期待する declaration_points",
//     "count": "期待する enemy_camp_piece_count",
//     "king_camp": "期待する king_in_enemy_camp",
//     "check_flag": "期待する in_check",
//     "line": "呼び出し元の行番号"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void expect(const ImpasseAnalysis& a, int total, int decl, int count, bool king_camp, bool check_flag, int line) {
    if (a.total_points != total) {
        std::fprintf(stderr, "失敗: total_points=%d 期待=%d (行 %d)\n", a.total_points, total, line);
        ++g_failures;
    }
    if (a.declaration_points != decl) {
        std::fprintf(stderr, "失敗: declaration_points=%d 期待=%d (行 %d)\n", a.declaration_points, decl, line);
        ++g_failures;
    }
    if (a.enemy_camp_piece_count != count) {
        std::fprintf(stderr, "失敗: enemy_camp_piece_count=%d 期待=%d (行 %d)\n", a.enemy_camp_piece_count, count, line);
        ++g_failures;
    }
    if (a.king_in_enemy_camp != king_camp) {
        std::fprintf(stderr, "失敗: king_in_enemy_camp の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
    if (a.in_check != check_flag) {
        std::fprintf(stderr, "失敗: in_check の値が期待と違う (行 %d)\n", line);
        ++g_failures;
    }
}

#define EXPECT(a, total, decl, count, king_camp, check_flag) \
    expect((a), (total), (decl), (count), (king_camp), (check_flag), __LINE__)

// {
//   "責務": {"test_mixed_camp": "玉・敵陣・王手の基本的な組み合わせを検査する"},
//   "処理": [
//     "先手玉(5,2,1)（敵陣 y=2・玉）、先手飛(1,3,1)（敵陣 y=3・5点）、先手歩(2,6,1)（敵陣外 y=6・1点）を置く",
//     "合計は 飛5 + 歩1 = 6、宣言点は飛の5、敵陣の駒は1枚、玉は敵陣にある"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_mixed_camp() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 2, 1, PieceType::King, Color::Black);
    place(pos, 1, 3, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 6, 1, PieceType::Pawn, Color::Black);
    place(pos, 5, 1, 9, PieceType::King, Color::White);
    EXPECT(analyze_impasse(pos, Color::Black), 6, 5, 1, true, false);
}

// {
//   "責務": {"test_piece_points": "駒種ごとの点数（5点・1点・玉0点）を盤上で検査する"},
//   "処理": [
//     "先手玉(5,5,5)を置き、y=5 の敵陣外に点数の異なる駒を並べる",
//     "z=1 の飛・角・馬・龍は各5点で計20点",
//     "z=2 の歩・香・桂・銀・金・と・成香・成桂・成銀は各1点で計9点",
//     "合計は 20 + 9 = 29、敵陣の駒は0枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_piece_points() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 1, 5, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 5, 1, PieceType::Bishop, Color::Black);
    place(pos, 3, 5, 1, PieceType::Horse, Color::Black);
    place(pos, 4, 5, 1, PieceType::Dragon, Color::Black);
    place(pos, 1, 5, 2, PieceType::Pawn, Color::Black);
    place(pos, 2, 5, 2, PieceType::Lance, Color::Black);
    place(pos, 3, 5, 2, PieceType::Knight, Color::Black);
    place(pos, 4, 5, 2, PieceType::Silver, Color::Black);
    place(pos, 5, 5, 2, PieceType::Gold, Color::Black);
    place(pos, 6, 5, 2, PieceType::ProPawn, Color::Black);
    place(pos, 7, 5, 2, PieceType::ProLance, Color::Black);
    place(pos, 8, 5, 2, PieceType::ProKnight, Color::Black);
    place(pos, 9, 5, 2, PieceType::ProSilver, Color::Black);
    EXPECT(analyze_impasse(pos, Color::Black), 29, 0, 0, false, false);
}

// {
//   "責務": {"test_hand_points": "持ち駒の点数が合計と宣言点の両方に入ることを検査する"},
//   "処理": [
//     "先手玉(5,5,5)を置き、先手の持ち駒は飛2枚（10点）、金1枚（1点）、歩3枚（3点）",
//     "持ち駒は合計 14 点で、宣言点にも 14 点が入る",
//     "さらに先手香(1,2,1)を敵陣（y=2）に置くと、合計は 15、宣言点は 15、敵陣の駒は1枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_hand_points() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    pos.add_hand(Color::Black, PieceType::Rook);
    pos.add_hand(Color::Black, PieceType::Rook);
    pos.add_hand(Color::Black, PieceType::Gold);
    pos.add_hand(Color::Black, PieceType::Pawn);
    pos.add_hand(Color::Black, PieceType::Pawn);
    pos.add_hand(Color::Black, PieceType::Pawn);
    EXPECT(analyze_impasse(pos, Color::Black), 14, 14, 0, false, false);

    place(pos, 1, 2, 1, PieceType::Lance, Color::Black);
    EXPECT(analyze_impasse(pos, Color::Black), 15, 15, 1, false, false);
}

// {
//   "責務": {"test_enemy_camp_boundary": "先手の敵陣の境界（y=3 は内、y=4 は外）を検査する"},
//   "処理": [
//     "先手玉(5,5,5)、先手金(1,4,1)（y=4 は敵陣外・1点）、先手飛(2,3,1)（y=3 は敵陣内・5点）を置く",
//     "合計は 1 + 5 = 6、宣言点は飛の 5、敵陣の駒は1枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_enemy_camp_boundary() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 1, 4, 1, PieceType::Gold, Color::Black);
    place(pos, 2, 3, 1, PieceType::Rook, Color::Black);
    EXPECT(analyze_impasse(pos, Color::Black), 6, 5, 1, false, false);
}

// {
//   "責務": {"test_black_camp_edge": "先手の敵陣の最奥段（y=1 は内）と外側（y=4 は外）を検査する"},
//   "処理": [
//     "先手玉(5,5,5)、先手飛(1,1,1)（y=1 は敵陣内・5点）、先手金(2,4,1)（y=4 は敵陣外・1点）を置く",
//     "合計は 5 + 1 = 6、宣言点は飛の 5、敵陣の駒は1枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_black_camp_edge() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 1, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 2, 4, 1, PieceType::Gold, Color::Black);
    EXPECT(analyze_impasse(pos, Color::Black), 6, 5, 1, false, false);
}

// {
//   "責務": {"test_white_camp": "後手の敵陣（y=7 は内、y=6 は外）と後手玉の敵陣判定を検査する"},
//   "処理": [
//     "後手玉(5,5,5)、後手歩(1,7,1)（y=7 は敵陣内・1点）、後手銀(2,6,1)（y=6 は敵陣外・1点）を置く",
//     "合計は 1 + 1 = 2、宣言点は歩の 1、敵陣の駒は1枚",
//     "後手玉を(5,9,9)に変えると、玉は敵陣（y=9）にあり king_in_enemy_camp が true になる"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_white_camp() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::White);
    place(pos, 1, 7, 1, PieceType::Pawn, Color::White);
    place(pos, 2, 6, 1, PieceType::Silver, Color::White);
    EXPECT(analyze_impasse(pos, Color::White), 2, 1, 1, false, false);

    Position3D pos_camp = Position3D::empty();
    place(pos_camp, 5, 9, 9, PieceType::King, Color::White);
    EXPECT(analyze_impasse(pos_camp, Color::White), 0, 0, 0, true, false);
}

// {
//   "責務": {"test_white_camp_edge": "後手の敵陣の最奥段（y=9 は内）と外側（y=6 は外）を検査する"},
//   "処理": [
//     "後手玉(5,5,5)、後手飛(1,9,1)（y=9 は敵陣内・5点）、後手金(2,6,1)（y=6 は敵陣外・1点）を置く",
//     "合計は 5 + 1 = 6、宣言点は飛の 5、敵陣の駒は1枚"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_white_camp_edge() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::White);
    place(pos, 1, 9, 1, PieceType::Rook, Color::White);
    place(pos, 2, 6, 1, PieceType::Gold, Color::White);
    EXPECT(analyze_impasse(pos, Color::White), 6, 5, 1, false, false);
}

// {
//   "責務": {"test_no_king": "玉が盤上に無い局面で、玉関連の値が既定値になることを検査する"},
//   "処理": [
//     "先手飛(1,2,1)（敵陣 y=2）だけを置き、相手の龍(9,9,9)も置く",
//     "先手の分析は合計5、宣言点5、敵陣1枚、玉が無いので king_in_enemy_camp と in_check は false",
//     "相手の龍は先手の点数に入らない"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_no_king() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 2, 1, PieceType::Rook, Color::Black);
    place(pos, 9, 9, 9, PieceType::Dragon, Color::White);
    EXPECT(analyze_impasse(pos, Color::Black), 5, 5, 1, false, false);
}

// {
//   "責務": {"test_in_check": "後手飛による先手玉の王手が検出されることを検査する"},
//   "処理": [
//     "先手玉(5,5,5)と後手飛(5,5,1)を置く（同じ筋で z 方向に利く）",
//     "先手の分析は in_check が true、点数は玉のみなので 0",
//     "後手の分析は玉が無いので in_check が false、後手飛の点数は5"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_in_check() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 5, 5, 1, PieceType::Rook, Color::White);
    EXPECT(analyze_impasse(pos, Color::Black), 0, 0, 0, false, true);
    EXPECT(analyze_impasse(pos, Color::White), 5, 0, 0, false, false);
}

// {
//   "責務": {"test_empty": "駒が無い局面の分析結果が全て既定値になることを検査する"},
//   "処理": ["空の局面で先手と後手の分析を行い、すべての値が0か false であることを確認する"],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_empty() {
    Position3D pos = Position3D::empty();
    EXPECT(analyze_impasse(pos, Color::Black), 0, 0, 0, false, false);
    EXPECT(analyze_impasse(pos, Color::White), 0, 0, 0, false, false);
}

}  // namespace

// {
//   "責務": {"main": "impasse の点数分析テストを順に実行し、結果を終了コードで返す"},
//   "処理": ["各テスト関数を呼び出す", "失敗が1件でもあれば 1 を返す"],
//   "戻り値": {"code": "成功なら 0、失敗なら 1"}
// }
int main() {
    test_mixed_camp();
    test_piece_points();
    test_hand_points();
    test_enemy_camp_boundary();
    test_black_camp_edge();
    test_white_camp();
    test_white_camp_edge();
    test_no_king();
    test_in_check();
    test_empty();

    if (g_failures != 0) {
        std::fprintf(stderr, "impasse_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("impasse_test: すべて成功\n");
    return 0;
}

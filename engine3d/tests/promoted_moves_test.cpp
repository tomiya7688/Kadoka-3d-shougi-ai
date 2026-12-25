// 成駒（と金・成香・成桂・成銀）の移動先候補が、元の駒の動きである金将と同じになることを検査するテストです。
// 設計書 doc/specifications/3D_RULES.md の成駒対応表と「と金・成香・成桂・成銀: 金将と同じ18マス」に従います。
// 標準ライブラリとテスト用の Position3D のみを使い、失敗が1件でもあれば非0で終了します。

#include <algorithm>
#include <cstdio>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/step_moves.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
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
        std::fprintf(stderr, "FAILED: %s\n", message);
    }
    return cond;
}

// {
//   "責務": {"sort_by_index": "候補一覧を盤の添字順に並べ替え、集合として比較できる形にする"},
//   "処理": ["square_index の昇順で std::sort する"],
//   "引数": {"list": "並べ替える候補一覧（直接書き換える）"},
//   "副作用": "list の並び順を変更する"
// }
void sort_by_index(std::vector<Square3D>& list) {
    std::sort(list.begin(), list.end(), [](Square3D a, Square3D b) {
        return kadoka::shogi3d::square_index(a) < kadoka::shogi3d::square_index(b);
    });
}

// {
//   "責務": {"moves_on_board": "局面にその駒を置き、置いた駒の移動先候補を返す"},
//   "処理": [
//     "Position3D::empty() で空の局面を作る",
//     "set_piece で sq に type と color の駒を置く",
//     "piece_at で置けたことと駒種を確認する。置けなければ失敗として空を返す",
//     "局面から読み出した駒種で step_destinations を呼び、添字順に並べて返す"
//   ],
//   "引数": {"type": "置く駒種", "color": "手番", "sq": "置くマス"},
//   "戻り値": {"moves": "添字順に並べた移動先候補の一覧"},
//   "副作用": "失敗時に g_failures を増やす"
// }
std::vector<Square3D> moves_on_board(PieceType type, Color color, Square3D sq) {
    Position3D pos = Position3D::empty();
    const bool placed = pos.set_piece(sq, Piece{type, color});
    check(placed, "局面へ駒を置けること");
    const auto stored = pos.piece_at(sq);
    check(stored.has_value() && stored->type == type && stored->color == color,
          "置いた駒を局面から読み出せること");
    // 局面から読み出した駒種を使い、実際に置いた駒の候補を求める
    const PieceType read_type = stored.has_value() ? stored->type : PieceType::None;
    std::vector<Square3D> moves = kadoka::shogi3d::step_destinations(read_type, color, sq);
    sort_by_index(moves);
    return moves;
}

// {
//   "責務": {"check_same_as_gold": "成駒の候補が、同じ手番・同じマスの金将の候補と一致することを検査する"},
//   "処理": [
//     "金将の候補を求め、添字順に並べる",
//     "成駒の候補を求め、添字順に並べる",
//     "両者の件数と要素が一致することを確認する"
//   ],
//   "引数": {
//     "promoted": "成駒の駒種",
//     "name": "失敗時に表示する駒名",
//     "color": "手番",
//     "sq": "検査するマス"
//   },
//   "副作用": "失敗があれば g_failures を増やす"
// }
void check_same_as_gold(PieceType promoted, const char* name, Color color, Square3D sq) {
    const auto gold = moves_on_board(PieceType::Gold, color, sq);
    const auto promoted_moves = moves_on_board(promoted, color, sq);
    check(promoted_moves.size() == gold.size(), name);
    check(promoted_moves == gold, name);
}

// {
//   "責務": {"test_promoted_same_as_gold": "と・成香・成桂・成銀が、盤の中央と端で金と同じ移動先になることを検査する"},
//   "処理": [
//     "盤中央 (5,5,5) の先手と後手、端の (1,1,1) 先手と (9,9,9) 後手を検査点にする",
//     "各検査点で ProPawn・ProLance・ProKnight・ProSilver を金将と比べる"
//   ],
//   "副作用": "失敗があれば g_failures を増やす"
// }
void test_promoted_same_as_gold() {
    struct Point {
        Square3D sq;
        Color color;
    };
    // 中央（5,5,5）の先後と、端（1,1,1）・（9,9,9）の先後を検査点にする
    const Point points[] = {
        {Square3D{5, 5, 5}, Color::Black},
        {Square3D{5, 5, 5}, Color::White},
        {Square3D{1, 1, 1}, Color::Black},
        {Square3D{9, 9, 9}, Color::White},
    };
    // 基準の金将が中央で18マスであることを先に確認する
    check(moves_on_board(PieceType::Gold, Color::Black, Square3D{5, 5, 5}).size() == 18,
          "中央の金将は18マス（検査の基準の確認）");
    for (const Point& p : points) {
        check_same_as_gold(PieceType::ProPawn, "と（ProPawn）は金将と同じ移動先", p.color, p.sq);
        check_same_as_gold(PieceType::ProLance, "成香（ProLance）は金将と同じ移動先", p.color, p.sq);
        check_same_as_gold(PieceType::ProKnight, "成桂（ProKnight）は金将と同じ移動先", p.color, p.sq);
        check_same_as_gold(PieceType::ProSilver, "成銀（ProSilver）は金将と同じ移動先", p.color, p.sq);
    }
}

}  // namespace

// {
//   "責務": {"main": "成駒の移動検査をすべて実行し、結果を終了コードで返す"},
//   "処理": ["test_promoted_same_as_gold を呼ぶ", "失敗が0件なら 0、1件以上なら 1 を返す"],
//   "戻り値": {"code": "0 なら全て成功、1 なら失敗あり"},
//   "副作用": "失敗内容を標準エラーへ出力する"
// }
int main() {
    test_promoted_same_as_gold();
    if (g_failures != 0) {
        std::fprintf(stderr, "失敗: %d 件\n", g_failures);
        return 1;
    }
    std::printf("promoted_moves_test: all passed\n");
    return 0;
}

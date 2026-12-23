// 擬似合法手の生成（generate_pseudo_legal_moves）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。

#include <cstdio>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/pseudo_moves.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::PieceType;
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

// {
//   "責務": {"count_if_to": "手の一覧のうち移動先が sq の手の件数を数える"},
//   "処理": ["moves を走査し、to が sq と一致する手を数える"],
//   "引数": {"moves": "手の一覧", "sq": "移動先の座標"},
//   "戻り値": {"count": "移動先が sq の手の件数"},
//   "副作用": "なし"
// }
int count_to(const std::vector<Move3D>& moves, Square3D sq) {
    int count = 0;
    for (const Move3D& m : moves) {
        if (m.to == sq) {
            ++count;
        }
    }
    return count;
}

// {
//   "責務": {"test_king_only_has_26_moves": "王1枚だけの局面で擬似合法手が26件になることを確かめる"},
//   "処理": [
//     "盤の中央 (5,5,5) に先手の王を置く",
//     "手番 Black で生成し、件数が 26 であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool test_king_only_has_26_moves() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 5, 5}, Piece{PieceType::King, Color::Black});
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);
    return check(moves.size() == 26, "王1枚の局面の手数は 26 であること");
}

// {
//   "責務": {"test_ally_square_excluded": "味方の駒があるマスへの手が含まれないことを確かめる"},
//   "処理": [
//     "中央 (5,5,5) に先手の王、隣 (6,5,5) に先手の歩を置く",
//     "生成した手のうち移動先が (6,5,5) のものが無いことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool test_ally_square_excluded() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 5, 5}, Piece{PieceType::King, Color::Black});
    pos.set_piece(Square3D{6, 5, 5}, Piece{PieceType::Pawn, Color::Black});
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);
    return check(count_to(moves, Square3D{6, 5, 5}) == 0, "味方の歩のマスへの手が含まれないこと");
}

// {
//   "責務": {"test_pawn_promotion_zone": "成りエリアへ進む歩が成る手と成らない手の2種類を出すことを確かめる"},
//   "処理": [
//     "先手の歩を (5,4,5) に置く（手前は y=4、前進先は y=3 の成りエリア）",
//     "移動元 (5,4,5) から移動先 (5,3,5) への手を数える",
//     "件数が 2 で、成る手と成らない手が1つずつあることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool test_pawn_promotion_zone() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 4, 5}, Piece{PieceType::Pawn, Color::Black});
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);

    int promote_count = 0;
    int no_promote_count = 0;
    for (const Move3D& m : moves) {
        if (!m.from || !(*m.from == Square3D{5, 4, 5}) || !(m.to == Square3D{5, 3, 5})) {
            continue;
        }
        if (m.promote) {
            ++promote_count;
        } else {
            ++no_promote_count;
        }
    }
    check(promote_count == 1, "成る手が1つあること");
    return check(no_promote_count == 1, "成らない手が1つあること");
}

// {
//   "責務": {"test_drop_on_empty_squares": "持ち駒の歩を盤上の空きマスすべてに打てることを確かめる"},
//   "処理": [
//     "先手の王を (5,5,5) に置き、先手の持ち駒に歩を1枚入れる",
//     "駒打ちの手（from がない手）の件数を数える",
//     "空きマス 728 件（729 - 王のマス1）すべてに先手の歩が打てること（公式変種166に行き所制約が無いため最奥段も含む）を確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool test_drop_on_empty_squares() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 5, 5}, Piece{PieceType::King, Color::Black});
    pos.add_hand(Color::Black, PieceType::Pawn);
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);

    int drop_count = 0;
    for (const Move3D& m : moves) {
        if (m.is_drop() && m.drop_piece == PieceType::Pawn) {
            ++drop_count;
        }
    }
    // 公式変種166に行き所のない駒の制約が無いため、最奥段 y=1 を含む 728 件すべてに打てる。
    return check(drop_count == 728, "歩の打ちは最奥段を含む空きマス 728 件であること");
}

// {
//   "責務": {"test_last_rank_promote_is_optional": "最奥段へ進む歩は成る手と成らない手の両方を生成することを確かめる"},
//   "処理": [
//     "先手の歩を (5,2,5) に置く（前進先は最奥段 y=1）",
//     "移動先 (5,1,5) への手のうち promote=false の件数が 1 であることを確認する",
//     "promote=true の件数が 1 であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {"公式変種166": "行き所のない駒の制約が無いため、強制成りは無く成りは任意。最奥段の定義は先手 y=1（暫定）"}
// }
bool test_last_rank_promote_is_optional() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 2, 5}, Piece{PieceType::Pawn, Color::Black});
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);

    int promote_count = 0;
    int no_promote_count = 0;
    for (const Move3D& m : moves) {
        if (!m.from || !(*m.from == Square3D{5, 2, 5}) || !(m.to == Square3D{5, 1, 5})) {
            continue;
        }
        if (m.promote) {
            ++promote_count;
        } else {
            ++no_promote_count;
        }
    }
    // 公式変種166に行き所制約が無いため、成らずに最奥段へ進む手も生成される。
    check(no_promote_count == 1, "最奥段への成らない歩の手が1つあること");
    return check(promote_count == 1, "最奥段への成る歩の手が1つあること");
}

// {
//   "責務": {"test_dragon_includes_king_neighbors": "龍の手に王の近傍マスが含まれ、重複しないことを確かめる"},
//   "処理": [
//     "先手の龍を中央 (5,5,5) に置く",
//     "王近傍の (4,4,5) への手を数え、重複が無く1件であることを確認する",
//     "(4,4,5) は角の経路にも王近傍にも入るため、重複除去の確認になる"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "常に true（結果は check で記録する）"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool test_dragon_includes_king_neighbors() {
    Position3D pos = Position3D::empty();
    pos.set_piece(Square3D{5, 5, 5}, Piece{PieceType::Dragon, Color::Black});
    pos.set_side_to_move(Color::Black);
    const auto moves = kadoka::shogi3d::generate_pseudo_legal_moves(pos);
    return check(count_to(moves, Square3D{4, 4, 5}) == 1, "龍の王近傍 (4,4,5) への手が重複なく1件あること");
}

}  // namespace

// {
//   "責務": {"main": "擬似合法手生成のテストをすべて実行し、結果を終了コードで返す"},
//   "処理": ["各テスト関数を実行する", "失敗が1件も無ければ 0、あれば 1 を返す"],
//   "引数": {},
//   "戻り値": {"exit_code": "成功なら 0、失敗があれば 1"},
//   "副作用": "標準出力・標準エラーへ結果を出力する"
// }
int main() {
    test_king_only_has_26_moves();
    test_ally_square_excluded();
    test_pawn_promotion_zone();
    test_drop_on_empty_squares();
    test_dragon_includes_king_neighbors();
    test_last_rank_promote_is_optional();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗: %d 件\n", g_failures);
        return 1;
    }
    std::puts("pseudo_moves_test: すべて成功");
    return 0;
}

// 合法手判定（is_square_attacked・in_check・legal_moves・is_checkmated・has_no_legal_moves）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。

#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::in_check;
using kadoka::shogi3d::is_checkmated;
using kadoka::shogi3d::is_square_attacked;
using kadoka::shogi3d::has_no_legal_moves;
using kadoka::shogi3d::legal_moves;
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
//   "責務": {"place": "局面の指定マスへ駒を置くテスト補助を行う"},
//   "処理": ["set_piece で駒を置き、失敗したら失敗件数を増やす"],
//   "引数": {
//     "pos": "駒を置く局面",
//     "x": "筋", "y": "段", "z": "層",
//     "type": "駒種", "color": "手番"
//   },
//   "戻り値": {"ok": "置けたら true"},
//   "副作用": "pos の盤面を変更する。失敗時は g_failures を増やす"
// }
bool place(Position3D& pos, std::uint8_t x, std::uint8_t y, std::uint8_t z, PieceType type, Color color) {
    const bool ok = pos.set_piece(Square3D{x, y, z}, Piece{type, color});
    return check(ok, "駒の配置に失敗した");
}

// {
//   "責務": {"moves_to": "手の一覧のうち移動先が sq の手の件数を数える"},
//   "処理": ["moves を走査し、to が sq と一致する手を数える"],
//   "引数": {"moves": "手の一覧", "sq": "移動先の座標"},
//   "戻り値": {"count": "移動先が sq の手の件数"},
//   "副作用": "なし"
// }
int moves_to(const std::vector<Move3D>& moves, Square3D sq) {
    int count = 0;
    for (const Move3D& m : moves) {
        if (m.to == sq) {
            ++count;
        }
    }
    return count;
}

// {
//   "責務": {"test_check_and_escape": "先手王が飛車に王手され、王の逃げ手のみが合法であることを確認する（検査a）"},
//   "処理": [
//     "先手王(5,5,5)と後手飛車(5,5,1)を置く",
//     "in_check(Black) が true であることを確認する",
//     "先手の合法手が1つ以上あり、いずれも適用後に先手王が王手されないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "補足": {
//     "仕様との差分": "依頼の『後手の手番で legal 手が生成されない』は後手飛車に手が残るため成立しない。代わりに先手番での合法手の健全性を確認する"
//   }
// }
void test_check_and_escape() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 5, 5, 1, PieceType::Rook, Color::White);

    check(in_check(pos, Color::Black), "a: 先手王は飛車に王手されているはず");
    check(!in_check(pos, Color::White), "a: 後手王は無いので王手ではないはず");

    const std::vector<Move3D> moves = legal_moves(pos);
    check(!moves.empty(), "a: 先手王は逃げ手を持つはず");
    for (const Move3D& m : moves) {
        // 合法手は王手を解消する手だけであるはず。
        const auto next = kadoka::shogi3d::apply_move(pos, m);
        check(next.has_value(), "a: 合法手は適用できるはず");
        if (next) {
            check(!in_check(*next, Color::Black), "a: 合法手の後に先手王が王手されてはならない");
        }
    }
}

// {
//   "責務": {"test_no_kings": "両王が盤上に無い、または一方のみの場合に王手にならないことを確認する（検査b・e）"},
//   "処理": [
//     "先手王(5,5,5)と後手王(1,1,1)の局面で in_check が両手番とも false であることを確認する",
//     "先手王が無く先手の飛車(5,5,5)のみの局面で in_check(Black) が false、先手の合法手が空でないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_no_kings() {
    // 検査b: 王同士が離れていれば王手ではない。
    Position3D pos_b = Position3D::empty();
    place(pos_b, 5, 5, 5, PieceType::King, Color::Black);
    place(pos_b, 1, 1, 1, PieceType::King, Color::White);
    check(!in_check(pos_b, Color::Black), "b: 先手王は王手されていないはず");
    check(!in_check(pos_b, Color::White), "b: 後手王は王手されていないはず");

    // 検査e: 先手王が盤に無い局面は王手ではなく、駒の手は生成される。
    Position3D pos_e = Position3D::empty();
    place(pos_e, 5, 5, 5, PieceType::Rook, Color::Black);
    place(pos_e, 1, 1, 1, PieceType::King, Color::White);
    check(!in_check(pos_e, Color::Black), "e: 先手王が無ければ in_check は false のはず");
    const std::vector<Move3D> moves_e = legal_moves(pos_e);
    check(!moves_e.empty(), "e: 王が無くても駒の合法手は返るはず");
    bool has_rook_move = false;
    for (const Move3D& m : moves_e) {
        if (m.from && *m.from == Square3D{5, 5, 5}) {
            has_rook_move = true;
        }
    }
    check(has_rook_move, "e: 飛車の移動手が含まれるはず");
}

// {
//   "責務": {"test_block_or_capture": "王手に対し、捕獲か合駒（遮断）だけが残り、王手を放置する金の手が除かれることを確認する（検査c）"},
//   "処理": [
//     "先手王(5,5,5)、後手飛車(5,5,1)、先手金(4,5,1)を置く",
//     "先手の合法手に金(4,5,1)から(5,5,1)への捕獲が1つだけ含まれることを確認する",
//     "金の合法手は捕獲(5,5,1)と合駒(5,5,2)の2つだけで、他の金の手は含まれないことを確認する",
//     "王が飛車の線 (5,5,2..4) へ移動する手は含まれないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "補足": {
//     "仕様との差分": "依頼の金の位置(4,5,5)では(5,5,1)を取れないため、(4,5,1)に置いた。根拠: 金は(4,5,1)→(5,5,1)の横一歩で捕獲できる",
//     "合駒の根拠": "金は(4,5,1)→(5,5,2)の斜め上（x+1,z+1）の一歩で飛車の線を遮断できるため、この手は合法として残る（エンジンの金の利きに従う）",
//     "王の逃げ": "(5,5,2..4) は飛車の線上で攻撃されるため除外される"
//   }
// }
void test_block_or_capture() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    place(pos, 5, 5, 1, PieceType::Rook, Color::White);
    place(pos, 4, 5, 1, PieceType::Gold, Color::Black);

    check(in_check(pos, Color::Black), "c: 先手王は王手されているはず");

    const std::vector<Move3D> moves = legal_moves(pos);
    int gold_capture = 0;
    int gold_block = 0;
    int gold_other = 0;
    int king_to_line = 0;
    for (const Move3D& m : moves) {
        if (m.from && *m.from == Square3D{4, 5, 1}) {
            if (m.to == Square3D{5, 5, 1}) {
                ++gold_capture;
            } else if (m.to == Square3D{5, 5, 2}) {
                ++gold_block;
            } else {
                ++gold_other;
            }
        }
        // 王が飛車の線 (5,5,2..4) へ移動する手は王手を解消しない。
        if (m.from && *m.from == Square3D{5, 5, 5} && m.to.x == 5 && m.to.y == 5 && m.to.z >= 2 && m.to.z <= 4) {
            ++king_to_line;
        }
    }
    check(gold_capture == 1, "c: 金による飛車の捕獲が1つだけ含まれるはず");
    check(gold_block == 1, "c: 金による線上 (5,5,2) への合駒が含まれるはず");
    check(gold_other == 0, "c: 金の捕獲と合駒以外の手は王手を放置するため含まれないはず");
    check(king_to_line == 0, "c: 王が飛車の線上へ移動する手は含まれないはず");
    check(moves_to(moves, Square3D{5, 5, 1}) == 1, "c: (5,5,1) へ行く合法手は捕獲1つだけのはず");
}

// {
//   "責務": {"test_is_square_attacked": "後手の歩が先手王のマスを攻撃する場合と攻撃しない場合を確認する（検査d）"},
//   "処理": [
//     "後手歩(5,4,5)のとき (5,5,5) が後手の利きに入ることを確認する",
//     "後手歩(5,6,5)のとき (5,5,5) が後手の利きに入らないことを確認する",
//     "先手歩(5,6,5)のとき (5,5,5) が先手の利きに入ることを確認する（前方は y 減少）"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_is_square_attacked() {
    const Square3D king_sq{5, 5, 5};

    Position3D attacked = Position3D::empty();
    place(attacked, 5, 5, 5, PieceType::King, Color::Black);
    place(attacked, 5, 4, 5, PieceType::Pawn, Color::White);
    check(is_square_attacked(attacked, king_sq, Color::White), "d: 後手歩(5,4,5)は(5,5,5)を攻撃するはず");
    check(in_check(attacked, Color::Black), "d: 後手歩(5,4,5)により先手王は王手のはず");

    Position3D not_attacked = Position3D::empty();
    place(not_attacked, 5, 5, 5, PieceType::King, Color::Black);
    place(not_attacked, 5, 6, 5, PieceType::Pawn, Color::White);
    check(!is_square_attacked(not_attacked, king_sq, Color::White), "d: 後手歩(5,6,5)は(5,5,5)を攻撃しないはず");
    check(!in_check(not_attacked, Color::Black), "d: 後手歩(5,6,5)では先手王は王手ではないはず");

    Position3D black_pawn = Position3D::empty();
    place(black_pawn, 5, 5, 5, PieceType::King, Color::White);
    place(black_pawn, 5, 6, 5, PieceType::Pawn, Color::Black);
    check(is_square_attacked(black_pawn, king_sq, Color::Black), "d: 先手歩(5,6,5)は(5,5,5)を攻撃するはず");
}

// {
//   "責務": {"test_king_alone": "先手王のみの局面で合法手が26件になることを確認する（検査f）"},
//   "処理": [
//     "先手王(5,5,5)のみを置く",
//     "legal_moves の件数が26であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "補足": {"根拠": "中央の王は 3x3x3 の 26 近傍すべてが空で、王手になる敵駒が無いため全て合法"}
// }
void test_king_alone() {
    Position3D pos = Position3D::empty();
    place(pos, 5, 5, 5, PieceType::King, Color::Black);
    const std::vector<Move3D> moves = legal_moves(pos);
    check(moves.size() == 26, "f: 中央の王単独は合法手が26件のはず");
    check(!in_check(pos, Color::Black), "f: 王単独では王手ではないはず");
}

// {
//   "責務": {"test_checkmate": "3枚の飛車で先手王(1,1,1)を詰ませた局面を確認する（検査g）"},
//   "処理": [
//     "先手王(1,1,1)と後手飛車(3,1,1)・(9,1,1)・(1,9,2)を置く",
//     "王手であり、合法手が無く詰みであることを確認する",
//     "飛車(1,9,2)を除いた局面は詰みではないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "根拠": {
//     "飛車の利き規則": "エンジンの飛車は始点と x,y,z のいずれか1座標を共有する地点へ動き、始点と終点を対角とする直方体内に他の駒が無いことが条件（暫定。engine3d/include/kadoka/shogi3d/rook_moves.hpp）",
//     "王の隣接マス": "(1,1,1) の盤内の隣接は {1,2}^3 の 7 マス: (2,1,1),(1,2,1),(2,2,1),(1,1,2),(2,1,2),(1,2,2),(2,2,2)",
//     "王手": "(3,1,1) から (1,1,1) へは直方体 x∈[1,3],y=1,z=1 内の (2,1,1) が空なので利く",
//     "利き": {
//       "(3,1,1)": "(2,1,1) を直接、(2,2,1) を直方体 x∈[2,3],y∈[1,2],z=1 が空なので利く",
//       "(1,9,2)": "(1,2,1)・(1,2,2)・(1,1,2)・(2,1,2)・(2,2,2) を直方体（x=1 または z=2 の面）内に駒が無いので利く",
//       "(9,1,1)": "王の逃げ道は増やさない（補助の攻撃駒）"
//     },
//     "王の捕獲": "隣接に後手の飛車は無いので、王は飛車を捕獲できない",
//     "結論": "王手かつ7マスすべてが利きに入り、王は逃げられない。後手の駒は他に無く合駒の手も無いので詰み"
//   }
// }
void test_checkmate() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::White);
    place(pos, 9, 1, 1, PieceType::Rook, Color::White);
    place(pos, 1, 9, 2, PieceType::Rook, Color::White);

    check(in_check(pos, Color::Black), "g: 先手王は王手されているはず");
    check(legal_moves(pos).empty(), "g: 詰みの局面では合法手が無いはず");
    check(is_checkmated(pos), "g: 詰みと判定されるはず");
    check(has_no_legal_moves(pos), "g: 合法手が無いと判定されるはず");

    // 対照: (1,9,2) の飛車を除くと (2,2,2) が利かず、王が逃げられるので詰みではない。
    Position3D not_mate = Position3D::empty();
    place(not_mate, 1, 1, 1, PieceType::King, Color::Black);
    place(not_mate, 3, 1, 1, PieceType::Rook, Color::White);
    place(not_mate, 9, 1, 1, PieceType::Rook, Color::White);
    check(in_check(not_mate, Color::Black), "g: 対照局面でも王手されているはず");
    check(!is_checkmated(not_mate), "g: 対照局面は詰みではないはず");
}

// {
//   "責務": {"contains_drop": "手の一覧に、指定の駒種を指定マスへ打つ手が含まれるかを調べる"},
//   "処理": ["moves を走査し、打ちの手で drop_piece と to が一致するものがあれば true とする"],
//   "引数": {"moves": "手の一覧", "type": "打つ駒種", "sq": "打つマス"},
//   "戻り値": {"found": "一致する打ちの手が1つでもあれば true"},
//   "副作用": "なし"
// }
bool contains_drop(const std::vector<Move3D>& moves, PieceType type, Square3D sq) {
    for (const Move3D& m : moves) {
        if (m.is_drop() && m.drop_piece == type && m.to == sq) {
            return true;
        }
    }
    return false;
}

// {
//   "責務": {"test_pawn_drop_mate": "歩の打ちで後手王を詰ませる手（打ち歩詰め）が合法手から除かれ、詰まない歩打ちは残ることを確認する"},
//   "処理": [
//     "後手王(1,1,1)のみを置く。先手飛車を (2,5,5)・(5,2,5)・(5,5,2) に置く",
//     "先手の持ち駒に歩を1枚加える",
//     "後手王は先手飛車のどれとも座標を1つも共有しないので、打つ前は王手されていないことを確認する",
//     "歩を (1,2,1) に打つと、後手王が歩に王手され、後手の合法手が無いことを apply_move と legal_moves で確認する",
//     "legal_moves に (1,2,1) への歩の打ちが含まれないことを確認する",
//     "同じ局面で歩を (1,3,1) に打つ手は含まれることを確認する（王手にならない対照）"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "根拠": {
//     "後手王の逃げ場": "(1,1,1) の盤内隣接は {1,2}^3 の7マス。a(2,1,1) c(2,2,1) d(1,1,2) e(2,1,2) f(1,2,2) g(2,2,2) と、打たれた歩の (1,2,1) = b",
//     "飛車の利き（規則は rook_moves.cpp の暫定規則: 1座標共有・始点と終点を対角とする直方体が空）": {
//       "(2,5,5)": "x=2 を共有し、直方体 x=2,y∈[1,5],z∈[1,5] は空なので a・c・e・g を攻撃する",
//       "(5,2,5)": "y=2 を共有し、直方体 x∈[1,5],y=2,z∈[1,5] は空なので b・c・f・g を攻撃する（b は歩が居るので、王が b を取った後も攻撃が残る）",
//       "(5,5,2)": "z=2 を共有し、直方体 x∈[1,5],y∈[1,5],z=2 は空なので d・e・f・g を攻撃する"
//     },
//     "王手": "歩(1,2,1)は先手の歩の前進（y 減少）で (1,1,1) を攻撃する",
//     "詰み": "逃げ場 a・c・d・e・f・g は飛車の利きに入り、b は (5,2,5) の利きで取れない。王の隣接は全て利き内なので後手の合法手は無い",
//     "打つ前の王手なし": "後手王(1,1,1)はどの飛車とも座標を共有しないため、打つ前は王手されていない（局面として自然）",
//     "対照": "歩(1,3,1)は (1,2,1) を攻撃するだけで王に届かないので王手ではなく、後手王は逃げ手を持つため詰みではない"
//   }
// }
void test_pawn_drop_mate() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::White);
    place(pos, 2, 5, 5, PieceType::Rook, Color::Black);
    place(pos, 5, 2, 5, PieceType::Rook, Color::Black);
    place(pos, 5, 5, 2, PieceType::Rook, Color::Black);
    check(pos.add_hand(Color::Black, PieceType::Pawn), "pawn: 先手の持ち駒に歩を加えられるはず");

    // 打つ前の局面で後手王は王手されていないはず。
    check(!in_check(pos, Color::White), "pawn: 打つ前に後手王は王手されていないはず");

    // 詰みになる歩打ち (1,2,1) を適用し、後手王の王手と後手の合法手が無いことを確認する。
    const Move3D mate_drop{std::nullopt, Square3D{1, 2, 1}, PieceType::Pawn, false};
    const auto after_mate = kadoka::shogi3d::apply_move(pos, mate_drop);
    check(after_mate.has_value(), "pawn: (1,2,1) への歩打ちは適用できるはず");
    if (after_mate) {
        check(in_check(*after_mate, Color::White), "pawn: 歩(1,2,1)により後手王は王手されているはず");
        check(legal_moves(*after_mate).empty(), "pawn: 後手は合法手を持たない（詰み）はず");
    }

    const std::vector<Move3D> moves = legal_moves(pos);
    check(!contains_drop(moves, PieceType::Pawn, Square3D{1, 2, 1}),
          "pawn: 打ち歩詰めの歩打ち (1,2,1) は合法手に含まれてはならない");

    // 対照: 同じ局面で (1,3,1) への歩打ちは王手ではなく、合法手に含まれるはず。
    check(contains_drop(moves, PieceType::Pawn, Square3D{1, 3, 1}),
          "pawn: 詰まない歩打ち (1,3,1) は合法手に含まれるはず");
}

}  // namespace

int main() {
    test_check_and_escape();
    test_no_kings();
    test_block_or_capture();
    test_is_square_attacked();
    test_king_alone();
    test_checkmate();
    test_pawn_drop_mate();

    if (g_failures != 0) {
        std::fprintf(stderr, "legal_moves_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("legal_moves_test: all passed\n");
    return 0;
}

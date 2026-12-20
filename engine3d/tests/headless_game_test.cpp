// 三次元将棋のヘッドレス対局（play_out）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。

#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::apply_move;
using kadoka::shogi3d::Color;
using kadoka::shogi3d::GameResult;
using kadoka::shogi3d::legal_moves;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PlayResult;
using kadoka::shogi3d::play_out;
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
//   "責務": {"test_no_legal_moves_at_start": "手番側に合法手が無い局面で、対局が手番側の負けになることを確認する（検査a）"},
//   "処理": [
//     "legal_moves の空を先に確認する（先手王(1,1,1)、後手の飛車(3,1,1)・(9,1,1)・(1,9,2)）",
//     "play_out の結果が WhiteWins、plies が 0、moves が空であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_no_legal_moves_at_start() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::White);
    place(pos, 9, 1, 1, PieceType::Rook, Color::White);
    place(pos, 1, 9, 2, PieceType::Rook, Color::White);

    // 前提: 先手の手番で合法手が無いこと。
    check(legal_moves(pos).empty(), "a: 前提として合法手が無いはず");

    const PlayResult result = play_out(pos, 20);
    check(result.result == GameResult::WhiteWins, "a: 先手に合法手が無いので後手の勝ちのはず");
    check(result.plies == 0, "a: 手数は0のはず");
    check(result.moves.empty(), "a: 指し手は空のはず");
}

// {
//   "責務": {"test_king_only_max_plies": "王だけの局面が手数上限まで進み、各手が合法であることを確認する（検査b）"},
//   "処理": [
//     "先手王(5,5,5)、後手王(1,1,1)の局面を用意する",
//     "max_plies=20 で play_out し、結果が MaxPlyReached、plies が 20 であることを確認する",
//     "開始局面から moves を順に apply_move し、各手が has_value になることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_king_only_max_plies() {
    Position3D start = Position3D::empty();
    place(start, 5, 5, 5, PieceType::King, Color::Black);
    place(start, 1, 1, 1, PieceType::King, Color::White);

    const PlayResult result = play_out(start, 20);
    check(result.result == GameResult::MaxPlyReached, "b: 手数上限で打ち切られるはず");
    check(result.plies == 20, "b: 手数は20のはず");

    // 開始局面から指し手を順に再適用し、すべて合法であることを確認する。
    Position3D current = start;
    for (const Move3D& move : result.moves) {
        const std::optional<Position3D> next = apply_move(current, move);
        if (!check(next.has_value(), "b: 指し手が直前の局面で適用できないはず")) {
            return;
        }
        current = *next;
    }
    check(current.ply() == 20, "b: 再適用後の手数は20のはず");
}

// {
//   "責務": {"test_moves_length_matches_plies": "任意の局面で moves の長さと plies が一致することを確認する（検査c）"},
//   "処理": [
//     "王だけの局面、詰み局面、王と駒が混在する局面を用意する",
//     "各局面について複数の上限で play_out し、moves.size() と plies が一致することを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_moves_length_matches_plies() {
    std::vector<Position3D> starts;

    Position3D kings = Position3D::empty();
    place(kings, 5, 5, 5, PieceType::King, Color::Black);
    place(kings, 1, 1, 1, PieceType::King, Color::White);
    starts.push_back(kings);

    Position3D mixed = Position3D::empty();
    place(mixed, 5, 5, 5, PieceType::King, Color::Black);
    place(mixed, 1, 1, 1, PieceType::King, Color::White);
    place(mixed, 5, 5, 4, PieceType::Rook, Color::Black);
    place(mixed, 9, 9, 9, PieceType::Pawn, Color::White);
    starts.push_back(mixed);

    Position3D mate = Position3D::empty();
    place(mate, 1, 1, 1, PieceType::King, Color::Black);
    place(mate, 3, 1, 1, PieceType::Rook, Color::White);
    place(mate, 9, 1, 1, PieceType::Rook, Color::White);
    place(mate, 1, 9, 2, PieceType::Rook, Color::White);
    starts.push_back(mate);

    const int limits[] = {0, 1, 5, 20};
    for (const Position3D& start : starts) {
        for (const int limit : limits) {
            const PlayResult result = play_out(start, limit);
            check(static_cast<int>(result.moves.size()) == result.plies,
                  "c: moves の長さは plies と一致するはず");
            check(result.plies <= limit, "c: 手数は上限を超えないはず");
        }
    }
}

// {
//   "責務": {"test_repetition_draw": "同一局面が4回出る対局が千日手の Draw で終局することを確認する（暫定。Issue #4〜#10で確定）"},
//   "処理": [
//     "王だけの局面（先手王(5,5,5)、後手王(1,1,1)）を先頭の合法手で進める",
//     "手数上限 500 で play_out し、結果が Draw で、手数が上限より小さいことを確認する",
//     "moves の長さと plies が一致することを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {"根拠": "王だけの局面は先頭の合法手の往復で同一局面が4回出るため、手数上限より前に千日手で終局する（暫定の既定値）"}
// }
void test_repetition_draw() {
    Position3D start = Position3D::empty();
    place(start, 5, 5, 5, PieceType::King, Color::Black);
    place(start, 1, 1, 1, PieceType::King, Color::White);

    const PlayResult result = play_out(start, 500);
    check(result.result == GameResult::Draw, "d: 王だけの往復は千日手の Draw になるはず");
    check(result.plies < 500, "d: 手数上限より前に終局するはず");
    check(static_cast<int>(result.moves.size()) == result.plies, "d: moves の長さは plies と一致するはず");
}

}  // namespace

int main() {
    test_no_legal_moves_at_start();
    test_king_only_max_plies();
    test_moves_length_matches_plies();
    test_repetition_draw();

    if (g_failures != 0) {
        std::fprintf(stderr, "headless_game_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("headless_game_test: all passed\n");
    return 0;
}

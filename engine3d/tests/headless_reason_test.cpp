// 三次元将棋のヘッドレス対局（play_out）の理由コードを確認するテストです。
// 詰み・千日手（連続王手の負けを含む）・上限手数の各 GameResult が、最小の入力で返ることを確認します。
// 投了・timeout・安全停止は GameResult に値が無いため、このテストの対象外です（報告に記録）。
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
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::PlayResult;
using kadoka::shogi3d::play_out;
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
//   "責務": {"replay_is_legal": "開始局面から指し手の列を順に適用し、すべて合法で、最後の局面が詰みでないことを確認する"},
//   "処理": [
//     "start から moves を順に apply_move し、nullopt が出たら失敗とする",
//     "最後の局面で手番側の合法手が1つ以上あることを確認する（詰みで終わっていないこと）"
//   ],
//   "引数": {
//     "start": "開始局面",
//     "moves": "再適用する指し手の列"
//   },
//   "戻り値": {"ok": "すべて合法で、最後の局面に合法手が残っていれば true"},
//   "副作用": "失敗時は g_failures を増やす"
// }
bool replay_is_legal(const Position3D& start, const std::vector<Move3D>& moves) {
    Position3D current = start;
    for (const Move3D& move : moves) {
        const std::optional<Position3D> next = apply_move(current, move);
        if (!check(next.has_value(), "指し手が直前の局面で適用できないはず")) {
            return false;
        }
        current = *next;
    }
    return check(!legal_moves(current).empty(), "最後の局面は詰みで終わっていないはず（連続王手の負けの前提）");
}

// {
//   "責務": {"test_mated_white_at_start": "後手に合法手が無い局面で、対局が後手の負け（BlackWins）になることを確認する（詰み・後手側）"},
//   "処理": [
//     "後手王(1,1,1)、先手の飛車(3,1,1)・(9,1,1)・(1,9,2)を置き、後手の手番にする",
//     "前提として後手の合法手が無いことを確認する",
//     "play_out の結果が BlackWins、plies が 0、moves が空であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_mated_white_at_start() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::White);
    place(pos, 3, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 9, 1, 1, PieceType::Rook, Color::Black);
    place(pos, 1, 9, 2, PieceType::Rook, Color::Black);
    pos.set_side_to_move(Color::White);

    check(legal_moves(pos).empty(), "詰み(後手): 前提として合法手が無いはず");

    const PlayResult result = play_out(pos, 20);
    check(result.result == GameResult::BlackWins, "詰み(後手): 後手に合法手が無いので先手の勝ちのはず");
    check(result.plies == 0, "詰み(後手): 手数は0のはず");
    check(result.moves.empty(), "詰み(後手): 指し手は空のはず");
}

// {
//   "責務": {"test_mated_black_beats_max_plies": "詰みの局面は手数上限が0でも、上限手数ではなく詰みとして終局することを確認する（判定順の確認）"},
//   "処理": [
//     "先手に合法手が無い局面（先手王(1,1,1)、後手の飛車3枚）を用意する",
//     "max_plies=0 で play_out し、結果が WhiteWins で、MaxPlyReached ではないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {"判定順": "合法手の有無 → 千日手 → 手数上限。詰みは上限到達より先に判定される"}
// }
void test_mated_black_beats_max_plies() {
    Position3D pos = Position3D::empty();
    place(pos, 1, 1, 1, PieceType::King, Color::Black);
    place(pos, 3, 1, 1, PieceType::Rook, Color::White);
    place(pos, 9, 1, 1, PieceType::Rook, Color::White);
    place(pos, 1, 9, 2, PieceType::Rook, Color::White);

    const PlayResult result = play_out(pos, 0);
    check(result.result == GameResult::WhiteWins, "詰み優先: 上限0でも詰みとして後手の勝ちのはず");
    check(result.result != GameResult::MaxPlyReached, "詰み優先: 上限到達の理由にはならないはず");
    check(result.plies == 0, "詰み優先: 手数は0のはず");
}

// {
//   "責務": {"test_max_plies_zero": "合法手がある局面で上限手数が0なら、手を指さずに MaxPlyReached で終わることを確認する（上限手数）"},
//   "処理": [
//     "王だけの局面（先手王(5,5,5)、後手王(1,1,1)）を用意する",
//     "max_plies=0 で play_out し、結果が MaxPlyReached、plies が 0、moves が空であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_max_plies_zero() {
    Position3D start = Position3D::empty();
    place(start, 5, 5, 5, PieceType::King, Color::Black);
    place(start, 1, 1, 1, PieceType::King, Color::White);

    const PlayResult result = play_out(start, 0);
    check(result.result == GameResult::MaxPlyReached, "上限0: MaxPlyReached で終わるはず");
    check(result.plies == 0, "上限0: 手数は0のはず");
    check(result.moves.empty(), "上限0: 指し手は空のはず");
}

// {
//   "責務": {"test_perpetual_check_loss_white": "後手が連続王手をかけ続けた千日手が、後手の負け（BlackWins）として返ることを確認する（千日手・連続王手・後手側）"},
//   "処理": [
//     "先手王(3,6,2)、後手の飛車(3,4,7)・(7,2,9)を置き、先手の手番にする",
//     "上限 200 で play_out し、結果が BlackWins、plies が 17 であることを確認する",
//     "指し手を再適用し、最後の局面が詰みではないこと（千日手で終わったこと）を確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {
//     "根拠": "探索で見つけた最小の局面（駒を減らしても結果が変わらない形）",
//     "暫定": "連続王手の負けの既定値は暫定（Issue #4〜#10で確定）"
//   }
// }
void test_perpetual_check_loss_white() {
    Position3D start = Position3D::empty();
    place(start, 3, 6, 2, PieceType::King, Color::Black);
    place(start, 3, 4, 7, PieceType::Rook, Color::White);
    place(start, 7, 2, 9, PieceType::Rook, Color::White);

    const PlayResult result = play_out(start, 200);
    check(result.result == GameResult::BlackWins, "連続王手(後手): 後手の連続王手の負けで先手の勝ちのはず");
    check(result.plies == 17, "連続王手(後手): 手数は17のはず");
    check(static_cast<int>(result.moves.size()) == result.plies, "連続王手(後手): moves の長さは plies と一致するはず");
    replay_is_legal(start, result.moves);
}

// {
//   "責務": {"test_perpetual_check_loss_black": "先手が連続王手をかけ続けた千日手が、先手の負け（WhiteWins）として返ることを確認する（千日手・連続王手・先手側）"},
//   "処理": [
//     "後手王(3,6,2)、先手の飛車(3,4,7)・(7,2,9)を置き、後手の手番にする",
//     "上限 200 で play_out し、結果が WhiteWins、plies が 17 であることを確認する",
//     "指し手を再適用し、最後の局面が詰みではないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {"根拠": "test_perpetual_check_loss_white の局面で色を入れ替えたもの（探索で確認）"}
// }
void test_perpetual_check_loss_black() {
    Position3D start = Position3D::empty();
    place(start, 3, 6, 2, PieceType::King, Color::White);
    place(start, 3, 4, 7, PieceType::Rook, Color::Black);
    place(start, 7, 2, 9, PieceType::Rook, Color::Black);
    start.set_side_to_move(Color::White);

    const PlayResult result = play_out(start, 200);
    check(result.result == GameResult::WhiteWins, "連続王手(先手): 先手の連続王手の負けで後手の勝ちのはず");
    check(result.plies == 17, "連続王手(先手): 手数は17のはず");
    replay_is_legal(start, result.moves);
}

// {
//   "責務": {"test_perpetual_check_limit_boundary": "連続王手の千日手が手数上限と重なる時、千日手が優先されることと、上限が1手手前なら上限で終わることを確認する（判定順）"},
//   "処理": [
//     "連続王手の局面（test_perpetual_check_loss_white と同じ）を用意する",
//     "上限 17 で play_out し、結果が BlackWins、plies が 17 であることを確認する（千日手が上限より先に判定される）",
//     "上限 16 で play_out し、結果が MaxPlyReached、plies が 16 であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす",
//   "補足": {"判定順": "千日手の判定（4回目の出現）は手数上限の判定より前に行われる"}
// }
void test_perpetual_check_limit_boundary() {
    Position3D start = Position3D::empty();
    place(start, 3, 6, 2, PieceType::King, Color::Black);
    place(start, 3, 4, 7, PieceType::Rook, Color::White);
    place(start, 7, 2, 9, PieceType::Rook, Color::White);

    const PlayResult at_17 = play_out(start, 17);
    check(at_17.result == GameResult::BlackWins, "境界17: 千日手が上限より先に判定されるはず");
    check(at_17.plies == 17, "境界17: 手数は17のはず");

    const PlayResult at_16 = play_out(start, 16);
    check(at_16.result == GameResult::MaxPlyReached, "境界16: 千日手の前に上限で終わるはず");
    check(at_16.plies == 16, "境界16: 手数は16のはず");
}

// {
//   "責務": {"test_draw_repetition_is_not_mate": "王だけの千日手（Draw）が、詰みや上限手数のどちらとも区別された結果になることを確認する（千日手・Draw）"},
//   "処理": [
//     "王だけの局面（先手王(5,5,5)、後手王(1,1,1)）を用意する",
//     "上限 500 で play_out し、結果が Draw で、MaxPlyReached でも BlackWins/WhiteWins でもないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_draw_repetition_is_not_mate() {
    Position3D start = Position3D::empty();
    place(start, 5, 5, 5, PieceType::King, Color::Black);
    place(start, 1, 1, 1, PieceType::King, Color::White);

    const PlayResult result = play_out(start, 500);
    check(result.result == GameResult::Draw, "千日手(Draw): 王だけの往復は Draw で終わるはず");
    check(result.result != GameResult::MaxPlyReached, "千日手(Draw): 上限到達とは区別されるはず");
    check(result.result != GameResult::BlackWins && result.result != GameResult::WhiteWins,
          "千日手(Draw): 勝敗とは区別されるはず");
}

}  // namespace

int main() {
    test_mated_white_at_start();
    test_mated_black_beats_max_plies();
    test_max_plies_zero();
    test_perpetual_check_loss_white();
    test_perpetual_check_loss_black();
    test_perpetual_check_limit_boundary();
    test_draw_repetition_is_not_mate();

    if (g_failures != 0) {
        std::fprintf(stderr, "headless_reason_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("headless_reason_test: all passed\n");
    return 0;
}

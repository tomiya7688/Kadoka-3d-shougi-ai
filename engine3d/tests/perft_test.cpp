// 初期局面からの perft（深さごとの合法手数）を固定するテストです。
// 深さ 1 は駒種ごとの内訳も手で検算した値として固定します。
// 深さ 2 は外しています。理由は、Debug の ctest で深さ 2 の計算が約 187 秒かかり、60 秒以内の上限を満たさないためです（Release では約 22 秒）。
// 深さ 2 の値 179776 は手での全件検算が難しいため、固定せず doc/roadmap/UPSTREAM_PARITY.md に計測値として記録します。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。

#include <array>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::legal_moves;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::PieceType;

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
//   "責務": {"type_index": "駒種を内訳配列の添字へ変換する"},
//   "処理": ["Pawn・Lance・Knight・Silver・Gold・King・Rook・Bishop を 0..7 へ対応付ける", "それ以外は -1 を返す"],
//   "引数": {"type": "駒種"},
//   "戻り値": {"index": "内訳配列の添字。対象外なら -1"},
//   "副作用": "なし"
// }
int type_index(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
            return 0;
        case PieceType::Lance:
            return 1;
        case PieceType::Knight:
            return 2;
        case PieceType::Silver:
            return 3;
        case PieceType::Gold:
            return 4;
        case PieceType::King:
            return 5;
        case PieceType::Rook:
            return 6;
        case PieceType::Bishop:
            return 7;
        default:
            return -1;
    }
}

// {
//   "責務": {"count_by_piece": "合法手を、移動元の駒種ごとの件数へ分けて数える"},
//   "処理": [
//     "各手の移動元マスの駒を局面から取得する",
//     "駒打ちの手（移動元なし）は対象外として数えない",
//     "駒種ごとの添字へ件数を加える"
//   ],
//   "引数": {"pos": "手番を持つ初期局面", "moves": "pos の合法手一覧"},
//   "戻り値": {"counts": "駒種ごとの移動手の件数（添字は type_index）"},
//   "副作用": "なし"
// }
std::array<int, 8> count_by_piece(const Position3D& pos, const std::vector<Move3D>& moves) {
    std::array<int, 8> counts{};
    for (const Move3D& m : moves) {
        // 駒打ちは初期局面では発生しないが、念のため対象から外す。
        if (!m.from) {
            continue;
        }
        const auto piece = pos.piece_at(*m.from);
        if (!piece) {
            continue;
        }
        const int index = type_index(piece->type);
        if (index >= 0) {
            ++counts[static_cast<std::size_t>(index)];
        }
    }
    return counts;
}

// {
//   "責務": {"test_perft_depth1": "初期局面の深さ 1 の合法手数と駒種ごとの内訳が、手による検算値と一致することを確認する"},
//   "処理": [
//     "make_initial_position で初期局面を作り、legal_moves の件数が 424 であることを確認する",
//     "駒種ごとの内訳が 歩81・香32・桂0・銀88・金72・玉9・飛66・角76 であることを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "なし（失敗は g_failures に記録）"},
//   "副作用": "失敗時に g_failures を増やす",
//   "補足": {
//     "検算の根拠": [
//       "歩: y=7 の全81マスが各1歩前進（y=6 は空）",
//       "香: 外周81マスのうち外周の32本が y=8 へ1マス進み、その先は自歩で止まる",
//       "桂: 前方2段先は y=7 の自歩のみで、移動先が無い（0）",
//       "銀: 前方9マスのうち y=8 の内側 3..7 の空きマスのみ。計88",
//       "金: 8枚とも前方9マスが y=8 の内側の空きマス。後方・同層は自駒で0。計72",
//       "玉: 前方9マスのうち y=8 の内側 4..6 の9マスのみ。王手は受けない。計9",
//       "飛・角: y=8 層の中だけを動く（y=7 の自歩が遮蔽するため上下への移動は無い）。飛66・角76",
//       "以上の合計は 81+32+0+88+72+9+66+76 = 424"
//     ]
//   }
// }
void test_perft_depth1() {
    const Position3D pos = make_initial_position();
    const std::vector<Move3D> moves = legal_moves(pos);

    // 合計件数の固定値。
    check(moves.size() == 424, "perft 深さ1: 初期局面の合法手数は 424 のはず");

    // 駒種ごとの内訳の固定値。添字は type_index の順（歩・香・桂・銀・金・玉・飛・角）。
    const std::array<int, 8> expected = {81, 32, 0, 88, 72, 9, 66, 76};
    const std::array<int, 8> actual = count_by_piece(pos, moves);
    const char* names[8] = {"歩", "香", "桂", "銀", "金", "玉", "飛", "角"};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (actual[i] != expected[i]) {
            std::fprintf(stderr, "FAIL: perft 深さ1: %s の件数 %d（期待 %d）\n", names[i], actual[i], expected[i]);
            ++g_failures;
        }
    }
}

}  // namespace

int main() {
    test_perft_depth1();

    if (g_failures != 0) {
        std::fprintf(stderr, "perft_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("perft_test: all passed\n");
    return 0;
}

// 初期局面からの perft 深さ 2 を検査するプログラムです。
// Debug の ctest には入れず、CI の Release ジョブで実行します。
// 期待値 179776 は、深さ 1 の合法手数 424 の 2 乗から来ています。
// 根拠は、第 1 手ごとの第 2 手件数が全て 424 になることです（424 × 424 = 179776）。
// 一致すれば 0、不一致があれば 1 で終了します。標準ライブラリのみを使います。

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::apply_move;
using kadoka::shogi3d::legal_moves;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Position3D;

// 深さ 2 の期待値です。深さ 1 の 424 の 2 乗に一致します。
constexpr std::uint64_t kExpectedDepth2 = 179776;

// 初期局面の深さ 1 の合法手数です。第 1 手ごとの第 2 手件数もこの値になります。
constexpr std::size_t kExpectedDepth1 = 424;

// {
//   "責務": {"Depth2Result": "深さ 2 の検査結果を保持する"},
//   "処理": ["合計件数と、第 2 手件数が期待値と一致しなかった第 1 手の数を持つ"],
//   "フィールド": {
//     "total": "深さ 2 の合法手数の合計",
//     "depth1_count": "初期局面の合法手数",
//     "mismatched_first_moves": "第 2 手件数が 424 でなかった第 1 手の数（適用不可の手を含む）"
//   },
//   "副作用": "なし"
// }
struct Depth2Result {
    std::uint64_t total = 0;
    std::size_t depth1_count = 0;
    std::size_t mismatched_first_moves = 0;
};

// {
//   "責務": {"count_depth2": "初期局面から深さ 2 の合法手数を数え、第 1 手ごとの検算結果を返す"},
//   "処理": [
//     "初期局面の合法手を列挙し、件数を depth1_count に記録する",
//     "各第 1 手を apply_move で適用し、局面の合法手数を第 2 手件数として加える",
//     "第 2 手件数が 424 でない手、または適用できない手を mismatched_first_moves に数える"
//   ],
//   "引数": {"root": "手番を持つ初期局面"},
//   "戻り値": {"result": "合計件数と検算結果"},
//   "副作用": "なし"
// }
Depth2Result count_depth2(const Position3D& root) {
    Depth2Result result;
    const std::vector<Move3D> first_moves = legal_moves(root);
    result.depth1_count = first_moves.size();

    for (const Move3D& move : first_moves) {
        // 第 1 手を適用できない場合は検算不一致として数える。
        const std::optional<Position3D> after = apply_move(root, move);
        if (!after) {
            ++result.mismatched_first_moves;
            continue;
        }
        const std::size_t second_count = legal_moves(*after).size();
        result.total += second_count;
        if (second_count != kExpectedDepth1) {
            ++result.mismatched_first_moves;
        }
    }
    return result;
}

}  // namespace

// {
//   "責務": {"main": "深さ 2 の perft を実行し、期待値と一致するかを終了コードで返す"},
//   "処理": [
//     "初期局面から深さ 2 を数え、経過時間を測る",
//     "深さ 1 件数、第 1 手ごとの検算不一致、合計を標準出力へ表示する",
//     "合計が 179776 で、検算不一致が 0 件なら 0 を返す。それ以外は 1 を返す"
//   ],
//   "引数": {},
//   "戻り値": {"exit_code": "一致なら 0、不一致なら 1"},
//   "副作用": "標準出力へ結果と経過時間を表示する"
// }
int main() {
    const auto start = std::chrono::steady_clock::now();
    const Depth2Result result = count_depth2(make_initial_position());
    const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    std::printf("perft depth2: total=%llu expected=%llu depth1=%zu mismatched_first_moves=%zu elapsed=%.2fs\n",
                static_cast<unsigned long long>(result.total),
                static_cast<unsigned long long>(kExpectedDepth2),
                result.depth1_count,
                result.mismatched_first_moves,
                elapsed);

    const bool ok = result.depth1_count == kExpectedDepth1 &&
                    result.mismatched_first_moves == 0 &&
                    result.total == kExpectedDepth2;
    if (!ok) {
        std::fprintf(stderr, "FAIL: perft 深さ2 が期待値と一致しません\n");
        return 1;
    }
    std::printf("perft depth2: all passed\n");
    return 0;
}

// 三次元将棋の位置ハッシュ（Zobrist 方式）の実装です。
// 乱数は splitmix64 を固定 seed で回して作るため、ビルドや実行によらず同じ値になります。

#include "kadoka/shogi3d/position_hash.hpp"

#include <array>
#include <cstddef>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// 乱数の固定 seed です。変えると位置ハッシュの値が全て変わります。
constexpr std::uint64_t kZobristSeed = 0x3D5A17C0FFEE2024ULL;

// 駒種の表で使う種類数です（PieceType の 1..14 を 0..13 に詰めて使います）。
constexpr std::size_t kPieceKinds = 14;

// 盤面用の乱数表の要素数です（マス × 手番 × 駒種）。
constexpr std::size_t kBoardKeyCount = kSquareCount * 2 * kPieceKinds;

// {
//   "責務": {"splitmix64": "64 ビット値を攪拌して乱数らしい値にする"},
//   "処理": ["加算定数を足し、シフトと乗算で各ビットを混ぜる"],
//   "引数": {"x": "攪拌する値"},
//   "戻り値": {"value": "攪拌後の値"}
// }
constexpr std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// {
//   "責務": {"build_board_keys": "盤面用の乱数表を固定 seed から順に生成する"},
//   "処理": [
//     "状態を seed から始め、要素ごとに加算して splitmix64 で攪拌した値を入れる",
//     "並びは [マス添字][手番][駒種] の順で、常に同じ値になる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"keys": "盤面用の乱数表"}
// }
constexpr std::array<std::uint64_t, kBoardKeyCount> build_board_keys() {
    std::array<std::uint64_t, kBoardKeyCount> keys{};
    std::uint64_t state = kZobristSeed;
    for (std::size_t i = 0; i < kBoardKeyCount; ++i) {
        state += 0x9E3779B97F4A7C15ULL;
        keys[i] = splitmix64(state);
    }
    return keys;
}

// 盤面用の乱数表です。コンパイル時に固定 seed から作ります。
constexpr std::array<std::uint64_t, kBoardKeyCount> kBoardKeys = build_board_keys();

// {
//   "責務": {"board_key": "マス・手番・駒種に対応する盤面用の乱数を返す"},
//   "処理": ["[マス添字][手番][駒種 - 1] の位置を kBoardKeys から読む"],
//   "引数": {
//     "index": "マスの添字（0..728）",
//     "color": "駒の手番",
//     "type": "駒種（None 以外）"
//   },
//   "戻り値": {"key": "対応する乱数"}
// }
constexpr std::uint64_t board_key(std::size_t index, Color color, PieceType type) {
    const std::size_t kind = static_cast<std::size_t>(type) - 1;
    const std::size_t side = static_cast<std::size_t>(color);
    return kBoardKeys[(index * 2 + side) * kPieceKinds + kind];
}

// {
//   "責務": {"hand_key": "手番・駒種・枚数 k に対応する持ち駒用の乱数を返す"},
//   "処理": [
//     "手番・駒種・枚数を一意な 64 ビット値にまとめる",
//     "固定 seed を混ぜて splitmix64 で攪拌する",
//     "枚数に上限を設けないため、表ではなく関数で求める"
//   ],
//   "引数": {
//     "color": "持ち駒を持つ手番",
//     "type": "駒種（Pawn..Rook）",
//     "count": "持ち駒の枚数 k（1 以上）"
//   },
//   "戻り値": {"key": "対応する乱数"}
// }
constexpr std::uint64_t hand_key(Color color, PieceType type, int count) {
    const std::uint64_t tag = (static_cast<std::uint64_t>(color) << 48) |
                              (static_cast<std::uint64_t>(type) << 32) |
                              static_cast<std::uint64_t>(count);
    return splitmix64(kZobristSeed ^ splitmix64(tag + 0x5A17ULL));
}

// {
//   "責務": {"side_key": "後手番のときに XOR する手番用の乱数を返す"},
//   "処理": ["固定 seed から一意な値を攪拌して返す"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"key": "手番用の乱数"}
// }
constexpr std::uint64_t side_key() {
    return splitmix64(kZobristSeed ^ splitmix64(0x51DEULL));
}

}  // namespace

// {
//   "責務": {"position_hash": "局面の盤面・持ち駒・手番から 64 ビットの位置ハッシュを求める"},
//   "処理": [
//     "盤の全マスを走査し、駒があれば board_key を XOR する",
//     "手番ごと・駒種（Pawn..Rook）ごとに、枚数 1..n の hand_key を順に XOR する",
//     "手番が White なら side_key を XOR する"
//   ],
//   "引数": {"pos": "ハッシュを求める局面"},
//   "戻り値": {"hash": "局面の 64 ビット位置ハッシュ"},
//   "補足": {"空の局面": "駒も持ち駒もなく手番 Black の局面は 0 になる"}
// }
std::uint64_t position_hash(const Position3D& pos) {
    std::uint64_t hash = 0;

    // 盤面の各マスの駒を XOR する。空マスは寄与しない。
    const Board3D& board = pos.board();
    for (std::size_t i = 0; i < kSquareCount; ++i) {
        const Piece& piece = board[i];
        if (piece.empty()) {
            continue;
        }
        hash ^= board_key(i, piece.color, piece.type);
    }

    // 持ち駒は枚数 1..n の乱数を順に XOR し、枚数に応じた値にする。
    for (Color color : {Color::Black, Color::White}) {
        for (int t = static_cast<int>(PieceType::Pawn); t <= static_cast<int>(PieceType::Rook); ++t) {
            const PieceType type = static_cast<PieceType>(t);
            const int count = pos.hand_count(color, type);
            for (int k = 1; k <= count; ++k) {
                hash ^= hand_key(color, type, k);
            }
        }
    }

    // 手番が後手なら手番用の乱数を XOR する。
    if (pos.side_to_move() == Color::White) {
        hash ^= side_key();
    }

    return hash;
}

}  // namespace kadoka::shogi3d

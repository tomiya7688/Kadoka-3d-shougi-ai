// 三次元将棋の角行の移動先候補を求める翻訳単位です。
// 幾何条件は仕様書の「角行」に従い、遮蔽は暫定の軸平行直方体判定を使います（Issue #4〜#10で確定予定）。

#include "kadoka/shogi3d/bishop_moves.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"is_bishop_offset": "差分が角行の幾何条件（絶対値の最大が2成分以上で同値、かつ零でない）を満たすかを判定する"},
//   "処理": [
//     "各成分の絶対値を求め、最大値 m を得る",
//     "m が 0 なら（始点自身）不可とする",
//     "絶対値が m に等しい成分が2つ以上あれば true を返す"
//   ],
//   "引数": {"dx": "x 方向の差", "dy": "y 方向の差", "dz": "z 方向の差"},
//   "戻り値": {"ok": "角行の幾何条件を満たせば true"}
// }
bool is_bishop_offset(int dx, int dy, int dz) {
    const int ax = std::abs(dx);
    const int ay = std::abs(dy);
    const int az = std::abs(dz);
    const int m = std::max({ax, ay, az});
    if (m == 0) {
        return false;
    }
    int equal_count = 0;
    if (ax == m) {
        ++equal_count;
    }
    if (ay == m) {
        ++equal_count;
    }
    if (az == m) {
        ++equal_count;
    }
    return equal_count >= 2;
}

// {
//   "責務": {"is_blocked_by_box": "始点と終点を対角とする軸平行直方体の内部（始点・終点を除く）に駒があるかを判定する"},
//   "処理": [
//     "各軸の最小値と最大値から境界を含む直方体の範囲を求める",
//     "範囲内の全マスを走査し、始点・終点以外で駒がある（空でない）マスがあれば true を返す"
//   ],
//   "引数": {
//     "board": "現在の盤面",
//     "from": "始点（盤内であること）",
//     "to": "終点（盤内であること）"
//   },
//   "戻り値": {"blocked": "途中に駒があれば true"},
//   "補足": {"暫定": "仕様書の45度長方形方式の代わりに用いる暫定判定。確定後に置き換える（Issue #4〜#10）"}
// }
bool is_blocked_by_box(const Board3D& board, Square3D from, Square3D to) {
    const int x_lo = std::min<int>(from.x, to.x);
    const int x_hi = std::max<int>(from.x, to.x);
    const int y_lo = std::min<int>(from.y, to.y);
    const int y_hi = std::max<int>(from.y, to.y);
    const int z_lo = std::min<int>(from.z, to.z);
    const int z_hi = std::max<int>(from.z, to.z);

    for (int z = z_lo; z <= z_hi; ++z) {
        for (int y = y_lo; y <= y_hi; ++y) {
            for (int x = x_lo; x <= x_hi; ++x) {
                const Square3D sq{static_cast<std::uint8_t>(x),
                                   static_cast<std::uint8_t>(y),
                                   static_cast<std::uint8_t>(z)};
                // 始点と終点は遮蔽の対象外とする。
                if (sq == from || sq == to) {
                    continue;
                }
                if (!board[square_index(sq)].empty()) {
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

// {
//   "責務": {"bishop_destinations": "角行が from から到達しうる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外なら空を返す",
//     "盤内の全地点を添字の昇順に走査する",
//     "始点自身と幾何条件を満たさない地点を除外する",
//     "暫定の直方体判定で遮蔽される地点を除外する",
//     "終点の駒が味方なら除外し、空または敵駒なら候補に含める"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "角行を動かす手番",
//     "from": "角行の移動元"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。順序は添字の昇順"},
//   "補足": {"暫定": "遮蔽判定は軸平行直方体。Issue #4〜#10で45度長方形方式に確定する予定"}
// }
std::vector<Square3D> bishop_destinations(const Board3D& board, Color mover, Square3D from) {
    std::vector<Square3D> result;
    if (!from.valid()) {
        return result;
    }

    for (std::size_t index = 0; index < kSquareCount; ++index) {
        const Square3D to = square_from_index(static_cast<std::uint16_t>(index));
        if (to == from) {
            continue;
        }

        const int dx = static_cast<int>(to.x) - static_cast<int>(from.x);
        const int dy = static_cast<int>(to.y) - static_cast<int>(from.y);
        const int dz = static_cast<int>(to.z) - static_cast<int>(from.z);
        if (!is_bishop_offset(dx, dy, dz)) {
            continue;
        }

        // 暫定の遮蔽判定。Issue #4〜#10で確定する。
        if (is_blocked_by_box(board, from, to)) {
            continue;
        }

        // 終点の駒が味方なら移動できない。空または敵駒なら候補に含める（敵駒は捕獲）。
        const Piece& target = board[index];
        if (!target.empty() && target.color == mover) {
            continue;
        }

        result.push_back(to);
    }

    return result;
}

}  // namespace kadoka::shogi3d

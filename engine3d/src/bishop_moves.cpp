// 三次元将棋の角行の移動先候補を求める翻訳単位です。
// 幾何条件は仕様書の「角行」に従い、遮蔽は公式サイトの現行仕様（関数 Oi の移植）による遮蔽集合を使います（Issue #4〜#10）。

#include "kadoka/shogi3d/bishop_moves.hpp"

#include <algorithm>
#include <array>
#include <bitset>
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
//   "責務": {"sign_of": "0 でない整数の符号（+1 または -1）を返す"},
//   "処理": ["v が正なら 1、それ以外（負）なら -1 を返す"],
//   "引数": {"v": "符号を求める 0 でない整数"},
//   "戻り値": {"sign": "+1 または -1"},
//   "補足": {"0の扱い": "呼び出し側は差が 0 でない軸だけを渡すこと"}
// }
int sign_of(int v) {
    return v > 0 ? 1 : -1;
}

// {
//   "責務": {"collect_bishop_blocking_squares": "角行の移動 from→to の遮蔽集合を、呼び出し側の出力先 result に詰めて求める"},
//   "処理": [
//     "result を空にして、容量は再利用する",
//     "各軸の差 d = to - from を求め、絶対値の最大 n を得る。n が 0 なら空集合のまま戻る",
//     "平面ペア (x,y,z)、(x,z,y)、(y,z,x) の順に、(o,s,c) の |d[o]| と |d[s]| が n に等しいものだけを見る",
//     "l = 1..n について、c 軸の範囲 lo..hi（from と to の間を l 以内に広げた範囲）を求める",
//     "c 軸の値 dc を lo..hi で走査し、p[o] = from[o] + sign(d[o])*l、p[s] = from[s] + sign(d[s])*l、p[c] = dc とする",
//     "p が to と一致せず盤内なら、729 ビットの bitset で重複を判定し、未追加のマスだけを追加する"
//   ],
//   "引数": {
//     "from": "始点（盤内であること）",
//     "to": "終点（盤内であること）",
//     "result": "遮蔽集合の出力先。呼び出し前の内容は破棄される"
//   },
//   "戻り値": {"なし": "戻り値はない。結果は result に入る"},
//   "副作用": {"result": "内容が遮蔽集合で置き換わる。容量は増えることがあるが、呼び出しごとの確保は減らせる"},
//   "補足": {
//     "重複判定": "std::find による O(k²) の線形探索をやめ、添字に対応する bitset で O(1) に判定する",
//     "由来": "公式サイトの現行仕様の関数 Oi を移植したもの。平面ペアの順序は (x,y,z)、(x,z,y)、(y,z,x)"
//   }
// }
void collect_bishop_blocking_squares(Square3D from, Square3D to, std::vector<Square3D>& result) {
    result.clear();
    const std::array<int, 3> f{from.x, from.y, from.z};
    const std::array<int, 3> t{to.x, to.y, to.z};

    std::array<int, 3> d{};
    int n = 0;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        d[axis] = t[axis] - f[axis];
        n = std::max(n, std::abs(d[axis]));
    }
    if (n == 0) {
        return;
    }

    // 重複判定用。添字 0..728 に対応するビットが立っていれば追加済みとする。
    std::bitset<kSquareCount> seen;

    // 平面ペア (o, s, c) の並び。o と s の差が絶対値 n の軸、c が残りの軸。
    constexpr std::array<std::array<std::size_t, 3>, 3> kPlanePairs{{
        {0, 1, 2},
        {0, 2, 1},
        {1, 2, 0},
    }};

    for (const auto& pair : kPlanePairs) {
        const std::size_t o = pair[0];
        const std::size_t s = pair[1];
        const std::size_t c = pair[2];
        if (std::abs(d[o]) != n || std::abs(d[s]) != n) {
            continue;
        }

        for (int l = 1; l <= n; ++l) {
            // c 軸は from と to の間を、from から l 以内に限った範囲とする。
            const int lo = std::max(std::min(f[c], t[c]), f[c] - l);
            const int hi = std::min(std::max(f[c], t[c]), f[c] + l);
            for (int dc = lo; dc <= hi; ++dc) {
                std::array<int, 3> p{};
                p[o] = f[o] + sign_of(d[o]) * l;
                p[s] = f[s] + sign_of(d[s]) * l;
                p[c] = dc;

                // 終点自身は遮蔽集合に含めない。
                if (p == t) {
                    continue;
                }
                // 念のための盤内判定（座標は 1..9）。
                bool in_board = true;
                for (int v : p) {
                    if (v < 1 || v > 9) {
                        in_board = false;
                    }
                }
                if (!in_board) {
                    continue;
                }

                const Square3D sq{static_cast<std::uint8_t>(p[0]),
                                  static_cast<std::uint8_t>(p[1]),
                                  static_cast<std::uint8_t>(p[2])};
                // 重複を除いて追加する。
                const std::size_t index = square_index(sq);
                if (!seen.test(index)) {
                    seen.set(index);
                    result.push_back(sq);
                }
            }
        }
    }
}

// {
//   "責務": {"is_blocked_by_bishop_path": "角行の移動 from→to の遮蔽集合のいずれかのマスに駒があるかを判定する"},
//   "処理": [
//     "collect_bishop_blocking_squares で遮蔽集合を buffer に求める（buffer の容量は呼び出し側で再利用される）",
//     "集合の各マスについて盤面に駒（空でない）があれば true を返す",
//     "集合が空、または全マスが空なら false を返す"
//   ],
//   "引数": {
//     "board": "現在の盤面",
//     "from": "始点（盤内であること）",
//     "to": "終点（盤内であること）",
//     "buffer": "遮蔽集合の作業領域。呼び出しのたびに内容が書き換わる"
//   },
//   "戻り値": {"blocked": "遮蔽集合に駒が1つでもあれば true"},
//   "副作用": {"buffer": "遮蔽集合で内容が置き換わる"},
//   "補足": {"終点の駒": "終点は遮蔽集合に含まれないため、終点の敵駒（捕獲）は遮蔽として扱わない"}
// }
bool is_blocked_by_bishop_path(const Board3D& board, Square3D from, Square3D to,
                               std::vector<Square3D>& buffer) {
    collect_bishop_blocking_squares(from, to, buffer);
    for (const Square3D& sq : buffer) {
        if (!board[square_index(sq)].empty()) {
            return true;
        }
    }
    return false;
}

}  // namespace

// {
//   "責務": {"bishop_blocking_squares": "角行の移動 from→to で遮蔽に使われるマスの集合を公式仕様（関数 Oi）どおりに求める"},
//   "処理": [
//     "空の結果を用意し、collect_bishop_blocking_squares で遮蔽集合を求める",
//     "各軸の差 d = to - from を求め、絶対値の最大 n を得る。n が 0 なら空集合を返す",
//     "平面ペア (x,y,z)、(x,z,y)、(y,z,x) の順に、(o,s,c) の |d[o]| と |d[s]| が n に等しいものだけを見る",
//     "l = 1..n について、c 軸の範囲 lo..hi（from と to の間を l 以内に広げた範囲）を求める",
//     "c 軸の値 dc を lo..hi で走査し、p が to と一致せず盤内なら、重複を除いて集合に追加する"
//   ],
//   "引数": {
//     "from": "始点（盤内であること）",
//     "to": "終点（盤内であること）"
//   },
//   "戻り値": {"squares": "遮蔽集合。重複なし。始点と終点は含まない。差が角行の形でなければ空"},
//   "補足": {"由来": "公式サイトの現行仕様の関数 Oi を移植したもの。平面ペアの順序は (x,y,z)、(x,z,y)、(y,z,x)"}
// }
std::vector<Square3D> bishop_blocking_squares(Square3D from, Square3D to) {
    std::vector<Square3D> result;
    collect_bishop_blocking_squares(from, to, result);
    return result;
}

// {
//   "責務": {"bishop_destinations": "角行が from から到達しうる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外なら空を返す",
//     "盤内の全地点を添字の昇順に走査する",
//     "始点自身と幾何条件を満たさない地点を除外する",
//     "公式の遮蔽集合（bishop_blocking_squares）に駒があれば遮蔽されるとして除外する",
//     "終点の駒が味方なら除外し、空または敵駒なら候補に含める"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "角行を動かす手番",
//     "from": "角行の移動元"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。順序は添字の昇順"},
//   "補足": {"遮蔽": "遮蔽判定は公式サイトの現行仕様の遮蔽集合（Issue #4〜#10）"}
// }
std::vector<Square3D> bishop_destinations(const Board3D& board, Color mover, Square3D from) {
    std::vector<Square3D> result;
    if (!from.valid()) {
        return result;
    }

    // 遮蔽集合の作業領域を全候補で1つ再利用し、候補ごとの vector 確保を避ける。
    std::vector<Square3D> blockers;
    blockers.reserve(kSquareCount);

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

        // 公式の遮蔽集合に駒があれば移動できない。
        if (is_blocked_by_bishop_path(board, from, to, blockers)) {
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

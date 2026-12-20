// 三次元将棋の飛車の移動先候補を求める実装です。
// 幾何学的な候補列挙、直方体による遮蔽判定、味方駒の除外を行います。
// 遮蔽規則は暫定（Issue #4〜#10で確定）です。

#include "kadoka/shogi3d/rook_moves.hpp"

#include <algorithm>
#include <cstdint>

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"shares_one_axis": "2地点が x,y,z のいずれか1座標を共有するかを判定する"},
//   "処理": ["x,y,z のいずれかの成分が一致すれば true を返す"],
//   "引数": {"a": "比較元の座標", "b": "比較先の座標"},
//   "戻り値": {"shares": "1座標でも共有すれば true"}
// }
bool shares_one_axis(Square3D a, Square3D b) {
    return a.x == b.x || a.y == b.y || a.z == b.z;
}

// {
//   "責務": {"is_blocked": "始点と終点を対角とする直方体内に、始点・終点以外の駒があるかを判定する（暫定）"},
//   "処理": [
//     "各軸の最小と最大から境界面を含む直方体の範囲を求める",
//     "直方体内の全マスを走査する（1本の直線だけを見ない）",
//     "始点・終点は除外し、それ以外に駒が1つでもあれば遮蔽されたとみなす"
//   ],
//   "引数": {
//     "board": "現在の盤面",
//     "from": "移動元の座標（valid() であること）",
//     "to": "移動先の座標（valid() であること）"
//   },
//   "戻り値": {"blocked": "遮蔽されていれば true"},
//   "補足": {"暫定": "仕様の『始点と終点を対角とする直方体』に基づく。確定は Issue #4〜#10 で行う"}
// }
bool is_blocked(const Board3D& board, Square3D from, Square3D to) {
    // 直方体の各軸の範囲（境界を含む）を求める。
    const int x_lo = std::min(from.x, to.x);
    const int x_hi = std::max(from.x, to.x);
    const int y_lo = std::min(from.y, to.y);
    const int y_hi = std::max(from.y, to.y);
    const int z_lo = std::min(from.z, to.z);
    const int z_hi = std::max(from.z, to.z);

    for (int z = z_lo; z <= z_hi; ++z) {
        for (int y = y_lo; y <= y_hi; ++y) {
            for (int x = x_lo; x <= x_hi; ++x) {
                const Square3D cell{
                    static_cast<std::uint8_t>(x),
                    static_cast<std::uint8_t>(y),
                    static_cast<std::uint8_t>(z),
                };
                // 始点と終点は遮蔽の対象外とする。
                if (cell == from || cell == to) {
                    continue;
                }
                if (!board[square_index(cell)].empty()) {
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

// {
//   "責務": {"rook_destinations": "指定手番の飛車が始点から到達できる移動先候補を列挙する"},
//   "処理": [
//     "from が盤外なら空の候補を返す",
//     "盤内の全マスを z,y,x の順に走査する",
//     "from 自身と、from と1座標も共有しない地点を除外する",
//     "終点に味方駒があれば除外する",
//     "is_blocked で遮蔽されている地点を除外する（暫定）",
//     "残った地点を候補として追加する"
//   ],
//   "引数": {
//     "board": "現在の盤面（729マス）",
//     "mover": "飛車を動かす手番",
//     "from": "飛車の始点"
//   },
//   "戻り値": {"destinations": "移動先候補の座標列。走査順（z,y,x の昇順）で並ぶ"}
// }
std::vector<Square3D> rook_destinations(const Board3D& board, Color mover, Square3D from) {
    std::vector<Square3D> destinations;
    if (!from.valid()) {
        return destinations;
    }

    for (std::uint8_t z = 1; z <= 9; ++z) {
        for (std::uint8_t y = 1; y <= 9; ++y) {
            for (std::uint8_t x = 1; x <= 9; ++x) {
                const Square3D to{x, y, z};
                if (to == from || !shares_one_axis(from, to)) {
                    continue;
                }

                // 終点の味方駒は候補から除く。敵駒は捕獲として候補に残す。
                const Piece& target = board[square_index(to)];
                if (!target.empty() && target.color == mover) {
                    continue;
                }

                if (is_blocked(board, from, to)) {
                    continue;
                }
                destinations.push_back(to);
            }
        }
    }
    return destinations;
}

}  // namespace kadoka::shogi3d

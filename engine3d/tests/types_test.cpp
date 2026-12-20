// types.hpp の基本型と座標変換を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/types.hpp"

#include <cstdio>
#include <vector>

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Square3D;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["cond が false なら式と行番号を標準エラーへ出す", "失敗件数を1増やす"],
//   "引数": {"cond": "検査する条件", "expr": "条件の文字列", "line": "検査した行番号"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": {"g_failures": "失敗時に増える"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

// 検査マクロです。式の文字列と行番号を check へ渡します。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"sq": "座標を組み立てるテスト用の補助関数"},
//   "処理": ["引数をそのまま Square3D へ入れる"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "組み立てた座標"}
// }
Square3D sq(int x, int y, int z) {
    return Square3D{
        static_cast<std::uint8_t>(x),
        static_cast<std::uint8_t>(y),
        static_cast<std::uint8_t>(z),
    };
}

// {
//   "責務": {"test_index_endpoints": "添字 0 と 728 が角の座標に対応することを検査する"},
//   "処理": ["(1,1,1) の添字が 0 であることを確認する", "(9,9,9) の添字が 728 であることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_index_endpoints() {
    CHECK(kadoka::shogi3d::square_index(sq(1, 1, 1)) == 0);
    CHECK(kadoka::shogi3d::square_index(sq(9, 9, 9)) == 728);
}

// {
//   "責務": {"test_all_squares_roundtrip": "全729座標が一意な添字になり往復変換できることを検査する"},
//   "処理": ["z,y,x の順に全座標を走査する", "添字の重複を確認する", "square_from_index で元の座標へ戻ることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_all_squares_roundtrip() {
    std::vector<bool> seen(729, false);
    int count = 0;
    for (int z = 1; z <= 9; ++z) {
        for (int y = 1; y <= 9; ++y) {
            for (int x = 1; x <= 9; ++x) {
                const Square3D s = sq(x, y, z);
                const std::uint16_t idx = kadoka::shogi3d::square_index(s);
                CHECK(idx < 729);
                if (idx < 729) {
                    CHECK(!seen[idx]);
                    seen[idx] = true;
                }
                CHECK(kadoka::shogi3d::square_from_index(idx) == s);
                ++count;
            }
        }
    }
    CHECK(count == 729);
}

// {
//   "責務": {"test_valid_boundaries": "境界座標の valid 判定を検査する"},
//   "処理": ["角・辺・面の代表座標が有効であることを確認する", "0 と 10 を含む座標が無効であることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_valid_boundaries() {
    CHECK(sq(1, 1, 1).valid());
    CHECK(sq(9, 9, 9).valid());
    CHECK(sq(1, 9, 5).valid());
    CHECK(!sq(0, 1, 1).valid());
    CHECK(!sq(10, 1, 1).valid());
    CHECK(!sq(1, 0, 1).valid());
    CHECK(!sq(1, 1, 10).valid());
}

// {
//   "責務": {"test_try_conversions": "範囲検査付きの変換関数が範囲外で nullopt を返すことを検査する"},
//   "処理": ["範囲外座標で try_square_index が nullopt になることを確認する", "範囲内座標で値が得られることを確認する", "添字 729 で try_square_from_index が nullopt になることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_try_conversions() {
    CHECK(!kadoka::shogi3d::try_square_index(sq(0, 1, 1)).has_value());
    CHECK(!kadoka::shogi3d::try_square_index(sq(10, 1, 1)).has_value());
    CHECK(!kadoka::shogi3d::try_square_index(sq(1, 1, 0)).has_value());
    CHECK(kadoka::shogi3d::try_square_index(sq(1, 1, 1)).value_or(999) == 0);
    CHECK(kadoka::shogi3d::try_square_index(sq(9, 9, 9)).value_or(999) == 728);

    CHECK(!kadoka::shogi3d::try_square_from_index(729).has_value());
    CHECK(kadoka::shogi3d::try_square_from_index(728).has_value());
    CHECK(kadoka::shogi3d::try_square_from_index(728).value() == sq(9, 9, 9));
}

// {
//   "責務": {"test_move_is_drop": "Move3D::is_drop が from の有無と一致することを検査する"},
//   "処理": ["from を持たない手が駒打ちであることを確認する", "from を持つ手が駒打ちでないことを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_move_is_drop() {
    Move3D drop;
    drop.drop_piece = kadoka::shogi3d::PieceType::Pawn;
    drop.to = sq(5, 5, 5);
    CHECK(drop.is_drop());

    Move3D step;
    step.from = sq(1, 1, 1);
    step.to = sq(1, 2, 1);
    CHECK(!step.is_drop());
}

// {
//   "責務": {"test_color_helpers": "手番の反転と前進方向を検査する"},
//   "処理": ["opposite で先手と後手が入れ替わることを確認する", "forward_y の値が先手 -1、後手 +1 であることを確認する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_color_helpers() {
    CHECK(kadoka::shogi3d::opposite(Color::Black) == Color::White);
    CHECK(kadoka::shogi3d::opposite(Color::White) == Color::Black);
    CHECK(kadoka::shogi3d::forward_y(Color::Black) == -1);
    CHECK(kadoka::shogi3d::forward_y(Color::White) == 1);
}

}  // namespace

// {
//   "責務": {"main": "types.hpp の全検査を実行し、結果を終了コードで返す"},
//   "処理": ["各検査関数を順に呼ぶ", "失敗件数が0なら成功、1以上なら失敗として返す"],
//   "引数": {"なし": "引数は使わない"},
//   "戻り値": {"exit_code": "全件成功なら 0、失敗があれば 1"}
// }
int main() {
    test_index_endpoints();
    test_all_squares_roundtrip();
    test_valid_boundaries();
    test_try_conversions();
    test_move_is_drop();
    test_color_helpers();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗件数: %d\n", g_failures);
        return 1;
    }
    std::printf("types_test: すべて成功\n");
    return 0;
}

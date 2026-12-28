// 馬（Horse）と龍（Dragon）の移動先をテストします。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。
// 期待値は定義から手で計算した件数と、定義（角・飛車の方向条件と王将の26近傍）を判定する述語で作ります。
// 定義の正本: doc/specifications/3D_RULES.md（竜馬・龍の行）。実装の出力は期待値にしません。

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/pseudo_moves.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::Move3D;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

// 失敗件数を数えるカウンタです。
int g_failures = 0;

// {
//   "責務": {"check": "条件が真であることを確認し、偽なら失敗として記録する"},
//   "処理": ["cond が false なら g_failures を増やし、説明を標準エラーへ出す"],
//   "引数": {"cond": "確認する条件", "label": "失敗時に表示する説明"},
//   "戻り値": {"ok": "条件が真なら true"},
//   "副作用": "失敗時に g_failures を増やし、標準エラーへ出力する"
// }
bool check(bool cond, const std::string& label) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s\n", label.c_str());
        ++g_failures;
    }
    return cond;
}

// {
//   "責務": {"to_text": "座標を (x,y,z) の文字列にする"},
//   "処理": ["各成分を十進数にして連結する"],
//   "引数": {"sq": "座標"},
//   "戻り値": {"text": "表示用の文字列"},
//   "副作用": "なし"
// }
std::string to_text(Square3D sq) {
    return "(" + std::to_string(sq.x) + "," + std::to_string(sq.y) + "," + std::to_string(sq.z) + ")";
}

// {
//   "責務": {"make_square": "成分の int から Square3D を作る"},
//   "処理": ["各成分を std::uint8_t にキャストして返す"],
//   "引数": {"x": "筋", "y": "段", "z": "層"},
//   "戻り値": {"sq": "作成した座標"},
//   "副作用": "なし"
// }
Square3D make_square(int x, int y, int z) {
    return Square3D{
        static_cast<std::uint8_t>(x),
        static_cast<std::uint8_t>(y),
        static_cast<std::uint8_t>(z),
    };
}

// {
//   "責務": {"square_key": "座標を並べ替え用の整数キーに変換する"},
//   "処理": ["x*100 + y*10 + z を返す（各成分は 1..9 のため一意になる）"],
//   "引数": {"sq": "座標"},
//   "戻り値": {"key": "並べ替え用の整数"},
//   "副作用": "なし"
// }
int square_key(Square3D sq) {
    return sq.x * 100 + sq.y * 10 + sq.z;
}

// {
//   "責務": {"contains": "座標一覧に指定の座標が含まれるかを調べる"},
//   "処理": ["std::find で一致する要素を探す"],
//   "引数": {"list": "座標一覧", "sq": "探す座標"},
//   "戻り値": {"found": "含まれていれば true"},
//   "副作用": "なし"
// }
bool contains(const std::vector<Square3D>& list, Square3D sq) {
    return std::find(list.begin(), list.end(), sq) != list.end();
}

// {
//   "責務": {"abs_int": "int の絶対値を返す"},
//   "処理": ["負なら符号を反転する"],
//   "引数": {"v": "値"},
//   "戻り値": {"abs": "絶対値"},
//   "副作用": "なし"
// }
int abs_int(int v) {
    return v < 0 ? -v : v;
}

// {
//   "責務": {"is_bishop_delta": "移動量が角行の方向条件を満たすかを判定する"},
//   "処理": [
//     "3成分の絶対値の最大 n を求める",
//     "n が 0 なら移動量は 0 なので false を返す",
//     "絶対値が n に等しい成分が2つ以上あれば true を返す"
//   ],
//   "引数": {"dx": "筋の差", "dy": "段の差", "dz": "層の差"},
//   "戻り値": {"ok": "角行の方向条件を満たせば true"},
//   "副作用": "なし",
//   "補足": {"定義": "2軸を同じ距離 a だけ動かし、残りの1軸は a 以下（静止も可）"}
// }
bool is_bishop_delta(int dx, int dy, int dz) {
    const int a = abs_int(dx);
    const int b = abs_int(dy);
    const int c = abs_int(dz);
    const int n = std::max({a, b, c});
    if (n == 0) {
        return false;
    }
    const int same = (a == n ? 1 : 0) + (b == n ? 1 : 0) + (c == n ? 1 : 0);
    return same >= 2;
}

// {
//   "責務": {"is_rook_delta": "移動量が飛車の方向条件を満たすかを判定する"},
//   "処理": [
//     "全成分が 0 なら false を返す",
//     "いずれかの成分が 0 なら（始点と終点が1座標以上を共有するので）true を返す"
//   ],
//   "引数": {"dx": "筋の差", "dy": "段の差", "dz": "層の差"},
//   "戻り値": {"ok": "飛車の方向条件を満たせば true"},
//   "副作用": "なし",
//   "補足": {"定義": "始点と終点が x/y/z のいずれか1座標を共有する"}
// }
bool is_rook_delta(int dx, int dy, int dz) {
    if (dx == 0 && dy == 0 && dz == 0) {
        return false;
    }
    return dx == 0 || dy == 0 || dz == 0;
}

// {
//   "責務": {"is_king_delta": "移動量が王将の26近傍かを判定する"},
//   "処理": ["各成分の絶対値が 1 以下で、全成分が 0 ではないなら true を返す"],
//   "引数": {"dx": "筋の差", "dy": "段の差", "dz": "層の差"},
//   "戻り値": {"ok": "26近傍なら true"},
//   "副作用": "なし"
// }
bool is_king_delta(int dx, int dy, int dz) {
    if (dx == 0 && dy == 0 && dz == 0) {
        return false;
    }
    return abs_int(dx) <= 1 && abs_int(dy) <= 1 && abs_int(dz) <= 1;
}

// {
//   "責務": {"expected_destinations": "定義から、馬または龍が始点から動ける盤内の座標を列挙する"},
//   "処理": [
//     "x,y,z を 1..9 で総当たりし、始点からの差分を求める",
//     "始点自身は除く",
//     "Horse は角行の方向条件または王将の26近傍、Dragon は飛車の方向条件または王将の26近傍を満たすものを残す"
//   ],
//   "引数": {"type": "Horse または Dragon", "from": "始点の座標"},
//   "戻り値": {"squares": "期待する移動先の一覧（盤内のみ、重複なし）"},
//   "副作用": "なし",
//   "補足": {"用途": "実装の出力を使わずに定義から期待集合を作るための述語による列挙"}
// }
std::vector<Square3D> expected_destinations(PieceType type, Square3D from) {
    std::vector<Square3D> out;
    for (int x = 1; x <= 9; ++x) {
        for (int y = 1; y <= 9; ++y) {
            for (int z = 1; z <= 9; ++z) {
                const int dx = x - from.x;
                const int dy = y - from.y;
                const int dz = z - from.z;
                bool ok = false;
                if (type == PieceType::Horse) {
                    ok = is_bishop_delta(dx, dy, dz) || is_king_delta(dx, dy, dz);
                } else {
                    // Dragon（ここでは Horse 以外を Dragon として扱う）
                    ok = is_rook_delta(dx, dy, dz) || is_king_delta(dx, dy, dz);
                }
                if (ok && !(dx == 0 && dy == 0 && dz == 0)) {
                    out.push_back(make_square(x, y, z));
                }
            }
        }
    }
    return out;
}

// {
//   "責務": {"sign_int": "int の符号（-1, 0, 1）を返す"},
//   "処理": ["正なら 1、負なら -1、0 なら 0 を返す"],
//   "引数": {"v": "値"},
//   "戻り値": {"sign": "符号"},
//   "副作用": "なし"
// }
int sign_int(int v) {
    return (v > 0) - (v < 0);
}

// {
//   "責務": {"coords_of": "座標を成分の int 配列にする"},
//   "処理": ["x, y, z の順に int へ変換して並べる"],
//   "引数": {"sq": "座標"},
//   "戻り値": {"c": "x, y, z の配列"},
//   "副作用": "なし"
// }
std::array<int, 3> coords_of(Square3D sq) {
    return {static_cast<int>(sq.x), static_cast<int>(sq.y), static_cast<int>(sq.z)};
}

// {
//   "責務": {"bishop_shield_set": "角行の移動で遮蔽判定に使うマスの集合を公式の計算式で求める"},
//   "処理": [
//     "d = 終点 − 始点、n = max(|dx|,|dy|,|dz|) を求め、n = 0 なら空を返す",
//     "3通りの平面 (o,s,c) のうち |d[o]| = n かつ |d[s]| = n のものについて l = 1..n を回す",
//     "各 l で c 軸の範囲 lo..hi の点 p（p[o], p[s] は始点から l 進めた値）を集める",
//     "終点と一致する点は除く"
//   ],
//   "引数": {"from": "始点", "to": "終点"},
//   "戻り値": {"shield": "遮蔽判定に使うマスの一覧（始点と終点は含まない）"},
//   "副作用": "なし",
//   "補足": {"出典": "doc/specifications/3D_RULES.md「角行の遮蔽」の計算式"}
// }
std::vector<Square3D> bishop_shield_set(Square3D from, Square3D to) {
    std::vector<Square3D> out;
    const std::array<int, 3> start = coords_of(from);
    const std::array<int, 3> goal = coords_of(to);
    std::array<int, 3> d{};
    for (int i = 0; i < 3; ++i) {
        d[i] = goal[i] - start[i];
    }
    const int n = std::max({abs_int(d[0]), abs_int(d[1]), abs_int(d[2])});
    if (n == 0) {
        return out;
    }
    // (o, s, c) の3通りの平面
    const int planes[3][3] = {{0, 1, 2}, {0, 2, 1}, {1, 2, 0}};
    for (const auto& pl : planes) {
        const int o = pl[0];
        const int s = pl[1];
        const int c = pl[2];
        if (abs_int(d[o]) != n || abs_int(d[s]) != n) {
            continue;
        }
        for (int l = 1; l <= n; ++l) {
            const int lo = std::max(std::min(start[c], goal[c]), start[c] - l);
            const int hi = std::min(std::max(start[c], goal[c]), start[c] + l);
            for (int dc = lo; dc <= hi; ++dc) {
                std::array<int, 3> p{};
                p[o] = start[o] + sign_int(d[o]) * l;
                p[s] = start[s] + sign_int(d[s]) * l;
                p[c] = dc;
                if (p == goal) {
                    continue;
                }
                out.push_back(make_square(p[0], p[1], p[2]));
            }
        }
    }
    return out;
}

// {
//   "責務": {"rook_shield_set": "飛車の移動で遮蔽判定に使うマスの集合を直方体から求める"},
//   "処理": [
//     "始点と終点を対角とする軸平行の直方体の全マスを集める",
//     "始点と終点は除く"
//   ],
//   "引数": {"from": "始点", "to": "終点"},
//   "戻り値": {"shield": "遮蔽判定に使うマスの一覧（始点と終点は含まない）"},
//   "副作用": "なし",
//   "補足": {"出典": "doc/specifications/3D_RULES.md「飛車の遮蔽」の直方体判定"}
// }
std::vector<Square3D> rook_shield_set(Square3D from, Square3D to) {
    std::vector<Square3D> out;
    const std::array<int, 3> a = coords_of(from);
    const std::array<int, 3> b = coords_of(to);
    for (int x = std::min(a[0], b[0]); x <= std::max(a[0], b[0]); ++x) {
        for (int y = std::min(a[1], b[1]); y <= std::max(a[1], b[1]); ++y) {
            for (int z = std::min(a[2], b[2]); z <= std::max(a[2], b[2]); ++z) {
                const Square3D sq = make_square(x, y, z);
                if (sq == from || sq == to) {
                    continue;
                }
                out.push_back(sq);
            }
        }
    }
    return out;
}

// {
//   "責務": {"expected_destinations_shielded": "味方駒の遮蔽と味方の終点除外を加えて、定義から移動先の期待集合を作る"},
//   "処理": [
//     "expected_destinations で定義上の移動先を求める",
//     "味方の終点を除く",
//     "26近傍の1歩の移動は遮蔽されないので残す",
//     "それ以外は角行（馬）か飛車（龍）の遮蔽集合に味方が1つでもあれば除く"
//   ],
//   "引数": {"type": "Horse または Dragon", "from": "始点の座標", "allies": "味方駒の座標一覧"},
//   "戻り値": {"squares": "味方の遮蔽を考慮した期待する移動先の一覧"},
//   "副作用": "なし",
//   "補足": {"用途": "味方が遮蔽に効く場合の期待集合を、実装の出力を使わずに作る"}
// }
std::vector<Square3D> expected_destinations_shielded(PieceType type, Square3D from,
                                                     const std::vector<Square3D>& allies) {
    std::vector<Square3D> out;
    for (const Square3D sq : expected_destinations(type, from)) {
        if (contains(allies, sq)) {
            continue;
        }
        const std::array<int, 3> a = coords_of(from);
        const std::array<int, 3> b = coords_of(sq);
        if (is_king_delta(b[0] - a[0], b[1] - a[1], b[2] - a[2])) {
            out.push_back(sq);
            continue;
        }
        const auto shield = (type == PieceType::Horse) ? bishop_shield_set(from, sq) : rook_shield_set(from, sq);
        const bool blocked = std::any_of(shield.begin(), shield.end(), [&](Square3D s) { return contains(allies, s); });
        if (!blocked) {
            out.push_back(sq);
        }
    }
    return out;
}

// {
//   "責務": {"make_position": "駒1枚と任意の味方駒1枚だけを置いた先手番の局面を作る"},
//   "処理": [
//     "Position3D::empty() から始める",
//     "from に先手の type を置く",
//     "ally があれば、そのマスに先手の歩を置く",
//     "手番を先手にする"
//   ],
//   "引数": {"type": "検査する駒種", "from": "駒の座標", "ally": "味方駒を置くマス（無ければ nullopt）"},
//   "戻り値": {"pos": "作成した局面"},
//   "副作用": "なし"
// }
Position3D make_position(PieceType type, Square3D from, std::optional<Square3D> ally) {
    Position3D pos = Position3D::empty();
    pos.set_piece(from, Piece{type, Color::Black});
    if (ally.has_value()) {
        pos.set_piece(*ally, Piece{PieceType::Pawn, Color::Black});
    }
    pos.set_side_to_move(Color::Black);
    return pos;
}

// {
//   "責務": {"make_position_with_allies": "駒1枚と複数の味方の歩を置いた先手番の局面を作る"},
//   "処理": [
//     "Position3D::empty() から始める",
//     "from に先手の type を置く",
//     "allies の各マスに先手の歩を置く",
//     "手番を先手にする"
//   ],
//   "引数": {"type": "検査する駒種", "from": "駒の座標", "allies": "味方の歩を置くマスの一覧"},
//   "戻り値": {"pos": "作成した局面"},
//   "副作用": "なし"
// }
Position3D make_position_with_allies(PieceType type, Square3D from, const std::vector<Square3D>& allies) {
    Position3D pos = Position3D::empty();
    pos.set_piece(from, Piece{type, Color::Black});
    for (const Square3D ally : allies) {
        pos.set_piece(ally, Piece{PieceType::Pawn, Color::Black});
    }
    pos.set_side_to_move(Color::Black);
    return pos;
}

// {
//   "責務": {"destinations_of": "局面の擬似合法手から、始点の駒の移動先一覧を取り出す"},
//   "処理": [
//     "generate_pseudo_legal_moves で手を生成する",
//     "駒打ちを除き、移動元が from の手の移動先を集める"
//   ],
//   "引数": {"pos": "局面", "from": "駒の座標"},
//   "戻り値": {"squares": "移動先の一覧（重複を含むことがある）"},
//   "副作用": "なし"
// }
std::vector<Square3D> destinations_of(const Position3D& pos, Square3D from) {
    std::vector<Square3D> out;
    for (const Move3D& m : kadoka::shogi3d::generate_pseudo_legal_moves(pos)) {
        if (!m.is_drop() && m.from.has_value() && *m.from == from) {
            out.push_back(m.to);
        }
    }
    return out;
}

// {
//   "責務": {"check_exact": "移動先の一覧が期待集合と完全に一致するかを検査する"},
//   "処理": [
//     "実際の件数が手計算の件数と一致するかを確認する",
//     "全ての座標が盤内（1..9）であることを確認する",
//     "並べ替えて重複がないことを確認する",
//     "期待集合の件数が手計算の件数と一致することを確認する",
//     "並べ替えた両者が一致することを確認する"
//   ],
//   "引数": {
//     "actual": "実際の移動先一覧",
//     "expected": "期待する移動先一覧",
//     "hand_count": "手計算で求めた件数",
//     "label": "失敗時に表示する局面の説明"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void check_exact(std::vector<Square3D> actual, std::vector<Square3D> expected, std::size_t hand_count,
                 const std::string& label) {
    check(actual.size() == hand_count, label + ": 移動先の件数が手計算の " + std::to_string(hand_count) + " と一致");
    check(std::all_of(actual.begin(), actual.end(), [](Square3D s) { return s.valid(); }),
          label + ": 盤外の座標が出ない");
    auto by_key = [](Square3D a, Square3D b) { return square_key(a) < square_key(b); };
    std::sort(actual.begin(), actual.end(), by_key);
    std::sort(expected.begin(), expected.end(), by_key);
    check(std::adjacent_find(actual.begin(), actual.end()) == actual.end(), label + ": 移動先に重複がない");
    check(expected.size() == hand_count, label + ": 定義から作った期待集合の件数が手計算と一致");
    check(actual == expected, label + ": 移動先の集合が定義どおり");
}

// {
//   "責務": {"check_listed": "代表的な座標が含まれる・含まれないことを手で選んだ一覧で検査する"},
//   "処理": [
//     "include の各座標が actual に含まれることを確認する",
//     "exclude の各座標が actual に含まれないことを確認する",
//     "始点自身が含まれないことを確認する"
//   ],
//   "引数": {
//     "actual": "実際の移動先一覧",
//     "from": "始点の座標",
//     "include": "含まれるべき座標の一覧（手で定義を当てはめて選んだもの）",
//     "exclude": "含まれてはいけない座標の一覧（手で定義を当てはめて選んだもの）",
//     "label": "失敗時に表示する局面の説明"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void check_listed(const std::vector<Square3D>& actual, Square3D from, const std::vector<Square3D>& include,
                  const std::vector<Square3D>& exclude, const std::string& label) {
    for (const Square3D sq : include) {
        check(contains(actual, sq), label + ": " + to_text(sq) + " を含む");
    }
    for (const Square3D sq : exclude) {
        check(!contains(actual, sq), label + ": " + to_text(sq) + " を含まない");
    }
    check(!contains(actual, from), label + ": 始点 " + to_text(from) + " を含まない");
}

// {
//   "責務": {"test_horse_center": "盤中央(5,5,5)の馬の移動先を検査する"},
//   "処理": [
//     "期待件数 230 を手計算で確認する（角行 224 + 王将の26近傍 26 - 重なり 20）",
//     "定義から作った集合と完全一致することを確認する",
//     "代表的な座標の含む・含まないを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_horse_center() {
    const Square3D from = make_square(5, 5, 5);
    const auto actual = destinations_of(make_position(PieceType::Horse, from, std::nullopt), from);
    const std::string label = "中央(5,5,5)の馬";
    check_exact(actual, expected_destinations(PieceType::Horse, from), 230, label);
    check_listed(actual, from,
                 {make_square(6, 6, 6), make_square(8, 8, 8), make_square(9, 9, 5), make_square(6, 5, 5),
                  make_square(5, 6, 4), make_square(6, 4, 6)},
                 {make_square(5, 5, 1), make_square(9, 5, 5), make_square(7, 6, 5), make_square(8, 8, 9),
                  make_square(9, 7, 7), make_square(6, 7, 5)},
                 label);
}

// {
//   "責務": {"test_horse_ally_center": "中央の馬が味方駒のマスへ行かないことを検査する"},
//   "処理": [
//     "味方の歩を (6,5,5) に置く",
//     "期待集合（229 件）から (6,5,5) を除いたものと一致することを確認する",
//     "味方駒のマスが移動先に含まれないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_horse_ally_center() {
    const Square3D from = make_square(5, 5, 5);
    const Square3D ally = make_square(6, 5, 5);
    auto expected = expected_destinations(PieceType::Horse, from);
    expected.erase(std::remove(expected.begin(), expected.end(), ally), expected.end());
    const auto actual = destinations_of(make_position(PieceType::Horse, from, ally), from);
    const std::string label = "中央(5,5,5)の馬と味方(6,5,5)";
    check_exact(actual, expected, 229, label);
    check(!contains(actual, ally), label + ": 味方駒のマスへ行かない");
}

// {
//   "責務": {"test_dragon_center": "盤中央(5,5,5)の龍の移動先を検査する"},
//   "処理": [
//     "期待件数 224 を手計算で確認する（飛車 216 + 王将の26近傍 26 - 重なり 18）",
//     "定義から作った集合と完全一致することを確認する",
//     "代表的な座標の含む・含まないを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_dragon_center() {
    const Square3D from = make_square(5, 5, 5);
    const auto actual = destinations_of(make_position(PieceType::Dragon, from, std::nullopt), from);
    const std::string label = "中央(5,5,5)の龍";
    check_exact(actual, expected_destinations(PieceType::Dragon, from), 224, label);
    check_listed(actual, from,
                 {make_square(5, 5, 1), make_square(9, 5, 5), make_square(7, 6, 5), make_square(6, 6, 6),
                  make_square(6, 6, 5), make_square(5, 5, 9)},
                 {make_square(8, 8, 8), make_square(6, 7, 6), make_square(3, 3, 3), make_square(7, 8, 9)},
                 label);
}

// {
//   "責務": {"test_dragon_ally_center": "中央の龍が味方駒のマスへ行かないことを検査する"},
//   "処理": [
//     "味方の歩を (6,6,6) に置く（飛車の遮蔽に関係しない王近傍の1マス）",
//     "期待集合（223 件）から (6,6,6) を除いたものと一致することを確認する",
//     "味方駒のマスが移動先に含まれないことを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_dragon_ally_center() {
    const Square3D from = make_square(5, 5, 5);
    const Square3D ally = make_square(6, 6, 6);
    auto expected = expected_destinations(PieceType::Dragon, from);
    expected.erase(std::remove(expected.begin(), expected.end(), ally), expected.end());
    const auto actual = destinations_of(make_position(PieceType::Dragon, from, ally), from);
    const std::string label = "中央(5,5,5)の龍と味方(6,6,6)";
    check_exact(actual, expected, 223, label);
    check(!contains(actual, ally), label + ": 味方駒のマスへ行かない");
}

// {
//   "責務": {"test_horse_ally_shield_center": "中央の馬で味方駒が遮蔽に効く場合の移動先を検査する"},
//   "処理": [
//     "味方の歩を (6,5,5) と (6,6,6) に置く",
//     "期待集合を味方の遮蔽込みの定義から作り、件数 207 と一致することを確認する",
//     "味方駒のマスが移動先に含まれないことを確認する",
//     "代表的な座標の含む・含まないを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_horse_ally_shield_center() {
    const Square3D from = make_square(5, 5, 5);
    const std::vector<Square3D> allies = {make_square(6, 5, 5), make_square(6, 6, 6)};
    const auto actual = destinations_of(make_position_with_allies(PieceType::Horse, from, allies), from);
    const std::string label = "中央(5,5,5)の馬と味方(6,5,5),(6,6,6)";
    // 内訳: 角行 230 − 味方の終点 2 − 味方に遮蔽される 21 = 207
    check_exact(actual, expected_destinations_shielded(PieceType::Horse, from, allies), 207, label);
    for (const Square3D ally : allies) {
        check(!contains(actual, ally), label + ": 味方駒のマス " + to_text(ally) + " へ行かない");
    }
    check_listed(actual, from,
                 {make_square(4, 4, 4), make_square(6, 4, 6), make_square(5, 6, 4)},
                 {make_square(7, 7, 7), make_square(8, 8, 8), make_square(9, 9, 9), make_square(6, 6, 6)},
                 label);
}

// {
//   "責務": {"test_dragon_ally_shield_center": "中央の龍で味方駒が遮蔽に効く場合の移動先を検査する"},
//   "処理": [
//     "味方の歩を (6,5,5) と (6,6,6) に置く",
//     "期待集合を味方の遮蔽込みの定義から作り、件数 159 と一致することを確認する",
//     "味方駒のマスが移動先に含まれないことを確認する",
//     "代表的な座標の含む・含まないを確認する（26近傍の1歩は遮蔽されない）"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_dragon_ally_shield_center() {
    const Square3D from = make_square(5, 5, 5);
    const std::vector<Square3D> allies = {make_square(6, 5, 5), make_square(6, 6, 6)};
    const auto actual = destinations_of(make_position_with_allies(PieceType::Dragon, from, allies), from);
    const std::string label = "中央(5,5,5)の龍と味方(6,5,5),(6,6,6)";
    // 内訳: 飛車 224 − 味方の終点 2 − 味方に遮蔽される 63 = 159
    check_exact(actual, expected_destinations_shielded(PieceType::Dragon, from, allies), 159, label);
    for (const Square3D ally : allies) {
        check(!contains(actual, ally), label + ": 味方駒のマス " + to_text(ally) + " へ行かない");
    }
    check_listed(actual, from,
                 {make_square(6, 6, 5), make_square(6, 5, 4), make_square(5, 5, 1), make_square(4, 4, 5)},
                 {make_square(9, 5, 5), make_square(7, 5, 5), make_square(6, 5, 1), make_square(7, 7, 5),
                  make_square(6, 6, 6)},
                 label);
}

// {
//   "責務": {"test_horse_corner": "角付近の(1,1,1)の馬の移動先を検査する"},
//   "処理": [
//     "期待件数 119 を手計算で確認する（角行 116 + 王将の近傍 7 - 重なり 4）",
//     "定義から作った集合と完全一致することを確認する（盤外が出ないことを含む）",
//     "代表的な座標の含む・含まないを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_horse_corner() {
    const Square3D from = make_square(1, 1, 1);
    const auto actual = destinations_of(make_position(PieceType::Horse, from, std::nullopt), from);
    const std::string label = "角付近(1,1,1)の馬";
    check_exact(actual, expected_destinations(PieceType::Horse, from), 119, label);
    check_listed(actual, from,
                 {make_square(2, 2, 2), make_square(4, 4, 4), make_square(9, 9, 9), make_square(9, 9, 1),
                  make_square(2, 1, 1), make_square(5, 5, 1), make_square(2, 3, 3)},
                 {make_square(3, 1, 1), make_square(9, 1, 1), make_square(9, 8, 7), make_square(3, 2, 1)},
                 label);
}

// {
//   "責務": {"test_dragon_corner": "角付近の(1,1,1)の龍の移動先を検査する"},
//   "処理": [
//     "期待件数 217 を手計算で確認する（飛車 216 + 王将の近傍 7 - 重なり 6）",
//     "定義から作った集合と完全一致することを確認する（盤外が出ないことを含む）",
//     "代表的な座標の含む・含まないを確認する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "失敗時は g_failures を増やす"
// }
void test_dragon_corner() {
    const Square3D from = make_square(1, 1, 1);
    const auto actual = destinations_of(make_position(PieceType::Dragon, from, std::nullopt), from);
    const std::string label = "角付近(1,1,1)の龍";
    check_exact(actual, expected_destinations(PieceType::Dragon, from), 217, label);
    check_listed(actual, from,
                 {make_square(1, 1, 9), make_square(9, 1, 1), make_square(2, 2, 1), make_square(2, 1, 1)},
                 {make_square(3, 3, 3), make_square(5, 5, 5), make_square(9, 9, 9)},
                 label);
}

}  // namespace

// {
//   "責務": {"main": "馬と龍の移動先の検査を順に実行し、結果を終了コードで返す"},
//   "処理": [
//     "中央と角付近の各局面を検査する",
//     "失敗が1件でもあれば非0を返す"
//   ],
//   "引数": {},
//   "戻り値": {"code": "全て成功なら 0、失敗があれば 1"},
//   "副作用": "標準出力・標準エラーへ結果を出力する"
// }
int main() {
    test_horse_center();
    test_horse_ally_center();
    test_dragon_center();
    test_dragon_ally_center();
    test_horse_ally_shield_center();
    test_dragon_ally_shield_center();
    test_horse_corner();
    test_dragon_corner();

    if (g_failures != 0) {
        std::fprintf(stderr, "失敗: %d 件\n", g_failures);
        return 1;
    }
    std::puts("horse_dragon_moves_test: すべて成功");
    return 0;
}

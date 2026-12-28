// initial_position.hpp の make_initial_position を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/initial_position.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

using kadoka::shogi3d::Color;
using kadoka::shogi3d::make_initial_position;
using kadoka::shogi3d::Piece;
using kadoka::shogi3d::PieceType;
using kadoka::shogi3d::Position3D;
using kadoka::shogi3d::Square3D;

// 失敗件数を保持する変数です。
int g_failures = 0;

// {
//   "責務": {"check": "条件を検査し、失敗時に場所を表示して件数を増やす"},
//   "処理": ["cond が false なら式と行番号を標準エラーへ出す", "失敗件数を1増やす"],
//   "引数": {"cond": "検査する条件", "expr": "条件の文字列", "line": "検査した行番号"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "失敗: %s (行 %d)\n", expr, line);
        ++g_failures;
    }
}

// 条件式をそのまま検査へ渡すマクロです。
#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"is_piece": "指定マスに、指定の手番と駒種の駒があるかを判定する"},
//   "処理": ["piece_at で駒を取得する", "手番と駒種が一致すれば true を返す"],
//   "引数": {"pos": "検査する局面", "sq": "検査するマス", "color": "期待する手番", "type": "期待する駒種"},
//   "戻り値": {"ok": "一致すれば true"}
// }
bool is_piece(const Position3D& pos, Square3D sq, Color color, PieceType type) {
    const auto p = pos.piece_at(sq);
    return p.has_value() && p->type == type && p->color == color;
}

// {
//   "責務": {"test_totals": "盤上の総数と手番ごとの総数を検査する"},
//   "処理": ["盤を走査して駒数を数える", "総数 372、先手 186、後手 186 を確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_totals(const Position3D& pos) {
    int total = 0;
    int black = 0;
    int white = 0;
    for (const Piece& p : pos.board()) {
        if (p.empty()) {
            continue;
        }
        ++total;
        if (p.color == Color::Black) {
            ++black;
        } else {
            ++white;
        }
    }
    CHECK(total == 372);
    CHECK(black == 186);
    CHECK(white == 186);
}

// {
//   "責務": {"test_counts_by_type": "手番ごとの駒種別の枚数を検査する"},
//   "処理": [
//     "盤を走査して [手番][駒種] の枚数を数える",
//     "各側の内訳（玉1、金8、銀16、桂24、香32、歩81、角12、飛12）を確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_counts_by_type(const Position3D& pos) {
    int counts[2][16] = {};
    for (const Piece& p : pos.board()) {
        if (!p.empty()) {
            ++counts[static_cast<int>(p.color)][static_cast<int>(p.type)];
        }
    }
    for (int c = 0; c < 2; ++c) {
        CHECK(counts[c][static_cast<int>(PieceType::King)] == 1);
        CHECK(counts[c][static_cast<int>(PieceType::Gold)] == 8);
        CHECK(counts[c][static_cast<int>(PieceType::Silver)] == 16);
        CHECK(counts[c][static_cast<int>(PieceType::Knight)] == 24);
        CHECK(counts[c][static_cast<int>(PieceType::Lance)] == 32);
        CHECK(counts[c][static_cast<int>(PieceType::Pawn)] == 81);
        CHECK(counts[c][static_cast<int>(PieceType::Bishop)] == 12);
        CHECK(counts[c][static_cast<int>(PieceType::Rook)] == 12);
    }
}

// {
//   "責務": {"test_kings": "両玉の位置を検査する"},
//   "処理": ["(5,1,5) が White 玉、(5,9,5) が Black 玉であることを確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_kings(const Position3D& pos) {
    CHECK(is_piece(pos, Square3D{5, 1, 5}, Color::White, PieceType::King));
    CHECK(is_piece(pos, Square3D{5, 9, 5}, Color::Black, PieceType::King));
}

// {
//   "責務": {"test_pawns": "歩の配置を検査する"},
//   "処理": [
//     "y=3 の81マスすべてが White 歩であることを確認する",
//     "y=7 の81マスすべてが Black 歩であることを確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_pawns(const Position3D& pos) {
    for (int x = 1; x <= 9; ++x) {
        for (int z = 1; z <= 9; ++z) {
            CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 3, static_cast<std::uint8_t>(z)},
                           Color::White, PieceType::Pawn));
            CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 7, static_cast<std::uint8_t>(z)},
                           Color::Black, PieceType::Pawn));
        }
    }
}

// {
//   "責務": {"test_bishops_and_rooks": "角と飛の4集合の配置を検査する"},
//   "処理": [
//     "White 角、White 飛、Black 飛、Black 角の各座標集合（各12マス）に該当する駒があるか確認する"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_bishops_and_rooks(const Position3D& pos) {
    for (int k = 2; k <= 8; ++k) {
        CHECK(is_piece(pos, Square3D{2, 2, static_cast<std::uint8_t>(k)}, Color::White, PieceType::Bishop));
        CHECK(is_piece(pos, Square3D{8, 2, static_cast<std::uint8_t>(k)}, Color::White, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{2, 8, static_cast<std::uint8_t>(k)}, Color::Black, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{8, 8, static_cast<std::uint8_t>(k)}, Color::Black, PieceType::Bishop));
    }
    for (int x = 3; x <= 7; ++x) {
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 2, 2}, Color::White, PieceType::Bishop));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 2, 8}, Color::White, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 8, 2}, Color::Black, PieceType::Rook));
        CHECK(is_piece(pos, Square3D{static_cast<std::uint8_t>(x), 8, 8}, Color::Black, PieceType::Bishop));
    }
}

// {
//   "責務": {"test_turn_hands_ply": "手番・手数・持ち駒の初期値を検査する"},
//   "処理": ["手番が Black、手数が 0、全駒種の持ち駒が 0 であることを確認する"],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void test_turn_hands_ply(const Position3D& pos) {
    CHECK(pos.side_to_move() == Color::Black);
    CHECK(pos.ply() == 0);
    for (int c = 0; c < 2; ++c) {
        for (int t = 0; t < 16; ++t) {
            const auto color = static_cast<Color>(c);
            const auto type = static_cast<PieceType>(t);
            CHECK(pos.hand_count(color, type) == 0);
        }
    }
}

// {
//   "責務": {"color_name": "手番を公式 fixture と同じ英語表記へ変換する"},
//   "処理": ["Black なら \"Black\"、White なら \"White\" を返す"],
//   "引数": {"color": "変換する手番"},
//   "戻り値": {"name": "手番の表記"}
// }
const char* color_name(Color color) {
    return color == Color::Black ? "Black" : "White";
}

// {
//   "責務": {"species_name": "駒種を公式 fixture と同じ英語表記へ変換する"},
//   "処理": [
//     "King / Gold / Silver / Knight / Lance / Pawn / Bishop / Rook を対応する表記で返す",
//     "対象外の駒種は \"Unknown\" を返し、照合で必ず不一致になるようにする"
//   ],
//   "引数": {"type": "変換する駒種"},
//   "戻り値": {"name": "駒種の表記"}
// }
const char* species_name(PieceType type) {
    switch (type) {
        case PieceType::King:
            return "King";
        case PieceType::Gold:
            return "Gold";
        case PieceType::Silver:
            return "Silver";
        case PieceType::Knight:
            return "Knight";
        case PieceType::Lance:
            return "Lance";
        case PieceType::Pawn:
            return "Pawn";
        case PieceType::Bishop:
            return "Bishop";
        case PieceType::Rook:
            return "Rook";
        default:
            return "Unknown";
    }
}

// {
//   "責務": {"make_key": "1駒分の情報を照合用の1行の文字列にする"},
//   "処理": ["x, y, z, owner, species を半角空白区切りで連結する"],
//   "引数": {
//     "x": "筋",
//     "y": "段",
//     "z": "層",
//     "owner": "手番の表記",
//     "species": "駒種の表記"
//   },
//   "戻り値": {"key": "照合用の文字列"}
// }
std::string make_key(int x, int y, int z, const std::string& owner, const std::string& species) {
    return std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z) + " " + owner + " " + species;
}

// {
//   "責務": {"load_official_keys": "公式 fixture を読み、1駒1行の照合用文字列の多重集合にする"},
//   "処理": [
//     "ファイルを開けなければ nullopt を返す",
//     "1行目（ヘッダ）を読み飛ばす",
//     "空行を除き、タブ区切りで5列でない行があれば nullopt を返す",
//     "x, y, z を std::from_chars で整数にする。文字列の全体が数字として読めず、エラーがあれば nullopt を返す",
//     "make_key で照合用文字列を作って多重集合へ入れる"
//   ],
//   "引数": {"path": "fixture のパス"},
//   "戻り値": {"keys": "読み込めた照合用文字列の多重集合。読めない場合は nullopt"},
//   "補足": {"独立性": "期待値を実装から作らず、公式処理の出力を記録した fixture と比べる"}
// }
std::optional<std::multiset<std::string>> load_official_keys(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) {
        return std::nullopt;
    }

    std::multiset<std::string> keys;
    std::string line;
    bool header = true;
    while (std::getline(in, line)) {
        // 1行目はヘッダなので読み飛ばす。
        if (header) {
            header = false;
            continue;
        }
        // 改行コードが CRLF の場合に備えて末尾の CR を取り除く。
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        std::vector<std::string> fields;
        std::istringstream row(line);
        std::string field;
        while (std::getline(row, field, '\t')) {
            fields.push_back(field);
        }
        if (fields.size() != 5) {
            return std::nullopt;
        }

        // 座標を厳密に読む。終端が文字列の末尾と一致し、エラーがなければ正しい整数とみなす。
        int coords[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            const std::string& text = fields[static_cast<std::size_t>(i)];
            const char* first = text.data();
            const char* last = text.data() + text.size();
            const auto result = std::from_chars(first, last, coords[i]);
            if (result.ec != std::errc{} || result.ptr != last) {
                return std::nullopt;
            }
        }

        try {
            keys.insert(make_key(coords[0], coords[1], coords[2], fields[3], fields[4]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }
    return keys;
}

// {
//   "責務": {"board_keys": "盤上の全駒を照合用文字列の多重集合にする"},
//   "処理": [
//     "盤の添字ごとに、空でない駒を取り出す",
//     "添字を square_from_index で座標へ変換し、make_key で照合用文字列を作る"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"keys": "盤上の駒の照合用文字列の多重集合"}
// }
std::multiset<std::string> board_keys(const Position3D& pos) {
    std::multiset<std::string> keys;
    std::uint16_t index = 0;
    for (const Piece& p : pos.board()) {
        if (!p.empty()) {
            const Square3D sq = kadoka::shogi3d::square_from_index(index);
            keys.insert(make_key(sq.x, sq.y, sq.z, color_name(p.color), species_name(p.type)));
        }
        ++index;
    }
    return keys;
}

// {
//   "責務": {"print_samples": "不一致の要素の件数と先頭数件を標準エラーへ出す"},
//   "処理": ["件数を出した後、先頭から最大5件を1件ずつ出す"],
//   "引数": {
//     "label": "表示の見出し",
//     "items": "表示する照合用文字列の一覧"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": {"標準エラー": "見出しと件数、先頭の例を出力する"}
// }
void print_samples(const char* label, const std::vector<std::string>& items) {
    std::fprintf(stderr, "  %s: %zu 件\n", label, items.size());
    const std::size_t shown = std::min<std::size_t>(items.size(), 5);
    for (std::size_t i = 0; i < shown; ++i) {
        std::fprintf(stderr, "    %s\n", items[i].c_str());
    }
}

// {
//   "責務": {"test_official_fixture": "初期配置を公式 fixture と照合し、不一致を検出する"},
//   "処理": [
//     "fixture が読めなければ失敗にして戻る",
//     "盤上の駒の多重集合を作る",
//     "fixture にだけある要素（不足）と盤上にだけある要素（余分）を set_difference で求める",
//     "不足か余分があれば件数と先頭の例を標準エラーへ出し、失敗にする"
//   ],
//   "引数": {"pos": "検査する局面"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": {"失敗件数": "不一致または読込失敗があれば増やす"},
//   "エラー": {"読込失敗": "fixture が開けない、または形式が不正な場合は失敗にする"}
// }
void test_official_fixture(const Position3D& pos) {
    const std::filesystem::path fixture =
        std::filesystem::path(__FILE__).parent_path() / "data" / "initial_position_official.tsv";
    const std::optional<std::multiset<std::string>> official = load_official_keys(fixture);
    if (!official.has_value()) {
        std::fprintf(stderr, "失敗: 公式 fixture を読めません: %s\n", fixture.string().c_str());
        ++g_failures;
        return;
    }

    const std::multiset<std::string> actual = board_keys(pos);

    // 多重集合の差を取るので、件数の違いも重複の違いも検出できる。
    std::vector<std::string> missing;  // fixture にあり盤上にない
    std::set_difference(official->begin(), official->end(), actual.begin(), actual.end(),
                        std::back_inserter(missing));
    std::vector<std::string> extra;  // 盤上にあり fixture にない
    std::set_difference(actual.begin(), actual.end(), official->begin(), official->end(),
                        std::back_inserter(extra));

    if (!missing.empty() || !extra.empty()) {
        std::fprintf(stderr, "公式 fixture と不一致（fixture %zu 件、盤上 %zu 件）\n", official->size(),
                     actual.size());
        print_samples("不足（fixture にあり盤上にない）", missing);
        print_samples("余分（盤上にあり fixture にない）", extra);
    }
    CHECK(missing.empty() && extra.empty());
}

}  // namespace

// {
//   "責務": {"main": "初期配置の検査を実行し、失敗があれば非0で終了する"},
//   "処理": ["初期配置を作り、各検査関数を順に呼ぶ", "失敗件数が0なら成功、1件以上なら失敗を返す"],
//   "戻り値": {"code": "成功なら 0、失敗があれば 1"}
// }
int main() {
    const Position3D pos = make_initial_position();
    test_totals(pos);
    test_counts_by_type(pos);
    test_kings(pos);
    test_pawns(pos);
    test_bishops_and_rooks(pos);
    test_turn_hands_ply(pos);
    test_official_fixture(pos);

    if (g_failures != 0) {
        std::fprintf(stderr, "initial_position_test: %d 件失敗しました\n", g_failures);
        return 1;
    }
    std::printf("initial_position_test: すべて成功しました\n");
    return 0;
}

#undef CHECK

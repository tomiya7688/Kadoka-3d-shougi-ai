// notation.hpp の着手記法（移動・成り・打ち）の往復と不正入力の拒否を検査するテストです。
// 標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/notation.hpp"

#include <cstdio>
#include <string>

namespace {

using kadoka::shogi3d::format_move;
using kadoka::shogi3d::parse_move;
using kadoka::shogi3d::PieceType;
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
//   "責務": {"round_trip": "記法を parse して format し、元の文字列と一致するかを検査する"},
//   "処理": [
//     "parse_move で Move3D へ変換し、失敗したら不一致とする",
//     "format_move で文字列へ戻し、入力と比べる"
//   ],
//   "引数": {"text": "往復させる正しい形式の記法"},
//   "戻り値": {"same": "往復で一致すれば true"}
// }
bool round_trip(const std::string& text) {
    std::string error;
    const auto move = parse_move(text, &error);
    if (!move.has_value()) {
        return false;
    }
    return format_move(*move) == text;
}

// {
//   "責務": {"is_rejected": "不正な記法が nullopt になり、理由が空でないことを検査する"},
//   "処理": ["parse_move を呼び、結果が nullopt かつ error が空でないかを見る"],
//   "引数": {"text": "拒否されるべき記法"},
//   "戻り値": {"rejected": "拒否され理由が入っていれば true"}
// }
bool is_rejected(const std::string& text) {
    std::string error;
    const auto move = parse_move(text, &error);
    return !move.has_value() && !error.empty();
}

}  // namespace

int main() {
    // 移動の往復を検査します。
    CHECK(round_trip("5,5,5-5,4,5"));
    CHECK(round_trip("1,1,1-9,9,9"));
    CHECK(round_trip("9,9,9-1,1,1"));

    // 成りの往復を検査します。
    CHECK(round_trip("5,3,5-5,4,5+"));

    // 打ちの往復を、全ての駒記号について検査します。
    CHECK(round_trip("P*5,5,5"));
    CHECK(round_trip("L*1,2,3"));
    CHECK(round_trip("N*4,5,6"));
    CHECK(round_trip("S*7,8,9"));
    CHECK(round_trip("G*9,1,2"));
    CHECK(round_trip("B*3,3,3"));
    CHECK(round_trip("R*2,8,4"));

    // 解析結果の各フィールドを検査します。
    {
        std::string error;
        const auto move = parse_move("5,3,5-5,4,5+", &error);
        CHECK(move.has_value());
        if (move.has_value()) {
            CHECK(move->from.has_value());
            CHECK(move->from == (Square3D{5, 3, 5}));
            CHECK(move->to == (Square3D{5, 4, 5}));
            CHECK(move->drop_piece == PieceType::None);
            CHECK(move->promote);
            CHECK(!move->is_drop());
        }
    }
    {
        std::string error;
        const auto move = parse_move("R*2,8,4", &error);
        CHECK(move.has_value());
        if (move.has_value()) {
            CHECK(!move->from.has_value());
            CHECK(move->to == (Square3D{2, 8, 4}));
            CHECK(move->drop_piece == PieceType::Rook);
            CHECK(!move->promote);
            CHECK(move->is_drop());
        }
    }

    // 範囲外（0 と 10）の座標を拒否することを検査します。
    CHECK(is_rejected("0,5,5-5,4,5"));
    CHECK(is_rejected("5,0,5-5,4,5"));
    CHECK(is_rejected("5,5,0-5,4,5"));
    CHECK(is_rejected("5,5,5-10,4,5"));
    CHECK(is_rejected("5,5,5-5,10,5"));
    CHECK(is_rejected("5,5,5-5,4,10"));
    CHECK(is_rejected("P*0,5,5"));
    CHECK(is_rejected("P*5,5,10"));

    // 未知の駒記号（成駒や玉を含む）を拒否することを検査します。
    CHECK(is_rejected("K*5,5,5"));
    CHECK(is_rejected("T*5,5,5"));
    CHECK(is_rejected("p*5,5,5"));
    CHECK(is_rejected("Q*5,5,5"));

    // 区切りの誤りを拒否することを検査します。
    CHECK(is_rejected(""));
    CHECK(is_rejected("5,5,5 5,4,5"));
    CHECK(is_rejected("5,5,5--5,4,5"));
    CHECK(is_rejected("5,5,5-5,4"));
    CHECK(is_rejected("5,5,5-5,4,5,5"));
    CHECK(is_rejected("5;5;5-5;4;5"));
    CHECK(is_rejected("5,5,5"));
    CHECK(is_rejected("P5,5,5"));
    CHECK(is_rejected("P**5,5,5"));
    CHECK(is_rejected("P*5,5"));
    CHECK(is_rejected("P 5,5,5"));
    CHECK(is_rejected("P*5,5,5,5"));
    CHECK(is_rejected("5,5,a-5,4,5"));

    // 打ちに成りを付けた入力を拒否することを検査します。
    CHECK(is_rejected("P*5,5,5+"));

    // 失敗時に error へ日本語の理由が入ることを検査します。
    {
        std::string error;
        CHECK(!parse_move("P*0,5,5", &error).has_value());
        CHECK(error.find("範囲外") != std::string::npos);
    }
    {
        std::string error;
        CHECK(!parse_move("K*5,5,5", &error).has_value());
        CHECK(error.find("未知の駒記号") != std::string::npos);
    }

    // error に null を渡しても失敗時に落ちないことを検査します。
    CHECK(!parse_move("0,5,5-5,4,5", nullptr).has_value());

    if (g_failures == 0) {
        std::printf("notation_test: 全件合格\n");
        return 0;
    }
    std::fprintf(stderr, "notation_test: %d 件失敗\n", g_failures);
    return 1;
}

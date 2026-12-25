// ai_adapter.hpp の純粋な処理（要求の組み立て・応答の解析・id の照合）を検査するテストです。
// プロセスは起動しません。標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/ai_adapter.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace {

using kadoka::shogi3d::AiResponse;
using kadoka::shogi3d::build_choose_move_request;
using kadoka::shogi3d::parse_ai_response;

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

#define CHECK(cond) check((cond), #cond, __LINE__)

// {
//   "責務": {"check_request_contains_id_and_type": "要求の組み立てで id と type が含まれ、形式が一致することを検査する"},
//   "処理": [
//     "観測 JSON を渡して要求を組み立てる",
//     "期待する1行の文字列と完全一致することを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_request_contains_id_and_type() {
    std::string error;
    const auto request = build_choose_move_request(7, R"({"side_to_move":"black"})", &error);
    CHECK(request.has_value());
    CHECK(error.empty());
    if (request.has_value()) {
        CHECK(*request ==
              R"({"id":7,"type":"choose_move","observation":{"side_to_move":"black"}})");
        CHECK(request->find("\"id\":7") != std::string::npos);
        CHECK(request->find("\"type\":\"choose_move\"") != std::string::npos);
    }
}

// {
//   "責務": {"check_request_rejects_bad_observation": "改行を含む観測や閉じていない観測を要求に入れないことを検査する"},
//   "処理": [
//     "改行を含む観測を渡すと nullopt になり、理由が入る",
//     "閉じていない観測を渡すと nullopt になる"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_request_rejects_bad_observation() {
    std::string error;
    CHECK(!build_choose_move_request(1, "{\"a\":1,\n\"b\":2}", &error).has_value());
    CHECK(!error.empty());
    CHECK(!build_choose_move_request(1, R"({"a":[1,2})", nullptr).has_value());
}

// {
//   "責務": {"check_parse_move_and_resign": "応答の move と resign が正しく解析されることを検査する"},
//   "処理": [
//     "move の応答から移動元と移動先を取り出す",
//     "resign:true の応答から投了を取り出す"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_parse_move_and_resign() {
    std::string error;
    const auto move = parse_ai_response(R"({"id":7,"move":"1,2,3-4,5,6"})", 7, &error);
    CHECK(move.has_value());
    CHECK(error.empty());
    if (move.has_value()) {
        CHECK(!move->resign);
        CHECK(move->from.x == 1 && move->from.y == 2 && move->from.z == 3);
        CHECK(move->to.x == 4 && move->to.y == 5 && move->to.z == 6);
    }

    const auto resign = parse_ai_response(R"({"id":7,"resign":true})", 7, nullptr);
    CHECK(resign.has_value());
    if (resign.has_value()) {
        CHECK(resign->resign);
    }

    // 解析できない形式は拒否する（座標 0 や 10 は範囲外）。
    CHECK(!parse_ai_response(R"({"id":7,"move":"0,2,3-4,5,6"})", 7, nullptr).has_value());
    CHECK(!parse_ai_response(R"({"id":7,"move":"1,2,3-4,5,6","resign":true})", 7, nullptr).has_value());
    CHECK(!parse_ai_response(R"({"id":7})", 7, nullptr).has_value());
}

// {
//   "責務": {"check_reject_id_mismatch": "id が要求と一致しない応答を捨てることを検査する"},
//   "処理": [
//     "id が違う move 応答を nullopt にし、理由を入れる",
//     "id が違う resign 応答も nullopt にする",
//     "id が文字列の応答は整数ではないとして拒否する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_reject_id_mismatch() {
    std::string error;
    CHECK(!parse_ai_response(R"({"id":8,"move":"1,1,1-2,2,2"})", 7, &error).has_value());
    CHECK(error.find("一致") != std::string::npos);
    CHECK(!parse_ai_response(R"({"id":8,"resign":true})", 7, nullptr).has_value());
    CHECK(!parse_ai_response(R"({"id":"7","move":"1,1,1-2,2,2"})", 7, nullptr).has_value());
}

// {
//   "責務": {"check_reject_unclosed_json": "閉じていない JSON と不正な行を例外なしで拒否することを検査する"},
//   "処理": [
//     "閉じ括弧の無い行を nullopt にし、理由を入れる",
//     "閉じ引用符の無い文字列を含む行を拒否する",
//     "空の行と JSON でない行を拒否する"
//   ],
//   "引数": {},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_reject_unclosed_json() {
    std::string error;
    CHECK(!parse_ai_response(R"({"id":7,"move":"1,1,1-2,2,2")", 7, &error).has_value());
    CHECK(!error.empty());
    CHECK(!parse_ai_response(R"({"id":7,"move":"1,1,1-2,2,2)", 7, nullptr).has_value());
    CHECK(!parse_ai_response(R"({"id":7,"move":)", 7, nullptr).has_value());
    CHECK(!parse_ai_response("", 7, nullptr).has_value());
    CHECK(!parse_ai_response("hello", 7, nullptr).has_value());
    CHECK(!parse_ai_response("{\"id\":7,\"resign\":true}\n{}", 7, nullptr).has_value());
}

} // namespace

int main() {
    check_request_contains_id_and_type();
    check_request_rejects_bad_observation();
    check_parse_move_and_resign();
    check_reject_id_mismatch();
    check_reject_unclosed_json();

    if (g_failures != 0) {
        std::fprintf(stderr, "ai_adapter_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("ai_adapter_test: すべて成功\n");
    return 0;
}

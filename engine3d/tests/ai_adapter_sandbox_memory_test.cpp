// ai_adapter.hpp の sandbox の上限（RLIMIT_AS）が実プロセスで効くことを検査するテストです。
// sh と dd を子プロセスとして起動し、2GiB の入力バッファ確保が既定の 1GiB 上限で失敗すること、上限を 4GiB にすると成功することを確かめます。
// 補助プログラムは新規に作らず、既存の /bin/sh と coreutils の dd だけを使います。失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/ai_adapter.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

using kadoka::shogi3d::AiProcessResult;
using kadoka::shogi3d::AiProcessSpec;
using kadoka::shogi3d::AiProcessStatus;
using kadoka::shogi3d::kAiSandboxDefaultAddressSpaceBytes;
using kadoka::shogi3d::run_ai_process;

// 失敗件数を保持する変数です。
int g_failures = 0;

// 2GiB の確保を試す子のスクリプトです。標準入力を1行読んでから dd で入力バッファを確保し、成功なら ok、失敗なら ng を標準出力へ出します。
// dd は入力が /dev/null のため、確保したバッファのページには触れません。
const char kAllocScript[] =
    "read request; if dd if=/dev/null of=/dev/null bs=2147483648 count=1; then echo ok; else echo ng; fi";

// 2GiB の確保が成功する時の上限（4GiB）です。
constexpr std::uint64_t kLargerAddressSpaceBytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;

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
//   "責務": {"run_alloc_child": "2GiB の確保を試す子プロセスを、指定した RLIMIT_AS の上限で起動する"},
//   "処理": [
//     "program を /bin/sh、引数を -c と確保用のスクリプトにした要求を組み立てる",
//     "sandbox の address_space_bytes に上限を設定し、ネットワーク禁止は外す（本検査はメモリ上限だけを見るため）",
//     "run_ai_process で子を起動し、結果を返す"
//   ],
//   "引数": {"address_space_bytes": "子プロセスの RLIMIT_AS（バイト）"},
//   "戻り値": {"AiProcessResult": "子の実行結果。Ok のとき line が ok（確保成功）か ng（確保失敗）になる"},
//   "補足": "unshare は権限を要するため、環境に依存しないよう deny_network は false にする"
// }
AiProcessResult run_alloc_child(std::uint64_t address_space_bytes) {
    AiProcessSpec spec{};
    spec.program = "/bin/sh";
    spec.args = {"-c", kAllocScript};
    spec.timeout_ms = 5000;
    spec.sandbox.address_space_bytes = address_space_bytes;
    spec.sandbox.deny_network = false;
    return run_ai_process(spec, "request");
}

// {
//   "責務": {"check_alloc_fails_under_default_limit": "既定の 1GiB 上限では 2GiB の確保が失敗することを実プロセスで検査する"},
//   "処理": [
//     "既定の address_space_bytes で子を起動する",
//     "子が起動して ng を返すこと（確保が失敗したこと）を確かめる",
//     "結果を1行だけログへ出す"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_alloc_fails_under_default_limit() {
    const AiProcessResult result = run_alloc_child(kAiSandboxDefaultAddressSpaceBytes);
    CHECK(result.status == AiProcessStatus::Ok);
    CHECK(result.line == "ng");
    if (result.status == AiProcessStatus::Ok && result.line == "ng") {
        std::printf("sandbox 実検査: RLIMIT_AS 1GiB で 2GiB の確保は失敗しました（応答 ng）\n");
    } else {
        std::fprintf(stderr, "sandbox 実検査: 応答が想定と違います (status=%d, 応答=%s, 理由=%s)\n",
                     static_cast<int>(result.status), result.line.c_str(), result.error.c_str());
    }
}

// {
//   "責務": {"check_alloc_succeeds_under_larger_limit": "上限を 4GiB にすると同じ 2GiB の確保が成功することを実プロセスで検査する"},
//   "処理": [
//     "address_space_bytes を 4GiB にして子を起動する",
//     "子が ok を返すこと（確保が成功したこと）を確かめる",
//     "結果を1行だけログへ出す"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_alloc_succeeds_under_larger_limit() {
    const AiProcessResult result = run_alloc_child(kLargerAddressSpaceBytes);
    CHECK(result.status == AiProcessStatus::Ok);
    CHECK(result.line == "ok");
    if (result.status == AiProcessStatus::Ok && result.line == "ok") {
        std::printf("sandbox 実検査: RLIMIT_AS 4GiB では同じ 2GiB の確保が成功しました（応答 ok）\n");
    } else {
        std::fprintf(stderr, "sandbox 実検査: 応答が想定と違います (status=%d, 応答=%s, 理由=%s)\n",
                     static_cast<int>(result.status), result.line.c_str(), result.error.c_str());
    }
}

} // namespace

int main() {
    check_alloc_fails_under_default_limit();
    check_alloc_succeeds_under_larger_limit();

    if (g_failures != 0) {
        std::fprintf(stderr, "ai_adapter_sandbox_memory_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("ai_adapter_sandbox_memory_test: すべて成功\n");
    return 0;
}

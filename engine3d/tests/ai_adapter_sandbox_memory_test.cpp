// ai_adapter.hpp の sandbox の上限（RLIMIT_AS）が実プロセスで効くことを検査するテストです。
// sh と dd を子プロセスとして起動し、2GiB の入力バッファ確保が既定の 1GiB 上限で失敗すること、上限を 4GiB にすると成功することを確かめます。
// 補助プログラムは新規に作らず、既存の /bin/sh と coreutils の dd だけを使います。失敗が1件でもあれば非0で終了します。
// Windows には sh と dd が無いため、このテスト自身を子として起動し、2GiB を VirtualAlloc で確保します（上限は Job Object）。

#include "kadoka/shogi3d/ai_adapter.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <iostream>
#endif

namespace {

using kadoka::shogi3d::AiProcessResult;
using kadoka::shogi3d::AiProcessSpec;
using kadoka::shogi3d::AiProcessStatus;
using kadoka::shogi3d::kAiSandboxDefaultAddressSpaceBytes;
using kadoka::shogi3d::run_ai_process;

// 失敗件数を保持する変数です。
int g_failures = 0;

#ifdef _WIN32

// このテストを子として起動する時の引数です。
const char kAllocChildArg[] = "--alloc-child";

// {
//   "責務": {"alloc_child_main": "子として起動された時に 2GiB の確保を試して結果を出力する"},
//   "処理": [
//     "標準入力を1行読む",
//     "2GiB を VirtualAlloc でコミットし、成功なら ok、失敗なら ng を標準出力へ出す"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"code": "常に 0（確保の成否は出力で伝える）"}
// }
int alloc_child_main() {
    std::string request;
    std::getline(std::cin, request);
    void* block = VirtualAlloc(nullptr, static_cast<SIZE_T>(2147483648ULL), MEM_RESERVE | MEM_COMMIT,
                               PAGE_READWRITE);
    std::puts(block != nullptr ? "ok" : "ng");
    if (block != nullptr) {
        VirtualFree(block, 0, MEM_RELEASE);
    }
    return 0;
}

// {
//   "責務": {"self_path": "このテストの実行ファイルの絶対パスを UTF-8 で返す"},
//   "処理": ["GetModuleFileNameW の結果を UTF-8 に変換する"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"path": "絶対パス。取得に失敗した場合は空文字"}
// }
std::string self_path() {
    wchar_t wide[32768];
    const DWORD length = GetModuleFileNameW(nullptr, wide, 32768);
    if (length == 0 || length >= 32768) {
        return {};
    }
    char utf8[32768 * 3];
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(length), utf8,
                                         static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    return std::string(utf8, static_cast<std::size_t>(size > 0 ? size : 0));
}

#endif

// 2GiB の確保を試す子のスクリプトです。標準入力を1行読んでから dd で入力バッファを確保し、成功なら ok、失敗なら ng を標準出力へ出します。
// dd は入力が /dev/null のため、確保したバッファのページには触れません。
#ifndef _WIN32
const char kAllocScript[] =
    "read request; if dd if=/dev/null of=/dev/null bs=2147483648 count=1; then echo ok; else echo ng; fi";
#endif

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
//   "責務": {"run_alloc_child": "2GiB の確保を試す子プロセスを、指定したメモリ上限（RLIMIT_AS / Job Object）で起動する"},
//   "処理": [
//     "program を /bin/sh、引数を -c と確保用のスクリプトにした要求を組み立てる（Windows ではこのテスト自身と --alloc-child）",
//     "sandbox の address_space_bytes に上限を設定し、ネットワーク禁止は外す（本検査はメモリ上限だけを見るため）",
//     "run_ai_process で子を起動し、結果を返す"
//   ],
//   "引数": {"address_space_bytes": "子プロセスの RLIMIT_AS（バイト）"},
//   "戻り値": {"AiProcessResult": "子の実行結果。Ok のとき line が ok（確保成功）か ng（確保失敗）になる"},
//   "補足": "unshare は権限を要するため、環境に依存しないよう deny_network は false にする"
// }
AiProcessResult run_alloc_child(std::uint64_t address_space_bytes) {
    AiProcessSpec spec{};
#ifdef _WIN32
    spec.program = self_path();
    spec.args = {kAllocChildArg};
#else
    spec.program = "/bin/sh";
    spec.args = {"-c", kAllocScript};
#endif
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

// {
//   "責務": {"main": "メモリ上限の実検査を実行する"},
//   "処理": ["Windows で --alloc-child 付きなら子の処理だけを行う", "2つの検査を実行し、失敗件数で終了コードを決める"],
//   "引数": {"argc": "引数の数（Windows のみ）", "argv": "引数の並び（Windows のみ）"},
//   "戻り値": {"code": "成功は 0、失敗があれば 1"}
// }
#ifdef _WIN32
int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == kAllocChildArg) {
        return alloc_child_main();
    }
#else
int main() {
#endif
    check_alloc_fails_under_default_limit();
    check_alloc_succeeds_under_larger_limit();

    if (g_failures != 0) {
        std::fprintf(stderr, "ai_adapter_sandbox_memory_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("ai_adapter_sandbox_memory_test: すべて成功\n");
    return 0;
}

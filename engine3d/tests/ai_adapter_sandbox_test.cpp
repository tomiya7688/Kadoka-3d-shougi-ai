// ai_adapter.hpp の sandbox の純粋な部分（上限の既定値・環境変数の組み立て・上限の検査）を検査するテストです。
// プロセスは起動しません。標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include "kadoka/shogi3d/ai_adapter.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using kadoka::shogi3d::AiProcessSpec;
using kadoka::shogi3d::AiSandboxLimits;
using kadoka::shogi3d::build_child_environment;
using kadoka::shogi3d::kAiSandboxDefaultAddressSpaceBytes;
using kadoka::shogi3d::kAiSandboxDefaultCpuSeconds;
using kadoka::shogi3d::kAiSandboxDefaultPath;
using kadoka::shogi3d::validate_sandbox_limits;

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
//   "責務": {"check_default_limits": "上限の既定値が設計どおりの定数であることを検査する"},
//   "処理": [
//     "既定値の定数と、構造体の既定値が一致することを確かめる",
//     "CPU 10 秒、アドレス空間 1GiB、PATH は /usr/bin:/bin であることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_default_limits() {
    const AiSandboxLimits limits{};
    CHECK(kAiSandboxDefaultCpuSeconds == 10);
    CHECK(kAiSandboxDefaultAddressSpaceBytes == 1024ULL * 1024ULL * 1024ULL);
    CHECK(std::string(kAiSandboxDefaultPath) == "/usr/bin:/bin");
    CHECK(limits.cpu_seconds == kAiSandboxDefaultCpuSeconds);
    CHECK(limits.address_space_bytes == kAiSandboxDefaultAddressSpaceBytes);
    CHECK(limits.path == "/usr/bin:/bin");
    // AiProcessSpec の既定値も sandbox の既定値を持つことを確かめる。
    const AiProcessSpec spec{};
    CHECK(spec.sandbox.cpu_seconds == kAiSandboxDefaultCpuSeconds);
    CHECK(spec.sandbox.address_space_bytes == kAiSandboxDefaultAddressSpaceBytes);
    CHECK(spec.sandbox.path == "/usr/bin:/bin");
}

// {
//   "責務": {"check_child_environment": "環境変数が PATH の1件だけに固定されることを検査する"},
//   "処理": [
//     "既定の上限から組み立てると PATH=/usr/bin:/bin の1件だけになることを確かめる",
//     "PATH の値を変えると、その値だけが環境変数に入ることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_child_environment() {
    const std::vector<std::string> defaults = build_child_environment(AiSandboxLimits{});
    CHECK(defaults.size() == 1);
    CHECK(defaults.size() == 1 && defaults[0] == "PATH=/usr/bin:/bin");

    AiSandboxLimits custom{};
    custom.path = "/opt/ai/bin";
    const std::vector<std::string> customized = build_child_environment(custom);
    CHECK(customized.size() == 1);
    CHECK(customized.size() == 1 && customized[0] == "PATH=/opt/ai/bin");
}

// {
//   "責務": {"check_validate_sandbox_limits": "0 の上限を拒否し、既定値は受け付けることを検査する"},
//   "処理": [
//     "既定値は valid と判定され、error が空文字になることを確かめる",
//     "cpu_seconds が 0 の場合は拒否され、理由が入ることを確かめる",
//     "address_space_bytes が 0 の場合は拒否され、理由が入ることを確かめる"
//   ],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"なし": "戻り値はない"}
// }
void check_validate_sandbox_limits() {
    std::string error = "前の値";
    CHECK(validate_sandbox_limits(AiSandboxLimits{}, &error));
    CHECK(error.empty());

    AiSandboxLimits zero_cpu{};
    zero_cpu.cpu_seconds = 0;
    error.clear();
    CHECK(!validate_sandbox_limits(zero_cpu, &error));
    CHECK(!error.empty());

    AiSandboxLimits zero_as{};
    zero_as.address_space_bytes = 0;
    error.clear();
    CHECK(!validate_sandbox_limits(zero_as, &error));
    CHECK(!error.empty());

    // error が nullptr でも例外にならず、判定だけを返すことを確かめる。
    CHECK(!validate_sandbox_limits(zero_cpu, nullptr));
    CHECK(validate_sandbox_limits(AiSandboxLimits{}, nullptr));
}

} // namespace

int main() {
    check_default_limits();
    check_child_environment();
    check_validate_sandbox_limits();

    if (g_failures != 0) {
        std::fprintf(stderr, "ai_adapter_sandbox_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::printf("ai_adapter_sandbox_test: すべて成功\n");
    return 0;
}

#ifndef KADOKA_SHOGI3D_AI_ADAPTER_HPP
#define KADOKA_SHOGI3D_AI_ADAPTER_HPP

// 外部 AI プロセスと1行1メッセージの JSON で通信する Adapter を宣言するヘッダです。
// 純粋な処理（要求の組み立て・応答の解析と id の照合）はプロセスを使わずにテストできるように分けています。
// プロセス起動・期限・kill（run_ai_process）だけが POSIX の fork/exec/pipe を使います（設計: ARCHITECTURE.md の「外部 AI 連携の境界」）。

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"AiResponse": "外部 AI の応答（着手または投了）を表す"},
//   "フィールド": {
//     "resign": "true なら投了。false なら from と to の着手",
//     "from": "移動元の座標。1..9。投了のときは未使用",
//     "to": "移動先の座標。1..9。投了のときは未使用"
//   },
//   "補足": {"形式": "応答の move は x,y,z-x,y,z の文字列で、打つ手は表現しない"}
// }
struct AiResponse {
    bool resign{false};    // 投了かどうか
    Square3D from{1, 1, 1}; // 移動元
    Square3D to{1, 1, 1};   // 移動先
};

// {
//   "責務": {"build_choose_move_request": "choose_move 要求の1行 JSON を組み立てる"},
//   "処理": [
//     "observation_json が改行を含まず、1つの完全な JSON オブジェクトであることを確かめる",
//     "{\"id\":id,\"type\":\"choose_move\",\"observation\":...} の形で連結する"
//   ],
//   "引数": {
//     "id": "要求の識別子。応答の id と照合する",
//     "observation_json": "観測の JSON オブジェクト（1行。改行を含まない）",
//     "error": "失敗時に日本語の理由を入れる出力先。nullptr 可"
//   },
//   "戻り値": {"request": "組み立てた1行の要求（改行は含まない）。失敗時は nullopt"},
//   "エラー": "observation_json が不正なら nullopt を返し、error に理由を入れる。例外は投げない",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
std::optional<std::string> build_choose_move_request(std::int64_t id,
                                                     std::string_view observation_json,
                                                     std::string* error);

// {
//   "責務": {"parse_ai_response": "外部 AI の応答1行を解析し、要求の id と照合する"},
//   "処理": [
//     "改行を含む行、閉じていない JSON、余分な末尾文字を理由付きで拒否する",
//     "トップレベルのキーを走査し、id が整数であることを確かめる",
//     "id が expected_id と一致しなければ、その行を捨てる（理由を error に入れる）",
//     "resign が true なら投了、move が文字列なら x,y,z-x,y,z を解析する。両方ある・どちらも無いものは拒否する"
//   ],
//   "引数": {
//     "line": "応答の1行（末尾の改行を含まない）",
//     "expected_id": "照合する要求の id",
//     "error": "拒否した理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"response": "解析に成功した応答。拒否した場合は nullopt"},
//   "エラー": "例外は投げず、拒否は nullopt と error で返す",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える",
//   "補足": {"座標": "各成分は 1..9 の整数のみ受け付ける", "未知のキー": "無視する"}
// }
std::optional<AiResponse> parse_ai_response(std::string_view line,
                                            std::int64_t expected_id,
                                            std::string* error);

// {
//   "責務": {"AiProcessSpec": "外部 AI の起動条件（実行ファイル・引数・期限・出力上限）を表す"},
//   "フィールド": {
//     "program": "実行ファイルの絶対パス。相対パスは拒否する",
//     "args": "argv[1] 以降の引数",
//     "timeout_ms": "壁時計による期限（ミリ秒）。超えたら SIGKILL で止める",
//     "max_output_bytes": "標準出力の上限（バイト）。超えたら kill して拒否する"
//   },
//   "補足": {"環境": "環境変数は PATH だけを固定値で渡す", "未実装": "CPU・メモリ・ネットワークの制限は含まない（設計の未確定事項）"}
// }
struct AiProcessSpec {
    std::string program;                // 実行ファイルの絶対パス
    std::vector<std::string> args;      // 引数
    int timeout_ms{1000};               // 期限（ミリ秒）
    std::size_t max_output_bytes{65536}; // 標準出力の上限（バイト）
};

// {
//   "責務": {"AiProcessStatus": "外部 AI の実行結果の区分を表す"},
//   "値": {
//     "Ok": "期限内に応答行を得た",
//     "SpawnFailed": "起動できなかった（絶対パスでない・fork/exec の失敗を含む）",
//     "Timeout": "期限を超えたため kill した",
//     "OutputTooLarge": "標準出力が上限を超えたため kill した",
//     "IoError": "pipe への書き込み・読み出しに失敗した"
//   }
// }
enum class AiProcessStatus { Ok, SpawnFailed, Timeout, OutputTooLarge, IoError };

// {
//   "責務": {"AiProcessResult": "外部 AI の1回の実行結果を保持する"},
//   "フィールド": {
//     "status": "実行結果の区分",
//     "line": "標準出力の最初の1行（LF と直前の CR を除く）。Ok 以外では空",
//     "error": "失敗時の日本語の理由。Ok のときは空文字"
//   }
// }
struct AiProcessResult {
    AiProcessStatus status{AiProcessStatus::SpawnFailed}; // 実行結果
    std::string line;                                      // 応答の1行
    std::string error;                                     // 失敗理由
};

// {
//   "責務": {"run_ai_process": "外部 AI を1回起動し、要求1行を渡して応答1行を得る"},
//   "処理": [
//     "program が絶対パスか確かめ、標準入出力の pipe と exec 失敗報告用の pipe を作る",
//     "fork し、子では標準入出力を pipe へ繋いで execve する（失敗は親へ報告して終了する）",
//     "親は要求1行を書き込んで入力を閉じ、期限まで標準出力を読む",
//     "期限超過または上限超過なら SIGKILL で止めて回収し、結果の区分を返す",
//     "標準出力の最初の1行を line に入れる"
//   ],
//   "引数": {
//     "spec": "起動条件",
//     "request_line": "渡す要求の1行（末尾の改行は親が付ける）"
//   },
//   "戻り値": {"result": "実行結果の区分・応答行・失敗理由"},
//   "エラー": "失敗は区分と error で返し、例外は投げない",
//   "副作用": "子プロセスを起動して回収する。SIGPIPE の設定は呼び出しの前後で元に戻す",
//   "補足": {"テスト": "ai_adapter_test では呼ばない（プロセスを使わない）"}
// }
AiProcessResult run_ai_process(const AiProcessSpec& spec, std::string_view request_line);

} // namespace kadoka::shogi3d

#endif // KADOKA_SHOGI3D_AI_ADAPTER_HPP

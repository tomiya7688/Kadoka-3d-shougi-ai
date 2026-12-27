// 三次元将棋の学習 Pipeline の最小版（自己対局の生成 → リーグ評価 → 要約）を実行するツールです。
// 学習（モデルの更新）はまだ行わず、既存の generate_selfplay と run_league と bradley_terry を順に呼びます。
// 使い方: pipeline <局数> <seed> <手数上限> <出力先ディレクトリ>
// 出力: selfplay.jsonl、league_games.jsonl、summary.json（1コアで動かすことを想定します）。
// KADOKA_PIPELINE_NO_MAIN を定義してから include すると main は定義されず、テストから関数だけを呼べます。

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/league.hpp"
#include "kadoka/shogi3d/selfplay.hpp"

namespace kadoka::pipeline {

using kadoka::shogi3d::bradley_terry;
using kadoka::shogi3d::generate_selfplay;
using kadoka::shogi3d::LeagueGame;
using kadoka::shogi3d::LeaguePolicy;
using kadoka::shogi3d::parse_league_game_line;
using kadoka::shogi3d::run_league;

// {
//   "責務": {"kBradleyTerryIterations": "Bradley-Terry の MM 法の反復回数を表す定数"},
//   "処理": ["run_pipeline が bradley_terry へ渡す反復回数として使う"],
//   "補足": {"値": "既存の league_test と同じ 200 回とする"}
// }
inline constexpr int kBradleyTerryIterations = 200;

// {
//   "責務": {"PipelineOptions": "Pipeline の実行条件（局数・seed・手数上限・出力先）を保持する"},
//   "フィールド": {
//     "games": "自己対局の局数。リーグの周回数にも使う（1 以上）",
//     "seed": "自己対局とリーグの擬似乱数の種（32 ビット以下）",
//     "max_plies": "1局の手数上限（1 以上）",
//     "out_dir": "出力先ディレクトリ。無ければ作る"
//   }
// }
struct PipelineOptions {
    int games = 1;
    std::uint32_t seed = 1;
    int max_plies = 1;
    std::string out_dir;
};

// {
//   "責務": {"PipelineSummary": "Pipeline の要約（summary.json の中身）を保持する"},
//   "フィールド": {
//     "selfplay_games": "生成した自己対局の局数",
//     "total_plies": "自己対局の総手数（各局ヘッダの plies の合計）",
//     "league_games": "リーグで対局した局数",
//     "strengths": "参加者ごとの Bradley-Terry の強さ（添字が参加者番号）",
//     "elapsed_seconds": "Pipeline の経過秒（壁時計。要約の表示にだけ使い、生成結果には影響しない）"
//   }
// }
struct PipelineSummary {
    int selfplay_games = 0;
    std::int64_t total_plies = 0;
    int league_games = 0;
    std::vector<double> strengths;
    double elapsed_seconds = 0.0;
};

// {
//   "責務": {"sum_selfplay_plies": "自己対局の JSONL から各局ヘッダの plies を合計する"},
//   "処理": [
//     "改行で区切り、行頭が selfplay.header.draft の行だけを対象にする",
//     "その行の \"plies\": の後ろの整数を読み、合計へ足す"
//   ],
//   "引数": {"jsonl": "自己対局の JSONL 全体（局面行を含んでもよい）"},
//   "戻り値": {"total": "全局の手数の合計"},
//   "副作用": "なし",
//   "エラー": "ヘッダ行に plies が無い場合は std::logic_error を投げる",
//   "補足": "局面行は kind が異なるため対象外になる。生成器は手数を戻り値で返さないため、出力から読む"
// }
std::int64_t sum_selfplay_plies(std::string_view jsonl) {
    const std::string_view header_prefix = "{\"kind\":\"kadoka.3d.selfplay.header.draft\"";
    const std::string_view plies_key = "\"plies\":";
    std::int64_t total = 0;
    std::size_t pos = 0;
    while (pos < jsonl.size()) {
        std::size_t end = jsonl.find('\n', pos);
        if (end == std::string_view::npos) {
            end = jsonl.size();
        }
        const std::string_view line = jsonl.substr(pos, end - pos);
        pos = end + 1;
        if (line.substr(0, header_prefix.size()) != header_prefix) {
            continue;
        }
        const std::size_t key = line.find(plies_key);
        if (key == std::string_view::npos) {
            throw std::logic_error("自己対局のヘッダに plies がありません");
        }
        // strtoll は終端付きの文字列を要求するため、数値の部分を複製して読む。
        const std::string number(line.substr(key + plies_key.size()));
        total += std::strtoll(number.c_str(), nullptr, 10);
    }
    return total;
}

// {
//   "責務": {"write_text_file": "文字列を指定のファイルへ書き出す"},
//   "処理": ["バイナリモードで開き、全文を書いて閉じる"],
//   "引数": {"path": "書き出し先のパス", "text": "書き出す文字列"},
//   "戻り値": {"written": "書き出した文字数"},
//   "副作用": "path のファイルを作るか上書きする",
//   "エラー": "開けない・書けない場合は std::runtime_error を投げる",
//   "補足": "生成器の出力を変えずにそのまま保存するため、改行の変換はしない"
// }
std::size_t write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        throw std::runtime_error("出力ファイルを開けません: " + path.string());
    }
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    if (!file) {
        throw std::runtime_error("出力ファイルへ書けませんでした: " + path.string());
    }
    return text.size();
}

// {
//   "責務": {"summary_to_json": "要約を1行の JSON 文字列にする"},
//   "処理": [
//     "キー kind・seed・games・max_plies・total_plies・league_games・strengths・elapsed_seconds を固定の順で並べる",
//     "強さは小数6桁、経過秒は小数3桁で書き、末尾に改行を付ける"
//   ],
//   "引数": {
//     "options": "実行条件",
//     "summary": "要約"
//   },
//   "戻り値": {"json": "summary.json の中身"},
//   "副作用": "なし",
//   "補足": "文字列はすべて英数字と記号のみのため JSON のエスケープは使わない"
// }
std::string summary_to_json(const PipelineOptions& options, const PipelineSummary& summary) {
    char buf[64];
    std::string out = "{\"kind\":\"kadoka.3d.pipeline.summary.draft\",\"seed\":";
    out += std::to_string(options.seed);
    out += ",\"games\":" + std::to_string(summary.selfplay_games);
    out += ",\"max_plies\":" + std::to_string(options.max_plies);
    out += ",\"total_plies\":" + std::to_string(summary.total_plies);
    out += ",\"league_games\":" + std::to_string(summary.league_games);
    out += ",\"strengths\":[";
    for (std::size_t i = 0; i < summary.strengths.size(); ++i) {
        if (i > 0) {
            out += ',';
        }
        std::snprintf(buf, sizeof(buf), "%.6f", summary.strengths[i]);
        out += buf;
    }
    out += "],\"elapsed_seconds\":";
    std::snprintf(buf, sizeof(buf), "%.3f", summary.elapsed_seconds);
    out += buf;
    out += "}\n";
    return out;
}

// {
//   "責務": {"run_pipeline": "自己対局の生成・リーグ評価・要約の3段を順に実行し、3つのファイルを出力先へ書く"},
//   "処理": [
//     "games と max_plies が 1 未満なら例外を投げ、出力先ディレクトリを作る",
//     "generate_selfplay で自己対局を生成し、selfplay.jsonl へ書く。総手数はヘッダの plies から数える",
//     "参加者は UniformRandom と ChooseMove の2つ、周回数は games とし、run_league を呼ぶ",
//     "league_games.jsonl へ書き、bradley_terry で強さを求める",
//     "経過秒を測り、summary.json へ書く"
//   ],
//   "引数": {"options": "実行条件"},
//   "戻り値": {"summary": "書き出した要約と同じ内容"},
//   "副作用": "out_dir に selfplay.jsonl・league_games.jsonl・summary.json を作るか上書きする",
//   "エラー": "条件が不正なら std::invalid_argument を投げる。ファイルの入出力に失敗した場合は例外をそのまま投げる",
//   "補足": "リーグの seed は自己対局と同じ値を使う。局の seed は derive_game_seed で別に導出されるため、両者の乱数は独立である"
// }
PipelineSummary run_pipeline(const PipelineOptions& options) {
    if (options.games < 1 || options.max_plies < 1) {
        throw std::invalid_argument("局数と手数上限は 1 以上にしてください");
    }
    const auto started = std::chrono::steady_clock::now();
    const std::filesystem::path dir(options.out_dir);
    std::filesystem::create_directories(dir);

    // 段1: 自己対局を生成し、総手数を数える。
    std::string selfplay;
    generate_selfplay(options.seed, options.games, options.max_plies, selfplay);
    write_text_file(dir / "selfplay.jsonl", selfplay);

    PipelineSummary summary;
    summary.selfplay_games = options.games;
    summary.total_plies = sum_selfplay_plies(selfplay);

    // 段2: 一様ランダムと深さ1の探索を総当たりさせ、Bradley-Terry で強さを求める。
    const std::vector<LeaguePolicy> participants = {LeaguePolicy::UniformRandom, LeaguePolicy::ChooseMove};
    std::string league_text;
    const std::vector<LeagueGame> league_games =
        run_league(participants, options.seed, options.games, options.max_plies, league_text);
    write_text_file(dir / "league_games.jsonl", league_text);
    summary.league_games = static_cast<int>(league_games.size());
    summary.strengths = bradley_terry(static_cast<int>(participants.size()), league_games,
                                                       kBradleyTerryIterations);

    // 段3: 経過秒を測り、要約を書く。
    const auto finished = std::chrono::steady_clock::now();
    summary.elapsed_seconds = std::chrono::duration<double>(finished - started).count();
    write_text_file(dir / "summary.json", summary_to_json(options, summary));
    return summary;
}

// {
//   "責務": {"parse_decimal": "10 進数の文字列を、上限以下の非負整数として読む"},
//   "処理": [
//     "空文字・数字以外の文字・19 桁を超える長さは不正として拒否する",
//     "値が max を超える場合も不正とする"
//   ],
//   "引数": {
//     "text": "読む文字列",
//     "max": "許す最大値",
//     "value": "読んだ値の出力先"
//   },
//   "戻り値": {"ok": "読めて範囲内なら true"},
//   "副作用": "成功時に value を書き換える",
//   "エラー": "失敗時は false を返す（例外は投げない）",
//   "補足": "負の数と小数はこの関数の対象外として拒否する"
// }
bool parse_decimal(const std::string& text, std::uint64_t max, std::uint64_t& value) {
    if (text.empty() || text.size() > 19) {
        return false;
    }
    std::uint64_t result = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        result = result * 10 + static_cast<std::uint64_t>(c - '0');
    }
    if (result > max) {
        return false;
    }
    value = result;
    return true;
}

// {
//   "責務": {"parse_args": "コマンドライン引数（局数・seed・手数上限・出力先）を読み、実行条件へ変換する"},
//   "処理": [
//     "引数は4つ必要とし、足りない・余る場合は使い方を error に入れて失敗する",
//     "局数と手数上限は 1 以上、seed は 0 以上 2^32−1 以下の整数とする",
//     "出力先は空でない文字列とする"
//   ],
//   "引数": {
//     "argc": "引数の個数（実行ファイル名を含む）",
//     "argv": "引数の配列",
//     "options": "読んだ結果の出力先",
//     "error": "失敗時に日本語の理由を入れる出力先"
//   },
//   "戻り値": {"ok": "成功なら true"},
//   "副作用": "成功時に options を書き換え、失敗時に error を書き換える",
//   "エラー": "例外は投げず、失敗は false で返す",
//   "補足": "使い方: pipeline <局数> <seed> <手数上限> <出力先ディレクトリ>"
// }
bool parse_args(int argc, char** argv, PipelineOptions& options, std::string& error) {
    const std::string usage = "使い方: pipeline <局数> <seed> <手数上限> <出力先ディレクトリ>";
    if (argc != 5) {
        error = usage;
        return false;
    }
    const std::uint64_t int_max = 2147483647ULL;
    std::uint64_t games = 0;
    std::uint64_t seed = 0;
    std::uint64_t max_plies = 0;
    if (!parse_decimal(argv[1], int_max, games) || games < 1) {
        error = "局数は 1 以上の整数にしてください";
        return false;
    }
    if (!parse_decimal(argv[2], 4294967295ULL, seed)) {
        error = "seed は 0 以上 4294967295 以下の整数にしてください";
        return false;
    }
    if (!parse_decimal(argv[3], int_max, max_plies) || max_plies < 1) {
        error = "手数上限は 1 以上の整数にしてください";
        return false;
    }
    if (argv[4][0] == '\0') {
        error = "出力先ディレクトリを指定してください";
        return false;
    }
    options.games = static_cast<int>(games);
    options.seed = static_cast<std::uint32_t>(seed);
    options.max_plies = static_cast<int>(max_plies);
    options.out_dir = argv[4];
    error.clear();
    return true;
}

}  // namespace kadoka::pipeline

#ifndef KADOKA_PIPELINE_NO_MAIN

// {
//   "責務": {"main": "引数を読んで run_pipeline を1回実行し、結果を標準出力へ1行で出す"},
//   "処理": [
//     "parse_args に失敗したら使い方を標準エラーへ出して 2 で終了する",
//     "run_pipeline が例外を投げたら理由を標準エラーへ出して 1 で終了する",
//     "成功時は局数・総手数・リーグの局数・経過秒を1行で出して 0 で終了する"
//   ],
//   "引数": {"argc": "引数の個数", "argv": "引数の配列"},
//   "戻り値": {"status": "終了コード（0 成功、1 実行失敗、2 引数の誤り）"},
//   "副作用": "出力先ディレクトリにファイルを作り、標準出力・標準エラーへ書く",
//   "補足": "学習（モデルの更新）は行わない"
// }
int main(int argc, char** argv) {
    kadoka::pipeline::PipelineOptions options;
    std::string error;
    if (!kadoka::pipeline::parse_args(argc, argv, options, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 2;
    }
    try {
        const kadoka::pipeline::PipelineSummary summary = kadoka::pipeline::run_pipeline(options);
        std::printf("games=%d total_plies=%lld league_games=%d elapsed_seconds=%.3f\n", summary.selfplay_games,
                    static_cast<long long>(summary.total_plies), summary.league_games, summary.elapsed_seconds);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "失敗: %s\n", e.what());
        return 1;
    }
}

#endif  // KADOKA_PIPELINE_NO_MAIN

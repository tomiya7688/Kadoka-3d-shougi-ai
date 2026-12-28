// 自己対局の棋譜の取り込みと再生検証（game_importer）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 検査は (a) 生成した1局の再生一致、(b) 改ざんの検出（非合法手・結果不一致）、(c) 壊れた行の拒否です。

#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kadoka/shogi3d/game_importer.hpp"
#include "kadoka/shogi3d/selfplay.hpp"

namespace {

using kadoka::shogi3d::GameRecord;
using kadoka::shogi3d::generate_selfplay;
using kadoka::shogi3d::import_game_record;
using kadoka::shogi3d::replay_matches_record;

// 失敗件数を数えるカウンタです。
int g_failures = 0;

// {
//   "責務": {"check": "条件が真であることを確認し、偽なら失敗として記録する"},
//   "処理": ["cond が false なら g_failures を増やし、メッセージを標準エラーへ出す"],
//   "引数": {"cond": "確認する条件", "message": "失敗時に表示する説明"},
//   "戻り値": {"ok": "条件が真なら true"},
//   "副作用": "失敗時に g_failures を増やし、標準エラーへ出力する"
// }
bool check(bool cond, const std::string& message) {
    if (!cond) {
        ++g_failures;
        std::fprintf(stderr, "失敗: %s\n", message.c_str());
    }
    return cond;
}

// {
//   "責務": {"split_text_lines": "テスト用に棋譜テキストを改行で行に分ける"},
//   "処理": ["LF の位置で区切り、末尾の改行による空行は作らない"],
//   "引数": {"text": "棋譜テキスト"},
//   "戻り値": {"lines": "改行を含まない行の列"}
// }
std::vector<std::string> split_text_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    for (char c : text) {
        if (c == '\n') {
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

// {
//   "責務": {"join_text_lines": "行の列を改行区切りの棋譜テキストへ戻す"},
//   "処理": ["各行の末尾に LF を付けて連結する"],
//   "引数": {"lines": "改行を含まない行の列"},
//   "戻り値": {"text": "棋譜テキスト（末尾に LF を含む）"}
// }
std::string join_text_lines(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) {
        text += line;
        text += '\n';
    }
    return text;
}

// {
//   "責務": {"replace_first": "文字列中の最初の部分一致を別の文字列へ置き換える"},
//   "処理": ["from の最初の出現を to へ置き換え、出現しなければ何もしない"],
//   "引数": {"text": "対象の文字列", "from": "探す文字列", "to": "置き換える文字列"},
//   "戻り値": {"text": "置き換え後の文字列"}
// }
std::string replace_first(std::string text, const std::string& from, const std::string& to) {
    const std::size_t pos = text.find(from);
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
    return text;
}

// {
//   "責務": {"test_replay_selfplay_game": "seed 1・手数上限 40 の1局を取り込み、再生が記録と一致することを検査する"},
//   "処理": [
//     "generate_selfplay で seed 1、1局、手数上限 40 の棋譜を作る",
//     "import_game_record で取り込み、失敗しないことを確かめる",
//     "replay_matches_record が true を返すことを確かめる"
//   ],
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_replay_selfplay_game() {
    std::string out;
    generate_selfplay(1u, 1, 40, out);
    std::string error;
    const std::optional<GameRecord> record = import_game_record(out, &error);
    if (!check(record.has_value(), "(a) 取り込みに失敗した: " + error)) {
        return;
    }
    check(record->positions.size() == static_cast<std::size_t>(record->plies) + 1,
          "(a) 局面数が手数 + 1 と一致しない");
    error.clear();
    check(replay_matches_record(*record, &error), "(a) 再生が記録と一致しない: " + error);
}

// {
//   "責務": {"test_tampered_game_is_rejected": "改ざんした棋譜が非合法手または結果不一致として検出されることを検査する"},
//   "処理": [
//     "同じ1局の局面行の2行を入れ替え、取り込みは通るが再生で非合法手と判定されることを確かめる",
//     "ヘッダの結果を別の名前へ変え、再生で結果不一致と判定されることを確かめる"
//   ],
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_tampered_game_is_rejected() {
    std::string out;
    generate_selfplay(1u, 1, 40, out);

    // 局面行の2行（1手目と2手目の局面）を入れ替える。
    std::vector<std::string> lines = split_text_lines(out);
    if (!check(lines.size() >= 4, "(b) 行数が足りない")) {
        return;
    }
    std::vector<std::string> swapped = lines;
    std::swap(swapped[1], swapped[2]);
    std::string error;
    const std::optional<GameRecord> moved = import_game_record(join_text_lines(swapped), &error);
    if (check(moved.has_value(), "(b) 入れ替えた棋譜の取り込みに失敗した: " + error)) {
        error.clear();
        check(!replay_matches_record(*moved, &error), "(b) 非合法手を見逃した");
        check(error.find("非合法手") != std::string::npos, "(b) 非合法手の理由が出ていない: " + error);
    }

    // ヘッダの結果を別の名前へ変える。
    // 記録の結果と必ず違う名前へ置き換える（MaxPlyReached 以外なら MaxPlyReached、それなら WhiteWins）。
    const std::string header = lines[0];
    const bool max_ply = header.find("\"result\":\"MaxPlyReached\"") != std::string::npos;
    const std::string new_result = max_ply ? "\"result\":\"WhiteWins\"" : "\"result\":\"MaxPlyReached\"";
    const std::string old_result = max_ply ? "\"result\":\"MaxPlyReached\"" : "\"result\":\"";
    std::vector<std::string> retagged = lines;
    if (max_ply) {
        retagged[0] = replace_first(header, old_result, new_result);
    } else {
        // 結果名の中身だけを差し替える（"result":"名前" の名前部分）。
        const std::size_t begin = header.find(old_result) + old_result.size();
        const std::size_t end = header.find('"', begin);
        retagged[0] = header.substr(0, begin) + "MaxPlyReached" + header.substr(end);
    }
    error.clear();
    const std::optional<GameRecord> wrong = import_game_record(join_text_lines(retagged), &error);
    if (check(wrong.has_value(), "(b) 結果を変えた棋譜の取り込みに失敗した: " + error)) {
        error.clear();
        check(!replay_matches_record(*wrong, &error), "(b) 結果の不一致を見逃した");
        check(error.find("終局結果") != std::string::npos, "(b) 結果不一致の理由が出ていない: " + error);
    }
}

// {
//   "責務": {"test_malformed_lines_are_rejected": "形式が壊れた棋譜が取り込みで拒否されることを検査する"},
//   "処理": [
//     "空の入力、ヘッダだけの入力、局面行の欠落、局面行の破損、未知の結果名、版の不一致、CR を含む行を与える",
//     "いずれも nullopt になり、error に理由が入ることを確かめる"
//   ],
//   "副作用": "g_failures を変更する可能性がある"
// }
void test_malformed_lines_are_rejected() {
    std::string out;
    generate_selfplay(1u, 1, 3, out);
    const std::vector<std::string> lines = split_text_lines(out);
    if (!check(lines.size() >= 3, "(c) 行数が足りない")) {
        return;
    }

    // 各ケースは説明と入力テキスト。
    std::vector<std::pair<std::string, std::string>> cases;
    cases.emplace_back("空の入力", "");
    cases.emplace_back("ヘッダだけ", join_text_lines({lines[0]}));

    std::vector<std::string> missing = lines;
    missing.pop_back();
    cases.emplace_back("局面行の欠落", join_text_lines(missing));

    std::vector<std::string> broken = lines;
    broken[1] = broken[1].substr(0, broken[1].size() / 2);
    cases.emplace_back("局面行の破損", join_text_lines(broken));

    std::vector<std::string> unknown = lines;
    unknown[0] = replace_first(lines[0], "\"result\":\"", "\"result\":\"Unknown");
    cases.emplace_back("未知の結果名", join_text_lines(unknown));

    std::vector<std::string> version = lines;
    version[0] = replace_first(lines[0], "\"generator_version\":1", "\"generator_version\":2");
    cases.emplace_back("版の不一致", join_text_lines(version));

    std::vector<std::string> carriage = lines;
    carriage[1] += "\r";
    cases.emplace_back("CR を含む行", join_text_lines(carriage));

    for (const auto& [label, text] : cases) {
        std::string error;
        const std::optional<GameRecord> record = import_game_record(text, &error);
        check(!record.has_value(), "(c) " + label + " を拒否しなかった");
        check(!error.empty(), "(c) " + label + " の理由が空");
    }
}

}  // namespace

// {
//   "責務": {"main": "棋譜の取り込みと再生検証の検査を順に実行し、失敗があれば非0で終了する"},
//   "処理": [
//     "(a) 1局の再生一致、(b) 改ざんの検出、(c) 壊れた行の拒否を順に検査する",
//     "失敗が1件でもあれば非0を返す"
//   ],
//   "戻り値": {"status": "全件合格なら 0、失敗があれば 1"}
// }
int main() {
    test_replay_selfplay_game();
    test_tampered_game_is_rejected();
    test_malformed_lines_are_rejected();
    if (g_failures != 0) {
        std::fprintf(stderr, "game_importer_test: %d 件失敗\n", g_failures);
        return 1;
    }
    std::puts("game_importer_test: 全件合格");
    return 0;
}

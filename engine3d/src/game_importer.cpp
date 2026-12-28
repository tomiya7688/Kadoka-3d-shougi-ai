// 自己対局の棋譜 JSONL を読み戻し、初期局面から再生して記録と一致するかを検査する実装です。
// 行の読み込みは position_jsonl の parse_jsonl_line、局面の比較は position_json の to_json に任せます。
// 手の復元は legal_moves と apply_move で行い、終局判定は selfplay.cpp の play_one_game と同じ順序です。

#include "kadoka/shogi3d/game_importer.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_json.hpp"
#include "kadoka/shogi3d/position_jsonl.hpp"
#include "kadoka/shogi3d/repetition.hpp"
#include "kadoka/shogi3d/selfplay.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"set_error": "失敗時の理由を error へ入れる（nullptr なら何もしない）"},
//   "処理": ["error が nullptr でなければ、message を代入する"],
//   "引数": {
//     "error": "理由の出力先。nullptr 可",
//     "message": "日本語の理由"
//   },
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
void set_error(std::string* error, const std::string& message) {
    if (error != nullptr) {
        *error = message;
    }
}

// {
//   "責務": {"result_label": "終局理由を棋譜ヘッダに書く英字の名前へ変換する"},
//   "処理": ["selfplay.cpp の result_name と同じ対応で固定の文字列を返す"],
//   "引数": {"result": "終局理由"},
//   "戻り値": {"name": "英字の名前（BlackWins・WhiteWins・Draw・MaxPlyReached）"}
// }
const char* result_label(GameResult result) {
    switch (result) {
        case GameResult::BlackWins:
            return "BlackWins";
        case GameResult::WhiteWins:
            return "WhiteWins";
        case GameResult::Draw:
            return "Draw";
        case GameResult::MaxPlyReached:
            return "MaxPlyReached";
    }
    return "Unknown";
}

// {
//   "責務": {"parse_result_label": "棋譜ヘッダの英字の名前を終局理由へ戻す"},
//   "処理": ["result_label の逆の対応を調べ、既知の名前なら終局理由を返す"],
//   "引数": {"name": "棋譜ヘッダの結果名"},
//   "戻り値": {"result": "終局理由。未知の名前なら nullopt"}
// }
std::optional<GameResult> parse_result_label(std::string_view name) {
    if (name == "BlackWins") {
        return GameResult::BlackWins;
    }
    if (name == "WhiteWins") {
        return GameResult::WhiteWins;
    }
    if (name == "Draw") {
        return GameResult::Draw;
    }
    if (name == "MaxPlyReached") {
        return GameResult::MaxPlyReached;
    }
    return std::nullopt;
}

// {
//   "責務": {"read_uint_field": "ヘッダ文字列から \"key\":数値 の数値を読む"},
//   "処理": [
//     "\"key\": の並びを先頭から探し、直後の数字の並びを読む",
//     "数字が無い、または 19 桁を超える、または 64 bit を超える場合は失敗とする"
//   ],
//   "引数": {
//     "text": "検査するヘッダ行",
//     "key": "キー名（引用符を含まない）",
//     "value": "読んだ値の出力先"
//   },
//   "戻り値": {"found": "読めたら true"},
//   "副作用": "成功時のみ value に値を入れる"
// }
bool read_uint_field(std::string_view text, std::string_view key, std::uint64_t& value) {
    // 検索する接頭辞（例: "seed":）。
    const std::string prefix = "\"" + std::string(key) + "\":";
    const std::size_t found = text.find(prefix);
    if (found == std::string_view::npos) {
        return false;
    }

    // 数字の並びを読む。桁数を制限して桁あふれを防ぐ。
    std::size_t pos = found + prefix.size();
    std::uint64_t result = 0;
    std::size_t digits = 0;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
        if (digits >= 19) {
            return false;
        }
        const std::uint64_t digit = static_cast<std::uint64_t>(text[pos] - '0');
        if (result > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
            return false;
        }
        result = result * 10 + digit;
        ++digits;
        ++pos;
    }
    if (digits == 0) {
        return false;
    }
    value = result;
    return true;
}

// {
//   "責務": {"read_str_field": "ヘッダ文字列から \"key\":\"文字列\" の文字列を読む"},
//   "処理": [
//     "\"key\":\" の並びを先頭から探す",
//     "次の引用符までを値とする。引用符が無ければ失敗とする"
//   ],
//   "引数": {
//     "text": "検査するヘッダ行",
//     "key": "キー名（引用符を含まない）",
//     "value": "読んだ文字列の出力先"
//   },
//   "戻り値": {"found": "読めたら true"},
//   "副作用": "成功時のみ value に文字列を入れる"
// }
bool read_str_field(std::string_view text, std::string_view key, std::string& value) {
    // 検索する接頭辞（例: "result":"）。
    const std::string prefix = "\"" + std::string(key) + "\":\"";
    const std::size_t found = text.find(prefix);
    if (found == std::string_view::npos) {
        return false;
    }
    const std::size_t begin = found + prefix.size();
    const std::size_t end = text.find('"', begin);
    if (end == std::string_view::npos) {
        return false;
    }
    value = std::string(text.substr(begin, end - begin));
    return true;
}

// {
//   "責務": {"split_lines": "棋譜テキストを LF で行に分ける"},
//   "処理": [
//     "末尾に LF が1つあれば取り除く",
//     "LF の位置で区切り、空の行も含めて順に並べる"
//   ],
//   "引数": {"text": "1局分の棋譜テキスト"},
//   "戻り値": {"lines": "行の列（改行を含まない）"},
//   "補足": "行の中の CR は区切らない。CR を含む行は parse_jsonl_line が拒否する"
// }
std::vector<std::string_view> split_lines(std::string_view text) {
    // 末尾の改行は行の区切りとみなさない。
    if (!text.empty() && text.back() == '\n') {
        text.remove_suffix(1);
    }
    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while (true) {
        const std::size_t lf = text.find('\n', start);
        if (lf == std::string_view::npos) {
            lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, lf - start));
        start = lf + 1;
    }
    return lines;
}

// {
//   "責務": {"format_header": "生成器と同じ書式で棋譜ヘッダの1行を組み立てる"},
//   "処理": ["selfplay.cpp の generate_selfplay_from が書くヘッダと同じ順序・同じ書式で文字列を作る"],
//   "引数": {
//     "seed": "生成時の seed",
//     "game": "局番",
//     "generator_version": "生成器の版",
//     "plies": "手数",
//     "result": "終局理由"
//   },
//   "戻り値": {"header": "ヘッダ1行（改行を含まない）"},
//   "補足": "読み込んだ行をこの結果と比べ、書式が生成器と完全に一致することを確かめるために使う"
// }
std::string format_header(std::uint64_t seed, std::uint64_t game, std::uint64_t generator_version,
                          std::uint64_t plies, GameResult result) {
    std::string header = "{\"kind\":\"kadoka.3d.selfplay.header.draft\",\"seed\":";
    header += std::to_string(seed);
    header += ",\"game\":";
    header += std::to_string(game);
    header += ",\"generator_version\":";
    header += std::to_string(generator_version);
    header += ",\"plies\":";
    header += std::to_string(plies);
    header += ",\"result\":\"";
    header += result_label(result);
    header += "\"}";
    return header;
}

// {
//   "責務": {"terminal_result": "局面が終局かどうかを生成器と同じ順序で判定し、終局なら終局理由を返す"},
//   "処理": [
//     "合法手が無ければ手番側の負けとする（先手番なら WhiteWins、後手番なら BlackWins）",
//     "adjudicate_repetition が None 以外なら、その結果を終局理由へ変換する",
//     "どちらにも当たらなければ nullopt を返す"
//   ],
//   "引数": {
//     "history": "千日手の判定に使う局面の履歴（最新が末尾）",
//     "moves": "history の隣接する局面を結ぶ手の列"
//   },
//   "戻り値": {"result": "終局なら終局理由。継続中なら nullopt"},
//   "副作用": "なし",
//   "補足": "判定順は selfplay.cpp の play_one_game と同じ（合法手の有無 → 千日手）"
// }
std::optional<GameResult> terminal_result(const std::vector<Position3D>& history,
                                          const std::vector<Move3D>& moves) {
    const Position3D& current = history.back();
    if (legal_moves(current).empty()) {
        return current.side_to_move() == Color::Black ? GameResult::WhiteWins
                                                      : GameResult::BlackWins;
    }
    const RepetitionResult repetition = adjudicate_repetition(history, moves);
    switch (repetition.status) {
        case RepetitionStatus::PerpetualCheckLossBlack:
            return GameResult::WhiteWins;
        case RepetitionStatus::PerpetualCheckLossWhite:
            return GameResult::BlackWins;
        case RepetitionStatus::Draw:
            return GameResult::Draw;
        case RepetitionStatus::None:
            break;
    }
    return std::nullopt;
}

}  // namespace

// {
//   "責務": {"import_game_record": "1局分の棋譜テキストを検証して GameRecord を作る"},
//   "処理": [
//     "末尾の改行を1つ取り除き、LF で行に分ける（ヘッダ行と局面行の並び）",
//     "先頭行を棋譜ヘッダとして読み、seed・局番・版・手数・結果を取り出す",
//     "取り出した値から生成器と同じ書式でヘッダを組み直し、元の行と完全一致することを確かめる",
//     "手数が 0 以上、局番が 1 以上、版が kGeneratorVersion、結果名が既知であることを確かめる",
//     "残りの各行を parse_jsonl_line で局面に変換し、局面行の数が手数 + 1 と一致することを確かめる"
//   ],
//   "引数": {
//     "line": "1局分のテキスト（ヘッダ行と局面行を改行で区切ったもの）。末尾の改行は任意",
//     "error": "失敗時に日本語の理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"record": "検証に通った棋譜。失敗時は nullopt"},
//   "エラー": "形式が壊れている、または値が範囲外の場合は nullopt を返し、error に理由を入れる（例外は投げない）",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える",
//   "補足": "局面の妥当性（駒配置など）は parse_jsonl_line に任せる。合法手の検査は replay_matches_record で行う"
// }
std::optional<GameRecord> import_game_record(std::string_view line, std::string* error) {
    if (error != nullptr) {
        error->clear();
    }

    const std::vector<std::string_view> lines = split_lines(line);
    if (lines.size() < 2 || lines[0].empty()) {
        set_error(error, "棋譜が空、またはヘッダと局面行が無い");
        return std::nullopt;
    }

    // ヘッダの値を読む。
    std::uint64_t seed = 0;
    std::uint64_t game = 0;
    std::uint64_t generator_version = 0;
    std::uint64_t plies = 0;
    std::string result_name;
    const std::string_view header = lines[0];
    if (!read_uint_field(header, "seed", seed) || !read_uint_field(header, "game", game) ||
        !read_uint_field(header, "generator_version", generator_version) ||
        !read_uint_field(header, "plies", plies) || !read_str_field(header, "result", result_name)) {
        set_error(error, "ヘッダの必須項目（seed・game・generator_version・plies・result）を読めない");
        return std::nullopt;
    }

    // 値の範囲を確かめる。
    if (seed > std::numeric_limits<std::uint32_t>::max()) {
        set_error(error, "ヘッダの seed が 32 bit の範囲を超えている");
        return std::nullopt;
    }
    if (game < 1 || game > static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {
        set_error(error, "ヘッダの局番が 1 以上の範囲にない");
        return std::nullopt;
    }
    if (generator_version != static_cast<std::uint64_t>(kGeneratorVersion)) {
        set_error(error, "ヘッダの生成器の版が対応する版（kGeneratorVersion）と一致しない");
        return std::nullopt;
    }
    if (plies > static_cast<std::uint64_t>(std::numeric_limits<int>::max() - 1)) {
        set_error(error, "ヘッダの手数が範囲を超えている");
        return std::nullopt;
    }
    const std::optional<GameResult> result = parse_result_label(result_name);
    if (!result) {
        set_error(error, "ヘッダの結果名が既知の値ではない: " + result_name);
        return std::nullopt;
    }

    // 生成器と同じ書式で組み直し、元の行と完全一致することを確かめる。
    if (format_header(seed, game, generator_version, plies, *result) != std::string(header)) {
        set_error(error, "ヘッダの書式が生成器の出力と一致しない");
        return std::nullopt;
    }

    // 局面行の数は手数 + 1 と一致しなければならない。
    if (lines.size() - 1 != static_cast<std::size_t>(plies) + 1) {
        set_error(error, "局面行の数が手数 + 1 と一致しない");
        return std::nullopt;
    }

    // 局面行を1行ずつ検証して局面にする。
    GameRecord record;
    record.seed = static_cast<std::uint32_t>(seed);
    record.game = static_cast<int>(game);
    record.generator_version = static_cast<int>(generator_version);
    record.plies = static_cast<int>(plies);
    record.result = *result;
    record.positions.reserve(lines.size() - 1);
    for (std::size_t i = 1; i < lines.size(); ++i) {
        std::string line_error;
        const std::optional<Position3D> pos = parse_jsonl_line(lines[i], &line_error);
        if (!pos) {
            set_error(error, "局面行 " + std::to_string(i) + " が不正: " + line_error);
            return std::nullopt;
        }
        record.positions.push_back(*pos);
    }
    return record;
}

// {
//   "責務": {"replay_matches_record": "棋譜の初期局面から記録の手を合法手として再生し、結果が記録と一致するかを検査する"},
//   "処理": [
//     "positions の長さが plies + 1 と一致することを確かめる",
//     "各手番で、途中の局面に合法手が無い、または千日手の終局条件を満たしていないことを確かめる",
//     "隣接する2局面を結ぶ合法手を legal_moves と apply_move で探し、見つからなければ非合法手として拒否する",
//     "最後の局面で終局理由を決める（合法手が無ければ手番側の負け、千日手なら adjudicate_repetition の結果、どちらでもなければ MaxPlyReached）",
//     "決めた終局理由が record.result と一致するかを確かめる"
//   ],
//   "引数": {
//     "record": "再生して検査する棋譜（import_game_record の結果など）",
//     "error": "不一致・非合法手の理由（日本語）を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"matches": "棋譜が再生と一致すれば true、違反があれば false"},
//   "エラー": "違反（非合法手・途中の終局・結果の不一致）は false を返し、error に理由を入れる（例外は投げない）",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える",
//   "補足": {
//     "手数上限": "棋譜ヘッダに max_plies が無いため、MaxPlyReached の上限到達は検査しない（記録の手数で打ち切られたとみなす）",
//     "千日手": "途中の局面で千日手が成立していれば、生成器はその時点で終局したはずなので不一致とする"
//   }
// }
bool replay_matches_record(const GameRecord& record, std::string* error) {
    if (error != nullptr) {
        error->clear();
    }
    if (record.plies < 0 || record.positions.size() != static_cast<std::size_t>(record.plies) + 1) {
        set_error(error, "局面列の長さが手数 + 1 と一致しない");
        return false;
    }

    // 千日手の判定に使う履歴と、復元した手の列。
    std::vector<Position3D> history{record.positions.front()};
    std::vector<Move3D> moves;
    Position3D current = record.positions.front();

    for (int i = 0; i < record.plies; ++i) {
        // 途中の局面で終局していたなら、生成器はそこで止まっているはずなので不一致とする。
        const std::optional<GameResult> early = terminal_result(history, moves);
        if (early) {
            set_error(error, "第 " + std::to_string(i) + " 手の前の局面で既に終局条件を満たしている（記録の手数と不一致）");
            return false;
        }

        // 記録の次の局面を、合法手を適用した結果として探す。
        const std::string target = to_json(record.positions[static_cast<std::size_t>(i) + 1]);
        std::optional<Move3D> found_move;
        std::optional<Position3D> found_pos;
        for (const Move3D& candidate : legal_moves(current)) {
            std::optional<Position3D> next = apply_move(current, candidate);
            if (next && to_json(*next) == target) {
                found_move = candidate;
                found_pos = std::move(next);
                break;
            }
        }
        if (!found_move) {
            set_error(error, "第 " + std::to_string(i + 1) + " 手が非合法手である（記録の局面に至る合法手が無い）");
            return false;
        }

        moves.push_back(*found_move);
        current = *found_pos;
        history.push_back(current);
    }

    // 最後の局面で終局理由を決め、記録と比べる。
    // 手数上限は棋譜に無いため、終局条件が無ければ MaxPlyReached とみなす。
    const GameResult replayed = terminal_result(history, moves).value_or(GameResult::MaxPlyReached);
    if (replayed != record.result) {
        set_error(error, std::string("終局結果が記録と一致しない（記録: ") + result_label(record.result) +
                             "、再生: " + result_label(replayed) + "）");
        return false;
    }
    return true;
}

}  // namespace kadoka::shogi3d

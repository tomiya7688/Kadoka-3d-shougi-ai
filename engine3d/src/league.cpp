// 三次元将棋のリーグ（総当たり対局と Bradley-Terry 評価）の実装です。
// 局の seed は splitmix64 で組の番号と周回の番号から導出し、手の選択と終局判定は selfplay と同じ順序で行います。
// 勝敗は手数だけで決め、壁時計は使いません。

#include "kadoka/shogi3d/league.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/repetition.hpp"
#include "kadoka/shogi3d/search.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// league_games.jsonl の1行の kind 値です（暫定 schema）。
constexpr const char* kLeagueGameKind = "kadoka.3d.league.game.draft";

// ChooseMove 方策が choose_move に渡す探索の深さです。
constexpr int kLeagueChooseDepth = 1;

// {
//   "責務": {"uniform_index64": "64ビット乱数から 0 以上 n 未満の整数を一様に選ぶ"},
//   "処理": [
//     "棄却しきい値 threshold = 2^64 mod n を求める",
//     "乱数が threshold 以上になるまで引き直す",
//     "採用した乱数を n で割った余りを返す"
//   ],
//   "引数": {
//     "rng": "擬似乱数の生成器（呼び出しごとに状態が進む）",
//     "n": "選択肢の数（1 以上）"
//   },
//   "戻り値": {"index": "0 以上 n 未満の一様な整数"},
//   "副作用": "rng の内部状態を進める",
//   "補足": "std::uniform_int_distribution は処理系で結果が異なるため使わない"
// }
std::uint64_t uniform_index64(std::mt19937_64& rng, std::uint64_t n) {
    // 2^64 を n で割った余り。これ未満の乱数を捨てると残りは n の倍数個になる。
    const std::uint64_t threshold = (0ull - n) % n;
    while (true) {
        const std::uint64_t r = rng();
        if (r >= threshold) {
            return r % n;
        }
    }
}

// {
//   "責務": {"pick_move": "方策に従って現局面の合法手から1手を選ぶ"},
//   "処理": [
//     "UniformRandom は legal から局の乱数で一様に1手を選ぶ",
//     "ChooseMove は choose_move（深さ kLeagueChooseDepth）の結果を使う"
//   ],
//   "引数": {
//     "policy": "参加者の方策",
//     "current": "手番側の局面",
//     "legal": "current の合法手（空でないこと）",
//     "rng": "局の擬似乱数の生成器"
//   },
//   "戻り値": {"move": "選ばれた指し手"},
//   "副作用": "UniformRandom の場合のみ rng の状態が進む",
//   "エラー": "ChooseMove が指し手を返さなかった場合は std::logic_error を投げる"
// }
Move3D pick_move(LeaguePolicy policy, const Position3D& current, const std::vector<Move3D>& legal,
                 std::mt19937_64& rng) {
    if (policy == LeaguePolicy::UniformRandom) {
        return legal[static_cast<std::size_t>(uniform_index64(rng, legal.size()))];
    }
    const std::optional<Move3D> move = choose_move(current, kLeagueChooseDepth);
    if (!move) {
        throw std::logic_error("run_league: choose_move が合法手を返さなかった（実装の不整合）");
    }
    return *move;
}

// {
//   "責務": {"play_league_game": "初期局面から1局を方策に従って進め、終局理由と手数を返す"},
//   "処理": [
//     "手番ごとに legal_moves を求め、無ければ手番側の負けとする",
//     "履歴に対して adjudicate_repetition を呼び、None 以外なら千日手の結果とする",
//     "手数が max_plies に達していれば MaxPlyReached とする",
//     "手番側の方策で1手を選び、apply_move で適用する"
//   ],
//   "引数": {
//     "black_policy": "先手の方策",
//     "white_policy": "後手の方策",
//     "seed": "この局の擬似乱数の種",
//     "max_plies": "1局の手数上限",
//     "plies": "進めた手数の出力先"
//   },
//   "戻り値": {"result": "終局理由"},
//   "副作用": "plies に手数を入れる",
//   "エラー": "apply_move が合法手に対して nullopt を返した場合は std::logic_error を投げる",
//   "補足": "判定順は generate_selfplay_from と同じ（合法手の有無 → 千日手 → 手数上限）"
// }
GameResult play_league_game(LeaguePolicy black_policy, LeaguePolicy white_policy, std::uint64_t seed,
                            int max_plies, int& plies) {
    // 局ごとに新しい乱数列を作るので、局の結果は他の局に依存しない。
    std::mt19937_64 rng(seed);
    Position3D current = make_initial_position();
    // 千日手の判定に使う局面と手の履歴（開始局面を含む）。
    std::vector<Position3D> history{current};
    std::vector<Move3D> moves;
    plies = 0;

    while (true) {
        const std::vector<Move3D> legal = legal_moves(current);
        if (legal.empty()) {
            return current.side_to_move() == Color::Black ? GameResult::WhiteWins : GameResult::BlackWins;
        }

        // 千日手を判定する。生成器と同じ判定順を保つ。
        const RepetitionResult repetition = adjudicate_repetition(history, moves);
        if (repetition.status != RepetitionStatus::None) {
            if (repetition.status == RepetitionStatus::PerpetualCheckLossBlack) {
                return GameResult::WhiteWins;
            }
            if (repetition.status == RepetitionStatus::PerpetualCheckLossWhite) {
                return GameResult::BlackWins;
            }
            return GameResult::Draw;
        }

        // 手数上限に達したら打ち切る。
        if (plies >= max_plies) {
            return GameResult::MaxPlyReached;
        }

        // 手番側の方策で1手を選んで適用する。
        const LeaguePolicy policy = current.side_to_move() == Color::Black ? black_policy : white_policy;
        const Move3D chosen = pick_move(policy, current, legal, rng);
        const std::optional<Position3D> next = apply_move(current, chosen);
        if (!next) {
            throw std::logic_error("run_league: 合法手の適用に失敗した（実装の不整合）");
        }
        current = *next;
        moves.push_back(chosen);
        history.push_back(current);
        ++plies;
    }
}

// {
//   "責務": {"result_name": "終局理由を JSON に入れる英字の名前へ変換する"},
//   "処理": ["GameResult の各値を固定の文字列へ対応させる"],
//   "引数": {"result": "終局理由"},
//   "戻り値": {"name": "英字の名前（BlackWins・WhiteWins・Draw・MaxPlyReached）"}
// }
const char* result_name(GameResult result) {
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
//   "責務": {"parse_result_name": "英字の名前を終局理由へ戻す"},
//   "処理": ["result_name の4つの名前だけを受け付け、それ以外は false を返す"],
//   "引数": {
//     "name": "英字の名前",
//     "result": "変換後の終局理由の出力先"
//   },
//   "戻り値": {"ok": "名前が有効なら true"},
//   "副作用": "成功時に result へ値を入れる"
// }
bool parse_result_name(std::string_view name, GameResult& result) {
    if (name == "BlackWins") {
        result = GameResult::BlackWins;
    } else if (name == "WhiteWins") {
        result = GameResult::WhiteWins;
    } else if (name == "Draw") {
        result = GameResult::Draw;
    } else if (name == "MaxPlyReached") {
        result = GameResult::MaxPlyReached;
    } else {
        return false;
    }
    return true;
}

// {
//   "責務": {"black_score": "終局理由から先手の得点（勝ち 1、引き分け 0.5、負け 0）を求める"},
//   "処理": ["BlackWins は 1、WhiteWins は 0、Draw と MaxPlyReached は 0.5 を返す"],
//   "引数": {"result": "終局理由"},
//   "戻り値": {"score": "先手の得点"},
//   "補足": "手数上限による打ち切りは引き分けとして扱う"
// }
double black_score(GameResult result) {
    switch (result) {
        case GameResult::BlackWins:
            return 1.0;
        case GameResult::WhiteWins:
            return 0.0;
        case GameResult::Draw:
        case GameResult::MaxPlyReached:
            return 0.5;
    }
    return 0.5;
}

// 平らな JSON オブジェクトの1つの値です（文字列か非負整数）。
struct FlatValue {
    bool is_string = false;
    std::string text;
    std::uint64_t number = 0;
};

// {
//   "責務": {"read_flat_object": "キーが重複しない平らな JSON オブジェクトを、キーと値の対応へ読む"},
//   "処理": [
//     "先頭の '{' と末尾の '}' を確認し、末尾の後ろに文字が無いことを確かめる",
//     "各キーは '\"' で囲んだ文字列（エスケープ無し）とし、':' の後に文字列か非負整数の値を読む",
//     "同じキーが2回出たら拒否する"
//   ],
//   "引数": {
//     "line": "読み込む文字列",
//     "fields": "読んだキーと値の出力先",
//     "error": "失敗時に日本語の理由を入れる出力先"
//   },
//   "戻り値": {"ok": "読めたら true"},
//   "副作用": "成功・失敗に関わらず fields を書き換える",
//   "補足": "league_games.jsonl の行だけを対象にした最小の読み込みである"
// }
bool read_flat_object(std::string_view line, std::map<std::string, FlatValue>& fields, std::string& error) {
    std::size_t pos = 0;

    // 指定の1文字を読めたら進める。
    auto expect = [&](char c) {
        if (pos < line.size() && line[pos] == c) {
            ++pos;
            return true;
        }
        return false;
    };

    // '"' で囲んだ文字列を読む（エスケープは拒否する）。
    auto read_string = [&](std::string& out) {
        if (!expect('"')) {
            return false;
        }
        const std::size_t end = line.find('"', pos);
        if (end == std::string_view::npos) {
            return false;
        }
        const std::string_view body = line.substr(pos, end - pos);
        if (body.find('\\') != std::string_view::npos) {
            return false;
        }
        out.assign(body);
        pos = end + 1;
        return true;
    };

    if (!expect('{')) {
        error = "先頭が '{' ではありません";
        return false;
    }
    if (expect('}')) {
        error = "キーが1つもありません";
        return false;
    }
    while (true) {
        std::string key;
        if (!read_string(key)) {
            error = "キーの文字列が不正です";
            return false;
        }
        if (!expect(':')) {
            error = "':' がありません";
            return false;
        }
        FlatValue value;
        if (pos < line.size() && line[pos] == '"') {
            value.is_string = true;
            if (!read_string(value.text)) {
                error = "文字列の値が不正です";
                return false;
            }
        } else {
            if (pos >= line.size() || line[pos] < '0' || line[pos] > '9') {
                error = "値が非負整数でも文字列でもありません";
                return false;
            }
            std::uint64_t number = 0;
            while (pos < line.size() && line[pos] >= '0' && line[pos] <= '9') {
                const std::uint64_t digit = static_cast<std::uint64_t>(line[pos] - '0');
                // 64ビットを超える値は拒否する。
                if (number > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
                    error = "整数が大きすぎます";
                    return false;
                }
                number = number * 10 + digit;
                ++pos;
            }
            value.number = number;
        }
        if (fields.count(key) != 0) {
            error = "キーが重複しています: " + key;
            return false;
        }
        fields.emplace(key, value);
        if (expect(',')) {
            continue;
        }
        if (expect('}')) {
            break;
        }
        error = "',' か '}' がありません";
        return false;
    }
    if (pos != line.size()) {
        error = "オブジェクトの後ろに余分な文字があります";
        return false;
    }
    return true;
}

// {
//   "責務": {"take_int": "読んだフィールドから int の範囲の非負整数を取り出す"},
//   "処理": ["キーが無い・文字列である・範囲外なら false を返す"],
//   "引数": {
//     "fields": "読んだキーと値",
//     "key": "取り出すキー",
//     "out": "取り出した値の出力先"
//   },
//   "戻り値": {"ok": "取り出せたら true"},
//   "副作用": "成功時に out へ値を入れる"
// }
bool take_int(const std::map<std::string, FlatValue>& fields, const char* key, int& out) {
    const auto it = fields.find(key);
    if (it == fields.end() || it->second.is_string ||
        it->second.number > static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {
        return false;
    }
    out = static_cast<int>(it->second.number);
    return true;
}

}  // namespace

// {
//   "責務": {"splitmix64": "64 ビット整数から決定的な64ビット整数を作る（seed の混合に使う）"},
//   "処理": ["Steele らの splitmix64 の混合関数をそのまま適用する"],
//   "引数": {"x": "入力の64ビット整数"},
//   "戻り値": {"mixed": "混合後の64ビット整数。同じ入力なら常に同じ値"},
//   "副作用": "なし",
//   "補足": "既存の seed 方式（seed を std::mt19937 へ渡す）と同じく、seed は整数の列から決定的に作る"
// }
std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

// {
//   "責務": {"derive_game_seed": "リーグの seed から、組の番号と周回の番号に対応する局の seed を導出する"},
//   "処理": [
//     "league_seed を splitmix64 で混合し、その値に pairing_index を混ぜて再度混合する",
//     "得た値に round を混ぜて最後に混合し、その64ビット値を返す"
//   ],
//   "引数": {
//     "league_seed": "リーグ全体の seed",
//     "pairing_index": "総当たり表の中の組の番号（0 始まり）",
//     "round": "周回の番号（1 始まり）"
//   },
//   "戻り値": {"seed": "局の擬似乱数の種。同じ引数なら常に同じ値"},
//   "副作用": "なし",
//   "補足": "局の seed は局の順序や他の局の結果に依存しないため、途中から再開しても同じ局は同じ結果になる"
// }
std::uint64_t derive_game_seed(std::uint64_t league_seed, std::size_t pairing_index, int round) {
    std::uint64_t h = splitmix64(league_seed);
    h = splitmix64(h ^ static_cast<std::uint64_t>(pairing_index));
    h = splitmix64(h ^ static_cast<std::uint64_t>(round));
    return h;
}

// {
//   "責務": {"round_robin_pairings": "n 人の参加者の全ての組を、先後を入れ替えた組も含めて固定の順序で列挙する"},
//   "処理": [
//     "先手を 0 から n−1 まで、後手を 0 から n−1 まで順に回す",
//     "先手と後手が同じ組（自分自身との対局）は除く"
//   ],
//   "引数": {"n": "参加者の数（0 以上）"},
//   "戻り値": {"pairings": "n(n−1) 個の組を、先手の番号・後手の番号の順で並べた列。n が 0 か 1 なら空"},
//   "副作用": "なし",
//   "エラー": "n が負なら std::invalid_argument を投げる",
//   "補足": "同じ n なら常に同じ順序になるため、組の番号は局の seed の導出に使える"
// }
std::vector<Pairing> round_robin_pairings(int n) {
    if (n < 0) {
        throw std::invalid_argument("round_robin_pairings: n は 0 以上である必要があります");
    }
    std::vector<Pairing> pairings;
    for (int black = 0; black < n; ++black) {
        for (int white = 0; white < n; ++white) {
            if (black != white) {
                pairings.push_back(Pairing{black, white});
            }
        }
    }
    return pairings;
}

// {
//   "責務": {"append_league_game_line": "1局の結果を1行の JSON として出力へ追記する"},
//   "処理": [
//     "キー kind・game・round・pairing・black・white・seed・plies・result を固定の順で並べる",
//     "文字列はすべて英数字なので JSON のエスケープは使わない",
//     "末尾に改行を1つ付けて out へ追記する"
//   ],
//   "引数": {
//     "out": "追記先の文字列。既存の内容は消さない",
//     "game": "書き出す局の結果"
//   },
//   "戻り値": {"appended": "追記した文字数"},
//   "副作用": "out に1行分の文字列を追記する",
//   "補足": "1行は league_games.jsonl の1局に対応し、局面は含まない"
// }
std::size_t append_league_game_line(std::string& out, const LeagueGame& game) {
    const std::size_t before = out.size();
    out += "{\"kind\":\"";
    out += kLeagueGameKind;
    out += "\",\"game\":" + std::to_string(game.game);
    out += ",\"round\":" + std::to_string(game.round);
    out += ",\"pairing\":" + std::to_string(game.pairing);
    out += ",\"black\":" + std::to_string(game.black);
    out += ",\"white\":" + std::to_string(game.white);
    out += ",\"seed\":" + std::to_string(game.seed);
    out += ",\"plies\":" + std::to_string(game.plies);
    out += ",\"result\":\"";
    out += result_name(game.result);
    out += "\"}\n";
    return out.size() - before;
}

// {
//   "責務": {"parse_league_game_line": "league_games.jsonl の1行を検証して1局の結果へ戻す"},
//   "処理": [
//     "改行文字（LF・CR）を含む入力は構文不正として拒否する",
//     "平らな JSON オブジェクトとして読み、キーの重複・欠落・余分なキーを拒否する",
//     "kind が kadoka.3d.league.game.draft であることと、各値の型と範囲を検査する"
//   ],
//   "引数": {
//     "line": "読み込む1行の文字列（末尾の改行を含まない）",
//     "error": "失敗時に日本語の理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"game": "検証に通った1局の結果。失敗時は nullopt"},
//   "エラー": "検証に失敗した場合は nullopt を返し、error に理由を入れる",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える",
//   "補足": "既存の parse_jsonl_line は局面の行を読む関数のため、結果の行はこの関数で読む"
// }
std::optional<LeagueGame> parse_league_game_line(std::string_view line, std::string* error) {
    std::string message;
    auto fail = [&](const std::string& why) {
        if (error != nullptr) {
            *error = why;
        }
        return std::nullopt;
    };

    if (line.find('\n') != std::string_view::npos || line.find('\r') != std::string_view::npos) {
        return fail("改行を含む行は拒否します");
    }

    std::map<std::string, FlatValue> fields;
    if (!read_flat_object(line, fields, message)) {
        return fail("JSON の構文が不正です: " + message);
    }
    if (fields.size() != 9) {
        return fail("キーの数が仕様と一致しません");
    }

    const auto kind = fields.find("kind");
    if (kind == fields.end() || !kind->second.is_string || kind->second.text != kLeagueGameKind) {
        return fail("kind が不正です");
    }

    LeagueGame game;
    if (!take_int(fields, "game", game.game) || !take_int(fields, "round", game.round) ||
        !take_int(fields, "pairing", game.pairing) || !take_int(fields, "black", game.black) ||
        !take_int(fields, "white", game.white) || !take_int(fields, "plies", game.plies)) {
        return fail("整数の項目が不正です");
    }
    const auto seed = fields.find("seed");
    if (seed == fields.end() || seed->second.is_string) {
        return fail("seed が不正です");
    }
    game.seed = seed->second.number;

    const auto result = fields.find("result");
    if (result == fields.end() || !result->second.is_string ||
        !parse_result_name(result->second.text, game.result)) {
        return fail("result が不正です");
    }

    if (error != nullptr) {
        error->clear();
    }
    return game;
}

// {
//   "責務": {"run_league": "参加者を総当たりで rounds 周させ、各局を seed 付きで対局させて結果を out へ追記する"},
//   "処理": [
//     "rounds と max_plies が負なら std::invalid_argument を投げる",
//     "round_robin_pairings で組の列を作り、周回ごとに組の順に局を進める",
//     "各局の seed は derive_game_seed(seed, 組の番号, 周回) で導出する",
//     "局は初期局面から始め、手番ごとに合法手を求める。無ければ手番側の負けとする",
//     "千日手は adjudicate_repetition で判定し、手数上限は max_plies で判定する（生成器と同じ判定順）",
//     "手の選択は参加者の方策に従い、UniformRandom は局の乱数で選ぶ",
//     "局の結果を append_league_game_line で out へ1行ずつ追記する"
//   ],
//   "引数": {
//     "participants": "参加者ごとの方策。添字が参加者番号になる",
//     "seed": "リーグ全体の擬似乱数の種",
//     "rounds": "総当たりを回す周回数（0 以上）",
//     "max_plies": "1局の手数上限（0 以上）",
//     "out": "追記先の文字列。既存の内容は消さない"
//   },
//   "戻り値": {"games": "実行した局の結果を、局番号の順に並べた列"},
//   "副作用": "out に局の行を追記する",
//   "エラー": "rounds または max_plies が負なら std::invalid_argument を投げる。合法手の適用に失敗した場合は std::logic_error を投げる",
//   "補足": "壁時計は使わず、同じ引数なら結果と out の内容は完全に一致する"
// }
std::vector<LeagueGame> run_league(const std::vector<LeaguePolicy>& participants, std::uint64_t seed,
                                   int rounds, int max_plies, std::string& out) {
    if (rounds < 0 || max_plies < 0) {
        throw std::invalid_argument("run_league: rounds と max_plies は 0 以上である必要があります");
    }

    const std::vector<Pairing> pairings = round_robin_pairings(static_cast<int>(participants.size()));
    std::vector<LeagueGame> games;
    int game_no = 0;
    for (int round = 1; round <= rounds; ++round) {
        for (std::size_t p = 0; p < pairings.size(); ++p) {
            ++game_no;
            LeagueGame game;
            game.game = game_no;
            game.round = round;
            game.pairing = static_cast<int>(p);
            game.black = pairings[p].black;
            game.white = pairings[p].white;
            game.seed = derive_game_seed(seed, p, round);
            game.result = play_league_game(participants[static_cast<std::size_t>(game.black)],
                                           participants[static_cast<std::size_t>(game.white)], game.seed,
                                           max_plies, game.plies);
            append_league_game_line(out, game);
            games.push_back(game);
        }
    }
    return games;
}

// {
//   "責務": {"bradley_terry": "局の結果から参加者ごとの Bradley-Terry の強さを MM 法の反復で求める"},
//   "処理": [
//     "参加者 i の勝ち点 W_i を、勝ちを 1、引き分けを 0.5、負けを 0 として合計する",
//     "組 (i, j) の対局数 n_ij を数える",
//     "強さ p を 1 で初期化し、p_i ← W_i / Σ_{j≠i} n_ij /(p_i + p_j) を iterations 回繰り返す",
//     "各反復の後に強さの合計が参加者数になるよう正規化する"
//   ],
//   "引数": {
//     "n": "参加者の数（0 以上）",
//     "games": "局の結果の列。black と white は 0 以上 n 未満である必要がある",
//     "iterations": "MM 法の反復回数（0 以上）"
//   },
//   "戻り値": {"strengths": "参加者ごとの強さ（添字が参加者番号）。対局の無い参加者は 0 に近づく"},
//   "副作用": "なし",
//   "エラー": "n か iterations が負、または局の番号が範囲外、先手と後手が同じなら std::invalid_argument を投げる",
//   "補足": {
//     "引き分け": "MaxPlyReached も引き分けとして 0.5 勝に数える",
//     "分母が0の項": "p_i + p_j が0の項は寄与しないものとして除く（0除算を避ける）"
//   }
// }
std::vector<double> bradley_terry(int n, const std::vector<LeagueGame>& games, int iterations) {
    if (n < 0 || iterations < 0) {
        throw std::invalid_argument("bradley_terry: n と iterations は 0 以上である必要があります");
    }

    // 勝ち点 W_i と対局数の行列 n_ij を集計する。
    std::vector<double> wins(static_cast<std::size_t>(n), 0.0);
    std::vector<std::vector<double>> counts(static_cast<std::size_t>(n),
                                            std::vector<double>(static_cast<std::size_t>(n), 0.0));
    for (const LeagueGame& g : games) {
        if (g.black < 0 || g.black >= n || g.white < 0 || g.white >= n || g.black == g.white) {
            throw std::invalid_argument("bradley_terry: 局の参加者番号が不正です");
        }
        const auto b = static_cast<std::size_t>(g.black);
        const auto w = static_cast<std::size_t>(g.white);
        const double s = black_score(g.result);
        wins[b] += s;
        wins[w] += 1.0 - s;
        counts[b][w] += 1.0;
        counts[w][b] += 1.0;
    }

    // MM 法の反復（強さは 1 から始める）。
    std::vector<double> strengths(static_cast<std::size_t>(n), 1.0);
    for (int iter = 0; iter < iterations; ++iter) {
        std::vector<double> next = strengths;
        for (std::size_t i = 0; i < strengths.size(); ++i) {
            double denom = 0.0;
            for (std::size_t j = 0; j < strengths.size(); ++j) {
                if (j == i || counts[i][j] == 0.0 || strengths[i] + strengths[j] == 0.0) {
                    continue;
                }
                denom += counts[i][j] / (strengths[i] + strengths[j]);
            }
            // 対局の無い参加者は値を変えない。
            if (denom > 0.0) {
                next[i] = wins[i] / denom;
            }
        }

        // 合計を参加者数に合わせて、反復ごとのスケールのずれを消す。
        double sum = 0.0;
        for (double v : next) {
            sum += v;
        }
        if (sum > 0.0) {
            const double scale = static_cast<double>(n) / sum;
            for (double& v : next) {
                v *= scale;
            }
        }
        strengths = next;
    }
    return strengths;
}

}  // namespace kadoka::shogi3d

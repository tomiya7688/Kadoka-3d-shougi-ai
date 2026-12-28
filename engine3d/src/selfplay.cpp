// 三次元将棋の seed 付き自己対局生成の実装です。
// 手の選択だけを seed 付きの乱数で行い、終局判定は headless_game の play_out と同じ順序で行います。
// 局面の書き出しは position_jsonl の append_jsonl_line に任せます。

#include "kadoka/shogi3d/selfplay.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_jsonl.hpp"
#include "kadoka/shogi3d/repetition.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"uniform_index": "擬似乱数から 0 以上 n 未満の整数を一様に選ぶ"},
//   "処理": [
//     "棄却しきい値 threshold = 2^32 mod n を求める",
//     "乱数が threshold 以上になるまで引き直す（残りの範囲は n の倍数になり偏りが出ない）",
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
std::uint32_t uniform_index(std::mt19937& rng, std::uint32_t n) {
    // 2^32 を n で割った余り。これ未満の乱数を捨てると残りは n の倍数個になる。
    const std::uint32_t threshold = (0u - n) % n;
    while (true) {
        const std::uint32_t r = rng();
        if (r >= threshold) {
            return r % n;
        }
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
//   "責務": {"play_one_game": "start から1局を乱数で進め、局面行を positions へ、終局理由を戻り値へ書く"},
//   "処理": [
//     "start を開始局面として複製し、各手番で legal_moves を求め、無ければ手番側の負けとする（play_out と同じ判定順）",
//     "履歴に対して adjudicate_repetition を呼び、None 以外なら千日手の結果とする",
//     "手数が max_plies に達していれば MaxPlyReached とする",
//     "合法手から uniform_index で1手を選び、apply_move で適用する",
//     "各局面（開始局面と適用後の局面）を append_jsonl_line で positions へ追記する"
//   ],
//   "引数": {
//     "start": "1局の開始局面（呼び出し側の値は変えない）",
//     "rng": "手の選択に使う擬似乱数の生成器",
//     "max_plies": "1局の手数上限",
//     "positions": "局面行の追記先。既存の内容は消さない",
//     "plies": "進めた手数の出力先"
//   },
//   "戻り値": {"result": "終局理由"},
//   "副作用": "rng の状態と positions が進む。plies に手数を入れる",
//   "エラー": "apply_move が合法手に対して nullopt を返した場合は std::logic_error を投げる",
//   "補足": "千日手と手数上限の判定は暫定（Issue #4〜#10で確定）"
// }
GameResult play_one_game(const Position3D& start, std::mt19937& rng, int max_plies, std::string& positions,
                         int& plies) {
    Position3D current = start;
    // 千日手の判定に使う局面の履歴（開始局面を含む）。
    std::vector<Position3D> history;
    std::vector<Move3D> moves;
    history.push_back(current);
    plies = 0;

    while (true) {
        // 手番側の合法手を求める。無ければ手番側の負けとする。
        const std::vector<Move3D> legal = legal_moves(current);
        if (legal.empty()) {
            // 局面行は履歴の全局面を最後に書く。
            for (const Position3D& h : history) {
                append_jsonl_line(positions, h);
            }
            return current.side_to_move() == Color::Black ? GameResult::WhiteWins
                                                          : GameResult::BlackWins;
        }

        // 千日手を判定する。play_out と同じ判定順を保つ。
        const RepetitionResult repetition = adjudicate_repetition(history, moves);
        if (repetition.status != RepetitionStatus::None) {
            for (const Position3D& h : history) {
                append_jsonl_line(positions, h);
            }
            switch (repetition.status) {
                case RepetitionStatus::PerpetualCheckLossBlack:
                    return GameResult::WhiteWins;
                case RepetitionStatus::PerpetualCheckLossWhite:
                    return GameResult::BlackWins;
                case RepetitionStatus::Draw:
                case RepetitionStatus::None:
                    return GameResult::Draw;
            }
        }

        // 手数上限に達したら打ち切る。
        if (plies >= max_plies) {
            for (const Position3D& h : history) {
                append_jsonl_line(positions, h);
            }
            return GameResult::MaxPlyReached;
        }

        // 合法手から seed 付きの乱数で1手を選んで適用する。
        const std::uint32_t pick = uniform_index(rng, static_cast<std::uint32_t>(legal.size()));
        const Move3D& chosen = legal[pick];
        const std::optional<Position3D> next = apply_move(current, chosen);
        if (!next) {
            throw std::logic_error("generate_selfplay: 合法手の適用に失敗した（実装の不整合）");
        }
        current = *next;
        moves.push_back(chosen);
        history.push_back(current);
        ++plies;
    }
}

}  // namespace

// {
//   "責務": {"generate_selfplay_from": "指定した開始局面から seed 付きの自己対局を games 局生成し、JSONL を out へ追記する"},
//   "処理": [
//     "games と max_plies が負なら std::invalid_argument を投げる",
//     "seed から std::mt19937 を1つ作り、全局でこの乱数列を順に使う",
//     "各局を play_one_game で start から進め、局面行を一時的な文字列へ集める",
//     "局の先頭行に seed・局番・生成器の版・手数・結果を書き、続けて局面行を out へ追記する"
//   ],
//   "引数": {
//     "start": "各局の開始局面。手番・手数・持ち駒を含めてそのまま使う",
//     "seed": "擬似乱数の種。同じ値と引数なら出力は完全に一致する",
//     "games": "生成する局数（0 以上）",
//     "max_plies": "1局の手数上限（0 以上）",
//     "out": "追記先の文字列。既存の内容は消さない"
//   },
//   "戻り値": {"out": "引数の out に局の行を追記する（戻り値は無し）"},
//   "副作用": "out に JSONL の行を追記する",
//   "エラー": "games または max_plies が負なら std::invalid_argument を投げる",
//   "補足": {
//     "行の形式": "1局は ヘッダ1行 + 局面行（手数 + 1 行）。ヘッダは kGeneratorVersion を含む",
//     "局番": "1始まり",
//     "開始局面": "start が手番側に合法手を持たなければ、手数0・終局理由は手番側の負けの1局になる"
//   }
// }
void generate_selfplay_from(const Position3D& start, std::uint32_t seed, int games, int max_plies,
                            std::string& out) {
    if (games < 0 || max_plies < 0) {
        throw std::invalid_argument("generate_selfplay_from: games と max_plies は 0 以上である必要があります");
    }

    // 全局で同じ乱数列を順に使うので、seed が同じなら出力も同じになる。
    std::mt19937 rng(seed);
    for (int game = 1; game <= games; ++game) {
        std::string positions;
        int plies = 0;
        const GameResult result = play_one_game(start, rng, max_plies, positions, plies);

        // 局の先頭行（ヘッダ）。文字列はすべて英数字なので JSON のエスケープは不要。
        out += "{\"kind\":\"kadoka.3d.selfplay.header.draft\",\"seed\":";
        out += std::to_string(seed);
        out += ",\"game\":";
        out += std::to_string(game);
        out += ",\"generator_version\":";
        out += std::to_string(kGeneratorVersion);
        out += ",\"plies\":";
        out += std::to_string(plies);
        out += ",\"result\":\"";
        out += result_name(result);
        out += "\"}\n";

        // 続けて局面行を書く。各行は append_jsonl_line と同じ1行1局面の形式。
        out += positions;
    }
}

// {
//   "責務": {"generate_selfplay": "初期局面から seed 付きの自己対局を games 局生成し、JSONL を out へ追記する"},
//   "処理": ["make_initial_position() を開始局面として generate_selfplay_from を呼ぶ"],
//   "引数": {
//     "seed": "擬似乱数の種。同じ値と引数なら出力は完全に一致する",
//     "games": "生成する局数（0 以上）",
//     "max_plies": "1局の手数上限（0 以上）",
//     "out": "追記先の文字列。既存の内容は消さない"
//   },
//   "戻り値": {"out": "引数の out に局の行を追記する（戻り値は無し）"},
//   "副作用": "out に JSONL の行を追記する",
//   "エラー": "games または max_plies が負なら std::invalid_argument を投げる（generate_selfplay_from と同じ）",
//   "補足": "既存の出力（同じ seed・引数なら同じ出力）は変えない"
// }
void generate_selfplay(std::uint32_t seed, int games, int max_plies, std::string& out) {
    generate_selfplay_from(make_initial_position(), seed, games, max_plies, out);
}

}  // namespace kadoka::shogi3d

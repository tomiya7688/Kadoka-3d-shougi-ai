#ifndef KADOKA_SHOGI3D_LEAGUE_HPP
#define KADOKA_SHOGI3D_LEAGUE_HPP

// 三次元将棋の参加者を総当たりで対局させ、結果を Bradley-Terry 法で評価する機能を宣言するヘッダです。
// 局の seed は組み合わせの番号と局の番号から splitmix64 で決定的に導出し、勝敗は手数だけで決めます（壁時計は使いません）。
// 結果は league_games.jsonl へ1局1行で書き出します（暫定 schema: kadoka.3d.league.game.draft）。
// 参加者が指す方策は LeaguePolicy で選び、ai_adapter は使いません。

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"LeaguePolicy": "リーグの参加者が指す方策の種類を表す"},
//   "値": {
//     "UniformRandom": "合法手の中から乱数（局の seed 由来）で一様に1手を選ぶ",
//     "ChooseMove": "choose_move（深さ1）で1手を選ぶ。乱数は使わず決定的である"
//   },
//   "補足": "ChooseMove は既存の探索をそのまま使うため、参加者の方策として選べる例外である"
// }
enum class LeaguePolicy : std::uint8_t {
    UniformRandom,
    ChooseMove,
};

// {
//   "責務": {"Pairing": "総当たり表の1組（先手と後手の参加者番号）を表す"},
//   "フィールド": {
//     "black": "先手の参加者番号（0 始まり）",
//     "white": "後手の参加者番号（0 始まり）"
//   }
// }
struct Pairing {
    int black = 0;
    int white = 0;
};

// {
//   "責務": {"LeagueGame": "リーグの1局の結果を保持する"},
//   "フィールド": {
//     "game": "全体の中の局番号（1 始まり）",
//     "round": "総当たりを回した周回の番号（1 始まり）",
//     "pairing": "総当たり表の中の組の番号（0 始まり）",
//     "black": "先手の参加者番号",
//     "white": "後手の参加者番号",
//     "seed": "この局の擬似乱数の種（導出済み）",
//     "plies": "進めた手数",
//     "result": "終局理由（BlackWins・WhiteWins・Draw・MaxPlyReached）"
//   }
// }
struct LeagueGame {
    int game = 0;
    int round = 0;
    int pairing = 0;
    int black = 0;
    int white = 0;
    std::uint64_t seed = 0;
    int plies = 0;
    GameResult result = GameResult::Draw;
};

// {
//   "責務": {"splitmix64": "64 ビット整数から決定的な64ビット整数を作る（seed の混合に使う）"},
//   "処理": ["Steele らの splitmix64 の混合関数をそのまま適用する"],
//   "引数": {"x": "入力の64ビット整数"},
//   "戻り値": {"mixed": "混合後の64ビット整数。同じ入力なら常に同じ値"},
//   "副作用": "なし",
//   "補足": "既存の seed 方式（seed を std::mt19937 へ渡す）と同じく、seed は整数の列から決定的に作る"
// }
std::uint64_t splitmix64(std::uint64_t x);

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
std::uint64_t derive_game_seed(std::uint64_t league_seed, std::size_t pairing_index, int round);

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
std::vector<Pairing> round_robin_pairings(int n);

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
std::size_t append_league_game_line(std::string& out, const LeagueGame& game);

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
std::optional<LeagueGame> parse_league_game_line(std::string_view line, std::string* error);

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
                                   int rounds, int max_plies, std::string& out);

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
std::vector<double> bradley_terry(int n, const std::vector<LeagueGame>& games, int iterations);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_LEAGUE_HPP

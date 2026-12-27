// 三次元将棋のリーグ（総当たり・再現性・Bradley-Terry・league_games.jsonl の読み戻し）のテストです。
// 標準ライブラリのみを使い、失敗が1件でもあれば非0で終了します。
// 検査は (a) 同じ入力から同じ結果、(b) 総当たり表の組数 n(n-1)、(c) 常に勝つ参加者の強さが最大、(d) JSONL の1行の読み戻しです。

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "kadoka/shogi3d/league.hpp"

namespace {

using kadoka::shogi3d::bradley_terry;
using kadoka::shogi3d::LeagueGame;
using kadoka::shogi3d::LeaguePolicy;
using kadoka::shogi3d::Pairing;
using kadoka::shogi3d::parse_league_game_line;
using kadoka::shogi3d::round_robin_pairings;
using kadoka::shogi3d::run_league;

// 失敗件数を数えるカウンタです。
int g_failures = 0;

// {
//   "責務": {"check": "条件が真であることを確認し、偽なら失敗として記録する"},
//   "処理": ["cond が false なら g_failures を増やし、メッセージを標準エラーへ出す"],
//   "引数": {"cond": "確認する条件", "message": "失敗時に表示する説明"},
//   "戻り値": {"ok": "条件が真なら true"},
//   "副作用": "失敗時に g_failures を増やし、標準エラーへ出力する"
// }
bool check(bool cond, const char* message) {
    if (!cond) {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
    return cond;
}

// {
//   "責務": {"same_games": "2つの局の列が項目ごとに一致するかを比べる"},
//   "処理": ["長さと各局の全項目を順に比べる"],
//   "引数": {"a": "比べる局の列", "b": "比べる局の列"},
//   "戻り値": {"same": "全項目が一致したら true"},
//   "副作用": "なし"
// }
bool same_games(const std::vector<LeagueGame>& a, const std::vector<LeagueGame>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        const LeagueGame& x = a[i];
        const LeagueGame& y = b[i];
        if (x.game != y.game || x.round != y.round || x.pairing != y.pairing || x.black != y.black ||
            x.white != y.white || x.seed != y.seed || x.plies != y.plies || x.result != y.result) {
            return false;
        }
    }
    return true;
}

// {
//   "責務": {"test_same_input_same_result": "同じ入力から、局の結果・出力の文字列・強さが一致することを検査する（a）"},
//   "処理": [
//     "参加者4人（方策を交互に変える）、seed 固定、1周、手数上限 16 で run_league を2回実行する",
//     "局の結果、出力の文字列、Bradley-Terry の強さが2回で一致することを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "検査に成功したら true"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_same_input_same_result() {
    const std::vector<LeaguePolicy> participants = {LeaguePolicy::UniformRandom, LeaguePolicy::ChooseMove,
                                                    LeaguePolicy::UniformRandom, LeaguePolicy::ChooseMove};
    std::string out_a;
    std::string out_b;
    const std::vector<LeagueGame> games_a = run_league(participants, 20261227u, 1, 16, out_a);
    const std::vector<LeagueGame> games_b = run_league(participants, 20261227u, 1, 16, out_b);

    check(games_a.size() == 12, "(a) 4人の1周は 12 局になる");
    check(same_games(games_a, games_b), "(a) 同じ入力の局の結果が一致する");
    check(out_a == out_b, "(a) 同じ入力の出力の文字列が一致する");
    check(bradley_terry(4, games_a, 100) == bradley_terry(4, games_b, 100),
          "(a) 同じ結果から求めた強さが一致する");
}

// {
//   "責務": {"test_round_robin_table": "総当たり表が n(n−1) 組で、各の先後の組が1回ずつ現れることを検査する（b）"},
//   "処理": [
//     "n を 0 から 6 まで変え、組の数が n(n−1) であることを確かめる",
//     "自分自身との組が無いこと、同じ組が重複しないことを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "検査に成功したら true"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_round_robin_table() {
    for (int n = 0; n <= 6; ++n) {
        const std::vector<Pairing> pairings = round_robin_pairings(n);
        check(pairings.size() == static_cast<std::size_t>(n * (n - 1)), "(b) 組数が n(n-1) になる");

        bool ok = true;
        for (std::size_t i = 0; i < pairings.size(); ++i) {
            if (pairings[i].black == pairings[i].white) {
                ok = false;
            }
            for (std::size_t j = i + 1; j < pairings.size(); ++j) {
                if (pairings[i].black == pairings[j].black && pairings[i].white == pairings[j].white) {
                    ok = false;
                }
            }
        }
        check(ok, "(b) 自分自身との組が無く、組が重複しない");
    }
}

// {
//   "責務": {"test_always_winner_is_strongest": "常に勝つ参加者の強さが他より大きくなることを検査する（c）"},
//   "処理": [
//     "参加者0が全ての局に勝つ局の列（参加者1と2は互いに引き分け）を作る",
//     "Bradley-Terry の強さを 200 回の反復で求め、参加者0の強さが他の両方より大きいことを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "検査に成功したら true"},
//   "副作用": "失敗時に g_failures を増やす"
// }
void test_always_winner_is_strongest() {
    std::vector<LeagueGame> games;
    const std::vector<Pairing> pairings = round_robin_pairings(3);
    for (std::size_t p = 0; p < pairings.size(); ++p) {
        LeagueGame game;
        game.game = static_cast<int>(p) + 1;
        game.round = 1;
        game.pairing = static_cast<int>(p);
        game.black = pairings[p].black;
        game.white = pairings[p].white;
        if (game.black == 0) {
            game.result = kadoka::shogi3d::GameResult::BlackWins;
        } else if (game.white == 0) {
            game.result = kadoka::shogi3d::GameResult::WhiteWins;
        } else {
            game.result = kadoka::shogi3d::GameResult::Draw;
        }
        games.push_back(game);
    }

    const std::vector<double> strengths = bradley_terry(3, games, 200);
    check(strengths.size() == 3, "(c) 強さの数が参加者数と一致する");
    if (strengths.size() == 3) {
        check(strengths[0] > strengths[1] && strengths[0] > strengths[2],
              "(c) 常に勝つ参加者の強さが他より大きい");
    }
}

// {
//   "責務": {"test_league_line_round_trip": "league_games.jsonl に書いた1行を読み戻し、局の結果が一致することを検査する（d）"},
//   "処理": [
//     "参加者3人・1周・手数上限 16 で run_league を実行し、出力を league_games.jsonl へ書く",
//     "ファイルの1行目を読み、parse_league_game_line で局の結果へ戻す",
//     "戻した値が games[0] と一致し、行数が局数と等しいことを確かめる",
//     "キーが重複した行は拒否されることを確かめる"
//   ],
//   "引数": {},
//   "戻り値": {"ok": "検査に成功したら true"},
//   "副作用": "カレントディレクトリに league_games.jsonl を書き出す。失敗時に g_failures を増やす"
// }
void test_league_line_round_trip() {
    const std::vector<LeaguePolicy> participants = {LeaguePolicy::UniformRandom, LeaguePolicy::ChooseMove,
                                                    LeaguePolicy::UniformRandom};
    std::string out;
    const std::vector<LeagueGame> games = run_league(participants, 7u, 1, 16, out);
    check(games.size() == 6, "(d) 3人の1周は 6 局になる");

    {
        std::ofstream file("league_games.jsonl", std::ios::binary);
        file << out;
    }

    std::ifstream file("league_games.jsonl", std::ios::binary);
    std::string first;
    std::getline(file, first);
    std::size_t lines = 0;
    std::string line;
    if (!first.empty()) {
        ++lines;
    }
    while (std::getline(file, line)) {
        ++lines;
    }
    check(lines == games.size(), "(d) league_games.jsonl の行数が局数と一致する");

    std::string error;
    const auto parsed = parse_league_game_line(first, &error);
    check(parsed.has_value(), "(d) 1行目を読み戻せる");
    if (parsed) {
        check(same_games({*parsed}, {games[0]}), "(d) 読み戻した局の結果が書き出した局と一致する");
    }

    // キーが重複した行は拒否する。
    const std::string duplicated =
        "{\"kind\":\"kadoka.3d.league.game.draft\",\"game\":1,\"game\":1,\"round\":1,\"pairing\":0,"
        "\"black\":0,\"white\":1,\"seed\":1,\"plies\":0,\"result\":\"Draw\"}";
    check(!parse_league_game_line(duplicated, nullptr).has_value(), "(d) キーが重複した行は拒否する");
}

}  // namespace

// {
//   "責務": {"main": "リーグのテストを順に実行し、失敗が無ければ 0 を返す"},
//   "処理": ["各検査を実行し、失敗件数が0なら成功を表示する"],
//   "戻り値": {"exit_code": "失敗が無ければ 0、あれば 1"},
//   "副作用": "標準出力と標準エラーへ結果を書く"
// }
int main() {
    test_same_input_same_result();
    test_round_robin_table();
    test_always_winner_is_strongest();
    test_league_line_round_trip();

    if (g_failures != 0) {
        std::fprintf(stderr, "league_test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("league_test: all passed\n");
    return 0;
}

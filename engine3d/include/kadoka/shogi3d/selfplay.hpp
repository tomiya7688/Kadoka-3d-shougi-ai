#ifndef KADOKA_SHOGI3D_SELFPLAY_HPP
#define KADOKA_SHOGI3D_SELFPLAY_HPP

// 三次元将棋の seed 付き自己対局を生成し、JSONL として書き出す機能を宣言するヘッダです。
// 各局は初期配置から始め、手の選択は seed 付きの決定的な擬似乱数で行います。
// 学習は行わず、生成器の版は kGeneratorVersion で示します。
// 注意: 終局判定の順序と条件は headless_game の play_out と一致させます（暫定。Issue #4〜#10で確定）。

#include <cstdint>
#include <string>

namespace kadoka::shogi3d {

// {
//   "責務": {"kGeneratorVersion": "自己対局生成器の版を表す定数"},
//   "処理": ["出力の各局ヘッダに書き込み、生成ロジックを変えた時に増やす"],
//   "補足": {"版": "現在の版は 1"}
// }
inline constexpr int kGeneratorVersion = 1;

// {
//   "責務": {"generate_selfplay": "seed 付きの自己対局を games 局生成し、JSONL を out へ追記する"},
//   "処理": [
//     "games と max_plies が負なら std::invalid_argument を投げる",
//     "seed から std::mt19937 を1つ作り、全局でこの乱数列を順に使う",
//     "各局は make_initial_position から始める",
//     "各手番で legal_moves を求め、無ければ手番側の負けとして終了する",
//     "履歴に対して adjudicate_repetition を呼び、None 以外なら千日手の結果で終了する",
//     "手数が max_plies に達していれば MaxPlyReached として終了する",
//     "合法手の中から一様に1手を選び（自前の棄却法による整数の一様選択）、apply_move で適用する",
//     "局の先頭行に seed・局番・生成器の版・手数・結果を書き、続けて履歴の各局面を append_jsonl_line 形式で書く"
//   ],
//   "引数": {
//     "seed": "擬似乱数の種。同じ値と引数なら出力は完全に一致する",
//     "games": "生成する局数（0 以上）",
//     "max_plies": "1局の手数上限（0 以上）",
//     "out": "追記先の文字列。既存の内容は消さない"
//   },
//   "戻り値": {"out": "引数の out に局の行を追記する（戻り値は無し）"},
//   "副作用": "out に JSONL の行を追記する",
//   "エラー": "games または max_plies が負なら std::invalid_argument を投げる",
//   "補足": {
//     "行の形式": "1局は 1 + 局面数 行以上。局面行は append_jsonl_line と同じ1行1局面の形式",
//     "局面の範囲": "開始局面から終局時の局面までを、指した手の列から再現できる順に書く",
//     "終局判定": "play_out と同じ判定順（合法手の有無 → 千日手 → 手数上限）"
//   }
// }
void generate_selfplay(std::uint32_t seed, int games, int max_plies, std::string& out);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_SELFPLAY_HPP

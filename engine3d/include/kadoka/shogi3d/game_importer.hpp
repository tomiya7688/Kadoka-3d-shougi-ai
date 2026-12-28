#ifndef KADOKA_SHOGI3D_GAME_IMPORTER_HPP
#define KADOKA_SHOGI3D_GAME_IMPORTER_HPP

// 自己対局の棋譜 JSONL（selfplay.cpp の出力の1局分）を読み戻し、初期局面から再生して
// 記録された結果と一致するかを検査する機能を宣言するヘッダです。
// 棋譜の形式は「ヘッダ1行 + 局面行（手数 + 1 行）」で、手そのものは書かれていません。
// そのため再生では、隣接する2局面を結ぶ合法手を復元して検査します。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/headless_game.hpp"
#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"GameRecord": "取り込んだ1局の棋譜（ヘッダの値と局面列）を保持する"},
//   "フィールド": {
//     "seed": "生成時の擬似乱数の種",
//     "game": "局番（1始まり）",
//     "generator_version": "生成器の版（kGeneratorVersion と一致している）",
//     "plies": "記録された手数（positions.size() - 1 と一致する）",
//     "result": "記録された終局理由",
//     "positions": "記録の局面列。先頭が初期局面で、i + 1 番目は i 番目の手を適用した後の局面"
//   },
//   "副作用": "なし（値を保持するだけの構造体）",
//   "補足": "手は JSONL に書かれていないため、再生時に隣接する2局面を結ぶ合法手として復元する"
// }
struct GameRecord {
    std::uint32_t seed{0};                  // 生成時の seed
    int game{0};                            // 局番（1始まり）
    int generator_version{0};               // 生成器の版
    int plies{0};                           // 記録された手数
    GameResult result{GameResult::MaxPlyReached};  // 記録された終局理由
    std::vector<Position3D> positions;      // 記録の局面列（先頭が初期局面）
};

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
std::optional<GameRecord> import_game_record(std::string_view line, std::string* error);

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
bool replay_matches_record(const GameRecord& record, std::string* error);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_GAME_IMPORTER_HPP

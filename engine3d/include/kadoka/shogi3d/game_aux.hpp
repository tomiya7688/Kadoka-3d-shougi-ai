#ifndef KADOKA_SHOGI3D_GAME_AUX_HPP
#define KADOKA_SHOGI3D_GAME_AUX_HPP

// 三次元将棋の対局の補助情報（GameAux、1手ごとの記録）を1行の JSON として作る機能を宣言するヘッダです。
// 盤面の JSONL（position_json）とは別の行を作ります。schema 名は未確定のため JSON に含めません。
// 行の中身は改行を含まず、action は notation.hpp の format_move の結果をそのまま使います。

#include <cstdint>
#include <string>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"GameAuxEventType": "補助情報の出来事の種類を表す"},
//   "処理": [
//     "Move は着手（指し手）の出来事を表し、JSON では \"move\" と書く"
//   ],
//   "補足": {"未確定": "投了など他の出来事の種類は設計書の未確定事項のため、まだ定義しない"}
// }
enum class GameAuxEventType : std::uint8_t {
    Move,  // 着手
};

// {
//   "責務": {"GameAuxResult": "出来事の結果を表す（2D版の語彙に揃える）"},
//   "処理": [
//     "Accepted は合法で受理されたことを表し、JSON では \"accepted\" と書く",
//     "Illegal は不正として拒否されたことを表し、JSON では \"illegal\" と書く"
//   ],
//   "補足": {"理由": "拒否の理由は未確定のため、この行では扱わない"}
// }
enum class GameAuxResult : std::uint8_t {
    Accepted,  // 受理
    Illegal,   // 拒否
};

// {
//   "責務": {"GameAuxEvent": "対局の1手ごとの補助情報（GameAux）を保持する"},
//   "フィールド": {
//     "game_id": "対局の識別子。JSON 文字列として書き出すため、引用符と制御文字はエスケープされる",
//     "ply": "その出来事の時点の手数（0 以上）",
//     "event_index": "対局内での出来事の通し番号（0 以上）",
//     "event_type": "出来事の種類（GameAuxEventType）",
//     "actor": "行動した手番（Color。先手は black、後手は white と書く）",
//     "action": "行動の内容。format_move の着手記法で書き出す",
//     "result": "行動の結果（GameAuxResult）",
//     "black_ms": "先手の残り時間（ミリ秒）",
//     "white_ms": "後手の残り時間（ミリ秒）"
//   },
//   "処理": ["各フィールドを保持するだけで、検証は行わない"],
//   "補足": {
//     "action": "打つ手で駒記号に変換できない場合、format_move は空文字を返すため、呼び出し側は valid() な Move3D を渡す",
//     "未確定事項": "schema 名、盤面と補助情報を同じファイルに置くか、は JSON に含めない"
//   }
// }
struct GameAuxEvent {
    std::string game_id;               // 対局の識別子
    int ply{0};                        // 手数
    int event_index{0};                // 通し番号
    GameAuxEventType event_type{GameAuxEventType::Move};  // 出来事の種類
    Color actor{Color::Black};         // 行動した手番
    Move3D action{};                   // 行動の内容（着手）
    GameAuxResult result{GameAuxResult::Accepted};        // 結果
    std::int64_t black_ms{0};          // 先手の残り時間（ミリ秒）
    std::int64_t white_ms{0};          // 後手の残り時間（ミリ秒）
};

// {
//   "責務": {"to_json_line": "GameAuxEvent を改行を含まない1行の JSON 文字列へ変換する"},
//   "処理": [
//     "キーの順に game_id・ply・event_index・event_type・actor・action・result・clock を書く",
//     "action は format_move で着手記法の文字列にして書く",
//     "clock は {\"black_ms\":..,\"white_ms\":..} の形で書く",
//     "文字列はJSONの規則に従ってエスケープし、改行は含めない"
//   ],
//   "引数": {"event": "変換する補助情報"},
//   "戻り値": {"line": "改行を含まない1行の JSON 文字列"},
//   "副作用": "なし",
//   "補足": {"キー": "必須項目は全て常に含める。schema 名は含めない"}
// }
std::string to_json_line(const GameAuxEvent& event);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_GAME_AUX_HPP

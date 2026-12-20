#ifndef KADOKA_SHOGI3D_IMPASSE_HPP
#define KADOKA_SHOGI3D_IMPASSE_HPP

// 三次元将棋（9x9x9）の持将棋（入玉）に使う点数分析を提供するヘッダです。
// 点数の集計だけを行い、入玉宣言の勝敗判定や持将棋の勝敗は扱いません（未実装）。
// 点数・敵陣の範囲は暫定（Issue #4〜#10で確定）です。

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"ImpasseAnalysis": "一方の手番の持将棋用の点数分析結果を保持する"},
//   "処理": ["analyze_impasse が各フィールドを設定する"],
//   "フィールド": {
//     "total_points": "盤上の玉以外の駒と持ち駒の点数合計",
//     "declaration_points": "持ち駒と、敵陣にある自分の玉以外の駒の点数合計",
//     "enemy_camp_piece_count": "敵陣にある自分の玉以外の駒の数",
//     "king_in_enemy_camp": "自分の玉が敵陣にあるか（玉が無ければ false）",
//     "in_check": "自分の玉が王手されているか"
//   },
//   "補足": {"点数（暫定・Issue #4〜#10で確定）": "飛・竜・角・馬は5点、歩・香・桂・銀・金と成駒（と・成香・成桂・成銀）は1点、玉は0点"}
// }
struct ImpasseAnalysis {
    int total_points{0};             // 盤上の玉以外の駒と持ち駒の点数合計
    int declaration_points{0};       // 持ち駒と敵陣にある玉以外の駒の点数合計
    int enemy_camp_piece_count{0};   // 敵陣にある玉以外の駒の数
    bool king_in_enemy_camp{false};  // 玉が敵陣にあるか（玉が無ければ false）
    bool in_check{false};            // 玉が王手されているか
};

// {
//   "責務": {"analyze_impasse": "指定手番の持将棋用の点数を盤面と持ち駒から集計する"},
//   "処理": [
//     "盤上の全729マスを走査し、指定手番の駒だけを対象にする",
//     "玉は点数0とし、敵陣にあれば king_in_enemy_camp を true にする",
//     "玉以外の駒は点数を total_points に加え、敵陣にあれば declaration_points と enemy_camp_piece_count に加える",
//     "持ち駒は駒種の点数に枚数を掛けた値を total_points と declaration_points に加える",
//     "in_check は legal_moves.hpp の in_check で求める"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "color": "点数を分析する手番"
//   },
//   "戻り値": {"analysis": "点数分析の結果"},
//   "副作用": "なし",
//   "エラー": "玉が盤上に無ければ king_in_enemy_camp は false、in_check は false となる",
//   "補足": {
//     "敵陣（暫定・Issue #4〜#10で確定）": "先手（Black）は y∈{1,2,3}、後手（White）は y∈{7,8,9}。成りエリア（apply_move の in_promotion_zone）と同じ段の向き",
//     "持将棋の勝敗": "扱わない（未実装）"
//   }
// }
ImpasseAnalysis analyze_impasse(const Position3D& pos, Color color);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_IMPASSE_HPP

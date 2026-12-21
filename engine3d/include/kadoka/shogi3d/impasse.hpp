#ifndef KADOKA_SHOGI3D_IMPASSE_HPP
#define KADOKA_SHOGI3D_IMPASSE_HPP

// 三次元将棋（9x9x9）の持将棋（入玉）に使う点数分析と、入玉宣言の暫定判定を提供するヘッダです。
// 点数の集計と宣言の判定を行いますが、持将棋の勝敗（引き分け処理）は扱いません（未実装）。
// 点数・敵陣の範囲・判定条件は暫定（Issue #4〜#10で確定）です。

#include <cstdint>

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

// 入玉宣言の暫定判定の閾値です（暫定・Issue #4〜#10で確定）。
// 固定枚数・固定点数ではなく比率で定義します。比率は整数の分数で保持し、浮動小数は使いません。
// 比率の根拠は2D版（非玉駒 19 枚×2側、両者の総点数 54）で、3D版（非玉駒は約370枚）にも同じ比率を使います。
// {
//   "責務": {"kEnteringKing*": "入玉宣言の暫定判定で使う閾値を名前付きで保持する"},
//   "補足": {
//     "kEnteringKingMaxPly": "宣言できる手数の上限（比率ではない。この手数以下であること）",
//     "kEnteringKingEnemyCampNumerator / Denominator": "敵陣の比率 10/19。敵陣にある自分の非玉駒 × 19 >= 自分の非玉駒の総数 × 10 で満たす（2D版の非玉駒 19 枚中 10 枚）",
//     "kEnteringKingWinPointsNumerator / Denominator": "勝ちの点数比率 31/54。宣言点 × 54 >= 31 × 両者の総点数 で勝ち（2D版の総点数 54 に対する 31）",
//     "kEnteringKingRematchPointsNumerator / Denominator": "指し直しの点数比率 24/54。宣言点 × 54 >= 24 × 両者の総点数 で指し直し（未満は宣言側の負け）"
//   }
// }
inline constexpr int kEnteringKingMaxPly = 500;
inline constexpr int kEnteringKingEnemyCampNumerator = 10;
inline constexpr int kEnteringKingEnemyCampDenominator = 19;
inline constexpr int kEnteringKingWinPointsNumerator = 31;
inline constexpr int kEnteringKingWinPointsDenominator = 54;
inline constexpr int kEnteringKingRematchPointsNumerator = 24;
inline constexpr int kEnteringKingRematchPointsDenominator = 54;

// 入玉宣言の判定結果です（暫定。Issue #4〜#10で確定）。
enum class EnteringKingOutcome : std::uint8_t {
    DeclarerWins,   // 宣言側の勝ち
    DeclarerLoses,  // 宣言側の負け（宣言の条件違反と点数不足の両方を含む）
    Rematch,        // 指し直し
};

// {
//   "責務": {"EnteringKingResult": "入玉宣言の判定結果と、判定に使った各条件の成否を保持する"},
//   "処理": ["adjudicate_entering_king_declaration が各フィールドを設定する"],
//   "フィールド": {
//     "outcome": "判定結果",
//     "declarer_to_move": "宣言側が手番か（条件 a）",
//     "ply_ok": "手数が kEnteringKingMaxPly 以下か（条件 b）",
//     "king_in_camp": "宣言側の玉が敵陣にあるか（条件 c。玉が盤上に無ければ false）",
//     "enough_pieces": "敵陣の比率（kEnteringKingEnemyCamp*）を満たすか（条件 d）",
//     "not_in_check": "宣言側の玉が王手されていないか（条件 e）",
//     "points_ok": "宣言点の比率が指し直し（kEnteringKingRematchPoints*）以上か（条件 f の点数。条件違反でも計算する）",
//     "declaration_points": "宣言点（analyze_impasse の declaration_points）",
//     "total_points": "両者の総点数（両側の total_points の和。点数比率の分母に使う）"
//   },
//   "補足": {"判定順": "a〜e のどれかを満たさなければ DeclarerLoses（点数は見ない）。a〜e を満たせば点数で決める。総点数が 0 なら DeclarerLoses"}
// }
struct EnteringKingResult {
    EnteringKingOutcome outcome{EnteringKingOutcome::DeclarerLoses};  // 判定結果
    bool declarer_to_move{false};  // 宣言側が手番か
    bool ply_ok{false};            // 手数が上限以下か
    bool king_in_camp{false};      // 宣言側の玉が敵陣にあるか
    bool enough_pieces{false};     // 敵陣の比率を満たすか
    bool not_in_check{false};      // 宣言側の玉が王手されていないか
    bool points_ok{false};         // 宣言点が指し直しの比率以上か
    int declaration_points{0};     // 宣言点
    int total_points{0};           // 両者の総点数（点数比率の分母）
};

// {
//   "責務": {"adjudicate_entering_king_declaration": "入玉宣言の条件と宣言点から、暫定の勝敗（指し直しを含む）を判定する"},
//   "処理": [
//     "analyze_impasse で宣言側と相手側の点数分析を求め、総点数を両側の total_points の和とする",
//     "a: 宣言側が手番か、b: 手数が kEnteringKingMaxPly 以下か、c: 玉が敵陣にあるか、d: 敵陣の非玉駒 × 19 >= 自分の非玉駒の総数 × 10（盤上＋持ち駒）か、e: 王手されていないか、を求める",
//     "a〜e のどれかを満たさなければ DeclarerLoses とする（点数は見ない）",
//     "a〜e を満たす場合、総点数が 0 なら DeclarerLoses とする",
//     "総点数が 0 でない場合、宣言点 × 54 >= 31 × 総点数 なら DeclarerWins、宣言点 × 54 >= 24 × 総点数 なら Rematch、それ未満なら DeclarerLoses とする"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "declarer": "入玉を宣言する手番"
//   },
//   "戻り値": {"result": "判定結果と各条件の成否"},
//   "副作用": "なし",
//   "エラー": "宣言側の玉が盤上に無ければ king_in_camp は false となり DeclarerLoses を返す。例外は投げない",
//   "補足": {
//     "暫定（Issue #4〜#10で確定）": "2D版の比率（非玉駒19枚中10枚、総点数54に対する31・24）を3D版で流用している。敵陣は analyze_impasse の範囲",
//     "持将棋の勝敗": "引き分け処理は扱わない（未実装）"
//   }
// }
EnteringKingResult adjudicate_entering_king_declaration(const Position3D& pos, Color declarer);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_IMPASSE_HPP

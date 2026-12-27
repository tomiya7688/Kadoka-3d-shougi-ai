#ifndef KADOKA_SHOGI3D_CLI_HPP
#define KADOKA_SHOGI3D_CLI_HPP

// 三次元将棋を端末から対局するための1行1コマンドの対話型 CLI を提供するヘッダです。
// 設計は doc/roadmap/CLI_3D.md（案A）に従い、コマンドは show・moves・move・resign・save の5つです。
// 入出力は std::istream と std::ostream で受け取るため、テストでは文字列ストリームを差し替えて使えます。

#include <iosfwd>

namespace kadoka::shogi3d {

// {
//   "責務": {"run_cli": "標準入力の1行1コマンドを読み、局面を保持したまま処理して結果を出力へ書く"},
//   "処理": [
//     "先手番の初期局面を作り、それを現在の局面として保持する",
//     "入力を1行ずつ読み、前後の空白を取り除く。空行は無視する",
//     "先頭の語でコマンドを判定し、show・moves・move・resign・save のいずれかを実行する",
//     "未知のコマンドや引数の誤りは、エラー行を出力へ書いて読み続ける",
//     "resign を読んだら投了を記録して終了し、入力の終わりでも終了する"
//   ],
//   "引数": {
//     "in": "コマンドを読む入力ストリーム（1行1コマンド）",
//     "out": "局面・合法手・結果・エラーを書く出力ストリーム"
//   },
//   "戻り値": {"exit_code": "正常終了（resign または入力の終わり）なら 0"},
//   "副作用": "out へ書き出す。save コマンドはファイルを作成する",
//   "エラー": "コマンドの失敗は例外を投げず、「エラー: 」で始まる行を out へ書く",
//   "補足": {
//     "局面の不変": "不正な move は局面を変更しない",
//     "保存": "save は既存のファイルを上書きせず、既にあれば失敗行を出す（設計書の既定値に従う）",
//     "棋譜": "save は position_json の形式で現在の局面を1行の JSON として書く"
//   }
// }
int run_cli(std::istream& in, std::ostream& out);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_CLI_HPP

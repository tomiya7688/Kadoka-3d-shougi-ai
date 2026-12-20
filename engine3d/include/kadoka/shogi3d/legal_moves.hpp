#ifndef KADOKA_SHOGI3D_LEGAL_MOVES_HPP
#define KADOKA_SHOGI3D_LEGAL_MOVES_HPP

// 三次元将棋（9x9x9）の合法手判定を提供するヘッダです。
// 擬似合法手から、適用不能な手と自玉が攻撃される手を除き、王手・詰みの判定を行います。
// 打ち歩詰め（歩の打ちで相手を詰ませる手）は違法として除外します（暫定。Issue #4〜#10で確定）。
// 注意: 持将棋・千日手・行き所のない駒の禁止などは扱いません（暫定。Issue #4〜#10で確定）。

#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"is_square_attacked": "指定マスが、指定手番の駒の利きに入っているかを判定する"},
//   "処理": [
//     "pos をコピーし、コピーの手番を by に設定する",
//     "コピーに対して generate_pseudo_legal_moves を呼ぶ",
//     "打ちの手（from なし）を除き、移動先 to が sq と一致する手が1つでもあれば true とする"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "sq": "利きを調べるマスの座標",
//     "by": "利きを持つ側の手番"
//   },
//   "戻り値": {"attacked": "by の駒の利きに sq が入っていれば true"},
//   "副作用": "なし",
//   "補足": {
//     "成り・非成りの区別": "問わない（どちらの手でも to が sq なら利きとみなす）",
//     "前方への歩の空マス移動": "擬似合法手の to に含まれるため利きとみなす。王マスの判定では敵駒が居るマスのみ問題となる",
//     "暫定（Issue #4〜#10で確定）": "擬似合法手の駒の動き（Dragon・Horse の王近傍など）に従う"
//   }
// }
bool is_square_attacked(const Position3D& pos, Square3D sq, Color by);

// {
//   "責務": {"in_check": "指定手番の王が敵の利きに入っているか（王手されているか）を判定する"},
//   "処理": [
//     "find_king で color の王の座標を求める",
//     "王が無ければ false を返す",
//     "王があれば is_square_attacked で、王のマスが相手側 opposite(color) の利きに入るかを返す"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "color": "王が王手されているかを調べる手番"
//   },
//   "戻り値": {"check": "王が敵の利きにあれば true。王が盤上に無い場合は false"},
//   "副作用": "なし",
//   "補足": {"手番": "pos の手番には依存しない（color と相手側の利きで判定する）"}
// }
bool in_check(const Position3D& pos, Color color);

// {
//   "責務": {"legal_moves": "手番側の合法手（自玉が攻撃されない擬似合法手）を列挙する"},
//   "処理": [
//     "generate_pseudo_legal_moves で擬似合法手を生成する",
//     "各手を apply_move で適用する。適用できない手（王の捕獲を含む）は除く",
//     "適用後の局面で、元の手番側の王が in_check なら除く",
//     "歩の打ちで相手が王手され、相手の合法手が無い（打ち歩詰め）手は除く（暫定。Issue #4〜#10で確定）",
//     "残った手を生成順で返す"
//   ],
//   "引数": {"pos": "手番と盤面を持つ局面（変更しない）"},
//   "戻り値": {"moves": "合法手の一覧。王が盤上に無い場合は擬似合法手のうち適用可能で打ち歩詰めでないもの"},
//   "副作用": "なし",
//   "エラー": "適用不能な手は例外ではなく一覧から除外する",
//   "補足": {
//     "王の捕獲": "apply_move が敵玉への移動を nullopt にするため、王の捕獲は除外される",
//     "打ち歩詰め": "相手の合法手の数え方は打ち歩詰めを除外しない版に委ね、判定は1段で止まる"
//   }
// }
std::vector<Move3D> legal_moves(const Position3D& pos);

// {
//   "責務": {"is_checkmated": "手番側が王手されていて、合法手が1つも無い（詰み）かを判定する"},
//   "処理": [
//     "pos の手番側について in_check を求める",
//     "王手されていなければ false を返す",
//     "王手されていれば legal_moves が空かどうかを返す"
//   ],
//   "引数": {"pos": "判定対象の局面（変更しない）"},
//   "戻り値": {"mate": "手番側が詰みなら true"},
//   "副作用": "なし",
//   "補足": {"持将棋": "扱わない（暫定。Issue #4〜#10で確定）"}
// }
bool is_checkmated(const Position3D& pos);

// {
//   "責務": {"has_no_legal_moves": "手番側に合法手が1つも無いかを判定する（王手の有無は問わない）"},
//   "処理": ["legal_moves を求め、空なら true を返す"],
//   "引数": {"pos": "判定対象の局面（変更しない）"},
//   "戻り値": {"empty": "合法手が無ければ true"},
//   "副作用": "なし",
//   "補足": {"用途": "王手でない行き詰まりや、詰み以外の終局判定の基礎に使う（持将棋などは扱わない）"}
// }
bool has_no_legal_moves(const Position3D& pos);

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_LEGAL_MOVES_HPP

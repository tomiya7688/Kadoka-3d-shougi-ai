// 三次元将棋の合法手判定（is_square_attacked・in_check・legal_moves など）の実装です。
// 擬似合法手を apply_move で検証し、自玉が攻撃される手と打ち歩詰めを取り除きます。

#include "kadoka/shogi3d/legal_moves.hpp"

#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/pseudo_moves.hpp"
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
//   "補足": {"手番の扱い": "擬似合法手は手番側の駒で生成されるため、元の局面の手番に関係なく by 側の利きを得るにはコピーの手番を by にする"}
// }
bool is_square_attacked(const Position3D& pos, Square3D sq, Color by) {
    // 元の局面を変えないため、手番だけ by に変えたコピーで擬似合法手を生成する。
    Position3D view = pos;
    view.set_side_to_move(by);

    const std::vector<Move3D> moves = generate_pseudo_legal_moves(view);
    for (const Move3D& move : moves) {
        // 打ちの手は利きに含めない。
        if (move.is_drop()) {
            continue;
        }
        if (move.to == sq) {
            return true;
        }
    }
    return false;
}

// {
//   "責務": {"in_check": "指定手番の王が敵の利きに入っているか（王手されているか）を判定する"},
//   "処理": [
//     "find_king で color の王の座標を求める",
//     "王が無ければ false を返す",
//     "王があれば is_targeted_by_pieces で、王のマスが相手側 opposite(color) の盤上の駒の移動先に入るかを返す（相手の擬似合法手は全生成しない）"
//   ],
//   "引数": {
//     "pos": "判定対象の局面（変更しない）",
//     "color": "王が王手されているかを調べる手番"
//   },
//   "戻り値": {"check": "王が敵の利きにあれば true。王が盤上に無い場合は false"},
//   "副作用": "なし",
//   "補足": {"手番": "pos の手番には依存しない（color と相手側の利きで判定する）"}
// }
bool in_check(const Position3D& pos, Color color) {
    // 王が盤上に無ければ王手の概念が無いので false とする。
    const auto king = pos.find_king(color);
    if (!king) {
        return false;
    }
    // 相手の擬似合法手を全生成せず、相手の盤上の駒の移動先に王のマスがあるかだけを調べる。
    return is_targeted_by_pieces(pos, *king, opposite(color));
}

namespace {

// {
//   "責務": {"generate_legal_moves_impl": "手番側の合法手を列挙する内部関数。打ち歩詰めを除外するかを選べる"},
//   "処理": [
//     "generate_pseudo_legal_moves で擬似合法手を生成する",
//     "各手を apply_move で適用する。適用できない手（王の捕獲を含む）は除く",
//     "適用後の局面で、元の手番側の王が in_check なら除く",
//     "exclude_pawn_drop_mate が真で、歩の打ちが相手を打ち歩詰めにする手なら除く",
//     "残った手を生成順で返す"
//   ],
//   "引数": {
//     "pos": "手番と盤面を持つ局面（変更しない）",
//     "exclude_pawn_drop_mate": "真なら打ち歩詰めを除外する。偽なら除外しない（打ち歩詰め判定の中から呼ぶ時の再帰止め）"
//   },
//   "戻り値": {"moves": "合法手の一覧"},
//   "副作用": "なし",
//   "補足": {
//     "再帰の制限": "exclude_pawn_drop_mate が偽のとき打ち歩詰め判定を行わないため、判定は1段で止まる",
//     "打ち歩詰め": "暫定（Issue #4〜#10で確定）。相手が王手されていて相手の合法手が無い歩の打ちを違法とする"
//   }
// }
std::vector<Move3D> generate_legal_moves_impl(const Position3D& pos, bool exclude_pawn_drop_mate) {
    const Color side = pos.side_to_move();
    const std::vector<Move3D> pseudo = generate_pseudo_legal_moves(pos);

    std::vector<Move3D> result;
    result.reserve(pseudo.size());
    for (const Move3D& move : pseudo) {
        // 適用できない手（王の捕獲など）は除外する。
        const auto next = apply_move(pos, move);
        if (!next) {
            continue;
        }
        // 適用後に自玉が攻撃されている手は合法ではない。
        if (in_check(*next, side)) {
            continue;
        }
        // 歩の打ちで相手を詰ませる手（打ち歩詰め）は違法とする。
        if (exclude_pawn_drop_mate && move.is_drop() && move.drop_piece == PieceType::Pawn) {
            // next の手番は相手側。相手が王手されていて相手の合法手が無ければ打ち歩詰め。
            // 相手の合法手は打ち歩詰めを除外しない版で数える（再帰は1段のみ）。
            const Color defender = next->side_to_move();
            if (in_check(*next, defender) && generate_legal_moves_impl(*next, false).empty()) {
                continue;
            }
        }
        result.push_back(move);
    }
    return result;
}

}  // namespace

// {
//   "責務": {"legal_moves": "手番側の合法手（自玉が攻撃されず、打ち歩詰めでない擬似合法手）を列挙する"},
//   "処理": [
//     "generate_legal_moves_impl を打ち歩詰めの除外を有効にして呼ぶ",
//     "各手を apply_move で適用し、適用不能な手（王の捕獲を含む）は除く",
//     "適用後の局面で元の手番側の王が in_check なら除く",
//     "歩の打ちで相手が王手され、相手の合法手が無い（打ち歩詰め）手は除く（暫定。Issue #4〜#10で確定）",
//     "残った手を生成順で返す"
//   ],
//   "引数": {"pos": "手番と盤面を持つ局面（変更しない）"},
//   "戻り値": {"moves": "合法手の一覧。王が盤上に無い場合は擬似合法手のうち適用可能で打ち歩詰めでないもの"},
//   "副作用": "なし",
//   "エラー": "適用不能な手は例外ではなく一覧から除外する",
//   "補足": {
//     "王の捕獲": "apply_move が敵玉への移動を nullopt にするため、王の捕獲は除外される",
//     "打ち歩詰め": "相手の合法手の数え方は generate_legal_moves_impl(_, false) に委ね、判定が再帰しないようにする"
//   }
// }
std::vector<Move3D> legal_moves(const Position3D& pos) {
    return generate_legal_moves_impl(pos, true);
}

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
bool is_checkmated(const Position3D& pos) {
    if (!in_check(pos, pos.side_to_move())) {
        return false;
    }
    return legal_moves(pos).empty();
}

// {
//   "責務": {"has_no_legal_moves": "手番側に合法手が1つも無いかを判定する（王手の有無は問わない）"},
//   "処理": ["legal_moves を求め、空なら true を返す"],
//   "引数": {"pos": "判定対象の局面（変更しない）"},
//   "戻り値": {"empty": "合法手が無ければ true"},
//   "副作用": "なし",
//   "補足": {"用途": "王手でない行き詰まりや、詰み以外の終局判定の基礎に使う（持将棋などは扱わない）"}
// }
bool has_no_legal_moves(const Position3D& pos) {
    return legal_moves(pos).empty();
}

}  // namespace kadoka::shogi3d

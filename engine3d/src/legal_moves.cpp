// 三次元将棋の合法手判定（is_square_attacked・in_check・legal_moves など）の実装です。
// 擬似合法手を apply_move で検証し、自玉が攻撃される手と打ち歩詰めを取り除きます。

#include "kadoka/shogi3d/legal_moves.hpp"

#include <optional>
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
//   "責務": {"is_simple_board_move": "盤上の手が、成りや駒種指定を含まず、玉を動かさない単純な移動かを判定する"},
//   "処理": [
//     "打ち・成り・駒種指定付きの手なら false を返す",
//     "移動元と移動先が盤内で、移動元に手番側の玉以外の駒があることを確認する",
//     "移動先が空か、相手側の玉以外の駒であることを確認する（apply_move が受理する条件と同じ）",
//     "全て満たせば true を返す"
//   ],
//   "引数": {
//     "pos": "手番と盤面を持つ局面（変更しない）",
//     "move": "判定する擬似合法手",
//     "side": "手番側の色"
//   },
//   "戻り値": {"simple": "局面を適用せずに合法性を判定してよい手なら true"},
//   "副作用": "なし",
//   "補足": {"安全側": "条件を満たさない手は false とし、従来どおり apply_move で判定する"}
// }
bool is_simple_board_move(const Position3D& pos, const Move3D& move, Color side) {
    if (move.is_drop() || move.promote || move.drop_piece != PieceType::None) {
        return false;
    }
    const Square3D from = *move.from;
    if (!from.valid() || !move.to.valid()) {
        return false;
    }
    const auto mover = pos.piece_at(from);
    if (!mover || mover->empty() || mover->color != side || mover->type == PieceType::King) {
        return false;
    }
    const auto target = pos.piece_at(move.to);
    if (!target) {
        return false;
    }
    if (!target->empty() && (target->color == side || target->type == PieceType::King)) {
        return false;
    }
    return true;
}

// {
//   "責務": {"is_pinned_from": "手番側の玉が、指定マスの駒を取り除くと相手の利きに入るか（ピンされているか）を判定する"},
//   "処理": [
//     "from の駒を退避し、from マスを空にする（盤の書き換えに失敗したら安全側として true を返す）",
//     "is_targeted_by_pieces で、玉のマスが相手側 by の盤上の駒の移動先に入るかを求める",
//     "from マスへ退避した駒を戻す",
//     "玉が攻撃されていれば true を返す"
//   ],
//   "引数": {
//     "scratch": "判定用の局面。一時的に from を空にするが、返す時点では元に戻っている",
//     "from": "判定する駒の移動元マス（手番側の玉以外の駒があること）",
//     "king": "手番側の玉の座標",
//     "by": "相手側の手番"
//   },
//   "戻り値": {"pinned": "駒を取り除くと玉が攻撃される（ピンされている）なら true"},
//   "副作用": "scratch の from マスを一時的に変更するが、必ず元に戻す",
//   "補足": {
//     "単調性": "from を空にすると相手の利きは減らず増えるだけなので、現在王手されている局面では必ず true になる",
//     "用途": "移動後の局面を作らずに、移動後も玉が攻撃されないことを判定するために使う"
//   }
// }
bool is_pinned_from(Position3D& scratch, Square3D from, Square3D king, Color by) {
    const auto original = scratch.piece_at(from);
    if (!original || !scratch.set_piece(from, Piece{})) {
        return true;
    }
    const bool pinned = is_targeted_by_pieces(scratch, king, by);
    // from は範囲内と確認済みなので、元の駒を戻す。
    scratch.set_piece(from, *original);
    return pinned;
}

// {
//   "責務": {"generate_legal_moves_impl": "手番側の合法手を列挙する内部関数。打ち歩詰めを除外するかを選べる"},
//   "処理": [
//     "generate_pseudo_legal_moves で擬似合法手を生成する",
//     "玉があり王手されていない局面では、玉以外の駒の単純な盤上の手を is_pinned_from で判定し、ピンされていなければ局面を適用せず合法とする",
//     "それ以外の手は apply_move で適用する。適用できない手（王の捕獲を含む）は除く",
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
//     "打ち歩詰め": "暫定（Issue #4〜#10で確定）。相手が王手されていて相手の合法手が無い歩の打ちを違法とする",
//     "高速判定": "同じ移動元の判定結果を1手前の分で再利用する。結果は apply_move による判定と一致する"
//   }
// }
std::vector<Move3D> generate_legal_moves_impl(const Position3D& pos, bool exclude_pawn_drop_mate) {
    const Color side = pos.side_to_move();
    const std::vector<Move3D> pseudo = generate_pseudo_legal_moves(pos);

    // 玉があり王手されていない時だけ、玉以外の駒の手を適用せずに判定する。
    const auto king = pos.find_king(side);
    const bool fast_ok = king.has_value() && !in_check(pos, side);
    Position3D scratch = pos;
    std::optional<Square3D> cached_from;
    bool cached_pinned = false;

    std::vector<Move3D> result;
    result.reserve(pseudo.size());
    for (const Move3D& move : pseudo) {
        // 玉以外の駒がピンされていないと判定できる手は、局面を適用せず合法とする。
        if (fast_ok && is_simple_board_move(pos, move, side)) {
            const Square3D from = *move.from;
            if (!cached_from || !(*cached_from == from)) {
                cached_from = from;
                cached_pinned = is_pinned_from(scratch, from, *king, opposite(side));
            }
            if (!cached_pinned) {
                result.push_back(move);
                continue;
            }
        }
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

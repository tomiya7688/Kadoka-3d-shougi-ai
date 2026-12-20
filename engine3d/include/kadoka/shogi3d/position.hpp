#ifndef KADOKA_SHOGI3D_POSITION_HPP
#define KADOKA_SHOGI3D_POSITION_HPP

// 三次元将棋（9x9x9）の局面を表すヘッダです。
// 盤面・持ち駒・手番・手数をまとめて保持し、盤面の読み書きと持ち駒の増減を提供します。

#include <array>
#include <cstddef>
#include <optional>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

// {
//   "責務": {"Position3D": "3D将棋の局面（盤・持ち駒・手番・手数）を保持する"},
//   "処理": [
//     "盤は729マスの Board3D で保持し、座標は square_index で添字に変換する",
//     "持ち駒は手番ごと・駒種ごとの枚数として保持する",
//     "手番と手数は内部状態として保持し、設定を受け付ける"
//   ],
//   "フィールド": {
//     "board_": "729マス分の駒配置",
//     "hands_": "持ち駒の枚数。[手番][PieceType の値] で参照し、添字は 0..15",
//     "side_": "現在の手番",
//     "ply_": "現在の手数"
//   },
//   "副作用": "set_piece・add_hand・remove_hand・set_side_to_move・set_ply により局面が変化する",
//   "補足": {"持ち駒": "成駒と King は持ち駒にできない（枚数は常に0）"}
// }
class Position3D {
public:
    // {
    //   "責務": {"empty": "盤が空で手番 Black、手数0、持ち駒なしの局面を作る"},
    //   "処理": ["全マスを Piece{None} にする", "持ち駒の枚数を0にする", "手番を Black、手数を 0 にする"],
    //   "戻り値": {"position": "空の初期局面"}
    // }
    static Position3D empty();

    // {
    //   "責務": {"piece_at": "指定マスの駒を取得する"},
    //   "処理": ["sq が範囲外なら nullopt を返す", "範囲内なら対応する添字の駒を返す（空マスは Piece{None}）"],
    //   "引数": {"sq": "取得するマスの座標"},
    //   "戻り値": {"piece": "駒。範囲外なら nullopt"}
    // }
    std::optional<Piece> piece_at(Square3D sq) const;

    // {
    //   "責務": {"set_piece": "指定マスに駒を置く、または空にする"},
    //   "処理": ["sq が範囲外なら false を返す", "範囲内なら piece を盤に書き込む", "piece.type が None なら空マスになる"],
    //   "引数": {"sq": "置くマスの座標", "piece": "置く駒。type が None なら空にする"},
    //   "戻り値": {"ok": "設定できたら true、範囲外なら false"},
    //   "副作用": "盤面を変更する"
    // }
    bool set_piece(Square3D sq, Piece piece);

    // {
    //   "責務": {"board": "盤面への読み取り専用参照を返す"},
    //   "処理": ["内部の Board3D への const 参照を返す"],
    //   "戻り値": {"board": "729マスの駒配置"}
    // }
    const Board3D& board() const;

    // {
    //   "責務": {"hand_count": "指定手番が持つ指定駒種の持ち駒枚数を返す"},
    //   "処理": [
    //     "type が Pawn..Rook（Gold を含む）以外なら 0 を返す（King・成駒・None を含む）",
    //     "範囲内なら hands_ の該当枚数を返す"
    //   ],
    //   "引数": {"color": "持ち駒を持つ手番", "type": "駒種"},
    //   "戻り値": {"count": "持ち駒の枚数。持てない駒種は 0"}
    // }
    int hand_count(Color color, PieceType type) const;

    // {
    //   "責務": {"add_hand": "指定手番の持ち駒を1枚増やす"},
    //   "処理": [
    //     "type が Pawn..Rook（Gold を含む）以外なら false を返す（King・成駒・None を含む）",
    //     "該当する持ち駒の枚数を1増やす（上限は設けない）"
    //   ],
    //   "引数": {"color": "持ち駒を受け取る手番", "type": "増やす駒種"},
    //   "戻り値": {"ok": "増やせたら true、持てない駒種なら false"},
    //   "副作用": "持ち駒を変更する"
    // }
    bool add_hand(Color color, PieceType type);

    // {
    //   "責務": {"remove_hand": "指定手番の持ち駒を1枚減らす"},
    //   "処理": [
    //     "type が持てない駒種、または枚数が0なら false を返す",
    //     "それ以外は該当する持ち駒の枚数を1減らす"
    //   ],
    //   "引数": {"color": "持ち駒を失う手番", "type": "減らす駒種"},
    //   "戻り値": {"ok": "減らせたら true、失敗なら false"},
    //   "副作用": "持ち駒を変更する"
    // }
    bool remove_hand(Color color, PieceType type);

    // {
    //   "責務": {"side_to_move": "現在の手番を返す"},
    //   "処理": ["side_ の内部状態を返す"],
    //   "戻り値": {"color": "現在の手番"}
    // }
    Color side_to_move() const;

    // {
    //   "責務": {"set_side_to_move": "手番を設定する"},
    //   "処理": ["side_ を color にする"],
    //   "引数": {"color": "設定する手番"},
    //   "副作用": "手番を変更する"
    // }
    void set_side_to_move(Color color);

    // {
    //   "責務": {"ply": "現在の手数を返す"},
    //   "処理": ["ply_ を返す"],
    //   "戻り値": {"ply": "現在の手数"}
    // }
    int ply() const;

    // {
    //   "責務": {"set_ply": "手数を設定する"},
    //   "処理": ["ply_ を ply にする（0未満の検査は行わず、呼び出し側の責任とする）"],
    //   "引数": {"ply": "設定する手数"},
    //   "副作用": "手数を変更する"
    // }
    void set_ply(int ply);

    // {
    //   "責務": {"find_king": "指定手番の王将（King）の位置を探す"},
    //   "処理": [
    //     "盤を添字の小さい順に走査する",
    //     "種類 King かつ手番が一致する最初の駒の座標を返す",
    //     "見つからなければ nullopt を返す"
    //   ],
    //   "引数": {"color": "探す王将の手番"},
    //   "戻り値": {"sq": "王将の座標。無ければ nullopt。複数ある場合は最初の1つ"}
    // }
    std::optional<Square3D> find_king(Color color) const;

private:
    // 盤面の駒配置（添字は square_index で求める）です。
    Board3D board_{};

    // 持ち駒の枚数です。[手番の値][PieceType の値] で参照し、PieceType の値は 0..15 です。
    std::array<std::array<int, 16>, 2> hands_{};

    // 現在の手番です。
    Color side_{Color::Black};

    // 現在の手数です。
    int ply_{0};
};

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_POSITION_HPP

// 三次元将棋の局面（Position3D）の実装です。
// 盤の読み書き、持ち駒の増減、手番と手数の管理を行います。

#include "kadoka/shogi3d/position.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"is_hand_type": "駒種が持ち駒にできる種類かを判定する"},
//   "処理": ["Pawn から Rook（Gold を含む）の範囲なら true を返す", "King・成駒・None は false"],
//   "引数": {"type": "判定する駒種"},
//   "戻り値": {"ok": "持ち駒にできる種類なら true"}
// }
constexpr bool is_hand_type(PieceType type) {
    const auto value = static_cast<int>(type);
    return value >= static_cast<int>(PieceType::Pawn) && value <= static_cast<int>(PieceType::Rook);
}

}  // namespace

// {
//   "責務": {"empty": "盤が空で手番 Black、手数0、持ち駒なしの局面を作る"},
//   "処理": ["既定値で初期化された Position3D を返す（盤は全マス空、持ち駒は0）"],
//   "戻り値": {"position": "空の初期局面"}
// }
Position3D Position3D::empty() {
    // 既定のメンバ初期化子で空の盤・持ち駒0・手番 Black・手数0 が設定される。
    return Position3D{};
}

// {
//   "責務": {"piece_at": "指定マスの駒を取得する"},
//   "処理": ["try_square_index で範囲検査と添字変換を行う", "範囲外なら nullopt を返す", "範囲内なら盤の駒を返す"],
//   "引数": {"sq": "取得するマスの座標"},
//   "戻り値": {"piece": "駒。範囲外なら nullopt"}
// }
std::optional<Piece> Position3D::piece_at(Square3D sq) const {
    const auto index = try_square_index(sq);
    if (!index.has_value()) {
        return std::nullopt;
    }
    return board_[*index];
}

// {
//   "責務": {"set_piece": "指定マスに駒を置く、または空にする"},
//   "処理": ["try_square_index で範囲を検査する", "範囲外なら false を返す", "範囲内なら piece を盤へ書き込み true を返す"],
//   "引数": {"sq": "置くマスの座標", "piece": "置く駒。type が None なら空にする"},
//   "戻り値": {"ok": "設定できたら true、範囲外なら false"},
//   "副作用": "盤面を変更する"
// }
bool Position3D::set_piece(Square3D sq, Piece piece) {
    const auto index = try_square_index(sq);
    if (!index.has_value()) {
        return false;
    }
    board_[*index] = piece;
    return true;
}

// {
//   "責務": {"board": "盤面への読み取り専用参照を返す"},
//   "処理": ["内部の board_ への const 参照を返す"],
//   "戻り値": {"board": "729マスの駒配置"}
// }
const Board3D& Position3D::board() const {
    return board_;
}

// {
//   "責務": {"hand_count": "指定手番が持つ指定駒種の持ち駒枚数を返す"},
//   "処理": ["is_hand_type で持てない駒種を除外し、0 を返す", "持てる駒種なら hands_ の枚数を返す"],
//   "引数": {"color": "持ち駒を持つ手番", "type": "駒種"},
//   "戻り値": {"count": "持ち駒の枚数。持てない駒種は 0"}
// }
int Position3D::hand_count(Color color, PieceType type) const {
    if (!is_hand_type(type)) {
        return 0;
    }
    return hands_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)];
}

// {
//   "責務": {"add_hand": "指定手番の持ち駒を1枚増やす"},
//   "処理": ["is_hand_type で持てない駒種を検査し、false を返す", "該当する枚数を1増やして true を返す"],
//   "引数": {"color": "持ち駒を受け取る手番", "type": "増やす駒種"},
//   "戻り値": {"ok": "増やせたら true、持てない駒種なら false"},
//   "副作用": "持ち駒を変更する"
// }
bool Position3D::add_hand(Color color, PieceType type) {
    if (!is_hand_type(type)) {
        return false;
    }
    ++hands_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)];
    return true;
}

// {
//   "責務": {"remove_hand": "指定手番の持ち駒を1枚減らす"},
//   "処理": ["持てない駒種、または枚数が0なら false を返す", "それ以外は該当する枚数を1減らして true を返す"],
//   "引数": {"color": "持ち駒を失う手番", "type": "減らす駒種"},
//   "戻り値": {"ok": "減らせたら true、失敗なら false"},
//   "副作用": "持ち駒を変更する"
// }
bool Position3D::remove_hand(Color color, PieceType type) {
    if (hand_count(color, type) <= 0) {
        return false;
    }
    --hands_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)];
    return true;
}

// {
//   "責務": {"side_to_move": "現在の手番を返す"},
//   "処理": ["side_ を返す"],
//   "戻り値": {"color": "現在の手番"}
// }
Color Position3D::side_to_move() const {
    return side_;
}

// {
//   "責務": {"set_side_to_move": "手番を設定する"},
//   "処理": ["side_ を color にする"],
//   "引数": {"color": "設定する手番"},
//   "副作用": "手番を変更する"
// }
void Position3D::set_side_to_move(Color color) {
    side_ = color;
}

// {
//   "責務": {"ply": "現在の手数を返す"},
//   "処理": ["ply_ を返す"],
//   "戻り値": {"ply": "現在の手数"}
// }
int Position3D::ply() const {
    return ply_;
}

// {
//   "責務": {"set_ply": "手数を設定する"},
//   "処理": ["ply_ を ply にする（0未満の検査は行わない）"],
//   "引数": {"ply": "設定する手数"},
//   "副作用": "手数を変更する"
// }
void Position3D::set_ply(int ply) {
    ply_ = ply;
}

// {
//   "責務": {"find_king": "指定手番の王将（King）の位置を探す"},
//   "処理": [
//     "盤を添字の小さい順に走査する",
//     "種類 King かつ手番が一致する最初のマスの座標を square_from_index で求めて返す",
//     "見つからなければ nullopt を返す"
//   ],
//   "引数": {"color": "探す王将の手番"},
//   "戻り値": {"sq": "王将の座標。無ければ nullopt。複数ある場合は最初の1つ"}
// }
std::optional<Square3D> Position3D::find_king(Color color) const {
    for (std::size_t i = 0; i < kSquareCount; ++i) {
        const Piece& piece = board_[i];
        if (piece.type == PieceType::King && piece.color == color) {
            return square_from_index(static_cast<std::uint16_t>(i));
        }
    }
    return std::nullopt;
}

}  // namespace kadoka::shogi3d

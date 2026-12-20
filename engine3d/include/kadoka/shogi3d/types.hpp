#ifndef KADOKA_SHOGI3D_TYPES_HPP
#define KADOKA_SHOGI3D_TYPES_HPP

// 三次元将棋（9x9x9）の基本型を定義するヘッダです。
// 座標は x,y,z ともに 1..9 を使い、添字は (z-1)*81 + (y-1)*9 + (x-1) で 0..728 になります。

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace kadoka::shogi3d {

// {
//   "責務": {"Color": "手番（先手・後手）を表す"},
//   "処理": ["Black を先手、White を後手とする"],
//   "補足": {"値": "Black=0, White=1"}
// }
enum class Color : std::uint8_t {
    Black = 0,  // 先手
    White = 1,  // 後手
};

// {
//   "責務": {"opposite": "手番を反対側の手番へ変換する"},
//   "処理": ["Black なら White を返す", "それ以外は Black を返す"],
//   "引数": {"c": "変換元の手番"},
//   "戻り値": {"color": "反対側の手番"}
// }
constexpr Color opposite(Color c) {
    return c == Color::Black ? Color::White : Color::Black;
}

// {
//   "責務": {"forward_y": "手番ごとの『前』方向の y 増分を返す"},
//   "処理": ["Black は先手側なので y が減る方向（-1）を前とする", "White は y が増える方向（+1）を前とする"],
//   "引数": {"c": "対象の手番"},
//   "戻り値": {"dy": "前進方向の y 増分（-1 または +1）"}
// }
constexpr int forward_y(Color c) {
    return c == Color::Black ? -1 : 1;
}

// {
//   "責務": {"PieceType": "駒の種類を表す（2D版 engine の並びと同じ）"},
//   "処理": ["None を空マスとして扱う", "成駒は対応する基本駒の後ろに並べる"],
//   "補足": {"並び": "None, Pawn, Lance, Knight, Silver, Gold, Bishop, Rook, King, ProPawn, ProLance, ProKnight, ProSilver, Horse, Dragon"}
// }
enum class PieceType : std::uint8_t {
    None = 0,   // 空マス
    Pawn,       // 歩
    Lance,      // 香
    Knight,     // 桂
    Silver,     // 銀
    Gold,       // 金
    Bishop,     // 角
    Rook,       // 飛
    King,       // 玉
    ProPawn,    // と
    ProLance,   // 成香
    ProKnight,  // 成桂
    ProSilver,  // 成銀
    Horse,      // 馬
    Dragon,     // 龍
};

// {
//   "責務": {"Piece": "盤上の1マスに置かれる駒（種類と手番）を表す"},
//   "フィールド": {
//     "type": "駒の種類。None は空マス",
//     "color": "駒の所属する手番"
//   }
// }
struct Piece {
    PieceType type{PieceType::None};  // 駒の種類
    Color color{Color::Black};        // 駒の手番

    // {
    //   "責務": {"empty": "このマスが空きかどうかを判定する"},
    //   "処理": ["type が None なら空とみなす"],
    //   "戻り値": {"empty": "空なら true"}
    // }
    constexpr bool empty() const { return type == PieceType::None; }
};

// {
//   "責務": {"Square3D": "三次元盤面上の1マスの座標（x,y,z は 1..9）を表す"},
//   "フィールド": {
//     "x": "筋。1..9",
//     "y": "段。1..9",
//     "z": "層。1..9"
//   },
//   "補足": {"範囲": "valid() が true の座標だけが盤面上の有効な座標です"}
// }
struct Square3D {
    std::uint8_t x;  // 筋 1..9
    std::uint8_t y;  // 段 1..9
    std::uint8_t z;  // 層 1..9

    // {
    //   "責務": {"valid": "座標が盤面の範囲（各成分 1..9）に入っているかを判定する"},
    //   "処理": ["x,y,z のすべてが 1 以上 9 以下かを確認する"],
    //   "戻り値": {"valid": "範囲内なら true"}
    // }
    constexpr bool valid() const {
        return x >= 1 && x <= 9 && y >= 1 && y <= 9 && z >= 1 && z <= 9;
    }

    // {
    //   "責務": {"operator==": "2つの座標が同じマスかを比較する"},
    //   "処理": ["x,y,z の全成分を比較する"],
    //   "引数": {"lhs": "比較元", "rhs": "比較先"},
    //   "戻り値": {"equal": "全成分が一致すれば true"}
    // }
    friend bool operator==(const Square3D&, const Square3D&) = default;
};

// {
//   "責務": {"square_index": "3次元座標を0..728の添字へ変換する"},
//   "処理": ["層・段・筋の順で添字を計算する", "添字は (z-1)*81 + (y-1)*9 + (x-1)"],
//   "引数": {"sq": "変換する座標（valid() であること）"},
//   "戻り値": {"index": "添字。valid() でない座標の結果は未定義なので try_square_index を使う"},
//   "補足": {"前提": "呼び出し側が valid() を保証する"}
// }
constexpr std::uint16_t square_index(Square3D sq) {
    return static_cast<std::uint16_t>((sq.z - 1) * 81 + (sq.y - 1) * 9 + (sq.x - 1));
}

// {
//   "責務": {"try_square_index": "範囲検査付きで3次元座標を添字へ変換する"},
//   "処理": ["valid() でなければ nullopt を返す", "valid() なら square_index で変換する"],
//   "引数": {"sq": "変換する座標"},
//   "戻り値": {"index": "添字。範囲外の座標は nullopt"}
// }
constexpr std::optional<std::uint16_t> try_square_index(Square3D sq) {
    if (!sq.valid()) {
        return std::nullopt;
    }
    return square_index(sq);
}

// {
//   "責務": {"square_from_index": "0..728の添字を3次元座標へ変換する"},
//   "処理": ["層 = index / 81 + 1 を求める", "残りから段 = (rem / 9) + 1、筋 = (rem % 9) + 1 を求める"],
//   "引数": {"index": "変換する添字（0..728 であること）"},
//   "戻り値": {"sq": "対応する座標。範囲外の添字は未定義なので try_square_from_index を使う"},
//   "補足": {"前提": "呼び出し側が index < 729 を保証する"}
// }
constexpr Square3D square_from_index(std::uint16_t index) {
    const std::uint16_t z_part = static_cast<std::uint16_t>(index / 81);
    const std::uint16_t rem = static_cast<std::uint16_t>(index % 81);
    return Square3D{
        static_cast<std::uint8_t>(rem % 9 + 1),
        static_cast<std::uint8_t>(rem / 9 + 1),
        static_cast<std::uint8_t>(z_part + 1),
    };
}

// {
//   "責務": {"try_square_from_index": "範囲検査付きで添字を3次元座標へ変換する"},
//   "処理": ["index が 729 以上なら nullopt を返す", "それ以外は square_from_index で変換する"],
//   "引数": {"index": "変換する添字"},
//   "戻り値": {"sq": "対応する座標。範囲外の添字は nullopt"}
// }
constexpr std::optional<Square3D> try_square_from_index(std::uint16_t index) {
    if (index >= 729) {
        return std::nullopt;
    }
    return square_from_index(index);
}

// {
//   "責務": {"Move3D": "三次元将棋の1手（指し手または駒打ち）を表す"},
//   "フィールド": {
//     "from": "移動元。打つ手の場合は nullopt",
//     "to": "移動先",
//     "drop_piece": "打つ駒の種類。移動の手の場合は None",
//     "promote": "成るかどうか"
//   },
//   "補足": {"既定値": "to は (1,1,1) で初期化されるが、実際の手では必ず設定する"}
// }
struct Move3D {
    std::optional<Square3D> from;          // 移動元（打つ手は nullopt）
    Square3D to{1, 1, 1};                  // 移動先
    PieceType drop_piece{PieceType::None};  // 打つ駒（移動の手は None）
    bool promote{false};                   // 成るかどうか

    // {
    //   "責務": {"is_drop": "この手が駒打ちかどうかを判定する"},
    //   "処理": ["from が無い手を駒打ちとみなす"],
    //   "戻り値": {"is_drop": "駒打ちなら true"}
    // }
    constexpr bool is_drop() const { return !from.has_value(); }
};

// 盤面の総マス数（9 x 9 x 9）です。
inline constexpr std::size_t kSquareCount = 729;

// {
//   "責務": {"Board3D": "729マス分の駒配置を表す"},
//   "補足": {"添字": "square_index で得た添字で参照する"}
// }
using Board3D = std::array<Piece, kSquareCount>;

}  // namespace kadoka::shogi3d

#endif  // KADOKA_SHOGI3D_TYPES_HPP

// 三次元将棋の飛び駒以外の移動先候補（step_destinations）と香の移動先候補（lance_destinations）の実装です。
// 候補の形だけを返し、味方駒への移動や捕獲の可否は判定しません。

#include "kadoka/shogi3d/step_moves.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"offset_square": "基準マスから相対オフセットを足した座標を求め、盤内なら追加する"},
//   "処理": [
//     "from の各成分に dx, dy, dz を足す",
//     "結果の各成分が 1..9 の範囲内なら out に追加する",
//     "範囲外なら何もしない"
//   ],
//   "引数": {
//     "out": "候補を追加する一覧",
//     "from": "基準座標",
//     "dx": "筋の増分",
//     "dy": "段の増分",
//     "dz": "層の増分"
//   },
//   "戻り値": {"added": "追加したら true、盤外なら false"},
//   "副作用": "out に候補を追加する場合がある",
//   "補足": {"整数計算": "uint8_t の桁あふれを避けるため int で計算してから判定する"}
// }
bool offset_square(std::vector<Square3D>& out, Square3D from, int dx, int dy, int dz) {
    const int nx = static_cast<int>(from.x) + dx;
    const int ny = static_cast<int>(from.y) + dy;
    const int nz = static_cast<int>(from.z) + dz;
    if (nx < 1 || nx > 9 || ny < 1 || ny > 9 || nz < 1 || nz > 9) {
        return false;
    }
    out.push_back(Square3D{
        static_cast<std::uint8_t>(nx),
        static_cast<std::uint8_t>(ny),
        static_cast<std::uint8_t>(nz),
    });
    return true;
}

// {
//   "責務": {"add_king_neighbors": "26近傍（全0を除く）の盤内マスを候補に追加する"},
//   "処理": ["dx,dy,dz を -1..1 で総当たりし、全0以外を offset_square で追加する"],
//   "引数": {"out": "候補を追加する一覧", "from": "基準座標"},
//   "戻り値": {"count": "追加した件数（盤内のみ）"},
//   "副作用": "out に候補を追加する",
//   "補足": {"用途": "King・Horse・Dragon の候補に使う"}
// }
void add_king_neighbors(std::vector<Square3D>& out, Square3D from) {
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0 && dz == 0) {
                    continue;  // 自分自身は含めない
                }
                offset_square(out, from, dx, dy, dz);
            }
        }
    }
}

// {
//   "責務": {"add_gold_moves": "金と成駒の候補（26近傍から後方の8マスを除いた18マス）を追加する"},
//   "処理": [
//     "26近傍を総当たりする",
//     "dy が後方（back = -f）で、かつ dz=0 且つ dx=±1 の2マスを除外する",
//     "dy が後方で、かつ dz=±1 の6マス（dx=-1..1）を除外する",
//     "残りを offset_square で追加する"
//   ],
//   "引数": {"out": "候補を追加する一覧", "from": "基準座標", "f": "前方の y 増分（-1 または +1）"},
//   "戻り値": {"count": "追加した件数（盤内のみ）"},
//   "副作用": "out に候補を追加する",
//   "補足": {"用途": "Gold・ProPawn・ProLance・ProKnight・ProSilver の候補に使う"}
// }
void add_gold_moves(std::vector<Square3D>& out, Square3D from, int f) {
    const int back = -f;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0 && dz == 0) {
                    continue;  // 自分自身は含めない
                }
                if (dy == back) {
                    // 後方の2マス（dz=0, dx=±1）は除外する
                    if (dz == 0 && dx != 0) {
                        continue;
                    }
                    // 上下層の後方3マス（dz=±1, dx=-1..1）は除外する
                    if (dz != 0) {
                        continue;
                    }
                }
                offset_square(out, from, dx, dy, dz);
            }
        }
    }
}

// {
//   "責務": {"add_silver_moves": "銀の候補（前方9マスと後方斜め4マスの計13マス）を追加する"},
//   "処理": [
//     "dy=f の 9 マス（dx=-1..1, dz=-1..1）を追加する",
//     "dy=back の斜め 4 マス（dx=±1, dz=±1）を追加する"
//   ],
//   "引数": {"out": "候補を追加する一覧", "from": "基準座標", "f": "前方の y 増分（-1 または +1）"},
//   "戻り値": {"count": "追加した件数（盤内のみ）"},
//   "副作用": "out に候補を追加する",
//   "補足": {"用途": "Silver の候補に使う"}
// }
void add_silver_moves(std::vector<Square3D>& out, Square3D from, int f) {
    const int back = -f;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            offset_square(out, from, dx, f, dz);
        }
    }
    for (int dz = -1; dz <= 1; dz += 2) {
        for (int dx = -1; dx <= 1; dx += 2) {
            offset_square(out, from, dx, back, dz);
        }
    }
}

// {
//   "責務": {"add_knight_moves": "桂の候補（前方2段の左右4マス）を追加する"},
//   "処理": ["dy=2f の位置で dx=±1, dz=±1 の4マスを offset_square で追加する"],
//   "引数": {"out": "候補を追加する一覧", "from": "基準座標", "f": "前方の y 増分（-1 または +1）"},
//   "戻り値": {"count": "追加した件数（盤内のみ）"},
//   "副作用": "out に候補を追加する",
//   "補足": {"用途": "Knight の候補に使う"}
// }
void add_knight_moves(std::vector<Square3D>& out, Square3D from, int f) {
    for (int dz = -1; dz <= 1; dz += 2) {
        for (int dx = -1; dx <= 1; dx += 2) {
            offset_square(out, from, dx, 2 * f, dz);
        }
    }
}

// {
//   "責務": {"add_pawn_moves": "歩の候補（前方1マス）を追加する"},
//   "処理": ["dy=f, dx=0, dz=0 の1マスを offset_square で追加する"],
//   "引数": {"out": "候補を追加する一覧", "from": "基準座標", "f": "前方の y 増分（-1 または +1）"},
//   "戻り値": {"count": "追加した件数（盤内のみ）"},
//   "副作用": "out に候補を追加する",
//   "補足": {"用途": "Pawn の候補に使う"}
// }
void add_pawn_moves(std::vector<Square3D>& out, Square3D from, int f) {
    offset_square(out, from, 0, f, 0);
}

}  // namespace

// {
//   "責務": {"step_destinations": "飛び駒以外の駒が1手で動ける候補マスを返す"},
//   "処理": [
//     "f = forward_y(color) を求める",
//     "駒種ごとに対応する追加関数へ振り分ける",
//     "Lance・Bishop・Rook・None は何も追加しない"
//   ],
//   "引数": {"type": "駒の種類", "color": "駒の手番", "from": "移動元の座標"},
//   "戻り値": {"destinations": "移動先候補の一覧"},
//   "副作用": "なし",
//   "補足": {"暫定": "規則の細部は暫定（Issue #4〜#10で確定）"}
// }
std::vector<Square3D> step_destinations(PieceType type, Color color, Square3D from) {
    std::vector<Square3D> out;
    if (!from.valid()) {
        return out;
    }
    const int f = forward_y(color);
    switch (type) {
        case PieceType::King:
        case PieceType::Horse:
        case PieceType::Dragon:
            add_king_neighbors(out, from);
            break;
        case PieceType::Gold:
        case PieceType::ProPawn:
        case PieceType::ProLance:
        case PieceType::ProKnight:
        case PieceType::ProSilver:
            add_gold_moves(out, from, f);
            break;
        case PieceType::Silver:
            add_silver_moves(out, from, f);
            break;
        case PieceType::Knight:
            add_knight_moves(out, from, f);
            break;
        case PieceType::Pawn:
            add_pawn_moves(out, from, f);
            break;
        case PieceType::None:
        case PieceType::Lance:
        case PieceType::Bishop:
        case PieceType::Rook:
            break;
    }
    return out;
}

// {
//   "責務": {"lance_destinations": "香（Lance）が前方へ進める候補マスを返す"},
//   "処理": [
//     "from が盤外なら空を返す",
//     "f = forward_y(color) の方向へ 1 マスずつ進む",
//     "盤外に出たら止まる",
//     "駒があれば止まり、敵の駒なら候補に含めて終了、味方なら含めずに終了する"
//   ],
//   "引数": {
//     "board": "盤面（駒配置）",
//     "color": "香の手番",
//     "from": "香の座標"
//   },
//   "戻り値": {"destinations": "移動先候補の一覧"},
//   "副作用": "なし",
//   "補足": {"前提": "盤面の添字は square_index で求める"}
// }
std::vector<Square3D> lance_destinations(const Board3D& board, Color color, Square3D from) {
    std::vector<Square3D> out;
    if (!from.valid()) {
        return out;
    }
    const int f = forward_y(color);
    // 前方へ1マスずつ進む（x と z は固定）
    for (int step = 1;; ++step) {
        const int ny = static_cast<int>(from.y) + f * step;
        if (ny < 1 || ny > 9) {
            break;  // 盤外で止まる
        }
        const Square3D next{from.x, static_cast<std::uint8_t>(ny), from.z};
        const auto index = try_square_index(next);
        if (!index.has_value()) {
            break;  // 念のための範囲確認（上で検査済み）
        }
        const Piece& piece = board[*index];
        if (piece.empty()) {
            out.push_back(next);  // 空マスなので候補に含めて進む
            continue;
        }
        // 駒があるマスで止まる。敵の駒なら捕獲マスとして含める
        if (piece.color != color) {
            out.push_back(next);
        }
        break;
    }
    return out;
}

}  // namespace kadoka::shogi3d

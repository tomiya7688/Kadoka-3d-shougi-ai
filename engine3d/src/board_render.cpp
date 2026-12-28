// 9層の3D盤を文字列で表示する関数の実装です。
// 層を 3×3 に並べ、各断面に座標の目盛りを付けます。持ち駒は盤の下に先後別の1行で表します。

#include "kadoka/shogi3d/board_render.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// 1マスの表示幅（文字数）です。成駒の '+' と記号の2文字で揃えます。
constexpr std::size_t kCellWidth = 2;

// 盤の行を組む際の、行番号・区切り・盤枠を含む幅です（"y |" + 9マス × 2文字 + "|"）。
constexpr std::size_t kBoardWidth = 3 + 9 * kCellWidth + 1;

// 断面どうしの間に入れる空白の数です。
constexpr std::size_t kBoardGap = 2;

// 持ち駒の表示順です（歩、香、桂、銀、金、角、飛）。
constexpr std::array<PieceType, 7> kHandOrder = {
    PieceType::Pawn,   PieceType::Lance, PieceType::Knight, PieceType::Silver,
    PieceType::Gold,   PieceType::Bishop, PieceType::Rook,
};

// {
//   "責務": {"base_symbol": "駒種を基本駒の1文字記号へ変換する"},
//   "処理": [
//     "成駒は対応する基本駒の記号にする（と→P、成香→L、成桂→N、成銀→S、馬→B、龍→R）",
//     "基本駒は P,L,N,S,G,B,R,K の記号にする",
//     "None は空マスなので ' ' を返す"
//   ],
//   "引数": {"type": "変換する駒種"},
//   "戻り値": {"symbol": "基本駒の1文字記号。None は ' '"}
// }
char base_symbol(PieceType type) {
    switch (type) {
        case PieceType::Pawn:
        case PieceType::ProPawn:
            return 'P';
        case PieceType::Lance:
        case PieceType::ProLance:
            return 'L';
        case PieceType::Knight:
        case PieceType::ProKnight:
            return 'N';
        case PieceType::Silver:
        case PieceType::ProSilver:
            return 'S';
        case PieceType::Gold:
            return 'G';
        case PieceType::Bishop:
        case PieceType::Horse:
            return 'B';
        case PieceType::Rook:
        case PieceType::Dragon:
            return 'R';
        case PieceType::King:
            return 'K';
        case PieceType::None:
            break;
    }
    return ' ';
}

// {
//   "責務": {"is_promoted": "駒種が成駒かどうかを判定する"},
//   "処理": ["ProPawn 以降（ProPawn, ProLance, ProKnight, ProSilver, Horse, Dragon）なら true を返す"],
//   "引数": {"type": "判定する駒種"},
//   "戻り値": {"promoted": "成駒なら true"}
// }
bool is_promoted(PieceType type) {
    return type == PieceType::ProPawn || type == PieceType::ProLance ||
           type == PieceType::ProKnight || type == PieceType::ProSilver ||
           type == PieceType::Horse || type == PieceType::Dragon;
}

// {
//   "責務": {"render_cell": "1マス分の2文字の表示を作る"},
//   "処理": [
//     "空マスは ' .' を返す",
//     "駒は先手なら大文字、後手なら小文字の記号にする",
//     "成駒は先頭に '+' を置き、基本駒は先頭を ' ' にする"
//   ],
//   "引数": {"piece": "表示する駒（空マスは type が None）"},
//   "戻り値": {"cell": "2文字の表示"}
// }
std::string render_cell(const Piece& piece) {
    if (piece.empty()) {
        return " .";
    }
    char symbol = base_symbol(piece.type);
    if (piece.color == Color::White) {
        symbol = static_cast<char>(symbol - 'A' + 'a');
    }
    std::string cell = is_promoted(piece.type) ? "+" : " ";
    cell.push_back(symbol);
    return cell;
}

// {
//   "責務": {"rtrim": "文字列の末尾の空白を取り除く"},
//   "処理": ["末尾から空白でない文字の位置を探し、それより後ろを切り捨てる"],
//   "引数": {"text": "整形する文字列"},
//   "戻り値": {"text": "末尾の空白を除いた文字列"}
// }
std::string rtrim(std::string text) {
    while (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }
    return text;
}

// {
//   "責務": {"render_board_row": "1つの断面のうち y の1行を作る"},
//   "処理": [
//     "行番号 y、空白、区切り '|' を先頭に置く",
//     "x=1..9 の順に render_cell の結果を並べる",
//     "末尾に '|' を置く"
//   ],
//   "引数": {"pos": "表示する局面", "z": "断面の層（1..9）", "y": "行の段（1..9）"},
//   "戻り値": {"row": "盤の1行（kBoardWidth 文字）"}
// }
std::string render_board_row(const Position3D& pos, int z, int y) {
    std::string row = std::to_string(y) + " |";
    for (int x = 1; x <= 9; ++x) {
        const auto piece = pos.piece_at(Square3D{static_cast<std::uint8_t>(x),
                                                 static_cast<std::uint8_t>(y),
                                                 static_cast<std::uint8_t>(z)});
        row += piece.has_value() ? render_cell(*piece) : std::string(" ?");
    }
    row += "|";
    return row;
}

// {
//   "責務": {"render_column_line": "断面の列番号 x=1..9 の行を作る"},
//   "処理": ["盤の枠に合わせて3文字の空白を置く", "x=1..9 の番号を各マスの2文字目に置く", "末尾を1文字の空白で揃える"],
//   "引数": {"なし": "引数はない"},
//   "戻り値": {"line": "列番号の行（kBoardWidth 文字）"}
// }
std::string render_column_line() {
    std::string line = "   ";
    for (int x = 1; x <= 9; ++x) {
        line += ' ';
        line += static_cast<char>('0' + x);
    }
    line += ' ';
    return line;
}

// {
//   "責務": {"render_board_title": "断面の見出し z=N を盤の幅に揃えて作る"},
//   "処理": ["'z=' と層の数字を並べ、kBoardWidth 文字になるよう空白で埋める"],
//   "引数": {"z": "断面の層（1..9）"},
//   "戻り値": {"title": "見出しの文字列"}
// }
std::string render_board_title(int z) {
    std::string title = "z=";
    title += static_cast<char>('0' + z);
    title.resize(kBoardWidth, ' ');
    return title;
}

// {
//   "責務": {"render_hand_side": "指定手番の持ち駒を『記号と枚数』の列で作る"},
//   "処理": [
//     "持ち駒の表示順に枚数を調べ、1枚以上の駒を『記号＋枚数』で並べる（先手は大文字、後手は小文字）",
//     "1枚もなければ「なし」を返す"
//   ],
//   "引数": {"pos": "表示する局面", "color": "持ち駒を表示する手番"},
//   "戻り値": {"hand": "持ち駒の表示文字列"}
// }
std::string render_hand_side(const Position3D& pos, Color color) {
    std::string hand;
    for (const PieceType type : kHandOrder) {
        const int count = pos.hand_count(color, type);
        if (count <= 0) {
            continue;
        }
        if (!hand.empty()) {
            hand += ' ';
        }
        char symbol = base_symbol(type);
        if (color == Color::White) {
            symbol = static_cast<char>(symbol - 'A' + 'a');
        }
        hand += symbol;
        hand += std::to_string(count);
    }
    return hand.empty() ? std::string("なし") : hand;
}

// {
//   "責務": {"render_hand_line": "先後の持ち駒を盤の下の1行に組み立てる"},
//   "処理": ["「持ち駒 先手: …  後手: …」の形で、先手と後手の持ち駒を1行に並べる"],
//   "引数": {"pos": "表示する局面"},
//   "戻り値": {"line": "持ち駒の1行（改行を含まない）"}
// }
std::string render_hand_line(const Position3D& pos) {
    return "持ち駒 先手: " + render_hand_side(pos, Color::Black) +
           "  後手: " + render_hand_side(pos, Color::White);
}

}  // namespace

// {
//   "責務": {"render_board_text": "局面を9層の2D断面の文字列へ変換する"},
//   "処理": [
//     "層を上段・中段・下段（各3層）ごとに、見出し・列番号・9行の盤を組む",
//     "3つの断面を kBoardGap の空白で横に並べ、各行の末尾の空白を除く",
//     "段の間に空行を入れ、最後に持ち駒の1行を付ける"
//   ],
//   "引数": {"pos": "表示する局面"},
//   "戻り値": {"text": "改行で区切った盤の表示文字列"},
//   "副作用": "なし（局面は変更しない）"
// }
std::string render_board_text(const Position3D& pos) {
    std::string text;
    constexpr int kBandCount = 3;
    constexpr int kBoardsPerBand = 3;
    const std::string gap(kBoardGap, ' ');

    for (int band = 0; band < kBandCount; ++band) {
        // 見出し行（z の番号）と列番号の行を、上段の断面どうしを横に並べて作ります。
        std::string title_line;
        std::string column_line;
        for (int col = 0; col < kBoardsPerBand; ++col) {
            const int z = band * kBoardsPerBand + col + 1;
            if (col > 0) {
                title_line += gap;
                column_line += gap;
            }
            title_line += render_board_title(z);
            column_line += render_column_line();
        }
        text += rtrim(title_line) + '\n';
        text += rtrim(column_line) + '\n';

        // 各段（y=1..9）の行を、3つの断面について横に並べます。
        for (int y = 1; y <= 9; ++y) {
            std::string row_line;
            for (int col = 0; col < kBoardsPerBand; ++col) {
                const int z = band * kBoardsPerBand + col + 1;
                if (col > 0) {
                    row_line += gap;
                }
                row_line += render_board_row(pos, z, y);
            }
            text += rtrim(row_line) + '\n';
        }
        text += '\n';
    }

    text += render_hand_line(pos) + '\n';
    return text;
}

}  // namespace kadoka::shogi3d

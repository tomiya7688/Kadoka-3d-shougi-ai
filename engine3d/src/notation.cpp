// 三次元将棋の着手記法を Move3D と相互変換する実装です。
// 移動は「x1,y1,z1-x2,y2,z2」、成りは末尾の「+」、打ちは「駒記号*x,y,z」を扱います。

#include "kadoka/shogi3d/notation.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// 駒記号として使える基本駒の対応表です（成駒は扱いません）。
struct PieceSymbol {
    PieceType type;  // 駒の種類
    char symbol;     // 記法上の1文字
};

// 駒記号の対応表です。歩 P、香 L、桂 N、銀 S、金 G、角 B、飛 R。
constexpr PieceSymbol kPieceSymbols[] = {
    {PieceType::Pawn, 'P'},
    {PieceType::Lance, 'L'},
    {PieceType::Knight, 'N'},
    {PieceType::Silver, 'S'},
    {PieceType::Gold, 'G'},
    {PieceType::Bishop, 'B'},
    {PieceType::Rook, 'R'},
};

// {
//   "責務": {"symbol_of": "駒の種類を駒記号の1文字へ変換する"},
//   "処理": ["対応表から種類に一致する記号を探す"],
//   "引数": {"type": "変換する駒の種類"},
//   "戻り値": {"symbol": "駒記号。対応がない種類は '\\0'"}
// }
char symbol_of(PieceType type) {
    for (const PieceSymbol& entry : kPieceSymbols) {
        if (entry.type == type) {
            return entry.symbol;
        }
    }
    return '\0';
}

// {
//   "責務": {"type_of": "駒記号の1文字を駒の種類へ変換する"},
//   "処理": ["対応表から記号に一致する種類を探す", "一致がなければ None を返す"],
//   "引数": {"symbol": "変換する駒記号"},
//   "戻り値": {"type": "駒の種類。未知の記号は None"}
// }
PieceType type_of(char symbol) {
    for (const PieceSymbol& entry : kPieceSymbols) {
        if (entry.symbol == symbol) {
            return entry.type;
        }
    }
    return PieceType::None;
}

// {
//   "責務": {"set_error": "失敗理由を error へ書き込む"},
//   "処理": ["error が null でなければ理由の文字列を代入する"],
//   "引数": {"error": "書き込み先。null なら何もしない", "reason": "日本語の失敗理由"},
//   "副作用": "error が null でなければ、その文字列を書き換える"
// }
void set_error(std::string* error, const char* reason) {
    if (error != nullptr) {
        *error = reason;
    }
}

// {
//   "責務": {"parse_coord": "1桁の座標（1..9）を文字列から読む"},
//   "処理": [
//     "空文字列と数字以外の文字を形式の誤りとして拒否する",
//     "2桁以上は範囲外として拒否する",
//     "先頭が 0 の表記は正しい形式ではないため拒否する",
//     "値が 1..9 の範囲外なら範囲外として拒否する"
//   ],
//   "引数": {
//     "text": "読む座標の文字列",
//     "value": "読めた座標の書き込み先",
//     "error": "失敗理由の書き込み先。null でもよい"
//   },
//   "戻り値": {"ok": "読めたら true"},
//   "副作用": "成功時は value に座標を入れ、失敗時は error に理由を入れる",
//   "エラー": {"座標の形式の誤り": "数字以外を含む、または空", "範囲外": "1..9 の外"}
// }
bool parse_coord(std::string_view text, std::uint8_t& value, std::string* error) {
    if (text.empty()) {
        set_error(error, "座標が空です");
        return false;
    }
    for (char c : text) {
        if (c < '0' || c > '9') {
            set_error(error, "座標は数字で指定してください");
            return false;
        }
    }
    if (text.size() > 2) {
        set_error(error, "座標が範囲外です（1..9 で指定してください）");
        return false;
    }
    if (text.size() == 2 && text[0] == '0') {
        set_error(error, "座標の先頭に 0 は付けられません");
        return false;
    }
    int number = 0;
    for (char c : text) {
        number = number * 10 + (c - '0');
    }
    if (number < 1 || number > 9) {
        set_error(error, "座標が範囲外です（1..9 で指定してください）");
        return false;
    }
    value = static_cast<std::uint8_t>(number);
    return true;
}

// {
//   "責務": {"parse_triple": "「x,y,z」の形の座標を読む"},
//   "処理": [
//     "カンマで3つに分ける（個数が違えば区切りの誤り）",
//     "各成分を parse_coord で読む"
//   ],
//   "引数": {
//     "text": "読む座標の文字列",
//     "out": "読めた座標の書き込み先",
//     "error": "失敗理由の書き込み先。null でもよい"
//   },
//   "戻り値": {"ok": "読めたら true"},
//   "副作用": "成功時は out に座標を入れ、失敗時は error に理由を入れる",
//   "エラー": {"区切りの誤り": "カンマの個数が 2 でない"}
// }
bool parse_triple(std::string_view text, Square3D& out, std::string* error) {
    const std::size_t first = text.find(',');
    if (first == std::string_view::npos) {
        set_error(error, "区切りの誤りです（座標は x,y,z の形で指定してください）");
        return false;
    }
    const std::size_t second = text.find(',', first + 1);
    if (second == std::string_view::npos) {
        set_error(error, "区切りの誤りです（座標は x,y,z の形で指定してください）");
        return false;
    }
    if (text.find(',', second + 1) != std::string_view::npos) {
        set_error(error, "区切りの誤りです（座標は x,y,z の形で指定してください）");
        return false;
    }
    std::uint8_t x = 0;
    std::uint8_t y = 0;
    std::uint8_t z = 0;
    if (!parse_coord(text.substr(0, first), x, error)) {
        return false;
    }
    if (!parse_coord(text.substr(first + 1, second - first - 1), y, error)) {
        return false;
    }
    if (!parse_coord(text.substr(second + 1), z, error)) {
        return false;
    }
    out = Square3D{x, y, z};
    return true;
}

// {
//   "責務": {"parse_drop": "「駒記号*x,y,z」の形の駒打ちを読む"},
//   "処理": [
//     "末尾の「+」は成りの誤りとして拒否する",
//     "先頭の1文字を駒記号として対応表で調べる（未知なら拒否）",
//     "2文字目が「*」でなければ区切りの誤りとして拒否する",
//     "残りを parse_triple で座標として読む"
//   ],
//   "引数": {
//     "text": "読む駒打ちの文字列（「*」を含むこと）",
//     "error": "失敗理由の書き込み先。null でもよい"
//   },
//   "戻り値": {"move": "読めた駒打ち。失敗時は nullopt"},
//   "副作用": "失敗時は error に理由を入れる"
// }
std::optional<Move3D> parse_drop(std::string_view text, std::string* error) {
    if (text.back() == '+') {
        set_error(error, "打つ手に成りは指定できません");
        return std::nullopt;
    }
    if (text.size() < 2 || text[1] != '*') {
        set_error(error, "区切りの誤りです（駒打ちは「駒記号*x,y,z」の形で指定してください）");
        return std::nullopt;
    }
    const PieceType piece = type_of(text[0]);
    if (piece == PieceType::None) {
        set_error(error, "未知の駒記号です（P,L,N,S,G,B,R のいずれかを使ってください）");
        return std::nullopt;
    }
    Square3D to{1, 1, 1};
    if (!parse_triple(text.substr(2), to, error)) {
        return std::nullopt;
    }
    Move3D move;
    move.from = std::nullopt;
    move.to = to;
    move.drop_piece = piece;
    move.promote = false;
    return move;
}

// {
//   "責務": {"parse_board_move": "「x1,y1,z1-x2,y2,z2」（末尾の「+」は成り）の移動を読む"},
//   "処理": [
//     "末尾の「+」を成りとして取り除く",
//     "「-」が1つだけあることを確かめ、移動元と移動先に分ける",
//     "両方を parse_triple で座標として読む"
//   ],
//   "引数": {
//     "text": "読む移動の文字列",
//     "error": "失敗理由の書き込み先。null でもよい"
//   },
//   "戻り値": {"move": "読めた移動。失敗時は nullopt"},
//   "副作用": "失敗時は error に理由を入れる",
//   "エラー": {"区切りの誤り": "「-」が1つでない"}
// }
std::optional<Move3D> parse_board_move(std::string_view text, std::string* error) {
    bool promote = false;
    if (!text.empty() && text.back() == '+') {
        promote = true;
        text.remove_suffix(1);
    }
    const std::size_t dash = text.find('-');
    if (dash == std::string_view::npos || text.find('-', dash + 1) != std::string_view::npos) {
        set_error(error, "区切りの誤りです（移動は「x,y,z-x,y,z」の形で指定してください）");
        return std::nullopt;
    }
    Square3D from{1, 1, 1};
    Square3D to{1, 1, 1};
    if (!parse_triple(text.substr(0, dash), from, error)) {
        return std::nullopt;
    }
    if (!parse_triple(text.substr(dash + 1), to, error)) {
        return std::nullopt;
    }
    Move3D move;
    move.from = from;
    move.to = to;
    move.drop_piece = PieceType::None;
    move.promote = promote;
    return move;
}

}  // namespace

// {
//   "責務": {"format_move": "Move3D を着手記法の文字列へ変換する"},
//   "処理": [
//     "駒打ちなら駒記号・「*」・移動先の座標を連結する",
//     "駒記号に変換できない駒打ちは空文字列を返す",
//     "移動なら移動元・「-」・移動先を連結し、成る手なら「+」を付ける"
//   ],
//   "引数": {"move": "変換する指し手。座標は valid() であること"},
//   "戻り値": {"text": "着手記法の文字列。変換できない駒打ちは空文字列"}
// }
std::string format_move(const Move3D& move) {
    const auto coords = [](Square3D sq) {
        return std::to_string(sq.x) + "," + std::to_string(sq.y) + "," + std::to_string(sq.z);
    };
    if (move.is_drop()) {
        const char symbol = symbol_of(move.drop_piece);
        if (symbol == '\0') {
            return std::string();
        }
        return std::string(1, symbol) + "*" + coords(move.to);
    }
    std::string text = coords(*move.from) + "-" + coords(move.to);
    if (move.promote) {
        text += "+";
    }
    return text;
}

// {
//   "責務": {"parse_move": "着手記法の文字列を Move3D へ変換する"},
//   "処理": [
//     "空文字列を区切りの誤りとして拒否する",
//     "「*」があれば駒打ちとして読み、なければ移動として読む",
//     "各座標は 1..9 の範囲で検査し、例外は使わず nullopt で返す"
//   ],
//   "引数": {
//     "text": "検査する着手記法の文字列",
//     "error": "失敗時の日本語の理由を書き込む先。null でもよい"
//   },
//   "戻り値": {"move": "変換できた指し手。不正な入力は nullopt"},
//   "副作用": "失敗した場合に error へ理由を書き込む（error が null なら何もしない）"
// }
std::optional<Move3D> parse_move(std::string_view text, std::string* error) {
    if (text.empty()) {
        set_error(error, "着手記法が空です");
        return std::nullopt;
    }
    if (text.find('*') != std::string_view::npos) {
        return parse_drop(text, error);
    }
    return parse_board_move(text, error);
}

}  // namespace kadoka::shogi3d

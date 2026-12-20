// 三次元将棋の局面JSON（暫定 schema）の変換実装です。
// 書き出しは固定順のキーで組み立て、読み込みは自前の小さなパーサで厳格に検証します。

#include "kadoka/shogi3d/position_json.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// JSON の入れ子の最大深さです。スタックの過剰消費を防ぎます。
constexpr int kMaxJsonDepth = 64;

// JSON 整数の絶対値の上限です。これを超える値は構文として拒否します。
constexpr std::int64_t kMaxJsonMagnitude = 1'000'000'000'000;

// 持ち駒1種類あたりの枚数の上限です。盤のマス数（729）を超える持ち駒は局面として成立しないため、安全側の既定値として拒否します。
constexpr std::int64_t kMaxHandCount = static_cast<std::int64_t>(kSquareCount);

// 駒の名前と駒種の対応表です。JSON の駒名はこの表だけで扱います。
struct PieceName {
  PieceType type;        // 駒種
  std::string_view name; // JSON 上の駒名
};

constexpr std::array<PieceName, 14> kPieceNames{{
    {PieceType::Pawn, "pawn"},
    {PieceType::Lance, "lance"},
    {PieceType::Knight, "knight"},
    {PieceType::Silver, "silver"},
    {PieceType::Gold, "gold"},
    {PieceType::Bishop, "bishop"},
    {PieceType::Rook, "rook"},
    {PieceType::King, "king"},
    {PieceType::ProPawn, "pro_pawn"},
    {PieceType::ProLance, "pro_lance"},
    {PieceType::ProKnight, "pro_knight"},
    {PieceType::ProSilver, "pro_silver"},
    {PieceType::Horse, "horse"},
    {PieceType::Dragon, "dragon"},
}};

// 持ち駒として書き出す駒種の順序です。キーの順序を固定するために使います。
constexpr std::array<PieceType, 7> kHoldableOrder{
    PieceType::Pawn,
    PieceType::Lance,
    PieceType::Knight,
    PieceType::Silver,
    PieceType::Gold,
    PieceType::Bishop,
    PieceType::Rook,
};

// {
//   "責務": {"piece_name": "駒種を JSON 上の駒名へ変換する"},
//   "処理": ["対応表から駒種に一致する名前を返す",
//     "一致しなければ空の文字列を返す"], "引数": {"type": "変換する駒種"},
//   "戻り値": {"name": "駒名。対応がなければ空"}
// }
std::string_view piece_name(PieceType type) {
  for (const PieceName& entry : kPieceNames) {
    if (entry.type == type) {
      return entry.name;
    }
  }
  return {};
}

// {
//   "責務": {"find_piece_type": "JSON 上の駒名を駒種へ変換する"},
//   "処理": ["対応表から名前が一致する駒種を探す"],
//   "引数": {"name": "検索する駒名"},
//   "戻り値": {"type": "駒種。未知の名前は nullopt"}
// }
std::optional<PieceType> find_piece_type(std::string_view name) {
  for (const PieceName& entry : kPieceNames) {
    if (entry.name == name) {
      return entry.type;
    }
  }
  return std::nullopt;
}

// {
//   "責務": {"is_holdable":
//     "駒種が持ち駒にできる種類（Pawn..Rook）かを判定する"}, "処理": ["Pawn 以上Rook 以下なら true（Gold を含む）", "King・成駒・None は false"], "引数":
//   {"type": "判定する駒種"}, "戻り値": {"holdable": "持ち駒にできるなら true"}
// }
constexpr bool is_holdable(PieceType type) {
  return type >= PieceType::Pawn && type <= PieceType::Rook;
}

// {
//   "責務": {"color_name": "手番を JSON 上の文字列へ変換する"},
//   "処理": ["Black は black、White は white を返す"],
//   "引数": {"color": "変換する手番"},
//   "戻り値": {"name": "手番の文字列"}
// }
std::string_view color_name(Color color) {
  return color == Color::Black ? "black" : "white";
}

// {
//   "責務": {"parse_color": "JSON 上の文字列を手番へ変換する"},
//   "処理": ["black なら Black、white なら White を返す", "それ以外はnullopt"], "引数": {"name": "検査する文字列"}, "戻り値": {"color":
//     "手番。不正な文字列は nullopt"}
// }
std::optional<Color> parse_color(std::string_view name) {
  if (name == "black") {
    return Color::Black;
  }
  if (name == "white") {
    return Color::White;
  }
  return std::nullopt;
}

// {
//   "責務": {"append_hand": "指定手番の持ち駒を JSONオブジェクトとして出力へ追加する"}, "処理": [
//     "駒種の固定順で走査する",
//     "枚数が1以上の駒だけ『駒名』:枚数 を書く"
//   ],
//   "引数": {
//     "out": "追加先の文字列",
//     "pos": "局面",
//     "color": "対象の手番"
//   },
//   "副作用": "out に文字列を追記する"
// }
void append_hand(std::string& out, const Position3D& pos, Color color) {
  out += '{';
  bool first = true;
  for (PieceType type : kHoldableOrder) {
    const int count = pos.hand_count(color, type);
    if (count < 1) {
      continue;
    }
    if (!first) {
      out += ',';
    }
    first = false;
    out += '"';
    out += piece_name(type);
    out += "\":";
    out += std::to_string(count);
  }
  out += '}';
}

// {
//   "責務": {"assign_error": "error 出力先が nullptrでなければ理由を書き込む"}, "処理": ["error が nullptr なら何もしない",
//     "そうでなければ message で置き換える"], "引数": {"error": "出力先。nullptr可", "message": "書き込む文字列"}, "副作用": "error が nullptrでなければ、その文字列を書き換える"
// }
void assign_error(std::string* error, const std::string& message) {
  if (error != nullptr) {
    *error = message;
  }
}

// {
//   "責務": {"JsonKind": "パーサが読み取る JSON 値の種類を表す"},
//   "補足": {"対応範囲":
//     "null・真偽値・整数・文字列・配列・オブジェクトのみ。小数と指数表記は非対応"}
// }
enum class JsonKind { Null,
                      Bool,
                      Int,
                      String,
                      Array,
                      Object };

// {
//   "責務": {"JsonValue": "読み取った JSON 値を保持する"},
//   "フィールド": {
//     "kind": "値の種類",
//     "boolean": "真偽値（Bool のとき）",
//     "integer": "整数（Int のとき）",
//     "str": "文字列（String のとき）",
//     "items": "配列の要素（Array のとき）",
//     "keys": "オブジェクトのキー（出現順）",
//     "values": "オブジェクトの値。keys と同じ添字で対応する（Object のとき）"
//   },
//   "補足": {"再帰": "items と values は C++17 で不完全型を許される vectorを使う"}
// }
struct JsonValue {
  JsonKind kind{JsonKind::Null}; // 値の種類
  bool boolean{false};           // 真偽値
  std::int64_t integer{0};       // 整数
  std::string str;               // 文字列
  std::vector<JsonValue> items;  // 配列の要素
  std::vector<std::string> keys; // オブジェクトのキー（出現順）
  std::vector<JsonValue> values; // オブジェクトの値（keys と同じ添字）
};

// {
//   "責務": {"JsonParser": "文字列を1つの JSON 値として読む小さな再帰下降パーサ"},
//   "処理": [
//     "空白を読み飛ばしながら値を読む",
//     "未対応の構文・余分な文字・重複キーを拒否する",
//     "失敗時は位置付きの日本語の理由を保持する"
//   ],
//   "フィールド": {
//     "text_": "読み取る文字列",
//     "pos_": "現在の読み取り位置",
//     "err_": "失敗時の理由"
//   }
// }
class JsonParser {
public:
  // {
  //   "責務": {"JsonParser": "読み取る文字列を受け取って初期化する"},
  //   "引数": {"text": "読み取る JSON 文字列（呼び出し中は有効であること）"}
  // }
  explicit JsonParser(std::string_view text) : text_(text) {}

  // {
  //   "責務": {"parse": "文字列全体を1つの JSON 値として読む"},
  //   "処理": ["値を読み、末尾に空白以外が残っていれば拒否する"],
  //   "引数": {"out": "読み取った値の格納先", "err":
  //     "失敗時の日本語の理由の出力先"}, "戻り値": {"ok": "読めたら true"}
  // }
  bool parse(JsonValue& out, std::string& err) {
    const bool ok = parse_value(out, 0) && finish();
    if (!ok) {
      err = err_;
    }
    return ok;
  }

private:
  // {
  //   "責務": {"fail": "位置付きの失敗理由を記録する"},
  //   "処理": ["現在位置を付けた理由を err_ に入れる"],
  //   "引数": {"message": "失敗理由の本文"},
  //   "戻り値": {"ok": "常に false（呼び出し側の戻り値に使う）"},
  //   "副作用": "err_ を書き換える"
  // }
  bool fail(const std::string& message) {
    err_ = message + "（位置 " + std::to_string(pos_) + "）";
    return false;
  }

  // {
  //   "責務": {"is_digit": "文字が10進数字かを判定する"},
  //   "引数": {"c": "判定する文字"},
  //   "戻り値": {"digit": "0〜9なら true"}
  // }
  static bool is_digit(char c) { return c >= '0' && c <= '9'; }

  // {
  //   "責務": {"skip_ws": "JSONの空白文字（空白・タブ・改行・復帰）を読み飛ばす"}, "処理":
  //   ["現在位置から空白でない文字まで pos_ を進める"], "副作用": "pos_を進める"
  // }
  void skip_ws() {
    while (pos_ < text_.size()) {
      const char c = text_[pos_];
      if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
        break;
      }
      ++pos_;
    }
  }

  // {
  //   "責務": {"finish": "値の後ろに空白以外の文字が無いことを確認する"},
  //   "処理": ["空白を読み飛ばし、末尾に達していなければ失敗にする"],
  //   "戻り値": {"ok": "末尾なら true"}
  // }
  bool finish() {
    skip_ws();
    if (pos_ != text_.size()) {
      return fail("JSON の後に余分な文字があります");
    }
    return true;
  }

  // {
  //   "責務": {"parse_value": "現在位置の JSON 値を種類ごとに読む"},
  //   "処理": ["先頭文字で種類を判定し、対応する読み取り関数へ渡す",
  //     "未対応の先頭文字は拒否する"], "引数": {"out": "読み取った値の格納先",
  //     "depth": "現在の入れ子の深さ"}, "戻り値": {"ok": "読めたら true"},
  //   "副作用": "pos_ と out を変更する"
  // }
  bool parse_value(JsonValue& out, int depth) {
    skip_ws();
    if (pos_ >= text_.size()) {
      return fail("JSON の値がありません");
    }
    const char c = text_[pos_];
    switch (c) {
    case '{':
      return parse_object(out, depth);
    case '[':
      return parse_array(out, depth);
    case '"':
      out.kind = JsonKind::String;
      return parse_string(out.str);
    case 't':
      return parse_keyword("true", out, JsonKind::Bool, true);
    case 'f':
      return parse_keyword("false", out, JsonKind::Bool, false);
    case 'n':
      return parse_keyword("null", out, JsonKind::Null, false);
    default:
      break;
    }
    if (c == '-' || is_digit(c)) {
      return parse_int(out);
    }
    return fail("想定外の文字があります");
  }

  // {
  //   "責務": {"parse_keyword": "true・false・null の綴りを読む"},
  //   "処理": ["word と一致すれば種類と値を設定して進める",
  //     "一致しなければ失敗"], "引数": {"word": "読む綴り", "out": "格納先",
  //     "kind": "設定する種類", "value": "真偽値"}, "戻り値": {"ok": "一致したらtrue"}, "副作用": "pos_ と out を変更する"
  // }
  bool parse_keyword(std::string_view word, JsonValue& out, JsonKind kind,
                     bool value) {
    if (text_.substr(pos_, word.size()) != word) {
      return fail("未対応の値です");
    }
    pos_ += word.size();
    out.kind = kind;
    out.boolean = value;
    return true;
  }

  // {
  //   "責務": {"parse_string": "引用符で囲まれた文字列を読む"},
  //   "処理": [
  //     "エスケープは \" \\ \/ \b \f \n \r \t のみ対応する",
  //     "\\u を含む未対応のエスケープと制御文字は拒否する"
  //   ],
  //   "引数": {"out": "読み取った文字列の格納先"},
  //   "戻り値": {"ok": "読めたら true"},
  //   "副作用": "pos_ と out を変更する"
  // }
  bool parse_string(std::string& out) {
    ++pos_; // 開始の引用符を読み飛ばす
    out.clear();
    while (true) {
      if (pos_ >= text_.size()) {
        return fail("文字列が閉じられていません");
      }
      const char c = text_[pos_++];
      if (c == '"') {
        return true;
      }
      if (static_cast<unsigned char>(c) < 0x20) {
        return fail("文字列に制御文字があります");
      }
      if (c != '\\') {
        out.push_back(c);
        continue;
      }
      if (pos_ >= text_.size()) {
        return fail("エスケープが途中で終わっています");
      }
      const char e = text_[pos_++];
      switch (e) {
      case '"':
        out.push_back('"');
        break;
      case '\\':
        out.push_back('\\');
        break;
      case '/':
        out.push_back('/');
        break;
      case 'b':
        out.push_back('\b');
        break;
      case 'f':
        out.push_back('\f');
        break;
      case 'n':
        out.push_back('\n');
        break;
      case 'r':
        out.push_back('\r');
        break;
      case 't':
        out.push_back('\t');
        break;
      default:
        return fail("未対応のエスケープです（\\u は非対応）");
      }
    }
  }

  // {
  //   "責務": {"parse_int": "符号付きの10進整数を読む"},
  //   "処理": [
  //     "先頭の0は単独の0だけ許す",
  //     "小数・指数表記は拒否する",
  //     "絶対値が上限を超えたら拒否する"
  //   ],
  //   "引数": {"out": "読み取った整数の格納先"},
  //   "戻り値": {"ok": "読めたら true"},
  //   "副作用": "pos_ と out を変更する"
  // }
  bool parse_int(JsonValue& out) {
    out.kind = JsonKind::Int;
    bool negative = false;
    if (text_[pos_] == '-') {
      negative = true;
      ++pos_;
    }
    if (pos_ >= text_.size() || !is_digit(text_[pos_])) {
      return fail("数値の桁がありません");
    }
    const bool leading_zero = text_[pos_] == '0';
    std::int64_t magnitude = 0;
    std::size_t digits = 0;
    while (pos_ < text_.size() && is_digit(text_[pos_])) {
      if (leading_zero && digits >= 1) {
        return fail("先頭に0を付けられません");
      }
      magnitude = magnitude * 10 + (text_[pos_] - '0');
      if (magnitude > kMaxJsonMagnitude) {
        return fail("整数が大きすぎます");
      }
      ++digits;
      ++pos_;
    }
    if (pos_ < text_.size() &&
        (text_[pos_] == '.' || text_[pos_] == 'e' || text_[pos_] == 'E')) {
      return fail("小数や指数表記は対応していません");
    }
    out.integer = negative ? -magnitude : magnitude;
    return true;
  }

  // {
  //   "責務": {"parse_array": "角括弧で囲まれた配列を読む"},
  //   "処理": ["要素を読み、',' で区切り、']' で閉じる", "末尾の余分な ','は要素読み取りで拒否される"], "引数": {"out": "格納先", "depth":
  //     "現在の入れ子の深さ"}, "戻り値": {"ok": "読めたら true"}, "副作用": "pos_と out を変更する"
  // }
  bool parse_array(JsonValue& out, int depth) {
    if (depth >= kMaxJsonDepth) {
      return fail("入れ子が深すぎます");
    }
    out.kind = JsonKind::Array;
    ++pos_; // '[' を読み飛ばす
    skip_ws();
    if (pos_ < text_.size() && text_[pos_] == ']') {
      ++pos_;
      return true;
    }
    while (true) {
      JsonValue item;
      if (!parse_value(item, depth + 1)) {
        return false;
      }
      out.items.push_back(std::move(item));
      skip_ws();
      if (pos_ >= text_.size()) {
        return fail("配列が閉じられていません");
      }
      const char c = text_[pos_++];
      if (c == ']') {
        return true;
      }
      if (c != ',') {
        return fail("配列の区切りが不正です");
      }
    }
  }

  // {
  //   "責務": {"parse_object": "波括弧で囲まれたオブジェクトを読む"},
  //   "処理": [
  //     "キーは文字列のみ許し、同じキーの重複を拒否する",
  //     "キーと値を出現順に keys と values へ入れる"
  //   ],
  //   "引数": {"out": "格納先", "depth": "現在の入れ子の深さ"},
  //   "戻り値": {"ok": "読めたら true"},
  //   "副作用": "pos_ と out を変更する"
  // }
  bool parse_object(JsonValue& out, int depth) {
    if (depth >= kMaxJsonDepth) {
      return fail("入れ子が深すぎます");
    }
    out.kind = JsonKind::Object;
    ++pos_; // '{' を読み飛ばす
    skip_ws();
    if (pos_ < text_.size() && text_[pos_] == '}') {
      ++pos_;
      return true;
    }
    while (true) {
      skip_ws();
      if (pos_ >= text_.size() || text_[pos_] != '"') {
        return fail("キーは文字列である必要があります");
      }
      std::string key;
      if (!parse_string(key)) {
        return false;
      }
      if (std::find(out.keys.begin(), out.keys.end(), key) != out.keys.end()) {
        return fail("キーが重複しています: " + key);
      }
      skip_ws();
      if (pos_ >= text_.size() || text_[pos_] != ':') {
        return fail("':' がありません");
      }
      ++pos_;
      JsonValue value;
      if (!parse_value(value, depth + 1)) {
        return false;
      }
      out.keys.push_back(std::move(key));
      out.values.push_back(std::move(value));
      skip_ws();
      if (pos_ >= text_.size()) {
        return fail("オブジェクトが閉じられていません");
      }
      const char c = text_[pos_++];
      if (c == '}') {
        return true;
      }
      if (c != ',') {
        return fail("オブジェクトの区切りが不正です");
      }
    }
  }

  // 読み取る文字列です。
  std::string_view text_;

  // 現在の読み取り位置です。
  std::size_t pos_{0};

  // 失敗時の日本語の理由です。
  std::string err_;
};

// {
//   "責務": {"find_member": "オブジェクトからキーに対応する値を探す"},
//   "処理": ["keys を先頭から走査し、一致する添字の値を返す"],
//   "引数": {"obj": "オブジェクト", "key": "探すキー"},
//   "戻り値": {"value": "値へのポインタ。無ければ nullptr"}
// }
const JsonValue* find_member(const JsonValue& obj, std::string_view key) {
  for (std::size_t i = 0; i < obj.keys.size(); ++i) {
    if (std::string_view(obj.keys[i]) == key) {
      return &obj.values[i];
    }
  }
  return nullptr;
}

// {
//   "責務": {"check_keys": "オブジェクトのキーが期待どおりの集合かを検査する"},
//   "処理": [
//     "期待しないキーがあれば拒否する",
//     "期待するキーが欠けていれば拒否する"
//   ],
//   "引数": {"obj": "検査するオブジェクト", "expected":
//     "必須キーの一覧（全てが必須）", "err": "失敗時の理由の出力先"}, "戻り値":
//   {"ok": "集合が一致すれば true"}, "副作用": "失敗時は err を書き換える"
// }
bool check_keys(const JsonValue& obj,
                std::initializer_list<std::string_view> expected,
                std::string& err) {
  for (const std::string& key : obj.keys) {
    bool known = false;
    for (std::string_view name : expected) {
      if (std::string_view(key) == name) {
        known = true;
        break;
      }
    }
    if (!known) {
      err = "未知のキーです: " + key;
      return false;
    }
  }
  for (std::string_view name : expected) {
    if (find_member(obj, name) == nullptr) {
      err = "必須キーがありません: " + std::string(name);
      return false;
    }
  }
  return true;
}

// {
//   "責務": {"get_int": "整数値を範囲付きで取り出す"},
//   "処理": [
//     "値が無い、または整数でなければ失敗にする",
//     "lo 以上 hi 以下でなければ失敗にする"
//   ],
//   "引数": {
//     "value": "取り出す値（nullptr 可）",
//     "lo": "許す最小値",
//     "hi": "許す最大値",
//     "name": "エラーメッセージに使う項目名",
//     "err": "失敗時の理由の出力先",
//     "out": "取り出した整数の格納先"
//   },
//   "戻り値": {"ok": "取り出せたら true"},
//   "副作用": "失敗時は err を、成功時は out を書き換える"
// }
bool get_int(const JsonValue* value, std::int64_t lo, std::int64_t hi,
             std::string_view name, std::string& err, std::int64_t& out) {
  const std::string label(name);
  if (value == nullptr || value->kind != JsonKind::Int) {
    err = label + " は整数である必要があります";
    return false;
  }
  if (value->integer < lo || value->integer > hi) {
    err = label + " の値が範囲外です";
    return false;
  }
  out = value->integer;
  return true;
}

// {
//   "責務": {"build_position": "検証済みの JSON 値から局面を組み立てる"},
//   "処理": [
//     "schema・board_size・pieces・hands・side_to_move・ply を順に検証する",
//     "座標は1..9、同じ座標の重複は拒否する",
//     "持ち駒は Pawn..Rook のみ、枚数は 0 以上 kMaxHandCount 以下に限る"
//   ],
//   "引数": {"root": "読み取り済みのルート値", "pos": "組み立て先（空の局面）",
//     "err": "失敗時の理由の出力先"}, "戻り値": {"ok": "検証に通ったら true"},
//   "副作用": "pos を書き換え、失敗時は err を書き換える"
// }
bool build_position(const JsonValue& root, Position3D& pos, std::string& err) {
  if (root.kind != JsonKind::Object) {
    err = "ルートはオブジェクトである必要があります";
    return false;
  }
  if (!check_keys(
          root,
          {"schema", "board_size", "pieces", "hands", "side_to_move", "ply"},
          err)) {
    return false;
  }

  // schema の検証
  const JsonValue* schema = find_member(root, "schema");
  if (schema->kind != JsonKind::String ||
      std::string_view(schema->str) != kPositionJsonSchema) {
    err = "schema が kadoka.3d.position.draft ではありません";
    return false;
  }

  // board_size の検証（[9,9,9] のみ許す）
  const JsonValue* board_size = find_member(root, "board_size");
  if (board_size->kind != JsonKind::Array || board_size->items.size() != 3) {
    err = "board_size は要素数3の配列である必要があります";
    return false;
  }
  for (const JsonValue& item : board_size->items) {
    std::int64_t dim = 0;
    if (!get_int(&item, 9, 9, "board_size の要素（9 であること）", err, dim)) {
      return false;
    }
  }

  // pieces の検証と配置
  const JsonValue* pieces = find_member(root, "pieces");
  if (pieces->kind != JsonKind::Array) {
    err = "pieces は配列である必要があります";
    return false;
  }
  std::array<bool, kSquareCount> occupied{}; // 配置済みの添字（重複検出用）
  for (const JsonValue& item : pieces->items) {
    if (item.kind != JsonKind::Object) {
      err = "pieces の要素はオブジェクトである必要があります";
      return false;
    }
    if (!check_keys(item, {"x", "y", "z", "piece", "color"}, err)) {
      return false;
    }
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t z = 0;
    if (!get_int(find_member(item, "x"), 1, 9, "x", err, x) ||
        !get_int(find_member(item, "y"), 1, 9, "y", err, y) ||
        !get_int(find_member(item, "z"), 1, 9, "z", err, z)) {
      return false;
    }
    const JsonValue* piece_value = find_member(item, "piece");
    if (piece_value->kind != JsonKind::String) {
      err = "piece は文字列である必要があります";
      return false;
    }
    const std::optional<PieceType> type = find_piece_type(piece_value->str);
    if (!type.has_value() || *type == PieceType::None) {
      err = "未知の駒名です: " + piece_value->str;
      return false;
    }
    const JsonValue* color_value = find_member(item, "color");
    const std::optional<Color> color = color_value->kind == JsonKind::String
                                           ? parse_color(color_value->str)
                                           : std::nullopt;
    if (!color.has_value()) {
      err = "color は black か white である必要があります";
      return false;
    }
    const Square3D sq{static_cast<std::uint8_t>(x),
                      static_cast<std::uint8_t>(y),
                      static_cast<std::uint8_t>(z)};
    const std::optional<std::uint16_t> index = try_square_index(sq);
    if (!index.has_value()) {
      err = "座標が盤面の範囲外です";
      return false;
    }
    if (occupied[*index]) {
      err = "同じ座標に駒が重複しています";
      return false;
    }
    occupied[*index] = true;
    pos.set_piece(sq, Piece{*type, *color});
  }

  // hands の検証と持ち駒の設定
  const JsonValue* hands = find_member(root, "hands");
  if (hands->kind != JsonKind::Object) {
    err = "hands はオブジェクトである必要があります";
    return false;
  }
  if (!check_keys(*hands, {"black", "white"}, err)) {
    return false;
  }
  for (std::size_t side = 0; side < 2; ++side) {
    const Color color = side == 0 ? Color::Black : Color::White;
    const JsonValue* hand = find_member(*hands, color_name(color));
    if (hand->kind != JsonKind::Object) {
      err = "持ち駒はオブジェクトである必要があります";
      return false;
    }
    for (std::size_t i = 0; i < hand->keys.size(); ++i) {
      const std::string& name = hand->keys[i];
      const std::optional<PieceType> type = find_piece_type(name);
      if (!type.has_value()) {
        err = "持ち駒に未知の駒名があります: " + name;
        return false;
      }
      if (!is_holdable(*type)) {
        err = "持ち駒にできない駒です: " + name;
        return false;
      }
      std::int64_t count = 0;
      if (!get_int(&hand->values[i], 0, kMaxHandCount, name, err, count)) {
        return false;
      }
      for (std::int64_t n = 0; n < count; ++n) {
        if (!pos.add_hand(color, *type)) {
          err = "持ち駒を設定できません: " + name;
          return false;
        }
      }
    }
  }

  // side_to_move の検証
  const JsonValue* side_value = find_member(root, "side_to_move");
  const std::optional<Color> side_color = side_value->kind == JsonKind::String
                                              ? parse_color(side_value->str)
                                              : std::nullopt;
  if (!side_color.has_value()) {
    err = "side_to_move は black か white である必要があります";
    return false;
  }
  pos.set_side_to_move(*side_color);

  // ply の検証（0 以上の int に限る）
  std::int64_t ply = 0;
  if (!get_int(find_member(root, "ply"), 0, std::numeric_limits<int>::max(),
               "ply", err, ply)) {
    return false;
  }
  pos.set_ply(static_cast<int>(ply));

  err.clear();
  return true;
}

} // namespace

// {
//   "責務": {"to_json": "Position3D を暫定JSON文字列へ変換する"},
//   "処理": [
//     "schema・board_size・pieces・hands・side_to_move・ply の順に書く",
//     "盤は添字の昇順（z,y,x の昇順）で走査し、空マスを飛ばす",
//     "持ち駒は枚数が1以上のものだけ書く"
//   ],
//   "引数": {"pos": "変換する局面"},
//   "戻り値": {"json": "暫定局面JSONの文字列"},
//   "副作用": "pos を変更しない"
// }
std::string to_json(const Position3D& pos) {
  std::string out;
  out += "{\"schema\":\"";
  out += kPositionJsonSchema;
  out += "\",\"board_size\":[9,9,9],\"pieces\":[";

  // 盤面の駒を添字の昇順（z,y,x の昇順）で書き出す
  const Board3D& board = pos.board();
  bool first = true;
  for (std::size_t i = 0; i < kSquareCount; ++i) {
    const Piece& piece = board[i];
    if (piece.empty()) {
      continue;
    }
    const std::string_view name = piece_name(piece.type);
    if (name.empty()) {
      continue; // 対応表に無い駒種は出力しない（None は empty() で除外済み）
    }
    const Square3D sq = square_from_index(static_cast<std::uint16_t>(i));
    if (!first) {
      out += ',';
    }
    first = false;
    out += "{\"x\":" + std::to_string(static_cast<int>(sq.x));
    out += ",\"y\":" + std::to_string(static_cast<int>(sq.y));
    out += ",\"z\":" + std::to_string(static_cast<int>(sq.z));
    out += ",\"piece\":\"";
    out += name;
    out += "\",\"color\":\"";
    out += color_name(piece.color);
    out += "\"}";
  }

  // 持ち駒は先手・後手の順に書く
  out += "],\"hands\":{\"black\":";
  append_hand(out, pos, Color::Black);
  out += ",\"white\":";
  append_hand(out, pos, Color::White);
  out += "},\"side_to_move\":\"";
  out += color_name(pos.side_to_move());
  out += "\",\"ply\":";
  out += std::to_string(pos.ply());
  out += '}';
  return out;
}

// {
//   "責務": {"from_json": "暫定局面JSON文字列を厳格に検証して Position3D を作る"},
//   "処理": [
//     "自前パーサで JSON として読み、失敗なら理由を返す",
//     "読めた値を build_position で検証して局面を組み立てる"
//   ],
//   "引数": {
//     "text": "読み込む JSON 文字列",
//     "error": "失敗時に理由を入れる出力先。nullptr 可"
//   },
//   "戻り値": {"pos": "検証に通った局面。失敗時は nullopt"},
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
std::optional<Position3D> from_json(std::string_view text, std::string* error) {
  JsonValue root;
  std::string err;
  if (!JsonParser(text).parse(root, err)) {
    assign_error(error, err);
    return std::nullopt;
  }
  Position3D pos = Position3D::empty();
  if (!build_position(root, pos, err)) {
    assign_error(error, err);
    return std::nullopt;
  }
  assign_error(error, "");
  return pos;
}

} // namespace kadoka::shogi3d

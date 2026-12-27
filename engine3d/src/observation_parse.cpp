// 観測JSON文字列を読み戻して PlayerObservation を作る実装です。
// 処理は次の3段階です。
//   1. 文字列を小さなJSON値の木へ読む（閉じ忘れ・余分な文字・構文の誤りを検出）
//   2. 木の形（キーの過不足・型）と値の範囲（座標・枚数・駒名）を観測の規則で検査する
//   3. 検査に通った値から PlayerObservation を組み立てる
// 外部ライブラリは使わず、標準ライブラリだけで書きます。

#include "kadoka/shogi3d/observation_parse.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// JSON の入れ子の深さの上限です。これを超える入力は再帰を深くしすぎるため拒否します。
constexpr int kMaxNestingDepth = 32;

// 駒の名前と駒種の対応表です。to_json（player_observation.cpp）と同じ表記を使います。
struct PieceName {
  PieceType type;        // 駒種
  std::string_view name; // JSON 上の駒名
};

// 駒種と JSON 上の駒名の対応表です。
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

// 持ち駒にできる駒種です。観測の持ち駒と同じ7種に限ります。
constexpr std::array<PieceType, 7> kHoldablePieces{
    PieceType::Pawn,
    PieceType::Lance,
    PieceType::Knight,
    PieceType::Silver,
    PieceType::Gold,
    PieceType::Bishop,
    PieceType::Rook,
};

// {
//   "責務": {"JsonKind": "読み取った JSON 値の種類を表す"},
//   "処理": [
//     "Object はキーと値の組、Array は要素の列、String は文字列、Number は数の字句、Literal は true・false・null"
//   ]
// }
enum class JsonKind : std::uint8_t {
  Object,
  Array,
  String,
  Number,
  Literal,
};

// {
//   "責務": {"JsonValue": "読み取った JSON 値を保持する"},
//   "フィールド": {
//     "kind": "値の種類",
//     "text": "String は復号後の文字列、Number は元の数の字句。それ以外は空",
//     "keys": "Object のキー。items と同じ位置に対応する",
//     "items": "Object の値、または Array の要素"
//   },
//   "補足": {"再帰": "items は要素型の vector で保持するため、型が自分自身を含んでも問題ない"}
// }
struct JsonValue {
  JsonKind kind{JsonKind::Literal};  // 値の種類
  std::string text;                  // 文字列または数の字句
  std::vector<std::string> keys;     // Object のキー（出現順）
  std::vector<JsonValue> items;      // Object の値、または Array の要素
};

// {
//   "責務": {"assign_error": "error 出力先が nullptr でなければ理由を書き込む"},
//   "処理": ["error が nullptr なら何もしない", "nullptr でなければ message を書き込む"],
//   "引数": {
//     "error": "理由の出力先。nullptr 可",
//     "message": "書き込む理由（日本語）"
//   },
//   "副作用": "error が nullptr でなければ、その文字列を変更する"
// }
void assign_error(std::string* error, const std::string& message) {
  if (error != nullptr) {
    *error = message;
  }
}

// {
//   "責務": {"JsonReader": "文字列を1つの JSON 値として読む小さな再帰下降パーサ"},
//   "処理": [
//     "空白を読み飛ばしながら値を1つ読む",
//     "値の後に空白以外の文字が残れば失敗とする",
//     "失敗は最初の1件だけを理由として保持する"
//   ],
//   "フィールド": {
//     "text_": "読み取る文字列（所有しない）",
//     "pos_": "次に読む位置",
//     "error_": "最初に検出した失敗の理由（日本語）"
//   },
//   "副作用": "read_document が呼ばれると pos_ と error_ を変更する",
//   "補足": {"対応範囲": "文字列のエスケープは \\\" \\\\ \\/ \\b \\f \\n \\r \\t と \\uXXXX（サロゲートは個別にUTF-8化）"}
// }
class JsonReader {
public:
  // {
  //   "責務": {"JsonReader": "読み取り対象の文字列を受け取って読み取り器を作る"},
  //   "引数": {"text": "読み取る JSON 文字列（所有しない。呼び出し中は有効であること）"}
  // }
  explicit JsonReader(std::string_view text) : text_(text) {}

  // {
  //   "責務": {"read_document": "文字列全体を1つの JSON 値として読む"},
  //   "処理": [
  //     "空白を読み飛ばし、空なら失敗とする",
  //     "値を1つ読み、後ろに空白以外が残れば失敗とする"
  //   ],
  //   "引数": {"out": "読み取った値の出力先"},
  //   "戻り値": {"ok": "読めれば true。失敗なら false で error が理由を持つ"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_document(JsonValue& out) {
    skip_ws();
    if (at_end()) {
      return fail("入力が空です");
    }
    if (!read_value(out, 0)) {
      return false;
    }
    skip_ws();
    if (!at_end()) {
      return fail("JSON の後に余分な文字があります");
    }
    return true;
  }

  // {
  //   "責務": {"error": "最初に検出した失敗の理由を返す"},
  //   "戻り値": {"message": "失敗の理由（日本語）。失敗していなければ空"}
  // }
  const std::string& error() const { return error_; }

private:
  // {
  //   "責務": {"at_end": "読み位置が文字列の末尾に達したかを判定する"},
  //   "戻り値": {"end": "末尾なら true"}
  // }
  bool at_end() const { return pos_ >= text_.size(); }

  // {
  //   "責務": {"peek": "現在位置の文字を読まずに返す"},
  //   "処理": ["末尾でないことは呼び出し側が確かめておく"],
  //   "戻り値": {"c": "現在位置の文字"}
  // }
  char peek() const { return text_[pos_]; }

  // {
  //   "責務": {"fail": "最初の失敗理由を保持し、失敗を返す"},
  //   "処理": ["error_ が空のときだけ message を書き込む", "false を返す"],
  //   "引数": {"message": "失敗の理由（日本語）"},
  //   "戻り値": {"ok": "常に false"},
  //   "副作用": "error_ を変更する場合がある"
  // }
  bool fail(const std::string& message) {
    if (error_.empty()) {
      error_ = message;
    }
    return false;
  }

  // {
  //   "責務": {"skip_ws": "JSON の空白（空白・タブ・改行・復帰）を読み飛ばす"},
  //   "副作用": "pos_ を進める"
  // }
  void skip_ws() {
    while (!at_end()) {
      const char c = peek();
      if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
        break;
      }
      ++pos_;
    }
  }

  // {
  //   "責務": {"read_value": "現在位置から1つの JSON 値を読む"},
  //   "処理": [
  //     "入れ子の深さが上限を超えれば失敗とする",
  //     "先頭の文字で種類を決め、オブジェクト・配列・文字列・数・リテラルへ振り分ける",
  //     "想定外の文字や末尾なら失敗とする"
  //   ],
  //   "引数": {
  //     "out": "読み取った値の出力先",
  //     "depth": "現在の入れ子の深さ"
  //   },
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_value(JsonValue& out, int depth) {
    if (depth > kMaxNestingDepth) {
      return fail("入れ子が深すぎます");
    }
    skip_ws();
    if (at_end()) {
      return fail("JSON が途中で終わっています");
    }
    const char c = peek();
    if (c == '{') {
      return read_object(out, depth);
    }
    if (c == '[') {
      return read_array(out, depth);
    }
    if (c == '"') {
      out.kind = JsonKind::String;
      return read_string(out.text);
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
      return read_number(out);
    }
    if (c == 't' || c == 'f' || c == 'n') {
      return read_literal(out);
    }
    return fail("想定外の文字があります");
  }

  // {
  //   "責務": {"read_object": "現在位置の JSON オブジェクトを読む"},
  //   "処理": [
  //     "{ の後ろで、空なら即座に閉じる",
  //     "キーを文字列として読み、: の後ろの値を読み、, か } で続ける",
  //     "閉じる前に末尾へ達すれば『閉じていない』失敗とする"
  //   ],
  //   "引数": {
  //     "out": "読み取ったオブジェクトの出力先",
  //     "depth": "このオブジェクトの入れ子の深さ"
  //   },
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_object(JsonValue& out, int depth) {
    out.kind = JsonKind::Object;
    ++pos_;  // '{' を読み飛ばす
    skip_ws();
    if (!at_end() && peek() == '}') {
      ++pos_;
      return true;
    }
    while (true) {
      skip_ws();
      if (at_end()) {
        return fail("オブジェクトが閉じていません");
      }
      if (peek() != '"') {
        return fail("オブジェクトのキーは文字列である必要があります");
      }
      std::string key;
      if (!read_string(key)) {
        return false;
      }
      skip_ws();
      if (at_end()) {
        return fail("オブジェクトが閉じていません");
      }
      if (peek() != ':') {
        return fail("キーの後に ':' がありません");
      }
      ++pos_;
      JsonValue value;
      if (!read_value(value, depth + 1)) {
        return false;
      }
      out.keys.push_back(std::move(key));
      out.items.push_back(std::move(value));
      skip_ws();
      if (at_end()) {
        return fail("オブジェクトが閉じていません");
      }
      if (peek() == ',') {
        ++pos_;
        continue;
      }
      if (peek() == '}') {
        ++pos_;
        return true;
      }
      return fail("オブジェクトの区切りが不正です");
    }
  }

  // {
  //   "責務": {"read_array": "現在位置の JSON 配列を読む"},
  //   "処理": [
  //     "[ の後ろで、空なら即座に閉じる",
  //     "値を読み、, か ] で続ける",
  //     "閉じる前に末尾へ達すれば『閉じていない』失敗とする"
  //   ],
  //   "引数": {
  //     "out": "読み取った配列の出力先",
  //     "depth": "この配列の入れ子の深さ"
  //   },
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_array(JsonValue& out, int depth) {
    out.kind = JsonKind::Array;
    ++pos_;  // '[' を読み飛ばす
    skip_ws();
    if (!at_end() && peek() == ']') {
      ++pos_;
      return true;
    }
    while (true) {
      JsonValue element;
      if (!read_value(element, depth + 1)) {
        return false;
      }
      out.items.push_back(std::move(element));
      skip_ws();
      if (at_end()) {
        return fail("配列が閉じていません");
      }
      if (peek() == ',') {
        ++pos_;
        continue;
      }
      if (peek() == ']') {
        ++pos_;
        return true;
      }
      return fail("配列の区切りが不正です");
    }
  }

  // {
  //   "責務": {"read_hex4": "4桁の16進数を読んで値にする"},
  //   "処理": ["4文字すべてが 0-9a-fA-F であることを確かめて値へ変換する"],
  //   "引数": {"value": "読み取った値の出力先"},
  //   "戻り値": {"ok": "4桁とも16進数なら true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_hex4(std::uint32_t& value) {
    if (text_.size() - pos_ < 4) {
      return fail("\\u の後に4桁の16進数が必要です");
    }
    value = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = text_[pos_++];
      std::uint32_t digit = 0;
      if (c >= '0' && c <= '9') {
        digit = static_cast<std::uint32_t>(c - '0');
      } else if (c >= 'a' && c <= 'f') {
        digit = static_cast<std::uint32_t>(c - 'a' + 10);
      } else if (c >= 'A' && c <= 'F') {
        digit = static_cast<std::uint32_t>(c - 'A' + 10);
      } else {
        return fail("\\u の後の文字が16進数ではありません");
      }
      value = value * 16 + digit;
    }
    return true;
  }

  // {
  //   "責務": {"append_utf8": "コードポイントを UTF-8 の byte 列として out へ追加する"},
  //   "処理": ["値の大きさに応じて1から3バイトに分けて追加する"],
  //   "引数": {
  //     "out": "追加先の文字列",
  //     "code": "コードポイント（\\u で読んだ16ビット値）"
  //   },
  //   "副作用": "out に文字を追記する"
  // }
  static void append_utf8(std::string& out, std::uint32_t code) {
    if (code < 0x80) {
      out += static_cast<char>(code);
    } else if (code < 0x800) {
      out += static_cast<char>(0xC0 | (code >> 6));
      out += static_cast<char>(0x80 | (code & 0x3F));
    } else {
      out += static_cast<char>(0xE0 | (code >> 12));
      out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (code & 0x3F));
    }
  }

  // {
  //   "責務": {"read_string": "現在位置の JSON 文字列を読み、エスケープを復号する"},
  //   "処理": [
  //     "開き引用符の後ろを1文字ずつ読む",
  //     "閉じ引用符で終わり、末尾に達すれば失敗とする",
  //     "制御文字（0x20 未満）の直書きと未知のエスケープは失敗とする"
  //   ],
  //   "引数": {"out": "復号後の文字列の出力先"},
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_string(std::string& out) {
    ++pos_;  // 開き引用符を読み飛ばす
    while (true) {
      if (at_end()) {
        return fail("文字列が閉じていません");
      }
      const char c = text_[pos_++];
      if (c == '"') {
        return true;
      }
      if (static_cast<unsigned char>(c) < 0x20) {
        return fail("文字列に制御文字があります");
      }
      if (c != '\\') {
        out += c;
        continue;
      }
      if (at_end()) {
        return fail("文字列が閉じていません");
      }
      const char e = text_[pos_++];
      switch (e) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          std::uint32_t code = 0;
          if (!read_hex4(code)) {
            return false;
          }
          append_utf8(out, code);
          break;
        }
        default:
          return fail("未対応のエスケープがあります");
      }
    }
  }

  // {
  //   "責務": {"read_number": "現在位置の JSON の数の字句を読む"},
  //   "処理": [
  //     "符号、整数部（先頭が 0 なら1桁だけ）、小数部、指数部を JSON の文法どおりに読む",
  //     "読んだ字句を text にそのまま保存する（整数かどうかは後段で判定する）"
  //   ],
  //   "引数": {"out": "数の値の出力先"},
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_number(JsonValue& out) {
    out.kind = JsonKind::Number;
    const std::size_t start = pos_;
    if (peek() == '-') {
      ++pos_;
    }
    if (at_end()) {
      return fail("数字が不完全です");
    }
    if (peek() == '0') {
      ++pos_;
    } else if (peek() >= '1' && peek() <= '9') {
      skip_digits();
    } else {
      return fail("数字の形式が不正です");
    }
    if (!at_end() && peek() == '.') {
      ++pos_;
      if (at_end() || !is_digit(peek())) {
        return fail("小数点の後に数字がありません");
      }
      skip_digits();
    }
    if (!at_end() && (peek() == 'e' || peek() == 'E')) {
      ++pos_;
      if (!at_end() && (peek() == '+' || peek() == '-')) {
        ++pos_;
      }
      if (at_end() || !is_digit(peek())) {
        return fail("指数部に数字がありません");
      }
      skip_digits();
    }
    out.text = std::string(text_.substr(start, pos_ - start));
    return true;
  }

  // {
  //   "責務": {"read_literal": "true・false・null のいずれかを読む"},
  //   "処理": ["3種の綴りに一致すれば読み進める", "一致しなければ失敗とする"],
  //   "引数": {"out": "値の出力先"},
  //   "戻り値": {"ok": "一致すれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_literal(JsonValue& out) {
    out.kind = JsonKind::Literal;
    for (std::string_view word : {std::string_view("true"), std::string_view("false"), std::string_view("null")}) {
      if (text_.substr(pos_, word.size()) == word) {
        pos_ += word.size();
        return true;
      }
    }
    return fail("想定外の文字があります");
  }

  // {
  //   "責務": {"is_digit": "文字が 0 から 9 の数字かを判定する"},
  //   "引数": {"c": "判定する文字"},
  //   "戻り値": {"digit": "数字なら true"}
  // }
  static bool is_digit(char c) { return c >= '0' && c <= '9'; }

  // {
  //   "責務": {"skip_digits": "現在位置から続く数字を読み飛ばす"},
  //   "副作用": "pos_ を進める"
  // }
  void skip_digits() {
    while (!at_end() && is_digit(peek())) {
      ++pos_;
    }
  }

  std::string_view text_;  // 読み取る文字列（所有しない）
  std::size_t pos_{0};     // 次に読む位置
  std::string error_;      // 最初に検出した失敗の理由
};

// {
//   "責務": {"find_member": "オブジェクトからキーに対応する値を探す"},
//   "処理": ["キーの出現順に一致を探し、最初の値を返す", "無ければ nullptr を返す"],
//   "引数": {
//     "obj": "探す対象のオブジェクト",
//     "key": "探すキー"
//   },
//   "戻り値": {"value": "見つかった値へのポインタ。無ければ nullptr"}
// }
const JsonValue* find_member(const JsonValue& obj, std::string_view key) {
  for (std::size_t i = 0; i < obj.keys.size(); ++i) {
    if (std::string_view(obj.keys[i]) == key) {
      return &obj.items[i];
    }
  }
  return nullptr;
}

// {
//   "責務": {"check_object_keys": "オブジェクトのキーが許可された集合で、必須キーを欠かさず、重複しないかを検査する"},
//   "処理": [
//     "値がオブジェクトでなければ失敗とする",
//     "許可されていないキーと、同じキーの重複を失敗とする",
//     "必須のキーが無ければ失敗とする"
//   ],
//   "引数": {
//     "obj": "検査する値",
//     "label": "エラー文に使う名前（日本語）",
//     "allowed": "許可されるキーの一覧",
//     "required": "必ず存在すべきキーの一覧",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "検査に通れば true"},
//   "副作用": "err を変更する場合がある"
// }
bool check_object_keys(const JsonValue& obj,
                       const std::string& label,
                       const std::vector<std::string_view>& allowed,
                       const std::vector<std::string_view>& required,
                       std::string& err) {
  if (obj.kind != JsonKind::Object) {
    err = label + " はオブジェクトである必要があります";
    return false;
  }
  for (std::size_t i = 0; i < obj.keys.size(); ++i) {
    const std::string_view key(obj.keys[i]);
    if (std::find(allowed.begin(), allowed.end(), key) == allowed.end()) {
      err = label + " に未知のキーがあります: " + obj.keys[i];
      return false;
    }
    for (std::size_t j = 0; j < i; ++j) {
      if (std::string_view(obj.keys[j]) == key) {
        err = label + " のキーが重複しています: " + obj.keys[i];
        return false;
      }
    }
  }
  for (std::string_view key : required) {
    if (find_member(obj, key) == nullptr) {
      err = label + " にキーがありません: " + std::string(key);
      return false;
    }
  }
  return true;
}

// {
//   "責務": {"get_integer": "数の値を、整数として範囲内であることを確かめて取り出す"},
//   "処理": [
//     "字句が符号付きの整数の形（小数・指数なし）かを確かめる",
//     "桁数が多すぎる値は範囲外として扱う",
//     "lo 以上 hi 以下なら out へ入れる"
//   ],
//   "引数": {
//     "value": "検査する値",
//     "label": "エラー文に使う名前（日本語）",
//     "lo": "許される最小値",
//     "hi": "許される最大値",
//     "out": "取り出した値の出力先",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "整数で範囲内なら true"},
//   "副作用": "out と err を変更する場合がある"
// }
bool get_integer(const JsonValue& value,
                 const std::string& label,
                 long long lo,
                 long long hi,
                 int& out,
                 std::string& err) {
  if (value.kind != JsonKind::Number) {
    err = label + " は整数である必要があります";
    return false;
  }
  const std::string& digits = value.text;
  const bool negative = !digits.empty() && digits[0] == '-';
  const std::size_t start = negative ? 1 : 0;
  bool integer_form = start < digits.size();
  for (std::size_t i = start; i < digits.size(); ++i) {
    if (digits[i] < '0' || digits[i] > '9') {
      integer_form = false;
    }
  }
  if (!integer_form) {
    err = label + " は整数である必要があります";
    return false;
  }
  // 18桁を超える値は long long に収まらないうえ、どの範囲の上限も超えるため範囲外とする。
  if (digits.size() - start > 18) {
    err = label + " が範囲 " + std::to_string(lo) + ".." + std::to_string(hi) + " の外です";
    return false;
  }
  long long number = 0;
  for (std::size_t i = start; i < digits.size(); ++i) {
    number = number * 10 + (digits[i] - '0');
  }
  if (negative) {
    number = -number;
  }
  if (number < lo || number > hi) {
    err = label + " が範囲 " + std::to_string(lo) + ".." + std::to_string(hi) + " の外です";
    return false;
  }
  out = static_cast<int>(number);
  return true;
}

// {
//   "責務": {"parse_piece_name": "JSON 上の駒名を駒種へ変換する"},
//   "処理": ["対応表から駒名に一致する駒種を探す", "一致しなければ nullopt を返す"],
//   "引数": {"name": "駒名"},
//   "戻り値": {"type": "駒種。未知の駒名なら nullopt"}
// }
std::optional<PieceType> parse_piece_name(std::string_view name) {
  for (const PieceName& entry : kPieceNames) {
    if (entry.name == name) {
      return entry.type;
    }
  }
  return std::nullopt;
}

// {
//   "責務": {"get_piece": "駒名の値を駒種へ変換し、未知の駒名を失敗とする"},
//   "引数": {
//     "value": "駒名の値",
//     "out": "駒種の出力先",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "既知の駒名の文字列なら true"},
//   "副作用": "out と err を変更する場合がある"
// }
bool get_piece(const JsonValue& value, PieceType& out, std::string& err) {
  if (value.kind != JsonKind::String) {
    err = "piece は文字列である必要があります";
    return false;
  }
  const std::optional<PieceType> type = parse_piece_name(value.text);
  if (!type.has_value()) {
    err = "未知の駒名です: " + value.text;
    return false;
  }
  out = *type;
  return true;
}

// {
//   "責務": {"get_color": "手番の文字列を手番へ変換し、black・white 以外を失敗とする"},
//   "引数": {
//     "value": "手番の値",
//     "label": "エラー文に使う名前（日本語）",
//     "out": "手番の出力先",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "black か white なら true"},
//   "副作用": "out と err を変更する場合がある"
// }
bool get_color(const JsonValue& value, const std::string& label, Color& out, std::string& err) {
  if (value.kind == JsonKind::String) {
    if (value.text == "black") {
      out = Color::Black;
      return true;
    }
    if (value.text == "white") {
      out = Color::White;
      return true;
    }
  }
  err = label + " は \"black\" か \"white\" である必要があります";
  return false;
}

// {
//   "責務": {"build_hands": "持ち駒のオブジェクトを、出現順の HandCount 一覧へ変換する"},
//   "処理": [
//     "既知の駒名のキーだけを許し、重複を失敗とする",
//     "各キーを駒種にし、持ち駒にできない駒種（玉・成駒）は失敗とする",
//     "枚数は1以上の整数であることを確かめて追加する"
//   ],
//   "引数": {
//     "hands": "持ち駒のオブジェクト（black または white）",
//     "label": "エラー文に使う名前（日本語）",
//     "out": "追加先の持ち駒一覧",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "検査に通れば true"},
//   "副作用": "out に要素を追加する。err を変更する場合がある"
// }
bool build_hands(const JsonValue& hands,
                 const std::string& label,
                 std::vector<HandCount>& out,
                 std::string& err) {
  std::vector<std::string_view> names;
  for (const PieceName& entry : kPieceNames) {
    names.push_back(entry.name);
  }
  if (!check_object_keys(hands, label, names, {}, err)) {
    return false;
  }
  for (std::size_t i = 0; i < hands.keys.size(); ++i) {
    const std::string key_label = label + "." + hands.keys[i];
    const std::optional<PieceType> type = parse_piece_name(hands.keys[i]);
    if (!type.has_value()) {
      err = "未知の駒名です: " + hands.keys[i];
      return false;
    }
    if (std::find(kHoldablePieces.begin(), kHoldablePieces.end(), *type) == kHoldablePieces.end()) {
      err = key_label + " は持ち駒にできない駒です";
      return false;
    }
    int count = 0;
    if (!get_integer(hands.items[i], key_label, 1, std::numeric_limits<int>::max(), count, err)) {
      return false;
    }
    out.push_back(HandCount{*type, count});
  }
  return true;
}

// {
//   "責務": {"build_pieces": "盤上の駒の配列を、検査済みの ObservedPiece 一覧へ変換する"},
//   "処理": [
//     "各要素のキーを x,y,z,piece,color に限って過不足なく検査する",
//     "座標は 1..9 の整数、駒名は既知、手番は black か white とする",
//     "同じ座標の駒が2つ以上あれば失敗とする"
//   ],
//   "引数": {
//     "arr": "pieces の配列",
//     "out": "追加先の駒一覧",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "検査に通れば true"},
//   "副作用": "out に要素を追加する。err を変更する場合がある"
// }
bool build_pieces(const JsonValue& arr, std::vector<ObservedPiece>& out, std::string& err) {
  if (arr.kind != JsonKind::Array) {
    err = "pieces は配列である必要があります";
    return false;
  }
  const std::vector<std::string_view> keys{"x", "y", "z", "piece", "color"};
  std::set<std::uint16_t> seen;  // 駒のある座標の添字（重複検査用）
  for (const JsonValue& item : arr.items) {
    if (!check_object_keys(item, "pieces の要素", keys, keys, err)) {
      return false;
    }
    int x = 0;
    int y = 0;
    int z = 0;
    if (!get_integer(*find_member(item, "x"), "x", 1, 9, x, err) ||
        !get_integer(*find_member(item, "y"), "y", 1, 9, y, err) ||
        !get_integer(*find_member(item, "z"), "z", 1, 9, z, err)) {
      return false;
    }
    PieceType type = PieceType::None;
    if (!get_piece(*find_member(item, "piece"), type, err)) {
      return false;
    }
    Color color = Color::Black;
    if (!get_color(*find_member(item, "color"), "color", color, err)) {
      return false;
    }
    const Square3D sq{static_cast<std::uint8_t>(x),
                      static_cast<std::uint8_t>(y),
                      static_cast<std::uint8_t>(z)};
    if (!seen.insert(square_index(sq)).second) {
      err = "同じ座標に駒が重複しています: (" + std::to_string(x) + "," + std::to_string(y) + "," +
            std::to_string(z) + ")";
      return false;
    }
    out.push_back(ObservedPiece{x, y, z, type, color});
  }
  return true;
}

// {
//   "責務": {"check_schema": "観測JSONの schema と version が既知の値であることを検査する"},
//   "処理": [
//     "schema が文字列で kObservationSchema と一致することを確かめる",
//     "version が整数で kObservationVersion と一致することを確かめる"
//   ],
//   "引数": {
//     "root": "最上位の JSON 値（キーの存在は呼び出し元で検査済み）",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "schema と version が既知の値なら true"},
//   "副作用": "err を変更する場合がある"
// }
bool check_schema(const JsonValue& root, std::string& err) {
  const JsonValue& schema = *find_member(root, "schema");
  if (schema.kind != JsonKind::String || std::string_view(schema.text) != kObservationSchema) {
    err = "schema は \"" + std::string(kObservationSchema) + "\" である必要があります";
    return false;
  }
  // 版の値は整数として読んでから1と比べる。整数でない値は get_integer が理由を返す。
  int version = 0;
  if (!get_integer(*find_member(root, "version"), "version", 0,
                   std::numeric_limits<int>::max(), version, err)) {
    return false;
  }
  if (version != kObservationVersion) {
    err = "version は " + std::to_string(kObservationVersion) + " である必要があります（読んだ値: " +
          std::to_string(version) + "）";
    return false;
  }
  return true;
}

// {
//   "責務": {"build_observation": "検証前の JSON 値の木から PlayerObservation を組み立てる"},
//   "処理": [
//     "最上位のキーを schema, version, side_to_move, ply, hands, pieces に限って検査する",
//     "schema と version が既知の値であることを検査する",
//     "手番・手数を読む",
//     "hands は black と white だけを持つことを検査し、持ち駒を読む",
//     "pieces を読む"
//   ],
//   "引数": {
//     "root": "最上位の JSON 値",
//     "obs": "組み立て先の観測",
//     "err": "理由の出力先"
//   },
//   "戻り値": {"ok": "検査に通れば true"},
//   "副作用": "obs と err を変更する場合がある"
// }
bool build_observation(const JsonValue& root, PlayerObservation& obs, std::string& err) {
  const std::vector<std::string_view> root_keys{"schema", "version", "side_to_move", "ply", "hands", "pieces"};
  if (!check_object_keys(root, "観測JSON", root_keys, root_keys, err)) {
    return false;
  }
  if (!check_schema(root, err)) {
    return false;
  }
  if (!get_color(*find_member(root, "side_to_move"), "side_to_move", obs.side_to_move, err)) {
    return false;
  }
  int ply = 0;
  if (!get_integer(*find_member(root, "ply"), "ply", 0, std::numeric_limits<int>::max(), ply, err)) {
    return false;
  }
  obs.ply = ply;

  const JsonValue& hands = *find_member(root, "hands");
  const std::vector<std::string_view> hand_keys{"black", "white"};
  if (!check_object_keys(hands, "hands", hand_keys, hand_keys, err)) {
    return false;
  }
  if (!build_hands(*find_member(hands, "black"), "hands.black", obs.black_hand, err) ||
      !build_hands(*find_member(hands, "white"), "hands.white", obs.white_hand, err)) {
    return false;
  }
  return build_pieces(*find_member(root, "pieces"), obs.pieces, err);
}

} // namespace

// {
//   "責務": {"parse_observation_json": "観測JSON文字列を厳格に検証して PlayerObservation を作る"},
//   "処理": [
//     "JsonReader で文字列を1つの JSON 値として読む。失敗なら理由を error へ書いて nullopt",
//     "最上位の値を観測の規則で検査し、PlayerObservation を組み立てる",
//     "検査に失敗すれば理由を error へ書いて nullopt"
//   ],
//   "引数": {
//     "text": "観測JSON文字列",
//     "error": "失敗時の理由の出力先。nullptr 可"
//   },
//   "戻り値": {"observation": "検証に通った観測。失敗時は nullopt"},
//   "副作用": "失敗時に error が nullptr でなければ理由を書き込む。成功時は error に触れない"
// }
std::optional<PlayerObservation> parse_observation_json(std::string_view text, std::string* error) {
  JsonReader reader(text);
  JsonValue root;
  if (!reader.read_document(root)) {
    assign_error(error, reader.error());
    return std::nullopt;
  }
  PlayerObservation obs;
  std::string err;
  if (!build_observation(root, obs, err)) {
    assign_error(error, err);
    return std::nullopt;
  }
  return obs;
}

} // namespace kadoka::shogi3d

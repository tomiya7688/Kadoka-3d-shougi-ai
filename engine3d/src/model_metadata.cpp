// 3D版モデルメタデータのJSONを検証する実装です。
// 処理は次の3段階です。
//   1. 文字列を小さなJSON値の木へ読む（閉じ忘れ・余分な文字・構文の誤りを検出）
//   2. 必須項目・schema・version・model_id・model_hash を設計書の規則で検査する
//   3. training_data_source と license が「未確定」なら、配布不可の理由を書いて false を返す
// 外部ライブラリは使わず、標準ライブラリだけで書きます（observation_parse.cpp と同じ方式）。

#include "kadoka/shogi3d/model_metadata.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kadoka::shogi3d {

namespace {

// JSON の入れ子の深さの上限です。これを超える入力は再帰を深くしすぎるため拒否します。
constexpr int kMaxNestingDepth = 32;

// 検査で使う固定の値です。
constexpr std::string_view kSchemaName = "kadoka.3d.model_metadata";
constexpr std::string_view kSchemaVersion = "1";
constexpr std::string_view kModelIdPrefix = "kadoka.3d.";
constexpr std::string_view kHashPrefix = "sha256:";
constexpr std::size_t kSha256HexLength = 64;
constexpr std::string_view kUndecided = "未確定";
constexpr std::string_view kDistributionBlocked = "配布不可: ";

// 必須項目の名前の一覧です。
constexpr std::array<std::string_view, 10> kRequiredKeys{
    "schema",
    "version",
    "model_id",
    "model_version",
    "rule_version",
    "input_schema",
    "training_data_source",
    "created_at",
    "model_hash",
    "license",
};

// version を除く必須項目のうち、文字列でなければならない項目の一覧です。
constexpr std::array<std::string_view, 9> kStringKeys{
    "schema",
    "model_id",
    "model_version",
    "rule_version",
    "input_schema",
    "training_data_source",
    "created_at",
    "model_hash",
    "license",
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
//     "text": "String は復号後の文字列、Number と Literal は元の字句。それ以外は空",
//     "keys": "Object のキー。items と同じ位置に対応する",
//     "items": "Object の値、または Array の要素"
//   },
//   "補足": {"再帰": "items は要素型の vector で保持するため、型が自分自身を含んでも問題ない"}
// }
struct JsonValue {
  JsonKind kind{JsonKind::Literal};  // 値の種類
  std::string text;                  // 文字列または字句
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
//   "責務": {"append_utf8": "Unicode のコードポイントを UTF-8 の byte 列に変換して末尾へ追加する"},
//   "処理": ["コードポイントの範囲に応じて 1 から 3 byte へ分けて追加する"],
//   "引数": {
//     "out": "追加先の文字列",
//     "cp": "コードポイント（サロゲート範囲は呼び出し側で除く）"
//   },
//   "副作用": "out を変更する"
// }
void append_utf8(std::string& out, std::uint32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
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
//   "補足": {"対応範囲": "文字列のエスケープは \\\" \\\\ \\/ \\b \\f \\n \\r \\t と \\uXXXX（サロゲートは未対応として拒否）"}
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
      JsonValue value;
      if (!read_value(value, depth + 1)) {
        return false;
      }
      out.items.push_back(std::move(value));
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
  //   "責務": {"read_hex4": "現在位置から4桁の16進数を読み、コードポイントの値にする"},
  //   "処理": ["4文字すべてが 0-9 a-f A-F であることを確かめて値へ変換する"],
  //   "引数": {"cp": "読み取った値の出力先"},
  //   "戻り値": {"ok": "4桁の16進数として読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_hex4(std::uint32_t& cp) {
    if (pos_ + 4 > text_.size()) {
      return fail("\\u の後ろの16進数が足りません");
    }
    cp = 0;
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
        return fail("\\u の後ろに16進数以外の文字があります");
      }
      cp = cp * 16 + digit;
    }
    return true;
  }

  // {
  //   "責務": {"read_string": "現在位置の JSON 文字列を読み、エスケープを復号して out へ書く"},
  //   "処理": [
  //     "先頭の引用符を読み飛ばし、閉じ引用符まで1文字ずつ読む",
  //     "制御文字とサロゲートは失敗とする",
  //     "未知のエスケープと閉じていない文字列は失敗とする"
  //   ],
  //   "引数": {"out": "復号後の文字列の出力先"},
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_string(std::string& out) {
    ++pos_;  // 先頭の引用符を読み飛ばす
    out.clear();
    while (!at_end()) {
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
      if (at_end()) {
        break;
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
        case 'u': {
          std::uint32_t cp = 0;
          if (!read_hex4(cp)) {
            return false;
          }
          if (cp >= 0xD800 && cp <= 0xDFFF) {
            return fail("サロゲートの \\u エスケープは未対応です");
          }
          append_utf8(out, cp);
          break;
        }
        default:
          return fail("未知のエスケープがあります");
      }
    }
    return fail("文字列が閉じていません");
  }

  // {
  //   "責務": {"read_number": "現在位置の数の字句を読み、字句のまま保持する"},
  //   "処理": ["- と数字と . e E + で続く字句を読み、空でなければ Number とする"],
  //   "引数": {"out": "読み取った値の出力先"},
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_number(JsonValue& out) {
    const std::size_t start = pos_;
    while (!at_end()) {
      const char c = peek();
      const bool numeric = (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E';
      if (!numeric) {
        break;
      }
      ++pos_;
    }
    if (pos_ == start) {
      return fail("数の字句が不正です");
    }
    out.kind = JsonKind::Number;
    out.text = std::string(text_.substr(start, pos_ - start));
    return true;
  }

  // {
  //   "責務": {"read_literal": "現在位置の true・false・null を読む"},
  //   "処理": ["3種の字句と一致すれば Literal とし、一致しなければ失敗とする"],
  //   "引数": {"out": "読み取った値の出力先"},
  //   "戻り値": {"ok": "読めれば true"},
  //   "副作用": "pos_ と error_ を変更する"
  // }
  bool read_literal(JsonValue& out) {
    for (std::string_view word : {std::string_view("true"), std::string_view("false"), std::string_view("null")}) {
      if (text_.substr(pos_, word.size()) == word) {
        pos_ += word.size();
        out.kind = JsonKind::Literal;
        out.text = std::string(word);
        return true;
      }
    }
    return fail("想定外のリテラルです");
  }

  std::string_view text_;  // 読み取る文字列（所有しない）
  std::size_t pos_{0};     // 次に読む位置
  std::string error_;      // 最初に検出した失敗の理由
};

// {
//   "責務": {"find_member": "オブジェクトの中から指定したキーの値を探す"},
//   "処理": ["keys を先頭から比べ、一致する位置の items を返す", "見つからなければ nullptr"],
//   "引数": {
//     "object": "探す対象のオブジェクト",
//     "key": "探すキー"
//   },
//   "戻り値": {"value": "見つかった値へのポインタ。見つからなければ nullptr"}
// }
const JsonValue* find_member(const JsonValue& object, std::string_view key) {
  for (std::size_t i = 0; i < object.keys.size(); ++i) {
    if (object.keys[i] == key) {
      return &object.items[i];
    }
  }
  return nullptr;
}

// {
//   "責務": {"has_duplicate_key": "オブジェクトに同じキーが2回以上現れるかを判定する"},
//   "処理": ["キーを順に組み合わせ、同じ文字列があれば重複とする"],
//   "引数": {"object": "調べるオブジェクト"},
//   "戻り値": {"duplicate": "重複があれば true"},
//   "補足": {"計算量": "項目数は少ないため、単純な二重ループで比べる"}
// }
bool has_duplicate_key(const JsonValue& object) {
  for (std::size_t i = 0; i < object.keys.size(); ++i) {
    for (std::size_t j = 0; j < i; ++j) {
      if (object.keys[i] == object.keys[j]) {
        return true;
      }
    }
  }
  return false;
}

// {
//   "責務": {"is_sha256_hash": "model_hash の値が sha256: と小文字 hex 64 桁の形式かを判定する"},
//   "処理": [
//     "sha256: で始まることを確かめる",
//     "その後ろが 64 文字で、0-9 と a-f だけからなることを確かめる"
//   ],
//   "引数": {"value": "検査する model_hash の値"},
//   "戻り値": {"valid": "形式に合えば true"}
// }
bool is_sha256_hash(std::string_view value) {
  if (value.substr(0, kHashPrefix.size()) != kHashPrefix) {
    return false;
  }
  const std::string_view hex = value.substr(kHashPrefix.size());
  if (hex.size() != kSha256HexLength) {
    return false;
  }
  for (const char c : hex) {
    const bool lower_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    if (!lower_hex) {
      return false;
    }
  }
  return true;
}

} // namespace

// {
//   "責務": {"validate_model_metadata_json": "3D版モデルのメタデータJSON文字列を検証し、配布可否を判定する"},
//   "処理": [
//     "JSON として読み、最上位がオブジェクトで重複キーが無いことを確かめる",
//     "必須項目の欠落を確かめ、文字列項目は文字列かつ非空であることを確かめる",
//     "schema・version・model_id・model_hash を設計書の規則で検査する",
//     "training_data_source と license が 未確定 なら配布不可の理由を書いて false を返す"
//   ],
//   "引数": {
//     "json": "メタデータのJSON文字列",
//     "error": "false の理由（日本語）の出力先。nullptr なら書かない"
//   },
//   "戻り値": {"valid": "検証に通り、配布してよければ true"},
//   "副作用": "false のとき error が nullptr でなければ理由を書き込む。true のとき error に触れない",
//   "エラー": [
//     "構文の誤り・必須項目の欠落・型や値の誤りは false（配布不可の理由ではない）",
//     "未確定の項目は false で、理由の先頭が『配布不可:』"
//   ]
// }
bool validate_model_metadata_json(std::string_view json, std::string* error) {
  JsonValue root;
  JsonReader reader(json);
  if (!reader.read_document(root)) {
    assign_error(error, "JSON の構文が不正です: " + reader.error());
    return false;
  }
  if (root.kind != JsonKind::Object) {
    assign_error(error, "最上位は JSON オブジェクトである必要があります");
    return false;
  }
  if (has_duplicate_key(root)) {
    assign_error(error, "キーが重複しています");
    return false;
  }

  // 必須項目の欠落を先に検査する。
  for (const std::string_view key : kRequiredKeys) {
    if (find_member(root, key) == nullptr) {
      assign_error(error, "必須項目がありません: " + std::string(key));
      return false;
    }
  }

  // 文字列でなければならない項目は、型と非空を確かめる。
  for (const std::string_view key : kStringKeys) {
    const JsonValue* value = find_member(root, key);
    if (value->kind != JsonKind::String || value->text.empty()) {
      assign_error(error, "文字列で、空でない値が必要です: " + std::string(key));
      return false;
    }
  }

  const JsonValue* schema = find_member(root, "schema");
  if (schema->text != kSchemaName) {
    assign_error(error, "schema は kadoka.3d.model_metadata である必要があります");
    return false;
  }

  const JsonValue* version = find_member(root, "version");
  if (version->kind != JsonKind::Number || version->text != kSchemaVersion) {
    assign_error(error, "version は 1 である必要があります");
    return false;
  }

  const JsonValue* model_id = find_member(root, "model_id");
  if (model_id->text.substr(0, kModelIdPrefix.size()) != kModelIdPrefix) {
    assign_error(error, "model_id は kadoka.3d. で始まる必要があります");
    return false;
  }

  const JsonValue* model_hash = find_member(root, "model_hash");
  if (!is_sha256_hash(model_hash->text)) {
    assign_error(error, "model_hash は sha256: と小文字 hex 64 桁である必要があります");
    return false;
  }

  // 配布の可否は、学習データの出所とライセンスが確定しているかで決める。
  const JsonValue* training_data_source = find_member(root, "training_data_source");
  if (training_data_source->text == kUndecided) {
    assign_error(error, std::string(kDistributionBlocked) + "training_data_source が未確定です");
    return false;
  }
  const JsonValue* license = find_member(root, "license");
  if (license->text == kUndecided) {
    assign_error(error, std::string(kDistributionBlocked) + "license が未確定です");
    return false;
  }

  return true;
}

} // namespace kadoka::shogi3d

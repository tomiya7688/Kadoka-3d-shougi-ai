// 3D版モデルメタデータの検証（model_metadata）を検査するテストです。
// 正常例が通ることと、schema 違い・version 違い・model_id の接頭辞違い・hash の形式違い・
// 未確定の配布不可を確かめます。標準ライブラリだけで書き、失敗が1件でもあれば非0で終了します。

#include <cstddef>
#include <iostream>
#include <string>

#include "kadoka/shogi3d/model_metadata.hpp"

namespace {

// 失敗した検査の件数です。
int g_failures = 0;

// 正しいメタデータJSONの最小例です。拒否の検査は、この例を1か所だけ書き換えて作ります。
const std::string kValidJson =
    R"({"schema":"kadoka.3d.model_metadata","version":1,)"
    R"("model_id":"kadoka.3d.baseline","model_version":"0.1.0","rule_version":"3d-1",)"
    R"("input_schema":"kadoka.3d.player_observation","training_data_source":"self_play_v1",)"
    R"("created_at":"2026-12-01","model_hash":"sha256:)"
    R"(0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",)"
    R"("license":"MIT"})";

// {
//   "責務": {"expect": "条件を検査し、偽なら失敗として記録する"},
//   "処理": ["condition が偽なら失敗件数を増やし、label を標準エラーへ出す"],
//   "引数": {"condition": "検査する条件", "label": "検査の名前"},
//   "副作用": "g_failures と標準エラー出力を変更する"
// }
void expect(bool condition, const std::string& label) {
  if (!condition) {
    ++g_failures;
    std::cerr << "失敗: " << label << "\n";
  }
}

// {
//   "責務": {"replace_once": "JSON 文字列の中の最初の一致を置き換えた文字列を作る"},
//   "処理": ["from が見つかればその位置を to で置き換える", "見つからなければ元の文字列をそのまま返す"],
//   "引数": {
//     "json": "元の JSON 文字列",
//     "from": "置き換える部分の文字列",
//     "to": "置き換え後の文字列"
//   },
//   "戻り値": {"result": "置き換え後の文字列"}
// }
std::string replace_once(const std::string& json, const std::string& from, const std::string& to) {
  const std::size_t pos = json.find(from);
  if (pos == std::string::npos) {
    return json;
  }
  return json.substr(0, pos) + to + json.substr(pos + from.size());
}

// {
//   "責務": {"check_rejected": "JSON を検証して、拒否され理由に期待する語が含まれることを検査する"},
//   "処理": [
//     "validate_model_metadata_json を呼び、戻り値が false であることを確かめる",
//     "理由に expected_word が含まれることを確かめる"
//   ],
//   "引数": {
//     "label": "検査の名前",
//     "json": "検証する JSON 文字列",
//     "expected_word": "理由に含まれることを期待する語"
//   },
//   "副作用": "g_failures と標準エラー出力を変更する場合がある"
// }
void check_rejected(const std::string& label, const std::string& json, const std::string& expected_word) {
  std::string error;
  const bool valid = kadoka::shogi3d::validate_model_metadata_json(json, &error);
  expect(!valid, label + ": 拒否されること");
  expect(error.find(expected_word) != std::string::npos, label + ": 理由に『" + expected_word + "』を含むこと");
}

} // namespace

int main() {
  // 正常例は通り、理由は空のままである。
  {
    std::string error = "未設定";
    const bool valid = kadoka::shogi3d::validate_model_metadata_json(kValidJson, &error);
    expect(valid, "正常例が通ること");
    expect(error == "未設定", "正常例では error に触れないこと");
  }

  // 正常例は error に nullptr を渡しても判定できる。
  expect(kadoka::shogi3d::validate_model_metadata_json(kValidJson, nullptr), "error が nullptr でも判定できること");

  // schema 違いは拒否する。
  check_rejected("schema 違い", replace_once(kValidJson, "kadoka.3d.model_metadata", "kadoka.model_metadata"),
                 "schema");

  // version 違いは拒否する（数値 2 と、文字列の 1 はどちらも拒否する）。
  check_rejected("version 違い（2）", replace_once(kValidJson, "\"version\":1", "\"version\":2"), "version");
  check_rejected("version 違い（文字列）", replace_once(kValidJson, "\"version\":1", "\"version\":\"1\""), "version");

  // model_id の接頭辞違いは拒否する。
  check_rejected("model_id の接頭辞違い", replace_once(kValidJson, "kadoka.3d.baseline", "kadoka.2d.baseline"),
                 "model_id");

  // hash の形式違いは拒否する（大文字・桁不足・接頭辞なし）。
  check_rejected("hash の大文字",
                 replace_once(kValidJson, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                              "0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef"),
                 "model_hash");
  check_rejected("hash の桁不足",
                 replace_once(kValidJson, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                              "0123456789abcdef"),
                 "model_hash");
  check_rejected("hash の接頭辞なし",
                 replace_once(kValidJson, "sha256:0123", "0123"),
                 "model_hash");

  // 未確定は配布不可として拒否し、理由に『配布不可』を含める。
  check_rejected("training_data_source が未確定",
                 replace_once(kValidJson, "\"training_data_source\":\"self_play_v1\"",
                              "\"training_data_source\":\"未確定\""),
                 "配布不可");
  check_rejected("license が未確定",
                 replace_once(kValidJson, "\"license\":\"MIT\"", "\"license\":\"未確定\""),
                 "配布不可");

  // 配布不可の理由は、構文・項目の誤りとは区別できる。
  {
    std::string error;
    kadoka::shogi3d::validate_model_metadata_json(
        replace_once(kValidJson, "\"license\":\"MIT\"", "\"license\":\"未確定\""), &error);
    expect(error.find("schema") == std::string::npos, "配布不可の理由は schema の誤りと区別されること");
  }

  // 必須項目の欠落は拒否する。
  check_rejected("必須項目の欠落", replace_once(kValidJson, ",\"license\":\"MIT\"", ""), "license");

  // 構文の誤りは拒否する（閉じ忘れ）。
  check_rejected("構文の誤り", kValidJson.substr(0, kValidJson.size() - 1), "構文");

  if (g_failures != 0) {
    std::cerr << "モデルメタデータ検査の失敗: " << g_failures << " 件\n";
    return 1;
  }
  std::cout << "モデルメタデータ検査: すべて合格\n";
  return 0;
}

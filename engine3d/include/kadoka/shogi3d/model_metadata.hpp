#ifndef KADOKA_SHOGI3D_MODEL_METADATA_HPP
#define KADOKA_SHOGI3D_MODEL_METADATA_HPP

// 3D版モデルのメタデータJSONを検証する機能を宣言するヘッダです。
// 検証は設計書 doc/specifications/POSITION_AND_MOVE.md の「3D版のモデルメタデータ・配布識別」節に従います。
// 例外は使わず、結果は bool と日本語の理由の組で返します。

#include <string>
#include <string_view>

namespace kadoka::shogi3d {

// {
//   "責務": {"validate_model_metadata_json": "3D版モデルのメタデータJSON文字列を検証し、配布可否を判定する"},
//   "処理": [
//     "JSON として閉じており、最上位がオブジェクトであることを確かめる",
//     "必須項目 schema, version, model_id, model_version, rule_version, input_schema, training_data_source, created_at, model_hash, license が揃っていることを確かめる",
//     "schema は kadoka.3d.model_metadata、version は数値の 1 とする",
//     "model_id は kadoka.3d. で始まる文字列とする",
//     "model_hash は sha256: と小文字 hex 64 桁の組とする",
//     "training_data_source または license が 未確定 なら、検証は通しても配布不可として false を返す"
//   ],
//   "引数": {
//     "json": "メタデータのJSON文字列（所有しない。呼び出し中は有効であること）",
//     "error": "false の理由（日本語）の出力先。nullptr なら書かない"
//   },
//   "戻り値": {"valid": "検証に通り、配布してよければ true。構文・項目の誤りと配布不可はいずれも false"},
//   "副作用": "false のとき error が nullptr でなければ理由を書き込む。true のとき error に触れない",
//   "エラー": [
//     "構文の誤り、必須項目の欠落、キーの重複、型や値の誤りは false と理由（構文・項目の誤り）",
//     "training_data_source または license が 未確定 の場合は false と理由の先頭に『配布不可:』を付ける"
//   ],
//   "補足": {
//     "区別": "配布不可は error の『配布不可:』で、構文・項目の誤りと区別できる",
//     "追加項目": "必須項目以外のキーは拒否しない"
//   }
// }
bool validate_model_metadata_json(std::string_view json, std::string* error);

} // namespace kadoka::shogi3d

#endif // KADOKA_SHOGI3D_MODEL_METADATA_HPP

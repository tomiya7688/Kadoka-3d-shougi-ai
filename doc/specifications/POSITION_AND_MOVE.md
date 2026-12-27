# 3D局面・指し手・データ形式（設計案）

> Status: Draft。未実装。これは実装の検討材料であり、現時点でワイヤ互換性を保証する規格ではない。

## 座標とメモリ表現

- 盤は x,y,z 各1..9の729マス。`x=筋`, `y=段`, `z=層`。
- 初期段階の内部盤は `std::array<Piece, 729>` を推奨。局面境界は `Square3D{x,y,z}` を受けるようにし、不正座標を拒否する。
- 保存・演算用の `SquareId` は `std::uint16_t`。1バイトでは729マスを識別できない。
- 0始まりの添字を `index=(z-1)*81+(y-1)*9+(x-1)` とする案。逆変換と境界チェックを単体テストで保証。
- `Color` は先手（black）、後手（white）。前方 `forward_y = black ? -1 : +1`。z方向を向きに応じて反転しない。
- 全種類の駒と成駒を表現し、持ち駒は両手番分を盤から独立して保持する。

## C++型の概形

```cpp
struct Square3D { std::uint8_t x, y, z; }; // 1..9
using Board3D = std::array<Piece, 729>;

struct Move3D {
  std::optional<Square3D> from; // absent => drop
  Square3D to;
  PieceType drop_piece;       // None unless drop
  bool promote;
};
```

本家 `engine/include/kadoka/types.hpp` の構造を参考にする。ただしその `Board=std::array<Piece,81>` と `Square{file,rank}` は2D仕様なのでそのまま移植しない。型は実装Issueで確定する。

## 局面操作

1. `Position3D::startpos()` は確認済みの**完全な初期配置fixture**から生成する。勝手な左右／層対称配置は作らない。
2. `Position3D::at(square)`, `side_to_move`, `hands`, `ply` を保持し、合法手のときだけ`after_move(move)`を返す。
3. 本家と同じく最初はimmutable/copy-basedでもよい。make/unmake、Zobrist hash、効率的占有集合は性能計測後に追加する。
4. 擬似合法手（駒形状・障害物・打ち／成り）と、合法手（王手回避・打ち歩詰め等）を別APIとする。
5. 王の詰みと、一般の移動可能マス数は同義ではない。3Dの特殊な飛車角遮蔽を `is_square_attacked` にも共通適用する。

## シリアライズ方針

- 通常のSFEN/USIは2Dの盤・段数・移動記号を前提とするため、勝手な3D拡張を標準SFEN/USIと呼ばない。
- まず `Position3D` と `Move3D` の**明示的な構造化JSON（暫定）**を定義し、テスト用fixtureとround-tripを用意する。最終的な層区切りのテキスト表現は別途比較する。
- 盤／持ち駒／手番／ply／バージョンを欠かさず記録する。入力エラーは型付きの失敗として扱う。
- 公開契約確定後は本家の `PlayerObservation/PlayerAction/ActionResult` と同じ責務を持つ3D版schemaをversion付きで定義する。2D形式との互換を偽装しない。

## 観測と投了の schema 名（Issue #11 の採用案）

- 観測の schema 名は `kadoka.3d.player_observation`、`"version": 1` とする。2D 版の `kadoka.player_observation` と同じ形にする。
- 投了は観測に含めず、行動の schema `kadoka.3d.player_action` の `"type": "resign"` として表す。着手記法とは別の行動にする。
- 退けた案: 投了を着手の一種として記法に入れる案（着手記法の `x,y,z-x,y,z` と衝突し、解析が複雑になるため）。
- 実装への反映: 観測の JSON は先頭に `"schema": "kadoka.3d.player_observation"` と `"version": 1` を持つ（to_json が出力し、parse_observation_json が違う値を理由付きで拒否する）。投了の行動 schema は未実装。

## 暫定fixture例（説明用。確定schemaではない）

```json
{
  "schema": "kadoka.3d.position.draft",
  "board_size": [9, 9, 9],
  "pieces": [{"x": 5, "y": 5, "z": 5, "piece": "king", "color": "black"}],
  "hands": {"black": {}, "white": {}},
  "side_to_move": "black",
  "ply": 0
}
```

## 必須テスト

- 添字 0 は (1,1,1)、添字728 は (9,9,9)。全729マスが互いに別の添字になる。
- 盤の各面・辺・頂点で座標検証し、範囲外が例外/エラーで拒否される。
- JSON往復で盤、持ち駒、手番、成り、着手数を保存する。
- 不正な盤サイズ・重複square・不明な駒種・不正なdrop/promoteを拒否する。
- 違法手の後も盤と手番は同一、合法手のみ局面が進む。

関連: [3Dルール](3D_RULES.md) / [アーキテクチャ](../architecture/ARCHITECTURE.md)。

## AI 向けの観測・行動・結果（Issue #11 の採用案）

> 要約: AI に渡す観測は、駒のある座標だけを並べた構造化 JSON（案B）とします。行動は `Move3D` と投了、結果は `accepted` / `illegal` と理由にします。確定は実装時に行います。

- **採用案（案B）**: 観測は `Position3D` の盤・持ち駒・手番・手数に1対1で対応させます。空マスは含めません。型ごとに検証でき、不正入力を拒否しやすいためです。
- **行動**: `Move3D`（移動元・移動先・打つ駒・成りの有無）と投了を持ちます。
- **結果**: 2D版の語彙（`accepted` / `illegal`）に揃え、拒否の理由を付けます。
- **未確定**: 3D 版の持ち時間を v1 に含めるか。手数を観測に含めるか。`illegal` を擬似合法の段階で判定するか、合法の段階で判定するか。schema 名（`kadoka.3d.player_observation` は仮）。
- **根拠**: 調査結果は scratchpad の round1 にあり、Issue #11 に要点を残します。

## JSONL の盤面と対局記録（Issue #13 の採用案）

> 要約: 1行1局面で、非空マスだけを列挙する形式（案B）を採ります。現行の暫定 JSON（`kadoka.3d.position.draft`）と同形にするため、互換の確認が最も少なく済みます。

- **採用案（案B）**: `pieces` に `{x,y,z,piece,color}` を列挙します。`hands`、`side_to_move`、`ply` を同じ行に持ちます。
- **GameAux（対局の補助情報）**: `game_id`、`ply`、`event_index`、`event_type`、`actor`、`action`、`result`、`clock` を持つ案です。実装は `engine3d/include/kadoka/shogi3d/game_aux.hpp` の `GameAuxEvent` と `to_json_line` で、1行1手の JSON を作ります。
  - `event_type` は `move` のみ、`actor` は `black` / `white`、`result` は `accepted` / `illegal`、`action` は `format_move` の着手記法です。
  - `clock` は `{"black_ms":..,"white_ms":..}` の残り時間（ミリ秒）です。
  - 投了など他の出来事の種類、拒否の理由は未確定のため含めません。
- **未確定**: ファイルサイズは未計測です（推定）。盤面と補助情報を同じファイルに置くか。持ち駒が 0 枚の表記。schema 名（GameAux の行には含めません）。
- **比較して退けた案**: 729 要素の配列（案A）は、行長が固定で学習には便利ですが、人が読みにくく、既存 draft と合わなくなるため採りません。

## 位置ハッシュ（Issue #10 の実装）

- 状態: 実装済み（`engine3d/src/position_hash.cpp`）。
- 要約: 盤面・持ち駒・手番から決まる 64 ビットの値です。千日手の数え上げに使えます。
- 方式: Zobrist 方式です。盤面は 729 マス × 手番 × 駒種の表、持ち駒は枚数ごとの値の XOR、手番は後手のときの XOR で求めます。
- 乱数: 固定の seed（splitmix64）から決定的に作ります。どの実行でも同じ値になります。
- 含めないもの: 手数（ply）は含めません。千日手の判定は、同じ局面の出現回数で行います。
- 検査: 同一局面の一致、盤面 1 マス・手番・持ち駒の枚数の変化による不一致、初期局面の再現性を `position_hash_test` で確認しています。
## 3D版のモデルメタデータ・配布識別（Issue #23 採用案）

- 状態: 採用（設計）。実装と検証器は未着手です。
- 要約: 3D 版のモデルは、3D 版専用の schema `kadoka.3d.model_metadata`（`"version": 1`）で記述します。2D 版の共有 schema は変えません。

### 採用理由と退けた案

- 採用（案B）: 3D 版専用の schema 名を持たせます。2D 版の検証器は、3D モデルを schema 名の違いで拒否できます。3D 版の観測（`kadoka.3d.player_observation`）と同じ方針です。
- 退けた案（案A）: 2D の `kadoka.model_metadata` に `game: "3d"` を任意項目として足す案です。2D 側の読み手が `game` を無視すると、3D モデルを検証なしで通してしまうおそれがあるため退けました。

### 必須項目

| 項目 | 内容 |
| --- | --- |
| `schema` | `kadoka.3d.model_metadata` |
| `version` | `1` |
| `model_id` | `kadoka.3d.` 接頭辞で始める識別子 |
| `model_version` | モデルの版 |
| `rule_version` | 対象とする 3D 版ルールの版 |
| `input_schema` | 入力の schema 名（現在は `kadoka.3d.player_observation`、version 1） |
| `training_data_source` | 学習データの出所。未確定なら `"未確定"` |
| `created_at` | 作成日 |
| `model_hash` | モデルファイルの SHA-256（`sha256:` + 小文字 hex 64 桁） |
| `license` | ライセンス。未確定なら `"未確定"` |

### 配布識別

- 配布の識別子は `model_id` + `model_version` + `model_hash` の組です。同名の別物を、ハッシュで区別します。
- `training_data_source` または `license` が「未確定」のモデルは配布しません。
- ハッシュは完全性の確認にだけ使います。署名や真正性の保証とは扱いません。

## 3D版のリーグ評価と再現可能な自己対局（Issue #25 採用案）

- 状態: 採用（設計）。実装は未着手です。
- 要約: 局ごとに seed を導出し、対局の組み合わせを固定の総当たり表で決め、結果を Bradley-Terry で評価します。勝敗は手数だけで決め、壁時計は使いません。

### 採用理由と退けた案

- 採用（案B）: 局ごとの seed 導出と固定の総当たり表を使います。途中から再開しても、同じ局は同じ結果になります。評価は対局の順序に依存しません。
- 退けた案（案A）: 単一の乱数列で全局を生成する案です。途中から再開すると以降の局が変わり、評価も対局の順序に依存するため退けました。

### 方針

- 既存の JSONL と既存の生成関数の出力は変えません。新しい関数と `league_games.jsonl` を追加します。
- 結果は手数だけで決めます。壁時計は判定に使いません。

## 棋譜の取り込みと再生検証（Issue #17）

- 状態: 実装済み。`import_game_record` で自己対局の1局を読み、`replay_matches_record` で初期局面から合法手を復元して再生し、記録の結果と照合します。
- 棋譜に手は書かれないため、隣接する2局面を結ぶ合法手として復元します。非合法手と結果不一致は error に理由を入れて拒否します。

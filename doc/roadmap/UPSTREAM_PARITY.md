# 本家追随ロードマップ

- 目的: 本家の機能と3D版の実装状況の差を、Issue 番号と対応づけて示します。
- 状態: 現行
- 最終確認日: 2026-12-27

> 要約: 3D版の基盤（Core・Runtime の一部、棋譜の取り込み、モデルメタデータ、リーグ評価）は実装済みです。ただし多くは暫定で、AI の本体・CLI・UI・学習は未着手です。

> 基準日: 2026-12-27。3D版 main（確認時 `70f5a31`）のソースとドキュメントを基に、本家 `tomiya7688/Kadoka-shougi-ai` の main（確認時 `4e74c6648c3a5c64633eb1451c766ca60329ba9f`）との差を棚卸ししたものです。3D版の実装状況は `engine3d/src` と `engine3d/tests` のファイル名、および `doc/specifications/` の状態記載で確認しました。ソースの中身は確認していません。状況は更新され得ます。

## 状態の区分

表の状態欄と内訳では、次の3区分を使います。

- **確定**: 仕様文書が「実装済み」または「採用」と記載し、対応するソースとテストのファイルがあるもの。
- **暫定**: ソースのファイルはあるが、仕様で暫定・部分と書かれているもの、または範囲を確認できていないもの。
- **未着手**: 対応するソースがないもの。設計文書や計画のみのものも未着手とします。

## 「本家に追いつく」の意味

- **実装済み基盤への追随**: 本家mainに存在する機能を、3D版のルールに合うよう移植し、3D用テストを通す。
- **計画された機能への追随**: 本家のIssues/READMEには存在するが、mainの実装としては未確認のAI・UI・学習機能を3Dでも段階的に実装する。
- 文書・Issueが存在するだけで実装済みとは数えない。3Dのルール検証・動作するAPI・自動テストの3点が揃って初めて到達とする。

## 本家の状態と3D版の差分

「3D版の実装状況（2026-12-27）」は、確定・暫定・未着手の3区分で書きます。

| 分野 | 本家mainで確認できるもの | 3D版の対応方針 | 分類 | 3D版の実装状況（2026-12-27） |
| --- | --- | --- | --- | --- |
| ビルド・CI | C++20 / CMake / Linux・Windows CI / CTest、検証ツール | まず最小C++20 CIとルールテストの土台 | 基盤追随 | 暫定。`.github/workflows/cpp.yml` で C++ のビルドと ctest を実行（#3）。`ci.yml` は文書・データ検証。Windows での実行は未確認。CTest の件数は 2026-12-20 の記録（14件合格）のままで、今回は再実行していません |
| Core | Position、81マス、SFEN、MoveGen、Legal、Attack、Repetition、Impasse、Terminal | 729マス、3D駒の移動・遮蔽、新局面表現・終局判定 | 基盤追随（大幅再実装） | 暫定。局面・移動候補・合法手・王手・詰み・初期配置・位置ハッシュは実装済み。飛車の遮蔽、成りエリア、詰み判定、千日手は暫定。持将棋・入玉宣言は未着手（公式に規則がない） |
| Runtime | Player API、Turn Runner、Headless、clock、outcome、GameHistory、プロセスBackend | 3D Player API、違法手非反映、時計、headless、3D履歴 | 基盤追随 | 暫定。ヘッドレス対局、観測（`player_observation`）、時計（`match_clock`）、棋譜の補助情報（`game_aux`）のファイルがある。違法手の再操作と外部プロセス通信は未着手 |
| AI Package | JSON観測パーサ、内部盤面変換・画面認識Adapter | 3D局面の正確な変換とAdapter | 基盤追随 | 暫定。JSON観測パーサ（`observation_parse`）と Adapter（`ai_adapter`）のファイルがある。画面認識の Adapter は未着手 |
| 学習データ入力 | Training Parser、Core History Parser、再帰Importer、回帰テスト | 3D版の履歴とschema変換 | 基盤追随 | 暫定。自己対局1局の取り込みと再生検証（`game_importer`、#17）は実装済み。Training Parser は未着手 |
| AIメタデータ | 共通schemaの文書と例、検証ツール | game/variant等の3D識別と互換管理 | 基盤追随 | 確定。3D専用の `kadoka.3d.model_metadata`（`model_metadata`、#23）。局面JSONの schema は暫定（`kadoka.3d.position.draft`）のまま |
| USI/CLI | CLI雛形。USI完成はREADME上もマイルストーン | 3D固有のCLI/transport。2D USIとは区別 | 計画追随 | 未着手。CLI のソースがない（#14） |
| AIファミリー | READMEと複数の設計・Issue。mainに `engines/` 実装フォルダは未確認 | Evaluateから段階導入。未実装を実装済み扱いしない | 計画追随 | 暫定。静的な駒割評価（`evaluate`、#15）と探索（`search`、#16）のファイルがある。探索の範囲は未確認。対応計画（`AI_FAMILY_3D.md`）は計画のみ |
| Game UI / 3D表示 | 本家にもUI関連Issueが存在。mainではGame UI実装未確認 | 9層の視認性を検証し入力可能にする | 計画追随 | 未着手。UI のソースがない。人間対局UIの方式は設計のみ（#19） |
| モデル作成 / 学習 / Model Hub / リーグ | 本家で多数の機能Issueが進行中 | Core・Runtime確立後に同じ設計原則で展開 | 計画追随 | 暫定。リーグ評価（`league`、#25）、自己対局（`selfplay`、#24）、モデルメタデータ（#23）が実装済み。学習本体・Model Hub は未着手 |

### 3D版の実装状況の内訳（2026-12-27）

`engine3d/src` と `engine3d/include/kadoka/shogi3d/`、`doc/specifications/` に存在するものだけを記載します。

- **確定**
  - 座標型・添字変換（types）。
  - 局面（position）と初期配置（initial_position）。
  - 歩・香・桂・銀・金・王と成駒の移動先候補（step_moves）。
  - 二歩の判定（drop_rules）。
  - 擬似合法手（pseudo_moves）。
  - 位置ハッシュ（position_hash、#10）。
  - 棋譜の取り込みと再生検証（game_importer、#17）。仕様で「実装済み」と記載。
  - 3D版のモデルメタデータ（model_metadata、#23）。
  - 3D版のリーグ評価と再現可能な自己対局（league、#25）。
- **暫定（実装はあるが、正本の規則や確定事項に対して暫定、または範囲が未確認）**
  - 飛車（rook_moves）: 直方体による暫定遮蔽。
  - 角行（bishop_moves）: 公式JSの計算式（Oi）を移植して遮蔽を判定。
  - 合法手・王手・詰み（legal_moves）: 詰みは公式の近似との差があり要検証。打ち歩詰めは暫定。
  - 着手適用（apply_move）: 成りエリアは暫定（先手 y∈{1,2,3}、後手 y∈{7,8,9}）。
  - 千日手（repetition）: 両側連続王手は公式JSの Ul/Gl に合わせ、最後に指した側の反則負けに確定（3D_RULES.md の千日手節）。判定の実装は `adjudicate_repetition`。
  - ヘッドレス対局（headless_game）: 合法手の先頭を選ぶ実装。
  - 時計（match_clock）、観測（player_observation）、棋譜の補助情報（game_aux）、1行1局面のJSONL（position_jsonl）: ファイルと対応テストがあります。対局への組み込みは未確認。
  - 局面JSON（position_json）: 暫定schema（`kadoka.3d.position.draft`）。
  - 観測の JSON パーサ（observation_parse）と Adapter（ai_adapter）。
  - 静的評価（evaluate）、探索（search）、自己対局（selfplay）: ファイルはあります。探索の範囲は未確認。学習は未実行。
  - perft: 深さ2の検査ファイル（`perft_depth2_release.cpp`）があります。固定値の確定は未確認。
  - 手番: 先手から始まる（公式JSの既定値）。
- **未着手（未実装。推測で実装済みとしない）**
  - 持将棋・入玉宣言（公式の変種166に規則がない）。
  - USI/CLI。
  - 違法手の再操作、Player API の本体。
  - 画面認識の Adapter。
  - 学習本体（Training Parser を含む）、Model Hub、モデルのレジストリ。
  - Game UI と 3D 表示。
  - 外部AIプロセスの通信。
  - ライセンスファイル（LICENSE）。リポジトリ直下にないことを確認しました。
  - 配布物の署名（設計のみ）。

## Issue 番号と実態の対応（2026-12-27）

追跡の対象は全体トラッカー #1 と、各 Issue です。状態は上の区分に従います。根拠の欄には、ファイル名または文書名を書きます。

| Issue | 内容 | 状態 | 根拠 |
| --- | --- | --- | --- |
| [#1](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) | 全体トラッカー（M0〜M4） | 暫定 | 本文書 |
| [#2](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/2) | 初期配置の実例 fixture | 暫定 | `initial_position`、`engine3d/tests/data/initial_position_official.tsv`。実例 fixture の確定は未決 |
| [#3](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/3) | C++ のビルドと ctest の CI | 暫定 | `.github/workflows/cpp.yml`。Windows は未確認 |
| [#4](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/4) | 規則の未確定事項の確定（#4〜#10 のいずれか） | 暫定 | `doc/specifications/3D_RULES.md` の未確定事項に「#4〜#10で確定」と記載。個別の対応は本文書では未確認 |
| [#5](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/5) | 王・金・歩・香・桂・銀と成駒の移動 | 確定 | `step_moves`、`step_moves_test`、`promoted_moves_test` |
| [#6](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/6) | 飛車・竜王の遮蔽 | 暫定 | `rook_moves`（直方体の暫定遮蔽） |
| [#7](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/7) | 角・竜馬の遮蔽 | 暫定 | `bishop_moves`（公式JSの計算式）。仕様の暫定節に記載 |
| [#8](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/8) | 成り・二歩・行き所のない駒 | 暫定 | `apply_move`（成りエリア暫定）、`drop_rules` |
| [#9](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/9) | 王手・合法手・打ち歩詰めの除外 | 暫定 | `legal_moves`。打ち歩詰めは暫定 |
| [#10](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/10) | 局面遷移・詰み・千日手・終局 | 暫定 | `position_hash`（確定）、`repetition`、`legal_moves`（詰みは要検証） |
| [#11](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/11) | Player の観測・着手・結果 | 暫定 | `player_observation`、`player_observation_test`。違法手の再操作は未着手 |
| [#12](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/12) | ヘッドレス対局と時計 | 暫定 | `headless_game`、`match_clock`。対局への組み込みは未確認 |
| [#13](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/13) | 1行1局面のJSONLと棋譜の補助情報 | 暫定 | `position_jsonl`、`game_aux`、対応テスト |
| [#14](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/14) | 最小 CLI | 未着手 | CLI のソースがない |
| [#15](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/15) | 静的な駒割評価 | 暫定 | `evaluate`、`evaluate_test` |
| [#16](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/16) | 探索（AI の思考） | 暫定 | `search`、`search_test`。範囲は未確認 |
| [#17](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/17) | 棋譜の取り込みと再生検証 | 確定 | `game_importer`、`game_importer_test`。仕様で「実装済み」と記載 |
| [#18](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/18) | perft（合法手数の検査） | 暫定 | `perft_test`、`perft_depth2_release`。固定値は未確認 |
| [#19](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/19) | 9層の人間対局UI | 未着手 | `doc/roadmap/UI_3D_HUMAN.md`（設計のみ） |
| [#20](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/20) | 3D版 AI ファミリーの対応 | 未着手 | `doc/roadmap/AI_FAMILY_3D.md`（計画のみ） |
| [#21](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/21) | 第三者利用のライセンス整理 | 未着手 | リポジトリ直下に LICENSE がない |
| [#22](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/22) | 外部AIプロセスとの通信境界 | 未着手 | `doc/architecture/ARCHITECTURE.md` の採用案（設計のみ） |
| [#23](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/23) | 3D版のモデルメタデータと配布識別 | 確定 | `model_metadata`、`model_metadata_test`。仕様で「実装済み」と記載 |
| [#24](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/24) | 学習の最小 Pipeline（生成→学習→評価） | 暫定 | `selfplay`。生成の実測のみ。学習は未実行 |
| [#25](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/25) | 3D版のリーグ評価と再現可能な自己対局 | 確定 | `league`、`league_test`。仕様で「実装済み」と記載 |
| [#26](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/26) | 3D将棋 1.0 の到達基準 | 暫定 | `doc/roadmap/RELEASE_1_0.md`（基準の文書。達成は未判定） |
| [#27](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/27) | 配布物の署名と attestation | 未着手 | `doc/roadmap/RELEASE_SIGNING.md`（設計のみ） |

## フェーズと到達条件

### M0 — ルールと基礎設計

- 将棋ったーの公開仕様と実対局の挙動を照合し、初期局面fixture・成り・打ちの未決部分を解消（#2、#4）。
- 3Dの座標、盤、Move、判定契約を明文化。参考資料と一次資料の根拠を記録。
- C++20／CMake／CTest／Linux・Windows CIの骨格（#3）。Windows は未確認。
- ライセンスは確定（#21）。コードは Apache-2.0、公式の素材は商用利用禁止の別条件（[ライセンスの方針](../legal/LICENSING.md)）。

### M1 — 3DゲームCore（最優先）

- 729マス局面と入出力のround-trip、手番・持ち駒・成り。
- 王／歩／香／桂／銀／金の動き、飛車の平面・直方体遮蔽、角の公式計算式（Oi）をそれぞれ独立検証（#5〜#7）。
- pseudo-legal → legal（王手、自玉王手回避、打ち歩詰め）→ 遷移 → 終局、AIなしで対局完走（#8〜#10、#18）。

#### M1の実装状況（2026-12-27）

- **確定**
  - 王／歩／香／桂／銀／金の移動先候補（step_moves）。
  - 擬似合法手（pseudo_moves）。
  - 局面（position）、初期配置（initial_position）、座標型（types）。
  - 位置ハッシュ（position_hash）。
  - 二歩の判定（drop_rules）。
- **暫定**
  - 729マス局面と入出力のround-trip: 局面JSONで入出力を実装。正式なschemaは未確定。
  - 飛車の遮蔽: 直方体による暫定実装。正本の方式ではない。
  - 角の遮蔽: 公式JSの計算式（Oi）を移植して実装。
  - 成り: 暫定の成りエリアで判定。成りエリアの確定は未決。強制成りは公式変種166に無いため扱わない。
  - 合法手・王手・詰み・打ち歩詰めの除外（legal_moves）: 王手・自玉王手回避は実装。打ち歩詰めは暫定。詰みは公式の近似との差を要検証。
  - 終局: 詰み・千日手・上限手数を実装（暫定）。
  - AIなしで対局完走: ヘッドレス対局（合法手の先頭を選ぶ）。時計は `match_clock` のファイルがありますが、対局への組み込みは未確認です。
- **未着手**
  - 持将棋・入玉宣言（公式の変種166に規則がない）。
  - 違法手の再操作。

### M2 — 本家Runtime相当

- 3D Player Observation/Action/Result、違法手再操作、Headless Match、時計。
- 3D版の `BoardState` / `GameAux` 相当のJSONL、入出力検証、CLI。
- 停止・投了・千日手等、採用済みの3Dルールに応じたゲーム結果区別。

### M3 — 最小AI・データ基盤

- 再現可能なランダム／基礎Evaluateエンジンを同じPlayer境界で動かす（#15、#16）。
- 3D AI Package観測パーサ、reference converter、最小training parser。
- 合法手数・ノード数・メモリ・1手遅延のベンチマークで3D探索爆発を計測。

### M4 — 本家の計画機能を段階導入

- Evaluate Learning、Hyper Fast、Mine Learning、Tree AI、Kadoka Best、Super Star、Obake等の3D版（#20）。
- Model Registry、Training、Dataset、リーグ、セキュリティ、モデル共有（#23〜#25）。リーグと自己対局は暫定、モデルメタデータは確定。
- 3D Game UI とAI作成UI、学習・評価UI、E2Eリリーステスト（#19、#26）。
- 配布物の署名と attestation（#27）は未着手。

## 優先順位原則

1. **ルール確定と検証がAIより先**。飛車角の遮蔽を仮置きしたまま探索結果を信頼しない。
2. **CoreとAIを分離**。UIや学習でルールを二重実装しない。
3. **追随対象を定期再確認**。本家mainが更新されたら、機能表に実装済み/計画中の変化を追記する。
4. **小さなIssueと受入テスト**。各Issueに目標・範囲・依存・完了条件・非対象を記載。
5. **ライセンスを分離**。本家の技術コードはMIT、キャラクター名・外観は本家別ライセンス。

関連: [Architecture](../architecture/ARCHITECTURE.md) / [Rule Reference](../specifications/3D_RULES.md) / [参考資料](../references/REFERENCES.md)。

## 追跡するGitHub Issue

- [全体トラッカー #1](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — M0からM4までのチェックリストと依存順。
- M0 ルール・ビルド・権利: [#2](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/2)、[#3](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/3)、[#21](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/21)。
- M1 3D Core: [#4](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/4) 〜 [#10](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/10)、[#18](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/18)（最優先の正しさ）。
- M2 Runtime: [#11](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/11) 〜 [#14](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/14)、[#22](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/22)（本家契約への追随）。
- M3/M4 AI・学習・UI・リリース: [#15](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/15) 〜 [#17](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/17)、[#19](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/19)、[#20](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/20)、[#23](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/23) 〜 [#27](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/27)（基盤完成後に着手）。

各 Issue の状態は「Issue 番号と実態の対応」の表を正とします。

## 追加の進捗（ラウンド1）

- #3 C++ のビルドと ctest を回す CI を追加しました（PR #63。既存の文書検査はそのまま）。
- #15 静的な駒割評価 `evaluate_material` を追加しました（PR #64）。探索の範囲は、本書の基準日では確認していません。
- #7 角行の遮蔽計算は bitset 化で改善しました（PR #67）。10 µs 以下は未達です。
- #24 学習の最小 Pipeline を計画しました（生成→学習→評価、1コア。実行はしていません）。

## 追加の進捗（ラウンド2）

- #11 AI向けの局面観測（駒のある座標のみ）と観測JSONを最小実装しました（PR #70）。投了と千日手の扱いは未確定です。
- #13 1行1局面の JSONL の書き出しと読み込みを追加しました（PR #66）。棋譜の補助情報（`game_aux`）のファイルは存在します（暫定）。
- #18 perft の深さ1を固定しました（PR #68）。深さ2の検査ファイルは存在しますが、固定値は未確認です。

## #18 perft 深さ2の期待値 179776 の根拠

> 要約: 初期局面の深さ 2 の期待値 179776 は、深さ 1 の合法手数 424 の 2 乗です。根拠は、各第 1 手の後の第 2 手件数がすべて 424 であることを program で全件確認した結果です。手による全件の検算は行っていません。

### 根拠の内容

- 深さ 1: 初期局面の合法手数は 424 です。駒種別の内訳も `engine3d/tests/perft_test.cpp` で固定しています。
- 深さ 2: 初期局面の各第 1 手（424 手）を適用した後の合法手数（第 2 手件数）がすべて 424 であれば、合計は 424 × 424 = 179,776 です。

### 確認の方法と結果

- 確認プログラム: `engine3d/tests/perft_depth2_release.cpp`。各第 1 手を `apply_move` で適用し、第 2 手件数が 424 でない手、または適用できない手を数えます。
- 2026-12-31 に、`g++ -O2 -std=c++20` で単独にビルドして実行しました（CMake の Release ビルドではありません）。出力は `total=179776 expected=179776 depth1=424 mismatched_first_moves=0` で、終了コードは 0 でした。実行時間は約 5.9 秒です。
- ソースは変更していません。ビルド物は作業用の一時ディレクトリに置き、コミットしていません。

### 根拠の弱い点

- 手による全件の検算は行っていません。第 2 手件数は、エンジン自身の `legal_moves` の出力です。そのため、この確認はエンジン内部の一貫性の確認であり、将棋のルールに照らした正しさを独立に示すものではありません。
- ルールの正しさは、別の実装との比較や手による検算で確かめるまで、未確認のままです。

## #24 学習 Pipeline の実測値（1コア、Release、200局）

- 実測値: `taskset -c 0` で Release ビルドの `generate_selfplay`（seed 1、max plies 40、200局）を実行しました。生成の経過は 124.0 秒で、総手数は 8000 手です（全局が手数上限で終了）。計測はファイル書き出しを除きます。
- 実測値: 1 手あたり約 15.5 ms、1 局あたり約 0.62 秒です。JSONL は約 159 MB（1 局あたり約 0.79 MB）です。
- 推定値: 設計書には #24 の規模見積もりの数値が無いため、上の実測と比べる基準は未確定です。学習時間は、この生成の実測からは推定できません（学習は未実行です）。
- 最小 Pipeline の実行（Release、1コア）: `cmake --build rel --target pipeline` の後に `taskset -c 0 ./rel/pipeline <局数> <seed> <手数上限> <出力先ディレクトリ>` を実行します（出力は selfplay.jsonl・league_games.jsonl・summary.json）。

### 1局あたりの速度の食い違いの測定（条件を揃えた再測定）

- 測定条件: `taskset -c 0`（1コア）、`generate_selfplay`、seed 1、手数上限 40、局数 20 と 200。経過時間は、生成のみ（書き出しを含まない）と、生成に続けて JSONL をファイルへ書き出した合計（書き出しを含む）の 2 通りで計りました。書き出しは `std::ofstream` で行い、fsync はしていません。
- 計測の方法: ベンチ専用の計測コードを作業ディレクトリの外に置き、コミットしていません。ソースは変更していません。
- 測定結果（1局あたりの秒数）:

| ビルド | 局数 | 書き出しを含まない（秒/局） | 書き出しを含む（秒/局） |
| --- | --- | --- | --- |
| Release | 20 | 0.6031 | 0.5997 |
| Release | 200 | 0.6011 | 0.5965 |
| Debug | 20 | 5.0611 | 5.0424 |
| Debug | 200 | 5.1595 | 未測定（処理を途中で止めたため） |

- 測定値の補足: Release の 200 局では、全局が手数上限 40 で終了し、総手数は 8000 手でした。書き出しの時間は 200 局で約 0.04 秒（約 159 MB）と小さく、局数による差は見られませんでした。
- 0.62 秒/局の値（上の「#24 学習 Pipeline の実測値」）: 同じ条件（Release、1コア、200局、seed 1、手数上限 40）の再測定では 0.597〜0.601 秒/局でした。前回の経過 124.0 秒に対して今回は約 119〜120 秒で、差は約 3〜4% です。機器や実行ごとの差と考えられますが、原因は確認していません。
- 4.12 秒/局の値: 本書と git の履歴（全ブランチ）に「4.12」の記録は見つかりませんでした。本書の記録にあるのはラウンド1・2の進捗と上の 0.62 秒/局だけで、「ラウンド5」「ラウンド9」の記録も本書にはありません。Debug（5.04〜5.16 秒/局）と Release（0.60 秒/局）のどちらでも、4.12 秒/局とは一致しませんでした。4.12 秒/局が出た条件（手数上限の違い、別の機器、別のビルドなど）は記録がないため確認できません。
- 結論: 0.62 秒/局は Release・1コア・200局・手数上限 40 の条件で再現しました（食い違いは解消）。4.12 秒/局は今回の条件では再現せず、出た条件が不明のため **未解決** です。

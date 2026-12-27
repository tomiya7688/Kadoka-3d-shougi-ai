# 本家追随ロードマップ

> 基準日: 2026-12-20。本家 `tomiya7688/Kadoka-shougi-ai` のmain（確認時 `4e74c6648c3a5c64633eb1451c766ca60329ba9f`）と現存するソース／ドキュメントを調査した棚卸し。3D版の実装状況は `engine3d/` の実装と CTest（14件合格）に基づく。状況は更新され得る。

## 「本家に追いつく」の意味

- **実装済み基盤への追随**: 本家mainに存在する機能を、3D版のルールに合うよう移植し、3D用テストを通す。
- **計画された機能への追随**: 本家のIssues/READMEには存在するが、mainの実装としては未確認のAI・UI・学習機能を3Dでも段階的に実装する。
- 文書・Issueが存在するだけで実装済みとは数えない。3Dのルール検証・動作するAPI・自動テストの3点が揃って初めて到達とする。

## 本家の状態と3D版の差分

「3D版の実装状況（2026-12-20）」は、完了・部分・未着手の3区分で書きます。「部分」は、実装済みの範囲と未実装の範囲を分けて後述します。

| 分野 | 本家mainで確認できるもの | 3D版の対応方針 | 分類 | 3D版の実装状況（2026-12-20） |
| --- | --- | --- | --- | --- |
| ビルド・CI | C++20 / CMake / Linux・Windows CI / CTest、検証ツール | まず最小C++20 CIとルールテストの土台 | 基盤追随 | 部分。CMake/CTest でローカルに14件合格。`.github/workflows/cpp.yml` で C++ のビルドと ctest を実行（PR #63）。`ci.yml` は文書・データ検証 |
| Core | Position、81マス、SFEN、MoveGen、Legal、Attack、Repetition、Impasse、Terminal | 729マス、3D駒の移動・遮蔽、新局面表現・終局判定 | 基盤追随（大幅再実装） | 部分。局面・移動候補・着手適用・合法手・王手・詰み・打ち歩詰め除外・千日手・初期配置を実装。角は公式の計算式で遮蔽判定。持将棋・入玉宣言は公式に規則がないため未実装 |
| Runtime | Player API、Turn Runner、Headless、clock、outcome、GameHistory、プロセスBackend | 3D Player API、違法手非反映、時計、headless、3D履歴 | 基盤追随 | 部分。ヘッドレス対局（合法手の先頭を選ぶ）のみ。Player API、違法手の再操作、時計、履歴は未実装 |
| AI Package | JSON観測パーサ、内部盤面変換・画面認識Adapter | 3D局面の正確な変換とAdapter | 基盤追随 | 未着手 |
| 学習データ入力 | Training Parser、Core History Parser、再帰Importer、回帰テスト | 3D版の履歴とschema変換 | 基盤追随 | 未着手 |
| AIメタデータ | 共通schemaの文書と例、検証ツール | game/variant等の3D識別と互換管理 | 基盤追随 | 未着手。局面JSONは暫定schema（`kadoka.3d.position.draft`）のみ |
| USI/CLI | CLI雛形。USI完成はREADME上もマイルストーン | 3D固有のCLI/transport。2D USIとは区別 | 計画追随 | 未着手 |
| AIファミリー | READMEと複数の設計・Issue。mainに `engines/` 実装フォルダは未確認 | Evaluateから段階導入。未実装を実装済み扱いしない | 計画追随 | 未着手 |
| Game UI / 3D表示 | 本家にもUI関連Issueが存在。mainではGame UI実装未確認 | 9層の視認性を検証し入力可能にする | 計画追随 | 未着手 |
| モデル作成 / 学習 / Model Hub / リーグ | 本家で多数の機能Issueが進行中 | Core・Runtime確立後に同じ設計原則で展開 | 計画追随 | 未着手 |

### 3D版の実装状況の内訳（2026-12-20）

`engine3d/src` と `engine3d/include/kadoka/shogi3d/` に存在するものだけを記載します。

- **完了（ローカルのCTestで確認）**
  - 座標型・添字変換（types）。
  - 局面（position）。
  - 歩・香・桂・銀・金・王と成駒の移動先候補（step_moves、lance）。
  - 打ち判定のうち二歩（drop_rules）。
  - 擬似合法手（pseudo_moves）。
  - 合法手・王手・詰み（legal_moves）。
  - ヘッドレス対局（headless_game）。
  - 局面JSON（position_json）の暫定schema。
- **部分（実装はあるが、正本の規則や確定事項に対して暫定）**
  - 飛車（rook_moves）: 直方体による暫定遮蔽。
  - 角行（bishop_moves）: 公式JSの計算式（Oi）を移植して遮蔽を判定。
  - 着手適用（apply_move）: 成りエリアは暫定（先手 y∈{1,2,3}、後手 y∈{7,8,9}）。成りは移動元か移動先がそのエリアにあるときに判定。
  - 手番: 先手から始まる（公式JSの既定値）。
- **未着手（未実装。推測で実装済みとしない）**
  - AI。
  - USI/CLI。
  - 持将棋・入玉宣言（公式の変種166に規則がない）。
  - 正式なschemaとRuntime（時計・違法手の再操作）。

## フェーズと到達条件

### M0 — ルールと基礎設計

- 将棋ったーの公開仕様と実対局の挙動を照合し、初期局面fixture・成り・打ちの未決部分を解消。
- 3Dの座標、盤、Move、判定契約を明文化。参考資料と一次資料の根拠を記録。
- C++20／CMake／CTest／Linux・Windows CIの骨格。

### M1 — 3DゲームCore（最優先）

- 729マス局面と入出力のround-trip、手番・持ち駒・成り。
- 王／歩／香／桂／銀／金の動き、飛車の平面・直方体遮蔽、角の公式計算式（Oi）をそれぞれ独立検証。
- pseudo-legal → legal（王手、自玉王手回避、打ち歩詰め）→ 遷移 → 終局、AIなしで対局完走。

#### M1の実装状況（2026-12-20）

- **完了**
  - 王／歩／香／桂／銀／金の移動先候補（step_moves、lance）。
  - 擬似合法手（pseudo_moves）、合法手・王手・詰み（legal_moves）。
  - 局面（position）、座標型（types）、局面JSON（暫定schema）。
  - 二歩の判定（drop_rules）。
- **部分**
  - 729マス局面と入出力のround-trip: 局面JSONで入出力を実装。正式なschemaは未確定。
  - 飛車の遮蔽: 直方体による暫定実装。正本の方式ではない。
  - 角の遮蔽: 公式JSの計算式（Oi）を移植して実装。
  - 成り: 暫定の成りエリアで判定。成りエリアの確定は未決。強制成りは公式変種166に無いため扱わない。
  - pseudo-legal → legal → 遷移: 王手・自玉王手回避は実装。打ち歩詰めは、歩の打ちで相手を詰ませる手を合法手から除外します（暫定。Issue #4〜#10で確定）。
  - 終局: 詰み・千日手・上限手数を実装。持将棋・入玉宣言は公式に規則がなく未実装。
  - AIなしで対局完走: ヘッドレス対局は実装（合法手の先頭を選ぶ）。時計と違法手の再操作は未実装。
- **未着手**
  - 持将棋・入玉宣言（公式の変種166に規則がない）。

### M2 — 本家Runtime相当

- 3D Player Observation/Action/Result、違法手再操作、Headless Match、時計。
- 3D版の `BoardState` / `GameAux` 相当のJSONL、入出力検証、CLI。
- 停止・投了・千日手等、採用済みの3Dルールに応じたゲーム結果区別。

### M3 — 最小AI・データ基盤

- 再現可能なランダム／基礎Evaluateエンジンを同じPlayer境界で動かす。
- 3D AI Package観測パーサ、reference converter、最小training parser。
- 合法手数・ノード数・メモリ・1手遅延のベンチマークで3D探索爆発を計測。

### M4 — 本家の計画機能を段階導入

- Evaluate Learning、Hyper Fast、Mine Learning、Tree AI、Kadoka Best、Super Star、Obake等の3D版。
- Model Registry、Training、Dataset、リーグ、セキュリティ、モデル共有。
- 3D Game UI とAI作成UI、学習・評価UI、E2Eリリーステスト。

## 優先順位原則

1. **ルール確定と検証がAIより先**。飛車角の遮蔽を仮置きしたまま探索結果を信頼しない。
2. **CoreとAIを分離**。UIや学習でルールを二重実装しない。
3. **追随対象を定期再確認**。本家mainが更新されたら、機能表に実装済み/計画中の変化を追記する。
4. **小さなIssueと受入テスト**。各Issueに目標・範囲・依存・完了条件・非対象を記載。
5. **ライセンスを分離**。本家の技術コードはMIT、キャラクター名・外観は本家別ライセンス。

関連: [Architecture](../architecture/ARCHITECTURE.md) / [Rule Reference](../specifications/3D_RULES.md) / [参考資料](../references/REFERENCES.md)。

## 追跡するGitHub Issue

- [全体トラッカー #1](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — M0からM4までのチェックリストと依存順。
- [M0 ルール・ビルド・権利 #2, #3, #21](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — 入口。
- [M1 3D Core #4〜#10 / #18](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — 最優先の正しさ。
- [M2 Runtime #11〜#14 / #22](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — 本家契約への追随。
- [M3/M4 AI・学習・UI #15〜#17 / #19〜#20 / #23〜#26](https://github.com/tomiya7688/Kadoka-3d-shougi-ai/issues/1) — 基盤完成後に着手。

## 追加の進捗（ラウンド1）

- #3 C++ のビルドと ctest を回す CI を追加しました（PR #63。既存の文書検査はそのまま）。
- #15 静的な駒割評価 `evaluate_material` を追加しました（PR #64）。探索は未実装です。
- #7 角行の遮蔽計算は bitset 化で改善しました（PR #67）。10 µs 以下は未達です。
- #24 学習の最小 Pipeline を計画しました（生成→学習→評価、1コア。実行はしていません）。

## 追加の進捗（ラウンド2）

- #11 AI向けの局面観測（駒のある座標のみ）と観測JSONを最小実装しました（PR #70）。投了と千日手の扱いは未確定です。
- #13 1行1局面の JSONL の書き出しと読み込みを追加しました（PR #66）。GameAux は未実装です。
- #18 perft は深さ1のみ固定しました（PR #68）。深さ2は未固定です。

## #24 学習 Pipeline の実測値（1コア、Release、200局）

- 実測値: `taskset -c 0` で Release ビルドの `generate_selfplay`（seed 1、max plies 40、200局）を実行しました。生成の経過は 124.0 秒で、総手数は 8000 手です（全局が手数上限で終了）。計測はファイル書き出しを除きます。
- 実測値: 1 手あたり約 15.5 ms、1 局あたり約 0.62 秒です。JSONL は約 159 MB（1 局あたり約 0.79 MB）です。
- 推定値: 設計書には #24 の規模見積もりの数値が無いため、上の実測と比べる基準は未確定です。学習時間は、この生成の実測からは推定できません（学習は未実行です）。
- 最小 Pipeline の実行（Release、1コア）: `cmake --build rel --target pipeline` の後に `taskset -c 0 ./rel/pipeline <局数> <seed> <手数上限> <出力先ディレクトリ>` を実行します（出力は selfplay.jsonl・league_games.jsonl・summary.json）。

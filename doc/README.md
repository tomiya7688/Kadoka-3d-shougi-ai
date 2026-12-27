# 設計書の目次

> 目的: 三次元将棋（9×9×9）の設計書の入口として、各文書の役割と参照順を示します。
> 状態: Draft（仕様策定フェーズ。記載の設計は実装済みを意味しません）
> 最終確認日: 2026-12-20

## 要約

このディレクトリは、Kadoka 3D Shougi AI の設計書の正本です。日本語（です・ます調）を正本とし、各ページの冒頭に要約を置きます。設計を変更する作業では、同じ作業の中で該当ページを更新します。

まず [3D将棋ルール整理](specifications/3D_RULES.md) で確定事項・未確定事項・暫定実装の範囲を確認してください。

## 目次

| 分類 | 文書 | 内容 |
| --- | --- | --- |
| アーキテクチャ | [アーキテクチャ設計](architecture/ARCHITECTURE.md) | モジュール・依存方向・設計原則（ゲームCoreとAIの責務分離） |
| 仕様 | [3D将棋ルール整理](specifications/3D_RULES.md) | 正本から確定した事実、未確定事項、暫定実装の範囲、検証項目 |
| 仕様 | [盤面と指し手の設計](specifications/POSITION_AND_MOVE.md) | 3座標・データ構造・シリアライズ方針 |
| ロードマップ | [本家追随ロードマップ](roadmap/UPSTREAM_PARITY.md) | 本家 Kadoka Shougi AI の機能との対応と追随計画 |
| ロードマップ | [配布物の署名と attestation 設計](roadmap/RELEASE_SIGNING.md) | 配布物の署名・検証の設計（鍵の準備までは未実行）（#27） |
| ロードマップ | [3D版AIファミリー計画](roadmap/AI_FAMILY_3D.md) | 本家 AI の 3D 版への対応計画と最小 I/F（#20） |
| ロードマップ | [9層の人間対局UI設計](roadmap/UI_3D_HUMAN.md) | 9層盤の見せ方と操作の設計（#19） |
| 参考 | [参考資料](references/REFERENCES.md) | 一次資料、本家の設計参照、3D将棋の類例、利用時の注意 |
| 開発 | [作業ループの手順](development/WORK_LOOP.md) | 作業の7種類、1ラウンド8〜12件の並列、PR・学習の規則 |

## 読み方

1. ルールの正本と座標系を確認する: [3D将棋ルール整理](specifications/3D_RULES.md)
2. 盤面と指し手のデータ形式を確認する: [盤面と指し手の設計](specifications/POSITION_AND_MOVE.md)
3. 責務の境界を確認する: [アーキテクチャ設計](architecture/ARCHITECTURE.md)
4. 本家との差分と追随の方針を確認する: [本家追随ロードマップ](roadmap/UPSTREAM_PARITY.md)
5. 出典と利用条件を確認する: [参考資料](references/REFERENCES.md)

## 記載の区別

- **確定事項**: 正本（将棋ったー）で確認できた事実。3D_RULES.md の「正本ページから確定した事実」に記します。
- **未確定事項**: 正本に記載がない、または解釈が分かれる事項。推測で実装せず、Issue で確定します。
- **暫定実装**: 現在のコードが近似している内容。正本の規則ではありません。

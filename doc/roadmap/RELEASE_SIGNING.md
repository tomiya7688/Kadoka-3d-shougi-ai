# 配布成果物のコード署名とArtifact Attestation設計

> 目的: 3D版が配布する成果物の真正性（誰が・どのworkflowから生成したか、改変されていないか）を利用者が検証できるようにするための署名・attestationの方式を決めます。
> 状態: 設計・目録生成済み、鍵は未準備。本文書は設計のみを扱い、鍵の作成・登録・署名の実行は行いません。実際の署名は、鍵と証明書の準備が済むまで行いません。
> 最終確認日: 2026-12-28
> 関連文書: [設計書の目次](../README.md)、[本家追随ロードマップ](UPSTREAM_PARITY.md)（本家との差分を扱う別の文書）
> 対応Issue: #27（P0 / Stop the line）

## 要約

3D版の配布成果物には、GitHub Actions の OIDC を使う **Artifact Attestation（SLSA の出所証明）** を全成果物に付けます。これにより、長期の署名鍵をリポジトリや secret に置かずに、成果物が公式 workflow から生成されたことを検証できます。Windows・macOS・Android は、OS が要求するコード署名（Authenticode、Developer ID と公証、Android の release 署名）を別途行います。OS 署名に必要な秘密情報は、署名 job の environment に限定して置きます。

2案を比べた結果、**案A（OIDC の attestation を基盤とし、OS 別署名を必要な経路だけに足す）**を採用します。案B（長期鍵で全成果物を署名する方式）は退けます。理由は [採用案](#採用案) と [比較する2案](#比較する2案) に書きます。

作者表記は Tomiya、配布物の目録（SHA-256 と作者表記を含む MANIFEST.json）は `tools/release_manifest.py` で生成し、暗号署名は鍵の準備後に行います。目録の生成は鍵を使いません。

現時点で、このリポジトリには公開 Release が 0 件あり、CPack 等の配布設定も確認できません。そのため、今回の設計は「初回の配布から必須の gate にする」ことを前提にします。

## 範囲と対象外

| 区分 | 内容 |
| --- | --- |
| 対象 | 3D版リポジトリが将来配布する成果物（実行ファイル、アーカイブ、チェックサム、コンテナイメージ、必要に応じて APK・AAB・インストーラー） |
| 対象外 | 鍵・証明書・keystore の作成と登録、署名の実行、release workflow の実装、既存成果物の再署名（いずれも鍵の準備後の別作業） |
| 対象外 | 本家リポジトリの配布方法。本家との差分は [本家追随ロードマップ](UPSTREAM_PARITY.md) で扱います |

## 現状

| 項目 | 現状 | 根拠 |
| --- | --- | --- |
| CI | `build-and-test`（Debug の build と ctest）と `perft-depth2-release`（Release の検査）の2 job。成果物を作る step と upload step はない | `.github/workflows/cpp.yml` |
| workflow の権限 | `permissions: contents: read` のみ。attestation 用の権限はない | `.github/workflows/cpp.yml` |
| 公開 Release | 0 件（REST API で 2026-12-27 に確認） | GitHub REST API |
| 配布設定 | CPack 等のパッケージ設定は確認できない。CMake の Release 条件は検査用の perft 実行ファイルのみ | `CMakeLists.txt` |

## 比較する2案

比較の観点は、(1) 署名の方式、(2) 鍵の扱い、(3) 配布の検証手順の3つです。

### 案A: OIDC の Artifact Attestation を基盤にし、OS 別署名を足す

- 全成果物に、GitHub Actions の OIDC で発行される短期証明書による attestation（SLSA provenance）を付けます。
- 長期の署名鍵は持ちません。署名者は workflow の実行 ID（リポジトリ・workflow・ref）で決まります。
- Windows・macOS・Android は、OS が要求する署名を行います。これは案Aでも案Bでも省けません。

### 案B: 長期鍵で全成果物と SHA256SUMS を署名する

- minisign や GPG 等の長期鍵を作り、秘密鍵を GitHub secret に置いて、全成果物と checksum ファイルに署名します。
- 公開鍵を README 等で配布し、利用者は公開鍵で検証します。

### 比較表

| 観点 | 案A（attestation 基盤） | 案B（長期鍵で署名） |
| --- | --- | --- |
| (1) 署名の方式 | SLSA provenance を OIDC で発行。成果物と workflow の対応を検証できる | 署名者は鍵の持ち主。「どの workflow で作ったか」は鍵だけでは分からない |
| (1) OS 署名との関係 | OS 署名は別経路で行う。役割は分かれる | OS 署名は別途必要。鍵が増える |
| (2) 鍵の扱い | 長期鍵なし。OIDC の短期証明書を使う。秘密情報は OS 証明書の接続情報だけ | 長期秘密鍵を secret に置く。保管・ローテーション・漏えい時の失効が必要 |
| (2) 漏えい時の影響 | 署名者は workflow の実行 ID に紐づくため、影響は限定的 | 鍵が漏えいすると、過去と将来の成果物を偽造できる |
| (3) 利用者の検証 | `gh attestation verify` で、リポジトリと workflow を指定して検証する | 公開鍵を別経路で信頼させる必要がある |
| 透明性 | Sigstore の透明性ログに記録される（第三者が確認できる） | 標準では第三者の記録がない |
| 初期コスト | 低い（GitHub の機能で完結する） | 中程度（鍵の作成・保管・公開の手順が必要） |

チェックサムだけで終える案は、Issue #27 が「checksum だけで終わらせない」と定めているため、比較の対象から外します。

## 採用案

**案A を採用します。**

採用理由は次のとおりです。

1. 長期の署名鍵を持たないため、鍵の漏えいと保管の事故を構造的に減らせます。
2. 署名者を「公式 workflow の実行」に結びつけられるため、利用者が「誰が・どこから作ったか」を確認できます。
3. 検証手順が GitHub の標準コマンドで完結し、利用者に公開鍵を配る必要がありません。
4. OS 署名は案Bでも必要なため、案Aを選んでも追加の負担は増えません。

退けた案B の理由は、長期鍵の保管・ローテーション・失効の運用が必要になり、鍵が漏えいした場合の影響が過去の全成果物に及ぶためです。案B は、将来 OIDC が使えない配布経路が出た場合の補助手段として、改めて検討します。

### 成果物ごとの役割分担

| 成果物 | 必須の署名・証明 | 方式 | 秘密情報 |
| --- | --- | --- | --- |
| 全成果物（ZIP・tar.gz など） | Artifact Attestation | OIDC による attestation（`actions/attest-build-provenance` の利用を想定。実装時に最新の安定版をコミット SHA で固定する） | なし |
| SHA256SUMS | 同上（manifest 自体も attestation の対象にする） | `sha256sum` で生成し、attestation を付ける | なし |
| Linux バイナリ・CLI | Attestation。cosign の keyless 署名を併用する場合がある | OIDC（Sigstore） | なし |
| Windows の .exe・.dll・.msi | Authenticode 署名と RFC 3161 タイムスタンプ | 信頼された CA の証明書。HSM 等に保管された鍵を使う署名サービスを優先する | 証明書の秘密鍵は CA 側の管理下に置き、リポジトリや secret に置かない |
| macOS の .app・.dmg | Developer ID での codesign と公証（notarization）、staple | Apple の Developer ID 証明書と公証の認証情報 | 証明書と認証情報は environment の secret に限定 |
| Android の APK・AAB | release 用の署名鍵（debug 鍵は使わない） | Play App Signing の利用を候補とする | keystore と パスワードは secret 管理。リポジトリに置かない |
| コンテナイメージ（該当する場合） | digest 固定と cosign 署名、attestation | OIDC（Sigstore） | なし |

Windows・macOS・Android の証明書は、対象の成果物を配布する段階で調達します。本設計はその方式を決めるもので、証明書の取得や支払いは行いません。

## 鍵と秘密情報の扱い

- リポジトリ、コミット、PR、Issue、設計書に、鍵・証明書・パスワード・keystore の値を書きません。
- OIDC による attestation は、job 単位で `id-token: write` と `attestations: write` を与えます。workflow の既定権限は `contents: read` のままにします。
- OS 証明書の接続情報は、`release-signing` という environment に限定して置きます。environment には、承認者の設定と、protected branch・tag からの実行だけを許可する設定を付けます。
- PR（特に fork からの PR）では、署名 job と秘密情報を使わせません。署名は配布用の tag か、手動の release workflow からだけ実行します。
- ログに秘密情報を出さないため、署名コマンドで `set -x` を使わず、環境変数の値を echo しません。
- 漏えいが疑われる場合は、該当する証明書や認証情報を直ちに失効させ、新しい認証情報を発行します。影響を受けた成果物は、利用者向けに注意書きを出し、必要なら再生成して再公開します。

## CI への組み込み（設計）

配布用の release workflow を、次の5 job に分けます。

1. **build**: 成果物を生成します。権限は `contents: read` のみです。
2. **checksum**: 生成した成果物の SHA-256 を `SHA256SUMS` に記録します。
3. **sign**: `release-signing` environment の中で、Windows・macOS・Android の OS 署名を行います。続けて、全成果物と `SHA256SUMS` に attestation を付けます。
4. **verify**: 署名と attestation を検証します。1件でも失敗した場合、後続の release job を実行しません。
5. **release**: 検証済みの成果物だけを GitHub Release に添付します。

- 署名不能・検証不能な配布物は release しない、という規則を、release job の必須条件（required check）として設定します。
- 署名 job が実行されない条件（PR、fork、tag ではない実行）では、release job も実行されないようにします。
- 既存の `cpp.yml` の build と test は、このフローの前段として残します。

## 配布の検証手順（利用者向け）

利用者は、配布元の Release から成果物と `SHA256SUMS` を取得し、次の順に確認します。`<OWNER>/<REPO>` と `<file>` は、利用する配布物に読み替えてください。

### 手順1: SHA-256 を確認する

Linux・macOS:

```sh
sha256sum -c SHA256SUMS
```

Windows（PowerShell）:

```powershell
Get-FileHash -Algorithm SHA256 <file>
```

表示されたハッシュが `SHA256SUMS` の値と一致すれば、ダウンロード中に改変されていません。

### 手順2: Artifact Attestation を確認する

```sh
gh attestation verify <file> --repo <OWNER>/<REPO>
```

成功すると、成果物が指定したリポジトリの workflow から生成されたことを確認できます。署名元の workflow を限定する場合は、`gh attestation verify --help` で確認したオプション（署名元の指定）を追加します。gh CLI のバージョンは、実装時に要件を README に明記します。

### 手順3: cosign 署名を確認する（併用する場合のみ）

```sh
cosign verify-blob --bundle <file>.sigstore.json \
  --certificate-identity-regexp "https://github.com/<OWNER>/<REPO>/" \
  --certificate-oidc-issuer https://token.actions.githubusercontent.com \
  <file>
```

### 手順4: OS の署名を確認する

Windows（PowerShell）:

```powershell
Get-AuthenticodeSignature <file>
```

`Status` が `Valid` で、発行者が配布元として想定した名称と一致することを確認します。`signtool verify /pa /v <file>` でも確認できます。

macOS:

```sh
codesign --verify --deep --strict --verbose=2 <app>
spctl --assess --type execute -vv <app>
xcrun stapler validate <dmg>
```

Android:

```sh
apksigner verify --print-certs <apk>
```

表示された証明書の指紋は、Release notes に記載された値と照合します。値は本文書に書きません。

### 検証に失敗した場合

いずれかの手順が失敗した成果物は、実行しないでください。配布元の Release と README の案内に従い、報告先に連絡します。

## 既存の成果物の対応状況（2026-12-27時点）

| 成果物 | 状態 | 対応 |
| --- | --- | --- |
| 公開 Release | 0 件（REST API で確認） | 対象なし。初回の配布から本設計の gate を必須にします |
| CI の生成物（artifact） | `cpp.yml` は成果物を upload していない | 対象なし |
| 未署名の公開バイナリ | 確認できない | 対象なし。存在する場合は、再 build または再署名の対象として別に扱います |

現時点で、未署名・検証不可の既存成果物は確認できません。そのため、既存成果物の注意書きや再公開の作業は発生しません。

## 実装の段取り（鍵の準備後）

Issue #27 の完了条件との対応を示します。

| 順 | 作業 | 完了条件との対応 |
| --- | --- | --- |
| 1 | 配布する成果物の種類を一覧にし、本文書の表を更新する | 配布成果物の種類を列挙する |
| 2 | 鍵と証明書を準備する（人手。リポジトリ外で行う） | 鍵・証明書の秘密情報をリポジトリに置かない |
| 3 | release workflow を追加し、attestation を先に導入する | 成果物の真正性を検証可能にする |
| 4 | OS 署名を、対象の成果物が出る時に追加する | 各成果物に適した署名を実装する |
| 5 | verify job と release の必須条件を設定する | CI で署名と attestation の検証を行う |
| 6 | 利用者向けの検証手順を README と Release notes に書く | 利用者向けの検証手順を文書化する |
| 7 | 初回の Release で、全手順が通ることを確認する | 最終成果物の SHA-256 と真正性を確認する |

鍵の準備（手順2）が済むまで、手順3以降の署名は実行しません。手順3の attestation は鍵を使わないため、先行して導入できます。

## 未解決事項

- Windows の証明書の調達方式（CA か署名サービスか）と、費用・承認の手続きは未定です。人が判断します。
- macOS の Developer ID 証明書と公証の認証情報の用意は未定です。
- Android の配布チャネル（Play App Signing を使うかどうか）は未定です。
- 配布成果物の形式（ZIP、tar.gz、インストーラーなど）は未定です。
- 署名 job を動かす条件（tag の形式、手動実行の承認者）は未定です。
- 使用する Action と gh CLI のバージョンは、実装時にコミット SHA とバージョンで固定します。

## 検証

- 本文書は設計のみです。署名、attestation、鍵・証明書の操作は行っていません。
- 本文書に、鍵・証明書・パスワード・keystore の値を書いていないことを確認しています。
- 検査は `python3 -I tools/check_docs.py` と `python3 -I tools/check_links.py doc/roadmap/RELEASE_SIGNING.md` で行います。

## 関連

- [設計書の目次](../README.md)
- [本家追随ロードマップ](UPSTREAM_PARITY.md)

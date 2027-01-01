# 黒画面閾値の材料と .114 remote 事前検証適用材料（2026-12-24）

設計書 `docs/ai/design/base-mechanism-design.md` §9 の対応。
材料集めのみ（閾値・入口の形は確定しない）。.104 への新規
ジョブ投入なし。

## 1. 黒画面閾値の材料

対象: `scratch/evidence`・`evidence`・`scratch/runs`・
`scratch/r013_head2_evidence` の全キャプチャ **2,549 点**
（`docs/ai/tmp/capture_stats_survey.ps1`・160x120 サンプリング
輝度平均・分散・色数）。生データ: `docs/ai/tmp/capture_stats.csv`。

分布（輝度平均）:

- 純黒: **35 点が平均 1 未満**（うち 25 点は平均 0.0・
  分散 0・色数 1・2,328 B の純黒ファイル。残り 10 点は
  平均 0.17〜1.98・色数 7〜12 のほぼ黒＝フェード遷移）。
- 正常の最暗: **13.54**（`input_refl_full` f6535・フェード中・
  色数 319）。次点は対戦画面 21.67 以上（色数 3,400+）。
- 中央値 76.21・p5 59.9。**1.98 と 13.54 の間に
  1,500 点超の空隙**がある。

分離の結論: 平均 8 の現行閾値は全 38 点の黒／ほぼ黒を
拾い、正常 2,511 点への誤検出は 0 件。色数でも
黒／ほぼ黒は最大 12・正常は最小 175 で分離する。

閾値案（確定はレビュー後）:

- 黒判定 = **輝度平均 < 5** または **輝度平均 < 20 かつ
  色数 <= 16**。現行の「平均 < 8」より正常側への
  マージンが 2 倍になり、黒側（最大 1.98）への
  マージンも残る。分散は補助指標（黒は 0・ほぼ黒は
  最大 311・正常は 66 以上と重なるため単独では使わない）。
- サイズ 2,328 B は純黒ファイルの指紋だが、ほぼ黒
  （3,676〜7,704 B）も含めるため閾値の主条件にはしない。

## 2. .114 remote 入口への事前検証適用の材料

対象: `S:\Documents\Kilo_Commons\Common_Operations\scripts\
background_build_remote.ps1`（49,415 B・引数 Slug/Profile/
SyncOnly/Detached・ジョブは名前付き profile で
`C:\Build\relay\profiles.json` から取得。正本ミラーは
`tools/build/profiles/relay-profiles.json`）。

launch_job と同じ preflight の適用可否:

- **実施できる（投入前・ローカル・同期前）**:
  - 脚本パース: profile の configure/build/run コマンドが
    参照する `tools/` 配下脚本を、正本ミラー
    `relay-profiles.json` から抽出してパース確認できる
    （同期前なのでローカルコピー＝投入されるコピー）。
  - 必要ファイル・同一コミット由来: `prelaunch_check.ps1`
    を profile の SourceDir/BuildDir で実行できる
    （同期はコピーであり、ローカルツリーの状態が投入状態）。
  - slug 未使用（ローカル側）: `scratch/<slug>.*` の
    存在確認は可能。
- **既に remote launcher 内に実装済み（重複させない）**:
  - ホストゲート: `precheck-114`（`check_remote_host_state.ps1`
    を SSH で実行・FAIL で投入中止）。
  - profile 実在性: `Get-ProfileConfig` が未知 profile で
    exit 4。
- **実施できない／未実装のギャップ**:
  - slug 未使用（remote 側）: ジョブディレクトリ
    `\\192.168.2.114\Build\jobs\<slug>` の衝突を
    launcher は確認しない（上書き・混在の検出ができない）。
  - 同期後の同一性: `verify_sync_identity.ps1` は
    コメント上「投入後のハッシュ確認」とされるが、
    launcher の自動実行ではない（手動手順）。
  - ビルド環境（.114 側）: cmake/vcvars の有無は
    job-runner 側の configure で初めて分かる。
    ローカル側の確認は .114 の環境を保証しない。
  - 任意脚本の `tools/` 配下チェック: remote ジョブは
    呼び出し側が脚本を渡さない（profile 固定）ため、
    「呼び出し脚本」概念が存在しない。profile コマンド
    パスに対するチェックに置き換える必要がある。

結論（設計判断待ち）: `launch_job` に remote モードを
追加する場合、profile ミラーからの脚本抽出・
`prelaunch_check` 実行・ローカル slug 検査・remote 側
jobs ルートの slug 検査までを入口で実施し、ホストゲートと
profile 実在性は launcher 内の実装をそのまま使う。
同期後同一性は自動化するか投入後必須手順とするかの
判断が要る。`launch_job` への remote モード追加は
レビュー後の実装事項。

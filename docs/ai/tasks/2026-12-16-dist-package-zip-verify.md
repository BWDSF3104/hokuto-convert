# 配布可能パッケージ化＋zip 作成・内容検証（env 既定OFF・起動構成・展開同一性）

**Status**: 完了
**Date**: 2026-12-16
**Next Action**: なし（組立＋zip＋内容検証＋展開同一性＋記録完了・2026-12-16 09:13 JST。残るは commit/push と報告のみ）

## 意図 / 背景

ユーザー指示 2026-12-16: 判断待ち（C1 系統の追求/断念）で止まらず、指示済みの**配布可能パッケージ化＋zip 作成へ自律継続**。既存の設計・記録（hk_b 配置設計ドラフト・外部接続準備手順書・settings.ini）に従い、パッケージ内容の検証（必要ファイルの過不足・env 既定OFF・起動に必要な構成・zip 展開後の同一性確認）まで実施。実際の外部接続はユーザーのタイミングのため実施せず、接続直前まで準備。並行検証可能な内容があれば .114 事前確認＋ソース同一性のうえ使用（不使用なら理由記録）。完了条件: ドキュメント整合（正典入口を検索して整合・直せない既知不整合は承認付きで明記・todo stale 残さない）＋commit/push 同時・ソース含む＋完了報告（完了件数/総数・すべて完了か・C1 判断待ち残るを明記）。

## 調査結果 / 変更内容

### 検証で発見・修正した構成問題（package_online.ps1）

1. **settings.ini の配置誤り**: runner は `runner_config/settings.ini`（CWD 相対・ps2_settings.cpp `DefaultConfigPath`）のみ読む。旧スクリプトはパッケージ直下 `settings.ini` を書いていた → **runner が読まない**。修正: `runner_config\settings.ini` へ配置（ディレクトリ作成）＋**BOM-less 書き込み**（`Set-Content -Encoding UTF8` は BOM 付与で ParseIniFile が先頭セクションヘッダを認識できない global 規則違反 → `[System.IO.File]::WriteAllText` + UTF8Encoding($false)）。README/bat の参照も更新。
2. **start_demo.bat の CWD 非依存化**: bat に `cd /d "%~dp0"` を追加（ELF 引数 `SLPM_666.60` と runner_config 解決が開始場所によらず成立）。
3. **[data] セクションは記録のみ**: runner kKeys に [data] なし（hk_b 設計ドラフトどおり情報記録・無害に無視）。[nat] mode=off は機能的（kKeys→PS2X_GGPO_NAT）。runner 側 C++ 必須チェックは未実装のまま（設計のみ・推奨維持: 今夜は設計のみ）。
4. zip ステップのコメントを現状更新（判定 exe 存在・ゲート結果・probe 既定OFF・「gate FAIL でも packaging 続行」指示反映）。

### パッケージ組立（2026-12-16 09:08 JST・hokuto_online_20261216）

- exe＋**29 runtime DLL**（GGPO.dll 含む）＋pcsx2gs.dll＋resources＋**data ツリー 12 ファイル（1169MB）**＋runner_config\settings.ini＋README（60 ファイル列挙）＋start_demo.bat＋collect_failure_logs.ps1＝**62 ファイル**。必須データチェック OK（data\hk_b.bin 存在）。
- **zip: `scratch/dist/hokuto_online_20261216.zip` 1071.3MB・SHA256 `BCF8FBC2983AAE22AFA98368D4CA5FE1487B08BAF48E502E0BD003B63C9186BC`**（推定 1.1-1.2GB 範囲内・下寄り）。エントリ 64＝ファイル 62＋dir 2（`mc0/`・`mc1/` 空ディレクトリ保持・CreateFromDirectory の構造エントリ）。

### .114（不使用・理由記録）

- パッケージ検証はファイルレベル・host 非依存（.104 で完結）。**.114 は録画・変換サーバ**（ゲート保護・GPU headless）でパッケージ run（GPU GS 必須・GUI）を載せるのは不適。relay 経路は selftest_2（exit0）検証済・ソース同一性 ALL_MATCH 済。接続準備の .114 事前確認は 08:43 JST PASS 実測済（cpu3%・録画なし・内存26.9GB・次回録画917分後）。

### 記録・整合

- 正典新設 `docs/ai/reference/dist-packaging.md`（memory-bank-guide 索引更新）／tonight-external-connection-procedure.md §A.1（runner_config\settings.ini・zip 参照）／hk_b 設計ドラフト（パッケージ実装状況＋誤字修正・副本統合は承認待ちのまま）／backlog にパッケージ関連 stale 項目なし（確認済）。

## Verification

- **内容（過不足）**: 62 ファイル（exe＋29 DLL＋pcsx2gs.dll＋resources＋data 12＋settings.ini＋README＋bat＋collect）。GGPO.dll 同梱（29 DLL 中・README 明記）。data\hk_b.bin 存在（exit4 チェック OK）。resources/ 同梱。
- **env 既定OFF**: settings.ini に probe キーなし（probe は env のみ・kKeys 非対応）／`[nat] mode=off` 明示／start_demo.bat は GS env のみ／README は probe opt-in（既定OFF）明記。
- **起動構成**: runner_config/settings.ini（runner 検索パス一致・BOM-less）／start_demo.bat `cd /d "%~dp0"`（CWD 基準で ELF＋runner_config 解決）／README 手動手順（フォルダ内実行）。
- **zip 展開同一性**（`tools/dist/verify_zip_identity.ps1`・temp 展開＋全 SHA256 比較）: **62/62 ALL_MATCH・mismatches=0**（zip_file_entries=62・pkg_files=62=extracted_files=62）。1 回目は集計がエントリ数 64（dir 2 含む）とファイル数 62 を比較し誤 FAIL → ファイルエントリのみフィルタに修正して再実行しクリーン確認。
- **parse チェック**: package_online.ps1／collect_failure_logs.ps1／verify_zip_identity.ps1 全 PARSE OK。
- temp 抽出物: `C:\Users\fujim\AppData\Local\Temp\kilo\pkg_extract_20261216_090921`／`_091017`（2.2GB・left in place・不要時 kilo-safe-rmdir で整理可・retention 記録）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

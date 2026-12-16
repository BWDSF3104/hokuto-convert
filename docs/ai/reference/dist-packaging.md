# 配布可能パッケージ化（package_online.ps1）— 正典（2026-12-16 整備）

 private-use 配布パッケージの組み立て・検証の正典。成果物は `scratch/dist/` 配下（**git 非同梱・repo untracked**: ゲーム由来ファイルは git に入れない・AGENTS.md 入力データ規則）。

## 1. 組み立て（`tools/dist/package_online.ps1`）

- 出力: `scratch/dist/<OutName>/`（既定 `hokuto_online_<yyyyMMdd>`）＋ **zip** `scratch/dist/<OutName>.zip`（Optimal・ dated filename・SHA256 出力）。既存出力があれば exit 3（上大書きしない・別 -OutName か手動整理）。
- 同梱内容:
  1. `ps2EntryRunner.exe`（判定 Release LTCG・既定 ExeBuildDir=`scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release`）＋ **同一ディレクトリの全 runtime DLL**（GGPO.dll 含む 29 本）。
  2. `pcsx2gs.dll`（GPU GS バックエンド・`scratch/build/pcsx2gs/Release`）＋ `resources/`（GS fonts/shaders・third_party/pcsx2gs_ref）。
  3. ゲームデータ **フル extracted ツリー**（`scratch/extracted/*`・data\・modules\・icon\・mc0\・mc1\ ＋ フラット legacy ファイル）。フラット単独は IOP module load stall の歴史的事実（pkg_verify 2026-12-11）ため構造維持が必須。
  4. `runner_config/settings.ini`（**BOM-less**・runner の検索パス `runner_config/settings.ini`（CWD 相対・ps2_settings DefaultConfigPath）に配置 — パッケージ直下の settings.ini は読まれないため配置が重要）。`[data] hk_b/require_hk_b` は必須データレイアウトの記録（runner 側 [data] チェックは設計のみ・kKeys 非対応で無害に無視）・`[nat] mode=off` は機能的（kKeys→PS2X_GGPO_NAT）。
  5. `README.md`（BOM-less・manifest＋run 手順＋hole-punch/relay のみ接続＋操作説明＋C1 probe 注記＋法的注意）。
  6. `start_demo.bat`（**`cd /d "%~dp0"` 付き** — CWD=パッケージ基準で ELF 引数 `SLPM_666.60` と runner_config 解決が開始場所によらず成立・GPU GS env 設定）。
  7. `collect_failure_logs.ps1`（失敗時証拠収集・同梱）。
- 必須データチェック: `data\hk_b.bin` 不在なら **exit 4**（パッケージ側ガード・hk_b 設計ドラフト 2026-12-16）。
- 検証 run は別工程（本スクリプトは組み立てのみ）。

## 2. 2026-12-16 実測（hokuto_online_20261216）

- 内容: exe＋**29 runtime DLL**＋pcsx2gs.dll＋resources＋**data ツリー 12 ファイル（source 1169MB）**＋settings.ini＋README＋bat＋collect ＝ **62 ファイル**（README manifest は README/bat 自身を除く 60 を列挙）。
- **zip: 1071.3MB・SHA256 `BCF8FBC2983AAE22AFA98368D4CA5FE1487B08BAF48E502E0BD003B63C9186BC`**（推定 1.1-1.2GB の範囲内・下寄り）。zip エントリ 64 = **ファイル 62＋ディレクトリ 2**（`mc0/`・`mc1/` 空ディレクトリ保持 — CreateFromDirectory の構造エントリ・同一性比較はファイルエントリ 62 対 62）。
- **展開同一性**（`tools/dist/verify_zip_identity.ps1`・temp 展開＋全ファイル SHA256 比較）: 62/62 ファイル **mismatches=0・ALL_MATCH**（1 回目はスクリプトの集計がエントリ数 64（dir 2 含む）とファイル数 62 を比較して誤 FAIL → ファイルエントリのみのフィルタに修正・再実行でクリーン記録）。
- env 既定OFF: settings.ini に probe キーなし（probe は env のみ・kKeys 非対応）／`[nat] mode=off` 明示／start_demo.bat は GS env のみ設定／README は probe を opt-in（`PS2X_EE_TIMER_LAZY=1`・既定OFF）と明記。
- 起動構成: runner_config/settings.ini（検索パス一致）・start_demo.bat の cd（CWD 基準解決）・README 手動手順（フォルダ内から実行）。

## 3. probe（C1）状態とパッケージ

- `PS2X_EE_TIMER_LAZY` probe は **既定OFF・env スイッチで両モード同梱**（zip は env で切替）。決定論ゲートは **FAIL**（cross-run 全点乖離・read-flush 未実装の既知経路）→ **既定化候補ではない**（decisions/2026-12-16-c1-ee-timer-lazy-evaluation-probe.md §ゲート結果）。C1 系統の追求/断念はユーザー判断待ち。
- ゲート FAIL でもパッケージ化は続行（ユーザー指示 2026-12-16: 「gate FAIL でも packaging 続行・既定 OFF を保つ」）。

## 4. 法的・著作権境界

- **private use パッケージ**（ユーザー決定 2026-12-11: 原作データ同梱・除外しない）。**公開・配布前に著作権・商標・素材の利用許諾を確認**（docs/PROJECT_SPEC.md §17）。
- ゲームデータ（hk_b.bin・ELF・modules 等）は **git 同梱なし**（scratch/dist untracked・commit 対象外）。ソース（package_online.ps1 等 tools）は commit/push 対象。

## 5. .114 の使用（今回: 不使用・理由記録）

- パッケージ検証は **ファイルレベル・host 非依存**（内容・同一性・構成は .104 で完結）→ .114 不要。
- .114 は **録画・変換サーバ**（ゲート保護対象・GPU headless）— パッケージ run（GPU GS 必須・GUI）を載せるのは不適。relay 経路は selftest_2（2026-12-16・exit0）検証済み・ソース同一性は ALL_MATCH 検証済み。
- 接続準備としての .114 事前確認（録画/CPU）は 2026-12-16 08:43 JST に PASS 実測済み（check_remote_host_state・cpu3%・録画なし・内存 26.9GB・次回録画 917分後）。

## 6. 制約・注意

- **実際の外部接続は未実施**（ユーザーのタイミング・agents は接続を勝手に行わない・tonight-external-connection-procedure.md 参照）。
- ファイアウォール rule は管理者権限＋**ユーザー承認後**（peer IP scoped・Private・Any 不可）。
- 仲介サーバ（nat_server.py）の host はユーザー決定（VPS 不採用・エージェントは設置/契約しない）。
- 旧パッケージ `scratch/dist/hokuto_online_20261211` は歴史的残置物（上書き・削除しない・整理は対象一覧提示＋承認）。
- zip 展開検証の temp 抽出物は `C:\Users\fujim\AppData\Local\Temp\kilo\pkg_extract_*`（検証後 kilo-safe-rmdir で整理可）。

## 7. 関連

- `docs/ai/reference/tonight-external-connection-procedure.md`（接続手順・PASS 基準・zip 転送）
- `docs/ai/reference/online-match-runbook.md`（オンライン対戦 runbook）
- `docs/ai/decisions/2026-12-16-hk_b-bin-placement-design-draft.md`（[data] 設計・副本統合は承認待ち）
- `docs/ai/decisions/2026-12-16-c1-ee-timer-lazy-evaluation-probe.md`（probe 状態・ゲート結果）
- `tools/dist/package_online.ps1`／`tools/dist/verify_zip_identity.ps1`／`tools/dist/collect_failure_logs.ps1`
- `docs/ai/tasks/2026-12-16-dist-package-zip-verify.md`（本整備の task file・検証記録）

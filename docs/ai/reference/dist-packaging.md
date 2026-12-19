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

## 3. probe（C1）状態とパッケージ — **adoption 済（2026-12-16・既定ON）**

- **C1（lazy＋flush mask=31）は adopted・既定ON**（ユーザー決定 2026-12-16・`decisions/2026-12-16-c1-adoption-default-on.md`）。決定論ゲートは Build 2 flush 機構で**通過**（絶対判定: rel_off/rel_m31 cross-run 16496/16496・gate 0x15adf9999b186a51 基準同一・flip 後再確認: default×2＋env-disable×1 全 PASS）。旧「probe 既定OFF・既定化候補ではない」処遇は superseded。
- **flip pkg（hokuto_online_20261216_flip・13:33 JST）**: flip exe（manifest `81c6e23af9f9501b`・vendor `0ab0a64`・exe sha 524E7E86…＝build exe 一致実測）＋ 62 ファイル・**zip 1071.3MB・SHA256 `A5345026AF7B95A2DE8CA1884C3353E1F41A06EDC7168A902C6511EB167925D2`**・展開同一性 **62/62 ALL_MATCH**（verify_zip_identity.ps1・相対パス指定時の false-FAIL を Resolve-Path 修正で解消）。README は adopted 状態（既定ON・無効化経路 `PS2X_EE_TIMER_LAZY=0`・ゲート証拠）を記載。
- 午前 pkg（hokuto_online_20261216・zip BCF8…・c1_lazy_1 exe）は **superseded**（flip 前の probe 時代 exe・歴史的残置物として保持・整理はユーザー判断）。
- env 既定ON の伝播: settings.ini/bat は C1 env を設定しない（binary 既定が effective）→ pkg は構成変更不要で adopted 挙動。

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
- zip 展開検証の temp 抽出物は `C:\Users\fujim\AppData\Local\Temp\kilo\pkg_extract_*`（**kilo-safe-rmdir はプロジェクト外削除を拒否するため %TEMP% に残る**（2026-12-16 実測・OS の一時領域クリーンアップに任せる）・正典ツール外的強制削除は行わない）。

## 7. 関連

- `docs/ai/reference/tonight-external-connection-procedure.md`（接続手順・PASS 基準・zip 転送）
- `docs/ai/reference/online-match-runbook.md`（オンライン対戦 runbook）
- `docs/ai/decisions/2026-12-16-hk_b-bin-placement-design-draft.md`（[data] 設計・副本統合は承認待ち）
- `docs/ai/decisions/2026-12-16-c1-ee-timer-lazy-evaluation-probe.md`（probe 状態・ゲート結果）
- `tools/dist/package_online.ps1`／`tools/dist/verify_zip_identity.ps1`／`tools/dist/collect_failure_logs.ps1`
- `docs/ai/tasks/2026-12-16-dist-package-zip-verify.md`（本整備の task file・検証記録）

## 8. 現行構成での再作成手順＋検証基準（2026-12-19・展望段階・実施しない・判断事項）

**差分（2026-12-16 pkg 以降）**: semantic state 既定ON（binary 既定・settings.ini/bat 変更不要）・新 charselect asset（`asset_charselect_vs2p_p2.bin`・StateLoadAt=800・2026-12-20 既定化）・ランチャーからオンライン選択起動。

**手順**: `package_online.ps1 -OutName hokuto_online_<yyyyMMdd>`（既存 exit 3）→ charselect asset 同梱（runner_config・README に StateLoadAt=800 と状態明記）→ settings.ini BOM-less・[nat] mode=off・semantic キーなし → README にオンライン選択起動 → zip（SHA256）。

**検証基準**: verify_zip_identity.ps1 ALL_MATCH（mismatches=0）／zip 内 exe SHA256=build manifest 一致／**zip 内 exe 実起動 run**: boot 完走 exit 0・charselect asset load ok=1・online 時 session established＋battle（enum=2）・決定論ゲート（state-checksum ON/OFF）一致／GUI/GPU GS 必須（.114 不使用・headless 不可）。

**法的**: private use・ゲームデータ git 非同梱・公開前著作権確認（§4）。

### 同梱物・除外物・検証項目の確定（2026-12-19・再作成はしない・判断事項）

**同梱物**: runner exe（judge/release LTCG・sidecar manifest 同梱）・settings.ini（BOM-less・[nat] mode=off・semantic キーなし）・controller_map.ini（既定）・charselect asset（sset_charselect_vs2p_p2.bin・README に StateLoadAt=800 と charselect 状態を明記）・README（オンライン選択起動手順・asset 状態・検証手順）・.NET launcher（HokutoLauncher.exe）。
**除外物**: ゲームデータ（ISO/BIOS/抽出素材＝著作権境界・§4・ユーザー指定ローカルパスから読込）・ビルド生成物（obj/build・exe 以外）・git メタデータ・run/log 生成物・third_party（復元手順＋SHA256 検証は reference 正典参照）。
**検証項目（再作成時・事前固定）**:
1. erify_zip_identity.ps1 ALL_MATCH（mismatches=0）。
2. zip 内 exe SHA256 = build manifest 一致。
3. zip 内 exe 実起動 run: boot 完走 exit 0・charselect asset load ok=1・online session established＋battle（enum=2）・決定論ゲート（state-checksum ON/OFF）一致・GUI/GPU GS（headless 不可）。
4. settings.ini BOM-less＋[nat] mode=off＋semantic キーなしのテキスト確認。
5. README 再現性: fresh folder 展開 → 起動 → オンライン選択 → 上記 3 を再現。
6. zip 自体の SHA256 を記録（配布物の同一性基準）。

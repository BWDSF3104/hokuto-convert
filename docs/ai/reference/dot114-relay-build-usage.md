# .114 中継基盤での再ビルド・並行検証の使い方（正典）

恒久事実・運用・手順の記録（2026-12-16 整備・ユーザー指示「.114 も正しく使えるように」。run 単位の値は task file 側）。

## 1. 構成と役割（既存基盤の再利用・新規構築禁止）

- **.104（本端末）**: 投入側。`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` が robocopy 同期 → SSH `start <slug> <profile>` → ステータスポーリング → 成果物帰送をさばく。
- **.114（DESKTOP-4KSUC1J・headless）**: 実行側。
  - `C:\Build\relay\receive-build.ps1` — SSH forced command（`kilo_build_relay` キー）。`start|status|stop` のみ受理。ジョブごとにスケジュールタスク `BuildRelay-<slug>` を登録して `job-runner.ps1` を起動。**profile に runCommand がある場合のみ Interactive principal（GUI 必要）、なしなら S4U（headless 可）**。
  - `C:\Build\relay\job-runner.ps1` — エンコーダゲート（AmatsukazeCLI/x264*/x265* 生存時は待機）＋ buildDir 競合ゲート（同一 buildDir のアクティブジョブあり時のみ直列化・2026-12-07 並列 relay 対応）→ CMakeCache が無ければ configureCommand → buildCommand（BelowNormal）→ 任意 runCommand（Normal・タイムアウト付）。`jobIsolation: true` のプロファイルはジョブ毎ビルドディレクトリ使用。
  - `C:\Build\relay\check_remote_host_state.ps1` — **投入前ホストゲート**（fail-safe）。CPU>50%／録画プロセス（EpgDataCap_Bon・AmatsukazeCLI・x264*・x265*）／空き内存<2048MB／録画予約30分以内のいずれかで `state=FAIL` → 投入中止。録画・変換サーバの稼働を最優先で尊重する。
  - `C:\Build\relay\profiles.json` — **live** プロファイル定義（96・2026-12-16 時点）。正本は repo `tools/build/profiles/relay-profiles.json`。drift チェック: `python tools/build/check_relay_profiles.py`（MATCH/DRIFT・exit 0/2）。**live 編集は `add_*_profile*.ps1` スクリプト配置→ssh 実行→live→正本再正規化→commit** の手順（add_lan2_profile.ps1 パターン・Pure ASCII・WinPS 5.1 CP932 制約）。
- **SMB 共有**: `\\192.168.2.114\Build`（`HokutoConvert`＝同期先作業場・`relay`・`jobs`・`relay-test`）。**`C:\Build\HokutoConvert` が非 git コピーなのは設計どおり**（中継の作業場。git HEAD での同一性確認はしない）。
- **並行使用方針（ユーザー決定 2026-12-16）**: .114 でよいもの（非性能の検証・決定論ゲート・再現性 run・判定ビルド等）は .114 へ回し .104 と並行実施する。直列待ちを作らない。性能 A/B・perf 判定は .104 のみ（host を混ぜた perf 比較はしない）。.114 使用前は稼働ジョブ・空き容量確認と exe・データ同一性確認（§2 の手段）を省略しない。詳細: `docs/ai/decisions/2026-12-16-dot114-parallel-usage-policy.md`。

## 2. 同期（.104 → .114）と同一性確認

- 同期対象（`Invoke-Sync`・投入ごとに自動実行）: ルート（非再帰）／`scratch\vendor_unified`（再帰・**.git・third_party・generated 含む**）／`vendor\unified`／`scratch\extracted`／`scratch\ps2recomp_out_skip`／`runner_sources`／`runner_config`／`tools`。除外: `scratch\build`・`output`（**フルパス指定のみ**・名前指定は禁止＝次項の原則）。robocopy `/MT:16 /BYTES`（サイズ＋更新時刻比較・差分のみ）。
- **本体 repo の `.git` は同期されない**（ルート非再帰）→ .114 側 manifest の `main` 節は空。**provenance は `vendor` 節（同期 .git で実値）＋ generated/third_party 集約ハッシュ＋ELF ハッシュ**で担保する。
- **除外書き方の原則（2026-12-16 ユーザー決定・恒久対策実施済）: `/XD` はフルパス指定のみ。名前指定使禁止** — 名前指定は任意階層の同名ディレクトリを除外する（旧 `build`／`output` 名前指定が `tools\build`（ソース/ラッパースクリプト）を誤除外し、2026-12-16 に `vs_main_release_ltcg.ps1` 欠落として発見）。恒久対策: `Invoke-Sync` の名前指定トークンを除去しフルパス除外（`scratch\build`・`output`）のみに修正（背景・影響調査・検証: `docs/ai/decisions/2026-12-16-relay-sync-exclusion-fullpath.md`）。修正後 `tools\build` は自動同期対象（初回 ~0.34MB・以降差分・実測済）。**tools\build を変更したら手動コピーは不要**（自動同期される）が、同期後ハッシュ検証 `tools\build\verify_sync_identity.ps1`（ALL_MATCH）を必ず実行する。将来の同名ディレクトリ混入は同スクリプト＋sync ログ（Exc Dirs 行）で検出する。
- 同一性確認の手段（重畳）:
  1. `tools/build/source_manifest.py` — build 成功時に vendor git HEAD/dirty・generated 集約 sha256・third_party 集約 sha256・ELF sha256・flag check（/GL /LTCG arch:AVX2 fp:fast）を manifest 化（sidecar＋`build-manifests/<slug>.json`）。
  2. `tools/build/verify_sync_identity.ps1` — 主要ソース（EeScheduler.cpp/ee_scheduler.h/main.cpp×2/ps2_memory.cpp/ps2_runtime.cpp）と build ツール3点の SHA256 一致＋C1 probe マーカー（PS2X_EE_TIMER_LAZY）存在を両側で照合（読み取り専用）。
  3. `docs/ai/tmp/b114_source_parity.ps1` — generated 再コンパイルソースの per-file SHA256 parity（2026-12-14 設計: size/mtime 一致を同一性の証拠にしない）。
  4. profiles: `check_relay_profiles.py`（live vs 正本）。

## 3. 投入経路（turn を保持しない）

- 正典形（AGENTS.md）: `background_build.ps1 start <slug> -Command "pwsh -NoProfile -File ...\background_build_remote.ps1 -Slug <slug> -Profile <profile>" -Workdir <repo> -OutputDir scratch`。完了は bg-build-notify 通知で受信。2026-12-23 以降、remote launcher 自体も専用フォルダ `\Kilo\BackgroundBuild\` のスケジュールタスクで自動切り離し即戻る（非 `-Detached` の同期待ちポーリング経路は廃止、`-Detached` は互換のみ）。sync は投入前に自動実行されるため、**投入＝current ソース同期を伴う**。
- 投入前: `check_remote_host_state.ps1` が自動実行される（FAIL なら投入されない）。手動確認も可（ssh + `-File` 起動・インラインコード禁止）。
- 完了判定: プロセス終了＋終了コード＋ログ末尾＋成果物の更新日時/サイズ（status だけではない）。

## 4. プロファイル使い分け（Release LTCG 判定ライン）

| profile | 用途 | buildDir | 備考 |
|---|---|---|---|
| `unified-release-ltcg-judge-114` | **.114 での判定ビルド（正典ラッパー経路）** | `scratch\build\PS2Recomp_unified_release_ltcg_114`（専用） | 正典 `tools\build\vs_main_release_ltcg.ps1`（vendor clean ゲート・full /LTCG・manifest 再生成＋run-exe ゲート・slug `main_release_ltcg_114_build`）。S4U headless。**buildDir/slug を .104 正典と分離しているため成果物帰送が .104 正典判定ツリーを上大書きしない**。2026-12-16 追加。 |
| `unified-release-ltcg-incremental` | /LTCG:INCREMENTAL 同等性検証系 | `scratch\build\PS2Recomp_unified_ltcg_incr` | 判定 exe ではない（同等性 PASS まで判定 run は正典ライン）。Clean 禁止・.iobj 保全（`docs/ai/reference/release-ltcg-incremental.md`）。 |
| `unified-buildonly` | 反復ビルド（raw cmake full LTCG） | `scratch\build\PS2Recomp_unified_dev_noltcg_ninja` | manifest/run-exe ゲートなし。 dev exe は性能比較禁止（2026-12-01 rule）。 |
| `unified-runner-only` 等（runOnly） | run のみ | — | 成果物存在チェック後に run。GUI 必要→Interactive principal。 |
| `selftest` | 中継経路疎通（小さい実 cmake ビルド） | `C:\Build\relay-test\build` | 経路検証用（同期→SSH→タスク→ビルド→帰送）。 |

- 判定 run の既定 exe は **.104 正典**（`scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe`）。**.114 judge exe は host 差がある別物**（manifest `host` 節で識別）。.114 exe を判定に使う場合は manifest・flag check・ggpo firewall preflight を確認すること。
- 追加手順: `add_*_profile*.ps1`（Pure ASCII・WinPS 5.1）を `\\192.168.2.114\Build\relay\` へコピー→ssh `powershell -File` 実行→`check_relay_profiles.py` で live→正本再正規化＋MATCH 確認→commit。バックアップは `profiles.json.bak-<label>`。

## 5. ツールチェーン（.104 vs .114・2026-12-16 実測）

- 一致: cmake 4.4.4／git 2.56.1.windows.1／Python 3.10.8／VS 2022 BuildTools（vswhere [17,18) で両機とも `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`）／MSVC 14.44.35207／SDK 10.0.26100.0（.104 のみ 10.0.19041.0 追加）。
- **msbuild は両機とも PATH なし（通常）**。実パスは vswhere／`C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe` から特定して使う。
- sccache は両機とも PATH なし。CMake option は "when available" のため欠如で configure/build 可（速度差のみ）。
- .114 から GitHub 到達可（FetchContent: toml11 等・新ツリー configure 可）。
- 版確認コマンド（読み取り）: `vswhere -latest -products * -property installationVersion -property installationPath`／`where cmake git python`／`dir` for MSVC/SDK。

## 6. 制約と保護規則

- **.114 の既存ビルドツリー・成果物を削除・上書きしない**。整理が必要なら対象一覧と理由を報告してユーザー承認を待ってから（2026-12-16 ユーザー指示）。
- 重い本番ビルド（判定ビルドの初回 configure＋full LTCG・見込み 40 分超）は、投入判断をユーザーと別に考える（2026-12-16 指示では当晚は投入見送り・プロファイルまでの整備）。
- run profile（runCommand あり）は Interactive principal＝.114 の GUI セッションが必要。build-only profile は S4U で headless 可。
- 録画・変換サーバ（EpgDataCap_Bon/Amatsukaze）の稼働・予約はゲートが自動尊重する。手動回避しない。
- .114 へのファイル配置は `C:\Build` 配下（SMB 共有）で行い、repo 外パスへの恒久物を置かない。

## 7. 関連

- `docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md`（-Detached 導入経緯）
- `docs/ai/backlog.md` profiles/relay 基盤4項目（host 固有分離・正本 live 生成・run log header・増分同期自動化＝再提示条件待ち）
- `docs/ai/reference/tonight-external-connection-procedure.md`（.114 の外部接続での使い方・ssh 接続訂正）
- `docs/ai/tasks/2026-12-16-dot114-relay-rebuild-ready.md`（本整備の task file・検証記録）
- `tools/build/vs_main_release_ltcg.ps1`（正典判定ラッパー）／`source_manifest.py`／`check_run_exe.py`／`check_relay_profiles.py`

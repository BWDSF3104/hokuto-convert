# .114 中継基盤での Release LTCG 判定ビルド投入準備（並行検証可能な状態化）

**Status**: 完了
**Date**: 2026-12-16
**Next Action**: なし（残るはユーザー判断のみ: 自動同期の `build` 名除外変更（tools\build 自動同期化）を実施するか、tools\build 手動コピー＋verify_sync_identity.ps1 監視ルールを固定するか。提案は reference/dot114-relay-build-usage.md §2・本ファイル「発見」節）

## 意図 / 背景

ユーザー指示 2026-12-16（深夜監視・並行作業）: .114 を「当面 .104 で再ビルド」で終わらせず、**再ビルド投入可能＋並行検証可能な状態**まで整える。前提の訂正として、(1) .114 の `C:\Build\HokutoConvert` が非 git コピーなのは設計どおり（.104 から SMB 同期されるビルド中継の作業場。同一性は中継の同期リスト／マニフェスト／ハッシュで確認）, (2) msbuild が PATHにないのは通常（VS 2022 Build Tools の実パスを vswhere 等で特定して使う）, (3) 既存中継基盤（`background_build_remote.ps1`・.114 側 `C:\Build\relay`・SMB 共有 Build・ssh server114）を新規に作り直さず現状確認から入る。作業項目: 中継基盤現状確認／Release LTCG 判定ビルドプロファイルの要否＋追加（現行ソース＝C1 probe 含む同期対象をハッシュ/マニフェストで検証）／ツールチェーン一致確認／小さい selftest で経路疎通（重い本番ビルドは投入しない・録画ゲート厳守）／既存ツリー・成果物の保護（整理は一覧報告して承認待ち）／完了報告＋正典反映。中断規則: **c1_lazy_1_build の完了通知が来たら本作業を中断し C1 ゲート＋性能A/B へ最優先で復帰**。current-task.tsv 更新は task_manager 経由。

## 調査結果 / 変更内容

### 中継基盤の現状（確認済）

- **.104 側**: `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1`。robocopy 同期先 `\\192.168.2.114\Build\HokutoConvert`。同期対象: ルート（非再帰）／`scratch\vendor_unified`（再帰・.git・third_party・generated 含む）／`vendor\unified`／`scratch\extracted`／`scratch\ps2recomp_out_skip`／`runner_sources`／`runner_config`／`tools`。除外: `scratch\build`・`output`（任意階層の build/output ディレクトリ）。同期は投入ごとに自動実行（submit 前）。
- **.114 側**: `C:\Build\relay\receive-build.ps1`（SSH forced command・start/status/stop のみ・ジョブごとにスケジュールタスク `BuildRelay-<slug>` 登録。runCommand あり=Interactive／なし=S4U）、`job-runner.ps1`（エンコーダゲート AmatsukazeCLI/x264*/x265*＋buildDir 競合ゲート→configure（CMakeCache 無ければ）→build（BelowNormal）→run（Normal））、`check_remote_host_state.ps1`（投入前ホストゲート: CPU>50%／録画プロセス EpgDataCap_Bon・AmatsukazeCLI・x264*・x265*／空き内存<2048MB／録画予約30分以内→FAIL。FAIL-safe 設計）。`profiles.json`（live・96 profiles）。
- **既存プロファイル（判定ビルド関連）**: `unified-buildonly`（raw cmake full LTCG・buildDir `PS2Recomp_unified_dev_noltcg_ninja`・manifest/gate なし）、`unified-release-ltcg-incremental`（/LTCG:INCREMENTAL 同等性検証系・判定 exe ではない）、`selftest` 群（`C:\Build\relay-test` の小さい実 cmake ビルド）。**正典ラッパー `tools\build\vs_main_release_ltcg.ps1`（manifest 再生成＋run-exe ゲート付き判定ライン）を使うプロファイルは存在しなかった** → 追加。

### 変更: プロファイル `unified-release-ltcg-judge-114` 追加

- 追加スクリプト `add_judge_profile_114.ps1` を .114 `C:\Build\relay\` へ配置して実行（add_lan2_profile.ps1 と同じパターン: バックアップ `profiles.json.bak-judge-20261216`→ConvertFrom-Json→Add-Member→BOM-less UTF8→再読込検証）。
- 定義: workRoot `C:\Build\HokutoConvert`・buildDir **`scratch\build\PS2Recomp_unified_release_ltcg_114`（専用・.104 正典判定ツリー `PS2Recomp_unified_release_ltcg` と別）**・configureCommand/buildCommand = 正典ラッパー `tools\build\vs_main_release_ltcg.ps1`（-Mode configure/build・vendor clean ゲート有効・-Slug `main_release_ltcg_114_build`）・runCommand なし（S4U headless）・artifacts = exe＋sidecar manifest＋repo manifest 写し（帰送先はいずれも .104 側の新規パスで正典ツリーを上大書きしない）。
- **live→正本再正規化**: `tools/build/profiles/relay-profiles.json` を live と同期（96 profiles・drift check **MATCH**・sha256 `1a813842...`）。これにより 2026-12-15 の lan2 プロファイル分の既存 drift も解消。

### ツールチェーン一致（.104 vs .114・実測 2026-12-16 08:42 JST）

| 項目 | .104 | .114 | 一致 |
|---|---|---|---|
| cmake | 4.4.4（ユーザーローカル） | 4.4.4（`C:\Program Files\CMake`） | 版一致 |
| git | 2.56.1.windows.1 | 2.56.1.windows.1 | 一致 |
| Python | 3.10.8 | 3.10.8（`C:\Program Files\Python310`） | 一致 |
| VS 2022 | BuildTools（vswhere [17,18) で `C:\Program Files (x86)\...\BuildTools`） | BuildTools（同 x86 パス） | 一致 |
| MSVC | 14.44.35207 | 14.44.35207 | 一致 |
| Windows SDK | 10.0.26100.0＋10.0.19041.0 | 10.0.26100.0 | 26100 両機あり |
| sccache | PATH なし | PATH なし | 一致（CMake option は "when available"・欠如で構成可） |
| msbuild | PATH なし（通常） | PATH なし（通常） | 一致 |
| C: 空き | — | 1.5TB | 十分 |

- .104 にのみ VS 18 Community（`C:\Program Files\Microsoft Visual Studio\18`）あり — VS 17 2022 ジェネータには無関係。
- **.114 から GitHub 到達可**（`git ls-remote` toml11 HEAD 成功）→ 新ツリーの FetchContent configure（toml11 等）可能。
- **.114 投入前ゲート実測 PASS**（2026-12-16 08:43 JST）: cpu 3%／録画なし／空き内存 26,908MB／次回録画 12-17 00:00（917分後・警告窓外）。

### 制約（報告に含む）

1. 本体 repo の `.git` は同期対象外（ルート非再帰）→ .114 で生成される manifest の `main` 節は空。provenance は `vendor` 節（同期 .git で実値）＋generated/third_party 集約ハッシュ＋ELF ハッシュで担保。
2. 重い判定ビルド（新ツリーの初回 configure＋full LTCG・見込み 40 分超）は**未投入**（ユーザー指示: 重い本番ビルドは投入しない）。プロファイルは投入可能な状態にしてある。
3. .114 の judge exe は .104 正典判定 exe とは別物（host 差・manifest の host 節で区別）。判定運用は従来どおり .104 正典 exe。

### 投入済み検証ジョブ

- `relay114_selftest_1`（profile `selftest`・2026-12-16 08:44 JST 投入・pid 8140・ログ `scratch\relay114_selftest_1.log`・成果物 `scratch\relay_artifacts\relay114_selftest_1\selftest.exe` 投入前不在を記録）。本投入で同期経路（現行ソース＝C1 probe 含む）も同時に検証する。同期同一性のハッシュ検証スクリプト: `tools/build/verify_sync_identity.ps1`（selftest 完了後に実行）。

### 発見: `tools\build` は自動同期対象外（欠落発見・追記コピーで修正）

- selftest 投入後の同期同一性検証で `tools\build\vs_main_release_ltcg.ps1` が .114 側に**不存在**と判明。原因: `Invoke-Sync` の robocopy `/XD build output`（名前指定・任意階層除外）が `tools\build` ディレクトリごと除外するため。
- .114 側 `tools\build` の既存4ファイル（source_manifest.py/check_run_exe.py/verified_release_exes.json/vs_main_release_ltcg_incremental.ps1）は 12-14/12-15 の手動配置。判定ラッパーだけが手動配置されていなかった。
- 対処: `vs_main_release_ltcg.ps1` を追記コピー（上書きなし・新規配置）→ 再検証で ALL_MATCH。**恒久対策（同期除外変更）は共有 sync セマンティクスの変更ため未実施・ユーザー承認待ちとして提案**（`background_build_remote.ps1` の /XD を明示パス限定へ変更するか、tools\build を手動同期ルールとして固定し verify_sync_identity.ps1 で監視する）。
- 正典記録: `docs/ai/reference/dot114-relay-build-usage.md` §2 に同期除外の記載。

## Verification

- **selftest 疎通**（`relay114_selftest_1`・profile `selftest`・2026-12-16 08:44:24→08:44:56 JST・32秒・pid 8140）: 全同期ターゲット exit<8（失敗0）→ `precheck-114: PASS - safe-to-launch-114-run` → job accepted → gate 通過 → `build exit: 0` → `remote_state=done`（buildExit=0/runExit=0/exit=0）→ 成果物帰送 `scratch\relay_artifacts\relay114_selftest_1\selftest.exe`（10,240 B）。**中継経路（同期→SSH forced command→スケジュールタスク→cmake/VS ビルド→帰送）疎通確認済み**。重い本番ビルドは未投入（指示どおり）。
- **同期同一性ハッシュ検証**（`tools/build/verify_sync_identity.ps1`・selftest 同期後）: 主要ソース6点（EeScheduler.cpp/ee_scheduler.h/main.cpp×2/ps2_memory.cpp/ps2_runtime.cpp）＋tools\build 5点 **MATCH 11/11**・C1 probe マーカー（PS2X_EE_TIMER_LAZY）EeScheduler.cpp＋ee_scheduler.h 両側存在 → `sync_identity=ALL_MATCH`。**現行ソース（C1 probe 含む）が同期対象に漏れなく入ることをハッシュで確認**。
- **generated parity**（`docs/ai/tmp/b114_source_parity.ps1`）: `parity_mismatches=0`（全 part ファイル OK）。
- **profiles drift**（`python tools\build\check_relay_profiles.py`）: canonical=live `sha256=1a813842...` profiles=96 **MATCH**（judge プロファイル追加＋12-15 lan2 分 drift 解消を込み）。
- **ツールチェーン一致**: cmake 4.4.4=4.4.4・git 2.56.1=2.56.1・Python 3.10.8=3.10.8・VS 2022 BuildTools（x86 パス両機）・MSVC 14.44.35207 両機・SDK 10.0.26100.0 両機（.104 のみ 19041 追加）・sccache/msbuild 両機とも PATH なし（通常）。
- **.114 投入前ゲート**: 2026-12-16 08:43 JST 実測 PASS（cpu 3%・録画なし・内存 26,908MB・次回録画 917分後）。GitHub 到達可（toml11 ls-remote OK）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

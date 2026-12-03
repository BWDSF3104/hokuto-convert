# PS2Recomp 調査環境の再構成手順（常設参照）

`scratch/` を消去・再クローンした場合に L1〜L3 を再現するための恒久手順。patch の設計判断は `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`。運用規則は `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`。

## 0. 環境値

| 項目 | 値 |
|---|---|
| PS2Recomp 調査 clone | `scratch/vendor/PS2Recomp`（shallow clone）。**固定 SHA `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`**（2026-11-24 時点の `main`。採用決定時の上流再評価は `docs/RECOMPATIBILITY.md`） |
| 恒久 patch レコード | `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（2026-11-29 patch sync 実測: `patch_files=15` / verify `gap_files=0`。MSVC 互換 + 実験パッチ + 診断観測 + heap/callback境界検査。生成物 `register_functions.cpp` は除外） |
| build directory | `scratch/build/PS2Recomp` |
| コンパイラ | Visual Studio 2022 BuildTools / MSVC 19.44.35230.0 |
| 対象 ELF | `scratch/extracted/SLPM_666.60`（読み取り専用。entry `0x100008`） |
| 解析設定（コミット済み） | `tools/analysis/config/ps2recomp_hokuto.toml`、`ps2recomp_hokuto_skip.toml`、`ps2recomp_hokuto_skip2.toml`、`ps2recomp_analyzer.toml`、`ps2recomp_analyzer_skip.toml`、`ps2recomp_analyzer_jump_tables.toml`、`ps2recomp_analyzer_jump_tables2.toml` |
| jump table TOML 生成スクリプト | `tools/analysis/hk_make_jump_table_toml.py`、`tools/analysis/hk_make_jump_table_toml2.py` |
| タスク別恒久スクリプト | `tools/analysis/r003/`（8 本）、`tools/analysis/r004/`（18 本）、`tools/analysis/r006/`（66 本）、`tools/analysis/ghidra/`（1 本） |

## 0.1 再クローン時の復元手順

```text
git clone --depth 1 https://github.com/ps2dev/PS2Recomp.git scratch/vendor/PS2Recomp
git -C scratch/vendor/PS2Recomp fetch --depth 1 origin ccc1655f4fe015b1615eb1a5d63e15acf6d69561
git -C scratch/vendor/PS2Recomp checkout FETCH_HEAD
git -C scratch/vendor/PS2Recomp apply tools/analysis/patches/ps2recomp-scratch-modifications.patch
```

- patch は `scratch/` 内へ適用するもの。本リポジトリの恒久コードとして vendor を変更しない（`docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`）。
- patch に含まれる変更（11 ファイル）: `ps2xIOP/src/emulator/imports/iop_cdvd.cpp`、`ps2xRuntime/CMakeLists.txt`、`ps2xRuntime/include/ps2_log.h`、`ps2xRuntime/include/ps2_runtime.h`、`ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`、`ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp`、`ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp`、`ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp`、`ps2xRuntime/src/lib/gs/ps2_gs_memory.cpp`、`ps2xRuntime/src/lib/ps2_memory.cpp`、`ps2xRuntime/src/lib/ps2_runtime.cpp`。
- 設計判断: `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`（MSVC 互換・実験パッチ）と `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`（callback stack 隔離）。
- 生成物（`ps2_recompiled_functions.cpp`・`register_functions.cpp`）は patch に含まない。§2 で再生成する。
- patch 再生成と往復検証（正典）: `python tools/analysis/ps2recomp_patch_sync.py --vendor scratch/vendor/PS2Recomp --probe scratch/vendor_probe/ps2recomp_base --out tools/analysis/patches/ps2recomp-scratch-modifications.patch --verify-probe scratch/vendor_probe/ps2recomp_base2 --base-sha ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-29 実測 `patch_files=12 / gap_files=0`、2026-12-01 実測 `patch_files=15 / gap_files=0`）。

## 1. 設定・ビルド

```text
cmake -S scratch/vendor/PS2Recomp -B scratch/build/PS2Recomp
cmake --build scratch/build/PS2Recomp --config Release --target ps2_recomp
cmake --build scratch/build/PS2Recomp --config Release --target ps2_analyzer
cmake --build scratch/build/PS2Recomp --config Release --target ps2_runtime
cmake --build scratch/build/PS2Recomp --config Release --target ps2x_tests
cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner
```

- `ps2_runtime` / `ps2x_tests` / `ps2EntryRunner` は MSVC 互換最小パッチが前提（内容: `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`、症状: `docs/ai/known-issues/archive/KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`）。
- `ps2EntryRunner` は `/bigobj` が必要（`ps2xRuntime/CMakeLists.txt`）。
- 許容される既存警告: `LNK4006`（raylib / user32）、`LNK4088`（/FORCE）。

### 1A. PDB 付き Release probe build

```text
pwsh -NoProfile -File tools\analysis\crash\prepare_pdb_release_build.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -ConfigureIfMissing -Build
```

- 用途: crash 調査用の `.exe` / `.pdb` / `.map` を出す。
- 既存 `scratch/build/PS2Recomp` を上書きしないため、build directory は `scratch/build/PS2Recomp_release_pdb` のような別名を使う。
- 期待成果物: `scratch/build/PS2Recomp_release_pdb/ps2xRuntime/Release/ps2EntryRunner.exe`, `.pdb`, `.map`。
- 実行コマンド:
  ```text
  pwsh -NoProfile -File tools\analysis\crash\run_boot_probe.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -Probe before-initialize *> scratch\boot_probe_before_initialize.txt
  pwsh -NoProfile -File tools\analysis\crash\run_boot_probe.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -Probe after-initialize *> scratch\boot_probe_after_initialize.txt
  pwsh -NoProfile -File tools\analysis\crash\run_boot_probe.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -Probe after-loadelf *> scratch\boot_probe_after_loadelf.txt
  pwsh -NoProfile -File tools\analysis\crash\run_boot_probe.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -Probe before-run *> scratch\boot_probe_before_run.txt
  pwsh -NoProfile -File tools\analysis\crash\run_boot_probe.ps1 -BuildDir scratch\build\PS2Recomp_release_pdb -Probe log -StateHash 24000 *> scratch\boot_probe_log.txt
  ```

## 2. 翻訳（L1）

```text
scratch\build\PS2Recomp\ps2xRecomp\Release\ps2_recomp.exe tools\analysis\config\ps2recomp_hokuto.toml
scratch\build\PS2Recomp\ps2xRecomp\Release\ps2_recomp.exe tools\analysis\config\ps2recomp_hokuto_skip2.toml
scratch\build\PS2Recomp\ps2xRecomp\Release\ps2_recomp.exe tools\analysis\config\ps2recomp_analyzer_jump_tables.toml
```

期待結果（2026-11-26 実測）:

| config | decode failures | Unhandled instructions | warnings |
|---|---|---|---|
| `ps2recomp_hokuto.toml` | 0 | 8015 | - |
| `ps2recomp_hokuto_skip.toml` | 0 | 1 | 192 |
| `ps2recomp_hokuto_skip2.toml` | 0 | 0 | 192（errors 0） |
| `ps2recomp_analyzer_skip.toml` | 0 | 0 | 186 |
| `ps2recomp_analyzer_jump_tables.toml` | 0 | 0 | 186 |

- 生成 C++ の置き場: `scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp`、`scratch/ps2recomp_out_analyzer_jump_tables/`。git 管理外。
- 残課題: `unresolved JR/JALR` 192 件の正規化（`jump_tables` / `entry_points` / `patches`）。pad / stub の誤分類は `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`。

## 3. analyzer（SCE symbol 解決）

```text
scratch\build\PS2Recomp\ps2xAnalyzer\Release\ps2_analyzer.exe scratch/extracted/SLPM_666.60 tools\analysis\config\ps2recomp_analyzer.toml
```

期待結果: SCE SDK symbol match 423 件、rename 292 件、added 131 件。entry `_start`（`0x100008`）、entry call `_InitSys`（`0x1001e8`）。

## 4. L2 意味論テスト

```text
cd scratch/vendor/PS2Recomp
..\..\build\PS2Recomp\ps2xTest\Release\ps2x_tests.exe
```

期待結果: Total 523 / Passed 523 / Failed 0。**cwd を `scratch/vendor/PS2Recomp` に置くこと**（他の cwd ではデータ解決できない）。

## 5. L3 boot 実行（runner）

```text
& "scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60" *> "scratch\ps2EntryRunner_run<NN>_<slug>.txt"
```

- 起動・監視規則は `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。
- 到達済み状態（2026-11-26）: ELF load、entry `0x100008` 実行、IOP `module.pak` 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` / `\DATA\HK_B.BIN;1` 検索成功、IRX 11 本 load、`sceSifSetDma:DESC` の src/size が module.pak ELF offset と一致。
- 実験パッチ（`CD.cpp` の invalid 0xFF path 置換、`iop_cdvd.cpp` の `cdvdman:84` host file search）が前提。
- 停止点: `sub_001CDD40` から抜けない（heap 確保失敗）。詳細は `docs/ai/reference/guest-heap-allocator-layout.md` と `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`。
- callback stack 隔離実験の env: `PS2X_CALLBACK_STACK_DIAG=1`（判断: `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`）。

## 6. 恒久化しているもの / していないもの

| 恒久（git 追跡） | 一時（git 外・再生成前提） |
|---|---|
| `tools/analysis/config/*.toml`（解析設定 7 本） | `scratch/` 全体の生成物・ログ |
| `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（vendor 変更の patch レコード） | `scratch/vendor/PS2Recomp` の適用状態（再クローン時は §0.1 で再適用） |
| `tools/analysis/*.py`（恒久スクリプト 10 本） | `docs/ai/tmp/`（7 日で削除） |
| `tools/analysis/r003/`（8）・`r004/`（18）・`r006/`（66）・`ghidra/`（1）のタスク別スクリプト | |
| patch・実験パッチの設計判断（`docs/ai/decisions/`） | |

`scratch/vendor/PS2Recomp` を作り直した場合、§0.1 の patch を再適用しないと `ps2_runtime` / `ps2x_tests` / `ps2EntryRunner` はビルドできない。診断観測コード（`ps2_runtime.cpp` の `dispatchGuestBranch` 内）も同じ patch に含まれる。診断の追加手順は `docs/ai/reference/guest-heap-allocator-layout.md` §7。

## 関連

- `docs/RECOMPATIBILITY.md`（適合性評価と SHA 固定状況）
- `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」
- `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`
- `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`

# PS2Recomp 調査用クローンへの MSVC 互換最小パッチ

**Date**: 2026-11-26
**Status**: 採用
**Related**: `docs/ai/known-issues/KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`

## 決定

PS2Recomp の L2/L3 検証を進めるため、`scratch/vendor/PS2Recomp` の調査用クローンに最小限の MSVC 互換パッチを適用する。本リポジトリの恒久コードには含めず、`scratch/` 内の調査環境として扱う。

## 適用内容

- `ps2xRuntime/src/lib/gs/ps2_gs_memory.cpp`: `__attribute__((flatten))` を `inline` に変更。
- `ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp`: `__attribute__((always_inline)) inline` を `__forceinline` に変更。
- `ps2xRuntime/CMakeLists.txt`: `ps2EntryRunner` の MSVC compile options に `/bigobj` を追加。
- PS2Recomp 生成物を `ps2xRuntime/include/ps2_recompiled_functions.h`、`ps2xRuntime/include/ps2_recompiled_stubs.h`、`ps2xRuntime/src/runner/ps2_recompiled_functions.cpp`、`ps2xRuntime/src/runner/register_functions.cpp` に配置して `ps2EntryRunner` をビルド。
- 実験パッチとして `ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp` に invalid 0xFF guest path の hex log と `\DATA\HK_B.BIN;1` への暫定置換を追加。
- 実験パッチとして `ps2xIOP/src/emulator/imports/iop_cdvd.cpp` に `cdvdman:84`（`sceCdLayerSearchFile`）の host file search 対応を追加。

## 根拠

- 未パッチでは `ps2_runtime` / `ps2x_tests` / `ps2EntryRunner` が MSVC でビルドできなかった。
- パッチ後は `ps2_runtime.lib`、`ps2x_tests.exe`、`ps2EntryRunner.exe` が生成できた。
- `ps2x_tests` は cwd を `scratch/vendor/PS2Recomp` に置いた実行で 523/523 合格。
- `ps2EntryRunner.exe` は本 ELF を load し、entry `0x100008` 実行、IOP module.pak 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` 検索成功まで到達した。

## 影響

- L2 意味論テストは PS2Recomp 同梱テスト範囲で合格。本タイトル固有の命令意味検証は追加テストが必要。
- L3 は boot 到達まで成功。実験パッチ後は tick 130 まで frame upload 継続し、pc=0x6 直接分岐で停止。対戦画面到達・PCSX2 フレーム比較は未達。
- 恒久実装では vendor 直編集を前提にせず、upstream 差分または本プロジェクト側のビルド設定として再現性を確保する。

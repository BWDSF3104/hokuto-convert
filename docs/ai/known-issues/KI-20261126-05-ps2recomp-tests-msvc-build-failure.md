# KI-20261126-05: PS2Recomp ps2x_tests の MSVC ビルド失敗

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`

## 症状

`cmake --build scratch/build/PS2Recomp --config Release --target ps2x_tests` と `cmake --build scratch/build/PS2Recomp --config Release --target ps2_runtime` が `ps2_runtime` の `gs_cpu_backend.cpp` / `ps2_gs_memory.cpp` で失敗した。

主なエラー:

- `always_inline`: 定義されていない識別子
- `__attribute__` が `int` として解釈され再定義エラー
- `GSCpuBackend::PixelPipeline` が未定義型として多数参照される
- `ps2_gs_memory.cpp` で `FetchTexel` / `FetchQuad` の関数テンプレート呼び出しが MSVC で解釈できない
- 最終的に 100 エラー超でコンパイル中断

## 再現コマンド

```powershell
cmake --build scratch/build/PS2Recomp --config Release --target ps2x_tests
cmake --build scratch/build/PS2Recomp --config Release --target ps2_runtime
```

## 環境

- Visual Studio 2022 BuildTools
- MSVC 19.44.35230.0
- Windows SDK 10.0.26100.0
- CMake 4.4
- PS2Recomp clone SHA: `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`

## 影響

- `ps2_recomp.exe` のビルドと本 ELF の L1 解析は成功した。
- `ps2x_tests` による L2 意味論テストは未実施。
- `ps2_runtime` ターゲットも同じ MSVC 互換問題でビルド失敗し、`ps2xRuntime` 起動・L3 実行検証はブロック中。

## 暫定方針

- 本プロジェクトではまず `ps2_recomp` の L1 結果を優先する。
- L2 が必要になったら、MSVC 互換の修正パッチ作成、Clang 環境の導入、または PS2Recomp 側の修正版取得を検討する。
- 修正する場合は `scratch/vendor/PS2Recomp` 直編集ではなく、upstream 差分として扱い、適用差分を記録する。

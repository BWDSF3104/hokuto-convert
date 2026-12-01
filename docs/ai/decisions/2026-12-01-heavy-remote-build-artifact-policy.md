# 重量級 build の remote 投入と local 用成果物取得方針

**Date**: 2026-12-01
**Status**: 採用

## ユーザー指示
- 重量級のビルドは FPS 側に限らず remote に投げることを許可する。
- local 側では軽いビルド・runner 実行を可能にするため、remote から取得すべき成果物を精査する。

## 基本方針
- local 側:
  - candidate loop の lightweight runner 実行。
  - 変更が小さい場合の fast incremental build。
  - 画面確認・local dispatch/crash 解析。
- remote `.114` 側:
  - full configure + full build。
  - `/GL /LTCG /DEBUG:FULL /MAP` 系の重い profile。
  - giant translation unit、unity build、Review 系ビルドなど local で重いビルド。
  - FPS gate 以外の重量級 build も可。

## 取得すべき成果物
### Local runner に必須
- `scratch/build/<buildDir>/ps2xRuntime/Release/ps2EntryRunner.exe`
- 同じ `ps2xRuntime/Release` 内の実行時 DLL
  - 例: `SDL2.dll`, `avcodec-61.dll`, `avformat-61.dll`, `swresample-5.dll`, `swscale-8.dll`, `zlib1.dll`, `libwebp*.dll`, `OpenEXR*.dll`, `jxl*.dll`, `brotli*.dll`, `freetype.dll`, `harfbuzz.dll` 等。
  - remote profile の `artifacts` に exe だけを指定しても、local で runner を動かすには DLL も必要。
  - 当面は remote build 完了後、remote `ps2xRuntime/Release` ディレクトリを local 側へ mirror する運用を推奨。

### 解析に必要な成果物
- `ps2EntryRunner.map`
  - native crash 解析、RIP と guest PC の対応、関数境界確認に使う。
- `run.log`
  - perf / state hash / r004 diag / heap summary などの実行証跡。
- `build.log`
  - remote job の build 完了・警告・link/codegen 段階確認に使う。remote UNC から読む。

### 条件付きで取得
- `ps2EntryRunner.pdb`
  - WinDbg / native stack / crash 解析が必要なときだけ取得する。
  - 通常 candidate loop runner だけなら必須ではない。
- `.lib` 中間物
  - 例: `ps2_runtime.lib`, `imgui.lib`, `rlImGui.lib`。
  - local で再 link する予定がない限り基本は不要。

## 取得だけではビルド負荷を確実に下げないもの
- remote の object cache, CMake cache, vcxproj, `_deps`, unity build intermediate を local へコピーしても、local incremental build が確実に軽量になる保証はない。
  - remote path `C:\Build\HokutoConvert` と local path `S:\Documents\Kilo_Commons\HokutoConvert` が違う。
  - MSVC cache / PCH / unity object metadata が invalid 化しやすい。
  - 従って object cache 移植は補助であり、正典として local fast build tree を保つ。

## 現在 profiles に対する評価
- `fps-pdb-vendor-fps-*` profiles は exe / map / pdb を artifacts に含み、remote run 系では十分。
- `review-ghidra-rebuild-build` は artifacts が exe だけ。
  - Review remote build 完了後、local runner 用には `ps2xRuntime/Release` の DLL mirror が必要。
  - crash 解析が必要なら map / pdb も追加取得する。

## 当面の運用
1. 重量級 build が必要な場合は remote profile で投入する。
2. remote done 後は poller が profile artifacts をコピーする。
3. local runner に exe だけでは足りない場合、remote `ps2xRuntime/Release` を local へ mirror する。
4. local build を轻量に保つため、full LTCG/PDB/map build は local で毎回走らせない。
5. local candidate apply による small incremental build が必要なら、local fast build tree を使う。

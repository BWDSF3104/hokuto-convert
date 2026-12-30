# 生成ファイル分割の調査（2026-12-31・設計のみ・実装可否の判断材料）

**Date**: 2026-12-31

## 現状

- `ps2_recompiled_functions_part_*.cpp` は 17 個、part_000〜015 は各約 6.0〜6.2 MB、part_012 は 4.8 MB、part_016 は 0.84 MB。合計約 100 MB。
- 各 part は preamble + 関数境界単位の `void sub_0x...` 群で構成される。
- `CMakeLists.txt` は `file(GLOB RUNNER_GENERATED_SRC_FILES CONFIGURE_DEPENDS .../generated/*.cpp)` で拾うため、新規ファイルは reconfigure で自動採用される。
- 分割基盤は既存: `tools/analysis/split_parts.py`（combined → template 範囲で part 分割）、`genproof_*_split` / `split_test_out` の実績あり。

## 設計（更なる細分化）

- 対象: 6 MB の part を関数境界で 2〜3 MB 程度に再分割する。
- 機械的には split_parts.py の template 範囲を細分化するだけで可能。関数境界を跨がないため内容は不変。
- 影響範囲: (1) `prelaunch_check.ps1` の live-origin check 7（17 parts + 2 files の照合）がファイル集合の変更で壊れるため更新が必要。(2) vendor/new-ggpo の live import との整合（生成物は generator が発行する前提）。(3) build dir の GLOB は reconfigure で追従。

## 効果見込み

- ビルド時間: 現状 17 TU で `--parallel 8` は既に飽和しているため、細分化によるコンパイル並列度の改善は限定的。単一 part のコンパイルは約 57s（`2026-12-31-build-time-breakdown-measure.md`）で、総コンパイル量は不変。
- 文脈急増への効果: 6 MB ファイルの編集・検索・diff が重い問題は実在する。細分化は編集単位の軽量化に効くが、生成物の再生成・照合コストが増える。
- generator 全面着手の後回し（台帳 #1）とは切り分ける: 本調査は generator の発行範囲を変えない「分割粒度」の設計であり、pilot 全面とは別問題。

## 判定材料

- 実装可否: 機械的には可能だが、live-origin check 7 と generator template の変更を伴うため「判断不要範囲」ではない。判断材料として記録し、実装はしない。
- 再開トリガー: 6 MB ファイルの編集・検索が実害として観測された場合、または build 並列度の定量化で効果が示された場合。

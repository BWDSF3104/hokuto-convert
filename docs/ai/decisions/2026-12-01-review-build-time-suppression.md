# Decision: Review build時間はsplit groupingとregister一元化で抑える

**Date**: 2026-12-01
**Status**: 有効
**Supersedes**: なし。Review Stage3以降の Review build 時間を抑える運用を追加する。

## 背景

Review Ghidra 境界再コンパイルの split 出力は `scratch/recomp_ghidra_map_out_review_split/` に 1 関数 1 cpp を生成する。Review vendor へコピーした結果、`scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated` が 7022 cpp 相当になり、初回 Review runner build は `2026/12/01 09:48:34` 開始後も `10:29` 時点で約 `2278/7022` cpp しか経過していない。

現行 CMake は `PS2X_ENABLE_RUNNER_UNITY_BUILD=ON` でも generated cpp へ `SKIP_UNITY_BUILD_INCLUSION TRUE` を付与するため、Review では generated 1 関数ずつが個別 translation unit になる。既存 crash 側は `ps2_recompiled_functions_part_*.cpp` の約 17 parts に統合済みで、增量 build と audit が速い。

また Review vendor には次が同時に存在する。

- `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp`
- `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/register_functions.cpp`

MSBuild は `MSB8027` で同じ出力名Warnings を出しており、Review build 時間と成果物正確性の両方に将来リスクがある。

## 決定

1. 現行 `review_ghidra_map_runner_build_1` は止めない。完了または失敗確認まで status/log/exe metadata だけを観察する。
2. Review build 時間抑制の第一案は、Review split 出力を既存 crash 側と同じ `ps2_recompiled_functions_part_*.cpp` へ grouped する。
3. grouped 生成と Review vendor への置換は正典 scratch 用 pipeline script を使う。
   - grouping: `tools/r004/pipeline/r004_group_review_split_functions.py`
   - vendor_review への適用: `tools/r004/pipeline/r004_apply_grouped_review_generated.py`
4. Review register は既存 pipeline と同じ `src/runner/register_functions.cpp` を単一正典 compile unit にする。Review では重複する `generated/register_functions.cpp` を compile 対象から外す。置換 script は `generated/register_functions.cpp` を backup へ退避する。
5. grouped を Review vendor へ適用するのは、次の条件を満たす場合だけ。
   - 現行 Review build が完了または失敗して状態が確定している。
   - 実行中の build tree / vendor_review 生成物を壊さない。
   - grouped 適用後の build が成功する。
   - state compare / heap margin / screen observation gate が劣化しない。
6. grouping で足りない場合だけ、Review vendor 側 CMake で generated parts への unity inclusion を個別に試す。既定では split per-function 状態のまま unity inclusion を有効化しない。
7. FPS remote build 側へこの grouping 運用を混入しない。

## 将来の手順案

```text
python tools/r004/pipeline/r004_group_review_split_functions.py --input scratch/recomp_ghidra_map_out_review_split --output scratch/recomp_ghidra_map_out_review_split_grouped --max-bytes 6000000
python tools/r004/pipeline/r004_group_review_split_functions.py --input scratch/recomp_ghidra_map_out_review_split --output scratch/recomp_ghidra_map_out_review_split_grouped --max-bytes 6000000 --apply
python tools/r004/pipeline/r004_apply_grouped_review_generated.py --grouped-dir scratch/recomp_ghidra_map_out_review_split_grouped
python tools/r004/pipeline/r004_apply_grouped_review_generated.py --grouped-dir scratch/recomp_ghidra_map_out_review_split_grouped --apply
```

grouping の `--apply` は出力先を `scratch/recomp_ghidra_map_out_review_split_grouped/` に限定する。Review vendor への実際の置換は、apply script の dry-run 後、レビュー完了ゲートと実行中 build 非干渉を確認してから行う。

## 検証状態

- `python -m py_compile tools/r004/pipeline/r004_group_review_split_functions.py`: PASS
- `python tools/r004/pipeline/r004_group_review_split_functions.py --help`: PASS
- 小規模 sample grouping dry/apply: `scratch/review_group_test/` で PASS
- `python tools/r004/pipeline/r004_apply_grouped_review_generated.py --help`: PASS
- 小規模 sample apply dry/apply: `scratch/apply_test/` で PASS。old `FUN_*.cpp`, old generated part, duplicate generated register が backup へ移動し、grouped part だけが残ることを確認。
- 実 Review split output への dry-run: 未実施。現行 Review build 完了後に実施する。

## 関連

- `docs/ai/decisions/2026-12-01-review-base-from-crash-vendor.md`
- `docs/ai/decisions/2026-11-30-candidate-build-dual-track.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
- `docs/ai/tasks/2026-11-30-parallel-crash-safe-investigation.md`

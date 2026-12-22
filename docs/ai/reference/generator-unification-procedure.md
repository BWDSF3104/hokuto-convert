# generator 一本化の手順（§6.107 ③・2026-12-22）

目的: HEAD generator の出力 + ポスト生成 transform 群を 1 本の生成パイプラインに統合し、既定生成物 `d3641cfe`（17 parts・Phase 3 direct call notiming + selective noinline + strip_label_hit part_013）の再現性を確保する。既定生成物の切替はレジスタ保持実装と同時に行う。

## 前提差分（HEAD 再生成物 vs `d3641cfe`・§6.103）

- noinline 判定: HEAD は `opcode == OPCODE_COP1` のみ（1,482 件）→ 一本化では FP マーカー判定（1,767 件・`d3641cfe` と一致）に変更する。判定の正典は `strip_noinline_nonfp.py` が残す集合。
- `FunctionGuard`（ETW phase 2）: HEAD 再生成物 5,574 件 vs `d3641cfe` 0 件。ETW は既定 OFF で guard は inert なため、一本化生成物に残してよい（差分として明記する）。
- `eeCheckpointDue(8u)` 挿入: HEAD 37,828 件 vs `d3641cfe` 37,096 件。差は direct call 変換の網羅範囲差。静的検証で件数を記録し、決定論ゲートで担保する。
- direct blocks: HEAD 再生成物 35,413 件 vs `d3641cfe` 34,807 件（同上）。

## 手順（脚本化）

0. **等価性差分ゲート（切替前・必須）**: `python tools/analysis/generated_equiv_gate.py <new_dir> <baseline_dir>`（`docs/ai/reference/generated-switch-gate.md`）。説明できない差分が 1 件でもあれば次工程へ進まない。
1. **生成**: `docs/ai/tmp/genproof_run_multi.ps1`（skip2 config・VS bundled CMake 3.31・Ninja + `vcvars64.bat`・`-DFMT_UNICODE=OFF`・build-dir のみ toml11 `/utf-8` パッチ `docs/ai/tmp/patch_toml11_utf8.py`）で combined `ps2_recompiled_functions.cpp` を生成する。
2. **分割**: `python docs/ai/tmp/split_parts.py <combined.cpp> <template_parts_dir> <out_dir>` で 17 parts 化。template は現行 `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated`（47 件の手書き stub 置換を template から carry over する）。
3. **ポスト生成 transform**（現行パイプラインと同順序）: `apply_direct_call_transform_notiming.py` → `apply_noinline.py` → `strip_noinline_nonfp.py` → `strip_label_hit.py`（part_013 のみ）。
4. **静的検証**: `python docs/ai/tmp/gen_unify_verify.py <out_dir>`（下記）。noinline 1,767・plain_with_fp 287・direct blocks 件数・`FunctionGuard` 件数・`eeCheckpointDue` 件数を出力し、`d3641cfe` との非空白 diff を whitespace-only に限定して確認する。
5. **変換 precheck**（対象 part ごとに必須・`docs/ai/rules/transform-precheck-rule.md`）: `transform_precheck.py` → `smoke_compile_part.ps1`。
6. **dev precheck**（`ninja_main_dev_noltcg.ps1 -Mode build` via `background_build.ps1`）→ .114 judge ビルド → 同レシピ決定論ゲート（seat 間 mismatch=0）＋ step p50/p95 比較（基準 `d3641cfe`）。

## 既定切替の条件

- 上記 6 段すべて PASS し、step p50 が `d3641cfe`（7,078/7,086µs）に対して悪化しないこと。
- レジスタ保持 stage 1（`sub_00261470` shadow）の変換を一本化パイプラインに取り込むタイミングで切替える（保持変換はポスト生成 transform として `apply_gpr_shadow.py` を追加する形で統合する）。
- 悪化時は `d3641cfe` の transform パイプライン（`scratch/genproof_parts_prephase3` 起点）に退避する。

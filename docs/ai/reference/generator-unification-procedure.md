# generator 一本化の手順（§6.107 ③・2026-12-22）

目的: HEAD generator の出力 + ポスト生成 transform 群を 1 本の生成パイプラインに統合し、既定生成物 `d3641cfe`（17 parts・Phase 3 direct call notiming + selective noinline + strip_label_hit part_013）の再現性を確保する。既定生成物の切替はレジスタ保持実装と同時に行う。

## 前提差分（HEAD 再生成物 vs `d3641cfe`・§6.103）

- noinline 判定: HEAD は `opcode == OPCODE_COP1` のみ（1,482 件）→ 一本化では FP マーカー判定（1,767 件・`d3641cfe` と一致）に変更する。判定の正典は `strip_noinline_nonfp.py` が残す集合。
- `FunctionGuard`（ETW phase 2）: HEAD 再生成物 5,574 件 vs `d3641cfe` 0 件。ETW は既定 OFF で guard は inert なため、一本化生成物に残してよい（差分として明記する）。
- `eeCheckpointDue(8u)` 挿入: HEAD 37,828 件 vs `d3641cfe` 37,096 件。差は direct call 変換の網羅範囲差。静的検証で件数を記録し、決定論ゲートで担保する。
- direct blocks: HEAD 再生成物 35,413 件 vs `d3641cfe` 34,807 件（同上）。

## 手順（脚本化・投入順序は `docs/ai/reference/generated-switch-gate.md` に従う）

0. **検証範囲の導出**（必須・`docs/ai/reference/change-verification-scope-rule.md`）: 変更面を列挙し、各項目に検証手段を対応付ける。検証手段のない項目は切替前に手段を作るか、未検証として明記してユーザー判断を仰ぐ。
1. **生成**: `docs/ai/tmp/genproof_run_multi.ps1`（skip2 config・VS bundled CMake 3.31・Ninja + `vcvars64.bat`・`-DFMT_UNICODE=OFF`・build-dir のみ toml11 `/utf-8` パッチ `docs/ai/tmp/patch_toml11_utf8.py`）で combined `ps2_recompiled_functions.cpp` を生成する。
2. **分割＋スタブオーバーレイ**: `python tools/analysis/split_parts.py <combined.cpp> <template_parts_dir> <out_dir>` で 17 parts 化（テスト: `python -m pytest tools/analysis/tests/test_split_parts.py`）。template は現行 `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated`。template ボディに `ps2_stubs::` があれば combined に関係なく template ボディを採用する（§6.116 のスタブ差分 100 件の恒久対策・`unify-fix-design.md`）。
3. **ポスト生成 transform**: `strip_dc_timing.py` → `strip_etw_guard.py`（現行パイプラインの direct call 変換は生成器内製化済みのため不要）→ `apply_entry_case_augment.py <out_dir> <template_dir>`（再エントリ case の union＋ラベル挿入）→ `apply_gpr_shadow.py`（`sub_00261470` 保持変換・part_012）。
4. **等価性差分ゲート**（切替前・必須）: `python tools/analysis/generated_equiv_gate.py <out_dir> <baseline_dir>`。関数集合・スタブ集合・case 充足・noinline を hard gate し、count ドリフトは `--allow-count-drift "<理由>"` の明示が必要。説明できない差分が 1 件でもあれば次工程へ進まない。補助: `gen_unify_verify.py <out_dir> <template_dir>`。
5. **変換 precheck**（対象 part ごとに必須・`docs/ai/rules/transform-precheck-rule.md`）: `transform_precheck.py` → `smoke_compile_part.ps1`。
6. **dev precheck**（`ninja_main_dev_noltcg.ps1 -Mode build` via `background_build.ps1`）→ .114 judge ビルド（manifest 実確認）。
7. **harness ゲート**: `rb-harness-114`（delta）＋ `rb-harness-full-114`（full）。
8. **battle 成立ゲート**: 2-seat verify → `verify_battle_established.py`（`inBattle=1`・step/save/load n>0・checksum >0）。
9. **決定論＋性能**: `checksum_seat_compare.py`（seat 間 mismatch=0）＋ 同レシピ step p50/p95 比較（基準 `d3641cfe` 7,078/7,086µs）。

## 既定切替の条件

- 上記 0〜9 すべて PASS し、step p50 が `d3641cfe` に対して悪化しないこと。
- レジスタ保持 stage 1（`sub_00261470` shadow）の変換を一本化パイプラインに取り込むタイミングで切替える（保持変換はポスト生成 transform として `apply_gpr_shadow.py` を追加する形で統合する）。
- 悪化時は `d3641cfe` の transform パイプライン（`scratch/genproof_parts_prephase3` 起点）に退避する。
- 既定化は都度ユーザー判断。

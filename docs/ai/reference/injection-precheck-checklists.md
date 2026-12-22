# 投入直前チェックリスト（2026-12-23・優先順位表の各候補）

最終確認（2026-12-23・追加分2）: 候補 9 件すべてに「現行 live からの再構築」義務と停止条件（共通チェックの FAIL 取り消し・インライン化 1 件目の効果確認・pc-shadow pilot の停止条件・前候補 PASS 前提）が記載されていることを突合済み。stage 2 次点・予備・インライン化・pc-shadow は生成物変換のため再構築が必須で、scheduler delta・load probe はソース変更のためアンカー再確認が必須。

優先順位は `depth-residual-candidate-priority.md`（1: `sub_00239440`・2: `sub_001F7AD0`・3: インライン化 1 件目・4: pc-shadow pilot・5: インライン化 2 件目以降・6: pc-shadow 次点・7: stage 2 予備・8: scheduler delta・9: load 診断 probe）。共通ルール: 長時間コマンドは `background_build.ps1 start`／`background_build_remote.ps1 -Detached` のみ・同期待ちしない・計測 run 中は計測に触れない・生成物変更は 1 part のみ・投入前に退避し mtime を更新する。

## 共通チェック（全候補）

- [ ] 前候補の判定が記録済み（task ファイル §6.17x・commit+push）。
- [ ] nested repo が clean（`git -C scratch/vendor_unified/PS2Recomp status --short` は `ps2xRuntime/third_party/` のみ）。
- [ ] live aggregate を `compute_aggregate.py` で記録（投入前の基準値）。
- [ ] staging を現行 live から再構築し、差分が対象関数／呼び出し元 1 件のみであることを `diff_inline_staging.py` で確認。
- [ ] 投入前に現行 live part を `docs/ai/tmp/live_backup_<tag>_part_<NNN>.cpp` へ退避。
- [ ] コピー後に mtime を更新（`Copy-Item` の mtime 維持で ninja が再コンパイルをスキップする罠回避）。
- [ ] コピー後に `compute_aggregate.py` で投入後 aggregate を記録し、staging の aggregate と一致を確認。
- [ ] `smoke_compile_part.ps1 -Part <NNN>` PASS（実再コンパイル確認）。
- [ ] dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`・`background_build.ps1 start`）PASS。
- [ ] force-rebuild（`force-rebuild-part0NN-114`）→ judge（`unified-release-ltcg-judge-114`）→ manifest（vendor/generated/flagcheck・exe 更新日時/サイズ）確認。
- [ ] harness delta（`rb-harness-114`）→ full（`rb-harness-full-114`）: exit 0・1200 frames・`first_mismatch_frame=-1`・`load_failed=false`・全 depth サンプリング。
- [ ] 2-seat verify（投入版 GeneratedHash を渡すラッパー）→ battle 成立・決定論 mismatch=0／3,002 frames・step p50/p95 をベースライン（harness burst が権威）と比較。
- [ ] 判定結果を task ファイルに記録し commit+push。FAIL は各候補の取り消し手順で復旧してから次へ。

## 1. stage 2 `sub_00239440`（part_010）

- [ ] staging: `staging_239440_next`（aggregate `571073bd…`）→ `build_stage2_staging_from_live.ps1` で再構築。
- [ ] `stage2_preconvert_check.ps1` PASS（spill audit violations=0・transform precheck・等価性ゲート drift 0）。
- [ ] force-rebuild-part010-114・verify ラッパー `stage2_239440_verify_114.ps1`（`GeneratedHash` 必須）・分岐: `stage2-239440-verdict-branch.md`。

## 2. stage 2 `sub_001F7AD0`（part_008）

- [ ] staging: `staging_1f7ad0_next`（aggregate `0f5259aa…` は `sub_00239440` 採用前の値。採用後の場合は再構築して aggregate を再算出）。
- [ ] `stage2_preconvert_check.ps1` PASS。force-rebuild-part008-114。
- [ ] verify ラッパーは投入時に `stage2_239440_verify_114.ps1` を複製して作成・.114 配置・SHA256 照合。

## 3. インライン化 1 件目 `sub_0020D340` → `sub_001EA620`（part_007）

- [ ] staging: `staging_inline_20d340_current`（aggregate `3bfc842d…`・投入済み・judge 進行中）→ 投入直前は現行 live から再構築（`build_inline_20d340_from_live.ps1`・`transform_precheck.py`・`generated_equiv_gate.py`（direct_calls −1 明示））。旧 `staging_inline_20d340` は廃止扱い。
- [ ] force-rebuild-part007-114。verify は `unify_verify_114.ps1` に投入版 VendorPrefix/GeneratedHash/Tag を渡す。
- [ ] **停止条件**: 1 件目で step 効果が確認できなければ残り 7 件は投入しない（`inline-injection-plan.md`）。

## 4. pc-shadow pilot `sub_002ACB20`（part_015）

- [ ] staging: `build_pcshadow_staging_next.ps1` で現行 live から再構築 → `transform_precheck.py` PASS・`generated_equiv_gate.py` PASS（全指標 drift 0）。
- [ ] force-rebuild-part015-114（投入時に profile を追加・push）。
- [ ] **停止条件**: pilot で harness FAIL・step 悪化なら pc-shadow 群を停止。

## 5. インライン化 2 件目以降（7 件・sites 降順）

- [ ] 各件を `build_inline_stagings_from_live.ps1` で現行 live から再構築（staging 一覧は `inline-injection-plan.md`）。
- [ ] force-rebuild: part_001（4 件）・part_000（1 件）・part_002（2 件）。
- [ ] 1 件目 PASS が前提・1 件ずつ判定。

## 6. pc-shadow 次点（`1d64b0`/`1e5ac0`/`15db10`/`1faff0`）

- [ ] 各件を `build_pcshadow_staging_next.ps1` で現行 live から再構築（staging 一覧・静的消去数は `gpr-pc-shadow-design.md`）。
- [ ] force-rebuild: part_007（2 件）・part_003（1 件）・part_008（1 件、投入時に profile を追加・push）。
- [ ] pilot PASS が前提。`sub_0015DB10` は sync 比率 44.3% で最後寄り。

## 7. stage 2 予備（`sub_001E3480` part_007・`sub_002920A0` part_014）

- [ ] staging: `staging_1e3480_current`（`6af11d09…`）／`staging_2920a0_current`（`26b2b0f2…`）は現行 live（`3bfc842d…`）から再構築・preconvert PASS 済み。投入直前は現行 live から再構築してゲートを再実行。旧 `*_next` staging は廃止扱い。
- [ ] force-rebuild-part007-114／part014-114・verify ラッパー `stage2_1e3480_verify_114.ps1`／`stage2_2920a0_verify_114.ps1`（`GeneratedHash` 必須・.114 配置済み）。
- [ ] 効果はほぼ無い見込み。余力がある場合のみ。

## 8. scheduler delta（生成物不変・ps2xRuntime 4 ファイル）

- [ ] `check_scheduler_delta_anchors.py` → `ANCHOR_CHECK_PASS`（投入時点の nested HEAD で再確認）。
- [ ] `apply_scheduler_delta.py` → `scheduler_delta_precheck.ps1 -ExpectedAggregate <現行>`（生成物不変＋4 ファイル限定）。
- [ ] nested commit → dev precheck → judge → `sched-delta-harness-114`（ON）→ `sched-delta-harness-full-114`（ON）→ OFF harness → 2-seat verify → `save-breakdown-114`（ON）で scheduler us/save の改善を確認。改善不能なら不採用（合格基準 (d)）。

## 9. load 診断 probe（生成物不変・`ps2_runtime.cpp` のみ）

- [ ] `check_load_base_diff_probe_anchor.py` → `LOAD_BASE_DIFF_PROBE_ANCHOR_PASS`。
- [ ] `apply_load_base_diff_probe.py` → `git diff --name-only HEAD` で `ps2_runtime.cpp` のみを確認 → nested commit → dev precheck → judge。
- [ ] `load-base-diff-probe-114`（env `PS2X_LOAD_BASE_DIFF_PROBE=1`・probe 行 ≥30/seat・summary 集計）。結果は `load-probe-result-branches.md` の分岐で処理。
- [ ] probe は read-only のため決定論は probe 不在時の同レシピ verify で担保する。

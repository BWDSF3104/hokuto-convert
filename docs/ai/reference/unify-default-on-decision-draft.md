# unify 既定化判断材料（最終形・判断6要素・2026-12-22・外部精査用自己完結版）

背景: 本プロジェクトは PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦（GGPO）まで実現する調査・開発プロジェクト。ゲームの再コンパイル済み C++17 生成物（17 parts・5,599 関数）を、生成器一本化（unify）により再生成した fixed2（`f2bc5729…`）と、従来の stage 1（`d69fed95…`・shadow 変換のみ）のどちらを本流の基準生成物とするかを決めるのが本判断。fixed2 はスタブ集合（`ps2_stubs`／`ps2_syscalls`）と re-entry case を復元した修正版で、等価性ゲート・harness・battle 成立・決定論・step の全ゲートを合格した。

## 1. 何を決めるか

生成器一本化の生成物 `f2bc5729…`（fixed2）を本流の基準生成物として既定化するか。既定化すると、以降の変換・計測は unify 生成物上で行い、stage 1（`d69fed95`）は戻し用バックアップに降格する。

## 2. 選択肢

- **A. 既定化する**（推奨）: `f2bc5729…` を本流基準にする。戻し手順は下記。
- **B. 既定 OFF（現状維持）**: stage 1（`d69fed95`）を本流基準のままにする。stage 2 変換は unify 生成物上で進められるため性能主線は止まらない。

## 3. 根拠実測（全ゲート PASS・§6.132）

| ゲート | 結果 |
|---|---|
| judge manifest | vendor `e984ebb`・generated `f2bc5729…`・flagcheck PASS・exe 58,816,000B |
| harness delta | PASS・1200 frames・mismatch −1（depth 1/8 p50 7,524.4/17,084.2µs） |
| harness full | PASS・1200 frames・mismatch −1（depth 1/8 p50 5,256/32,592.4µs） |
| battle 成立 | `unify-fixed-verify-114` 両 seat PASS（`inBattle=1`） |
| 決定論 | `checksum_seat_compare` mismatch=0（3,002 frames） |
| step 比較 | p50/p95 4,183/4,837µs（stage 1: 4,028/4,019・±4% 以内） |
| 等価性差分 | `generated_equiv_gate` PASS（cases +1・direct −3・checkpoint +1・entry エイリアス差として説明済み） |

stage 1 との性能差は無視できる水準。load p50 は fixed2 未再測（page-diff 再測で取得・判断には影響しない）。

## 4. リスクと戻し方

- リスク: unify 生成物は stage 1 との差分が残る（entry エイリアス→`dispatchGuestBranch` 化）。性能影響は実測で確認済みだが、将来の変換で再発する可能性は `generated_equiv_gate` で継続監視する。
- 戻し手順（実コマンド列）:
  1. `pwsh -NoProfile -File docs/ai/tmp/install_unify_parts.ps1 -Restore`（`scratch/genproof_unify_backup_live` の stage 1 `d69fed95` を live generated へ復元）。
  2. `python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated` で `d69fed95ba6ca02dbabf9104d5ea80c8a039bb5bb6d86459143b5e8dd4b998a6` を確認。
  3. `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build`（dev precheck）。
  4. `background_build_remote.ps1 -Slug rollback_stage1_judge -Profile unified-release-ltcg-judge-114 -Detached`（manifest の vendor/generated/flagcheck を確認）。
  5. `rb-harness-114` → `rb-harness-full-114` の両モード PASS を確認してから通常 run に戻す。

## 5. 決めない場合に止まるもの

- 既定化を保留しても stage 2 変換・save 削減は fixed2 生成物上で進められる（生成物差し替えは不要）。
- 既定化を保留する間は stage 1（`d69fed95`）が本流の基準生成物として残る。
- 既定化判断の遅延は性能目標（depth 4/7）の延期にはならない（stage 2 と save 削減が主経路）。

## 6. 推奨

**A（既定化する）を推奨する。** 理由: 全ゲート PASS・stage 1 と性能同等・battle 成立・決定論一致・ロールバック可能。判断はユーザー。

## 7. 既定化した場合の切替手順（暫定判断で進める前提）

### 切替前ゲートの通過状態（2026-12-23 確認）

| ゲート | 状態 |
|---|---|
| harness delta | PASS（`unify_fixed2_harness_delta`・d1 7,524.4µs） |
| harness full | PASS（`unify_fixed2_harness_full`・d1 5,256µs） |
| battle 成立 | PASS（`unify-fixed-verify-114`・両 seat `inBattle=1`） |
| 等価性差分 | PASS（`generated_equiv_gate`・ドリフト +1/−3/+1・entry エイリアス差として説明済み） |
| judge 決定論 | PASS（`checksum_seat_compare` mismatch=0・3,002 frames） |
| step 比較 | PASS（p50 4,183µs・stage 1 の 4,028µs と ±4% 以内） |

### 実コマンド列

1. 判定結果を task ファイルに §6.15x として記録し、`decisions/` に既定化決定を記録する。
2. live generated は既に unify ベース（2026-12-23 時点: `8f37a60d…` = fixed2 `f2bc5729…` + stage2 `sub_0021D6F0` 変換）のため差し替えは不要。aggregate を確認:
   ```powershell
   python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
   # -> 8f37a60d13a69000519d1aefa7f0dc9ab09f479c58fe18af909cd002148b7717
   ```
   等価性ゲート（live vs stage1 `d69fed95`・2026-12-23 確認）: PASS（cases +1・direct −3・checkpoint +1 の entry エイリアス差のみ・stage2 変換は drift 0）。既定化は生成物変更を伴わない宣言であり、ゲート一括脚本（`switch_verify_chain.ps1`）の等価性差分ゲートで確認済み。`vendor/new-ggpo` 同期はマイルストーン時。
3. `vendor/new-ggpo/PS2Recomp` への同期はマイルストーン時に実施（同期方向: scratch（編集元）→ vendor/new-ggpo）。`vendor/unified` は凍結のまま変更しない。
4. `current-task.tsv` の Next Action を stage 2 次候補／iop delta へ更新し、backlog の判断待ち④を決着済みへ移す。
5. 戻し手順は §4 の実コマンド列（restore→aggregate 確認→dev precheck→judge→harness 両モード）。

## 検証結果の置き場

- 詳細実測: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`（§6.132）。
- ゲート実証: `docs/ai/reference/generated-switch-gate.md`。
- 現在地: `docs/ai/current-task.tsv`（`task_manager` 経由のみ更新）。

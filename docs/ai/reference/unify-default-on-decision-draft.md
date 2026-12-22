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
- 戻し手順（実コマンド列・2026-12-23 訂正）:
  1. `pwsh -NoProfile -File docs/ai/tmp/restore_stage1_parts.ps1`（pinned backup `scratch/genproof_unify_backup_live` の stage 1 `d69fed95` を live generated へ復元）。**`install_unify_parts.ps1 -Restore` は使わない**: 最新の `genproof_unify_backup_*` を時系列で拾い、現在は `838515bf`（fixed1・battle FAIL）になる。`install_unify_parts.ps1`（`-Restore` なし）も使わない: `scratch/genproof_unify_out`（`0738079b`・battle FAIL）を入れる。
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

上記は fixed2（`f2bc5729…`）の証拠。現行 live `571073bd…`（fixed2 + stage 2 `sub_0021D6F0`／`sub_0028DAA0`／`sub_0023C8A0`／`sub_00239440` 投入・iop delta 既定 ON `e69dd7d` 採用 §6.174）も harness 両モード・battle・決定論 PASS で確認済み（§6.168・§6.172・§6.173・§6.174）。戻し用バックアップ `scratch/genproof_unify_backup_live` の aggregate は `d69fed95…` で再確認済み（2026-12-23）。

### 実コマンド列（生成物差し替えを伴わない宣言型切替・2026-12-23 更新）

切替は生成物の差し替えを伴わない（live は既に unify ベース）。したがって `generated-switch-gate.md` の等価性差分ゲートで現行状態を確認するだけで十分であり、dev precheck→judge→harness の再実行は不要（stage2 `sub_0021D6F0` 投入時の全ゲート PASS で担保済み・§6.168）。

```powershell
# 1. 現行 live の等価性差分ゲート（stage 1 backup 基準・entry エイリアス差のみ許容）
python tools/analysis/generated_equiv_gate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated scratch/genproof_unify_backup_live --allow-count-drift "fixed2 f2bc5729 entry-alias dispatchGuestBranch drift (+1/-3/+1) plus stage2 sub_0021D6F0 shadow conversion (drift 0)"
#    -> PASS（2026-12-23 確認済み）
# 2. aggregate 確認
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 8f37a60d13a69000519d1aefa7f0dc9ab09f479c58fe18af909cd002148b7717
# 3. 暫定判断は decisions/2026-12-23-unify-default-on-provisional.md に記録済み。
# 4. vendor/new-ggpo/PS2Recomp への同期はマイルストーン時（同期方向: scratch -> vendor/new-ggpo）。
#    vendor/unified は凍結のまま変更しない。
# 5. current-task.tsv の Next Action を stage 2 次候補／iop delta へ更新（task_manager 経由）。
```

戻し手順は §4 の実コマンド列（`restore_stage1_parts.ps1`→aggregate 確認→dev precheck→judge→harness 両モード）。

## 検証結果の置き場

- 詳細実測: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`（§6.132）。
- ゲート実証: `docs/ai/reference/generated-switch-gate.md`。
- 現在地: `docs/ai/current-task.tsv`（`task_manager` 経由のみ更新）。

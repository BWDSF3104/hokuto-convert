# 段 4 pilot `sub_001018C0` 性能実測計画（2026-12-23）

## 測定対象と条件

- 対象: live `part_000` の `sub_001018C0` のみを `apply_gpr_shadow.py` で影化した生成物（staging `staging_pilot_1018c0`・preconvert 全 PASS・aggregate `11a334f2a4a490ace456eceb07785c3ae66914309bf2e786250146fd0061db55`）。他関数は live と不変。
- 測定対象外: `pc_local` 化と境界 materialize（段 3 の generator 専用差分）は本測定に含まれない。`apply_gpr_shadow.py` は direct call/return 前 spill のみ。
- 計測ホスト: `.114` のみ（host 混在の perf 比較禁止・dev exe での性能比較禁止）。judge: `unified-release-ltcg-judge-114`（slug `pilot_1018c0_judge_114`・precheck PASS・投入済み）。
- 既定化・mainline 統合は本測定の範囲外（別途ユーザー判断）。

## 投入順序（judge 完了後にすぐ投入）

1. judge manifest 確認（vendor head・generated aggregate `11a334f2…`・flagcheck PASS・exe 更新日時／サイズ）。
2. `background_build_remote.ps1 -Slug pilot_1018c0_harness_delta -Profile rb-harness-114 -Detached`（delta・1200 frames・depths 1/2/4/8）。
3. `background_build_remote.ps1 -Slug pilot_1018c0_harness_full -Profile rb-harness-full-114 -Detached`（full save）。
4. 2-seat verify: `docs/ai/tmp/stage4_pilot_1018c0_verify_114.ps1`（`unify_verify_114.ps1 -GeneratedHash 11a334f2… -Tag stage4_pilot_1018c0`・決定論 `checksum_seat_compare` mismatch=0 を基準）。
5. step p50/p95 は harness burst と合わせて `depth-budget-table.md` のモデル (a)/(b) に代入し、depth 4 不足（(a) −1,043µs／(b) −1,823µs）に対する寄与を記録する。step 単独の probe 値は harness から直接主張せず、harness burst のみで判定する（測れない条件では数値を主張しない）。

## 合格基準

- harness 両モード: `pass: true`・`frames: 1200`・`first_mismatch_frame: -1`・`load_failed: false`・各 depth `count` 9 以上（depth 1 は 10）。
- 2-seat verify: 両 seat `inBattle=1`・決定論 mismatch=0（3,002 frames）。
- burst p50 は fixed2 ベースライン（delta d1 7,524.4µs／d8 17,084.2µs・full d1 5,256µs／d8 32,592.4µs）と比較。悪化時は原因分類してから次工程へ進む。p95 悪化 >100µs は不合格条件（`judge-criteria-redesign-2026-12-23.md`）。

## 記録様式

- task ファイル §6.185 へ: judge slug・manifest（vendor/generated/exe）・harness delta/full の各 depth p50/p95/count・2-seat verify 結果・depth 4 モデル (a)/(b) の寄与換算・判定（採用／棄却／保留）を併記する。
- 判定は Net Benefit（spill・コードサイズ・命令キャッシュ・境界頻度を含む）で下す。1 関数分は step への寄与が小さい見込みであり、exclusive share ゲート（top-48 PC 未出現）も併記する。

# rollback harness depth 別実測の手順と合格基準（2026-12-23）

生成物切替・変換投入後の depth 別実測は judge 判定後（judge exe が確定した後）に実施する。詳細なゲート定義は `tools/rollback_gate/README.md`、実行順は `docs/ai/reference/verification-gates-inventory.md`。

## 手順

1. judge（`unified-release-ltcg-judge-114`）の manifest を確認する（vendor head・generated aggregate・flagcheck PASS・exe の更新日時／サイズ）。
2. harness delta を投入する: `background_build_remote.ps1 -Slug <slug>_harness_delta -Profile rb-harness-114 -Detached`（`PS2X_RB_HARNESS=1`・delta save・1200 frames・depths 1/2/4/8）。
3. harness full を投入する: `-Profile rb-harness-full-114`（full save）。
4. `[rb-harness]` JSON の `pass`・`first_mismatch_frame`・各 depth の `p50_us`/`p95_us` を記録する。
5. 画面確認ゲート（`docs/ai/reference/visual-gate-procedure.md`）: visual キャプチャ run（`visual-battle-capture-on/off-114` または .104 脚本）で 3 点（メニュー画面／バトル中／最終フレーム）を画像判別する。`visual_gate_report.ps1` の機械判定＋画像判別が 3 点 PASS でない限り既定化しない（checksum 一致は代替にならない）。

## 合格基準

- 両モードとも `pass: true`・`frames: 1200`・`first_mismatch_frame: -1`・`load_failed: false`。
- 各 depth の `count` が 9 以上（depth 1 は 10）。
- burst p50 をベースラインと比較する（fixed2: delta depth 1 7,524.4µs／depth 8 17,084.2µs・full depth 1 5,256µs／depth 8 32,592.4µs）。悪化時は原因分類してから次工程へ進む。

## 記録

- 実測値は task ファイルに §6.15x として記録し、生成物 aggregate と judge slug を併記する。
- 計測は .114 のみ（host 混在の perf 比較禁止）。dev exe での性能比較は禁止。

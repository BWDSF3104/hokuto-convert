# 性能不足分候補の実装: pre計測→full base間隔延長先頭→remainder差分化（効果/リスク順に1つずつ＋A/B・flip後 steady 0.95ms/F に対し目標 ~1.3ms 不足 ~0.35ms）

**Status**: 進行中
**Date**: 2026-12-16
**Next Action**: pre計測3点（save 3分解: copy/checksum/alloc・残余 step プロファイル: C1 adopted 後の再プロファイル・LLC/DTLB は non-temporal 判断材料として要否判断）→ full base 間隔延長（rollback 復元 chain 長＋load p95/p99 計測含め・工数S）を最初に実装＋A/B → remainder 差分化 → 1つずつ。rolling base/non-temporal は実測根拠なしで計画値不入り（外部精査: 楽観的）。IPU/GIF batching は C1 scope=all に内含済（66%）で候補外。per-frame 計装（p50/p95/p99・seat別 CPU・peer 待ち）は候補判定に必要なら着手

## 意図 / 背景

ユーザー決定 2026-12-16（adoption）: C1（lazy＋flush mask=31）は既定ON化・決定論ゲート通過済み（flip ゲート 3本全 PASS＋cross-run 完全一致・task 2026-12-16-c1-pursue-determinism-fix.md 完了済）。steady wall 削減実測 **0.95±0.16ms/frame**（A/B 3+3 交互・t≈6 有意）→ 目標 ~1.3ms/frame（v3 baseline 9.6ms・~14% 削減要件）に対し **不足 ~0.35ms**。counter 推算 2.13ms/F と wall の乖離 ~1.18ms/F は未解明（最大候補: 2seat 同期待ちによる効果消滅・per-frame 計装未導入）。

ユーザー指示: 不足分は別候補で埋める。**着手前に pre 計測**（save 3分解: copy/checksum/alloc・残余 step プロファイル: C1 adopted 後の再プロファイル必須・LLC/DTLB は non-temporal 判断材料として要否判断）→ **効果とリスクの順に1つずつ実装＋A/B**（full base 間隔延長先頭・rollback 復元 chain 長＋load p95/p99 計測含め・remainder 差分化など）。**rolling base／non-temporal store は実測根拠なしで計画値に入れない**（外部精査: 楽観的・single-core 負荷移動/cache汚染未実測）。**IPU/GIF batching は C1 scope=all に内含済**（per-call 62ns 中 ipu 25-26ns＋gif 16-17ns ≈ 66% が既に遅延済み）→ 候補外。**per-frame 計装（p50/p95/p99・seat別 CPU・peer 待ち）は候補判定に必要なら着手してよい**。

材料: `docs/ai/reference/perf-candidates-beyond-c1.md`（評価記録＋第5弾精査注意）／`decisions/2026-12-16-c1-adoption-default-on.md`／`decisions/2026-12-16-periodic-checksum-n10-design.md`（実装ゲート「C1・P1a の後」＝C1 完了・P1a 検証済 → N=10 設計は再検討対象・ユーザー判断）。既計測材料: save-prof remainder sections（iopSubsystem 640-656us/save 支配・saveFull ~4.1-4.3ms・saveDelta ~1.0-1.1ms・dirty_avg ~119us・remainder_avg ~998us・gsVram=0（P1a 活性））／deep decomposition run7/8b（既往・step 7.07ms は C1 採用前値→adopted 後再プロファイル要）／A/B wall（OFF 256.3s・ON 235.3s・σ≈7s）。

## 調査結果 / 変更内容

（記入）

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

# GS/DMA 削減 — 追わない・クローズ（ユーザー決定 2026-12-19 17:41 JST）

**Date**: 2026-12-19（17:41 JST）　**Status**: ユーザー決定確定（判断待ち項目から除外）

## 決定

**GS/DMA 削減は追わない。候補① submitDmaSend bookkeeping は閉じる。per-operation profiling（bookkeeping 分解計装）は開始しない。**

## 理由（ユーザー決定・静的解析証拠 commit 42485a1）

1. **除去可能な host 側は限定的（~µs オーダー）**: 候補① bookkeeping の上限 0.685 ms/frame のうち、safely 除去可能な host infra（診断ログ除去・mutex 緩和・channelBase 解決キャッシュ・純算術）は静的見積りで ~µs/frame オーダー — step 6.548 ms/frame に対し無視できる。
2. **大半は guest 観測可能／必須で除去不可**: IO レジスタ書込（QWC/MADR/TADR/CHCR＝DMA チャネル状態・guest が poll 読出可）／dispatchDmacHandlersForCause→`eeScheduler().dispatchIrq`（**guest IRQ ハンダ実行**）／consumeCompletedDmacCauses＋合成 cause（割込セマンティクス）— 除去は guest 挙動／状態変化。
3. **候補②③（gif/vif host 効率）見込み小・ペイロード削減 high risk**: gifNs/vifNs はペイロード転送＋GS/VIF 処理が機構そのもの・copy 最小化済み（host 効率余地限定的）。**ペイロード量削減は GS/VU セマンティクス変化＝high risk で非推奨**。
4. **性能目標基準（バースト評価）で意味なし**: 上限 0.685 を全除去しても step+save 7.703→7.018 のみ → fitting depth **D=1 のまま不変**（D=2: 21.05ms 依然 ✗）。観測 depth（2〜6）のカクつきに寄与せず — 「ロールバック実行してもカクつかない速度」（正典: `2026-12-19-perf-goal-rollback-stutter-free.md`）に対して benefit 不在。律速は step（guest 実行）。

## 影響と関連記録

- **判断待ちからの除外（今回更新）**: task `docs/ai/tasks/2026-12-18-dispatch-optimization-investigation.md` §判断待ち（GS/DMA 削減候補・候補①実装・per-operation profiling）／`docs/ai/current-task.tsv`（task_manager 経由）。
- **backlog 該当項目なし**（確認済: backlog「朝の判断材料」等は候補#1 等の別候補・GS/DMA 削減項目なし）→ backlog 更新不要。
- **コード**: 削減コードは実装されていない（候補は記録・静的解析材料まで）→ **削除不要**。DMA_PROF 計装（`PS2X_DMA_PROF`・observation-only・既定 OFF・vendor commit `18ecd51` ⊂ judge2 head `54c3a98`）は**観測ゲートとして残置**。
- **per-operation profiling**: **開始しない**（ユーザー指示）。候補① pursuing 前提（「per-operation profiling でコスト帰属を FIRST に確定」・task 680 行目）も本決定により開始しない。
- **実測コストは残る（参考・削減対象外）**: DMA submit 1.730 ms/frame（step ~26%）= bookkeeping 0.685 + gif 0.789 + vif 0.255（dma_prof_vs2p1 実測・両seat 一致）— ゲーム駆動ペイロード転送＋guest IRQ 挙動が支配で、host 側 safe 削減は小規模（静的解析で確定）。
- **次に掘る場所の提示（バースト評価観点）**: 本クローズ後も performance goal（カクつかない速度）の追跡は継続 — 掘る場所の提示は task file「GS/DMA 削減 追わない・クローズ＋次に掘る場所の提示」節（load 計測 → percentile 案A → depth 分布サンプル／帰属 → step 削減・ギャップ定量化後）。**実装の既定化・方針変更はユーザー判断のまま**。
- **再判断の条件（記録）**: 新たな文脈（新 workload・新 build 構成）で DMA submit が支配項として実測された場合、または per-operation profiling（新計装・ユーザー承認必須）で host 側コストが予期して大きいことが判明した場合のみ再検討。
- **先例**: 候補B（`2026-12-19-candidate-b-fast-mech-not-default.md`）・remainder delta（`2026-12-17-remainder-delta-not-default.md`)と同じく「benefit 不在 → クローズ／非既定化・判断待ちから除外」のパターン。
- **supersede**: 本件について既存の decisions ファイルは無い（従来の「非推奨」は task file 内の記録のみ・本決定がそれを確定）。
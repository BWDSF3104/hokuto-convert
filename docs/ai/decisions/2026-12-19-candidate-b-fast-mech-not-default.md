# 候補B（dispatch 機構分 PS2X_DISPATCH_FAST_MECH）既定化 — 非既定化（ユーザー決定 2026-12-19）

**Date**: 2026-12-19（17:26 JST）　**Status**: ユーザー決定確定（判断待ち項目から除外）

## 決定

**候補B は既定化しない。** env `PS2X_DISPATCH_FAST_MECH` は**既定 OFF のまま維持**。**コード削除は指示しない**（実装は env opt-in 経路として残置・vendor commit `c1347b7`）。**追及実装（per-PC branch_pre span 分解）は開始しない**（ユーザー判断待ち）。

## 理由（ユーザー決定・全4arm 実測証拠）

1. **性能利得なし（削減観測されず）**: 全4arm 実測で step 削減が観測されず — 2ペアとも ON が同等〜遅い:
   - pair1（ON'1b vs OFF'1）: step ON 7.673/7.656 vs OFF 6.406/6.439 ms/frame（ON **+1.25ms 遅い方向**）。
   - pair2（ON'2 vs OFF'2）: step ON 6.818/6.816 vs OFF 6.686/6.662 ms/frame（ON **+0.14ms 遅い方向**）。
   - **mechPre（branch_pre＝機構分の直接計測・pc_time sampled）ON/OFF 差なし**: 全arm 0.862-0.933 ms/frame ≈ 元 probe 実測（0.893-0.901）— FAST_MECH=1 で機構分コストが低下した形跡なし。
   - **実測削減 ≈0 << 検証済み上限 0.897ms/frame**（上限は「機構分全排除」の上限であり実装可能分ではない・task A/B 設計 192 行目）。
2. **run 間ばらつきが ON-OFF 差と同オーダー**: 同 ON 種別で step 0.85ms（ON'1b 7.67 vs ON'2 6.82）≥ ON-OFF 差 → N=2ペアでは分解不能（ノイズフロア以上.effect 不在）。
3. **機構分は低下せず（残差切り分け）**: 除去した部分（diag ring push＋2回目 slot 解決＋lookupFunction 間接参照）は branch_pre span 中で無視できる割合であり、span は残差コスト（cached bool 検査・dense slot 解決のメモリ読出・call overhead・branch mispredict）支配。
4. **挙動中立ではあるが benefit 不在**: 決定論ゲート **8/8 PASS**（arm 内 seat1 vs seat2 ×4＋arm 間 ON vs OFF ×4・mismatch=0・固定窓16496 全窓一致）→ FAST_MECH は状態列として挙動中立（安全）だが、**既定 ON にする benefit がない**。

## 影響と関連記録

- **判断待ちからの除外（今回更新）**: task `docs/ai/tasks/2026-12-18-dispatch-optimization-investigation.md` §判断待ち（候補B 既定化項目）／`docs/ai/current-task.tsv`（task_manager 経由）。
- **backlog 該当項目なし**: backlog「朝の判断材料 全件集約」等は候補#1 等の別候補であり、候補B（FAST_MECH）既定化の backlog 項目は存在しない → backlog 更新不要（確認済）。
- **実測証拠**: task `2026-12-18-dispatch-optimization-investigation.md`「全4arm 完了＋決定論ゲート 8/8 PASS＋formal 指標集計＋条件2 formal 検証」節（commit `14b0dda`・W=16496・budget 16667µs）。
- **コード残置**: `PS2X_DISPATCH_FAST_MECH` 実装（vendor `c1347b7`・env ゲート既定 OFF・起動時確定 cached bool・hot path per-frame overhead なし・guest コード改変なし）は env opt-in 経路として残置（削除指示なし・rollback = env OFF で即復元）。
- **追及実装は判断待ち**: per-PC branch_pre span 分解（除去可能割合の実測切り分け）は**開始しない**（ユーザー判断待ち）。mechPre に信号なしのため同計測の run 増で benefit が現れる可能性は低い。
- **percentile 別run案は別項目**: p50/p95/p99・予算超過率の別run案（案A phase:adv バッファ化＋judge3 build／案B 集約モード）は**引き続きユーザー判断待ち**（本決定の影響を受けない・未実施）。
- **先例**: remainder delta（`2026-12-17-remainder-delta-not-default.md`）と同じく「無益→非既定化・コードは残置・判断待ちから除外」のパターン。
- **再判断の条件（記録）**: N 増（統計力向上）または per-PC branch_pre span 分解で実測削減が出た場合のみ再検討。
- **supersede**: 本件について既存の decisions ファイルは無い（従来の「推奨: 非既定化」は task file 内の記録のみ・本決定がそれを確定）。
# remainder delta 既定化 — 非既定化（ユーザー決定 2026-12-17）

**Date**: 2026-12-17　**Status**: ユーザー決定確定（判断待ち項目から除外）

## 決定

**remainder delta は既定化しない。** env `PS2X_REMAINDER_DELTA` は**既定 OFF のまま維持**。**コード削除は今回指示しない**（プロトタイプは env opt-in 経路として残置）。

## 理由（ユーザー決定・実測証拠）

1. **性能利得なし**: 実測 net 約0（-0.001ms/frame・range -0.005〜+0.003・N=10・delta-alone same-session）。
2. **メモリ resident 削減も実測でほぼ無し**: N=60 で ON 2.28GB 対 OFF 2.25GB（ノイズ範囲）。ring ~0.13-0.26GB 削減は理論値のみ（delta entry basis・WorkingSet に実測されず）。
3. **見積り前提が成立しなかった**: dirty flag が RAM 書き込み毎に立ち skip 発火が希少 → 「40-80% skip で約 0.28-0.55ms/frame 削減」（perf-shortfall task pre 計測 item 4 の見積り）の前提が実測で崩壊。

## 影響と関連記録

- **判断待ちからの除外（今回更新）**: backlog「朝の判断材料 全件集約」／current-task.tsv perf-shortfall 行（task_manager 経由）／`docs/ai/tasks/2026-12-17-decision-brief.md` §5／`docs/ai/reference/perf-candidates-beyond-c1.md`／`docs/ai/reference/memory-reduction-investigation.md`。
- **stall 検証マトリクスは影響なし**: `2026-12-17-stall-vulnerability-investigation` の doomed 構成（baseline parity・N=10）は `PS2X_REMAINDER_DELTA=1` を**検証シナリオ構成**として使用（既定化ではない・既定は OFF のまま）。
- **実測証拠**: `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`「remainder delta化: 計測結果」節（remprof 計測・n60_on/n60_off・n30_on/n30_off・resident 比較・ON timeout 集簇の観察はサンプル小で非決定）。
- **歴史的推奨との関係**: 従来の推奨「ON 現時点で既定化しない（理由『不安定』から『無益』へ迁移）」は本決定で**非既定化として確定**。なお「ON arm 不安定との相関」は順序・環境の交絡と判定済（stall は delta 非起因の三重反証・3ee7277）であり、本決定の理由には含まない。
- **supersede**: 本件について既存の decisions ファイルは無い（旧推奨は task/backlog/brief 内の記録のみ・本決定がそれを確定）。
- **再判断の条件（記録）**: skip が発火する区間（changed_frames=0 かつ mutable）で実測削減が出た場合のみ再検討（decision-brief §5 の推奨が変わる条件と同一）。
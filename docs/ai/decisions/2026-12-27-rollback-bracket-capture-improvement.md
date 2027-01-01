# rollback bracket capture不足の改善案

**Date**: 2026-12-27
**Decision**: 次回以降のGGPO evidenceでは、早期rollbackのbracketを構造的に確保する。表示回復前の既定化・性能主張更新はしない。

## 現状（実物確認）

- `tools/run/visual_gate_check.ps1:191` はmax-depth rollbackについて、capture `<= loaded` と capture `> loaded` の両方を要求する。
- 18日reacquire2のGGPOは表示正常なのにvisual gate FAIL 2件（seat1 `loaded=2 depth=6`、seat2 `loaded=3366 depth=5`）だった。capture開始はf4500のため、`loaded < 4500` のrollbackは前captureが存在しない。
- `loaded=2` のようなsession直後のrollbackは、どのcapture frameでも前captureを確保できない（frame 0/1のcaptureはboot期で意味がない）。

## 改善案（実装可能な形）

1. **早期captureの追加**: 標準capture listに `1000, 3000` を追加し、17 framesとする（4500, 6000, 6520〜6700, 7000, 13700, 13990）。`ggpo_battle_evidence_run.ps1` の検証（strictly increasing・全frame < target）は満たす。18/20比較用15 framesとは条件が異なるため、manifestに `capture_count=17` と条件変更を明記する。
2. **gateの免除条件**: max-depth `loaded` がseatの最小capture frame以下の場合、前captureは構造的に不可能とする。`bracket_before=exempt (loaded <= first capture)` と記録し、後captureのみを要求する。`loaded > first capture` の場合は従来どおり前後両方を要求する。
3. **selection側**: `visual_selection.json` の `rollback_before` がexemptの場合、pointを `rollback_before_exempt` として記録し、promotion_check側でexemptを許容する（実装時にvisual_gate_check.ps1とpromotion_checkの両方を更新する）。

## 適用範囲

- 本案は次回以降の新規runに適用する。既存evidence（18日reacquire2など）は書き換えない。
- 改善案の実装自体は別判断とし、ここでは記録のみ。実装後は `tools/run/tests/test_visual_gate_check.ps1` に loaded < first capture のexemptケースと17 framesのケースを追加する。

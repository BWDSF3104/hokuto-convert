# Pre-StateLoad shortening: deferred (2027-01-01)

## Status
Deferred after the replay-offset gate PASS. The live VS2P main line takes
precedence; this item does not change current gate conditions.
Priority lowered 2027-01-01 (user): the saving is only a few minutes of
replay execution, and touching load timing carries verification cost
from past drift/blackout history that may not pay off. Keep it as a
record-only deferred item for spare time after the main line
(tagging, external NAT preparation/execution).

## Candidates and risks
- Earlier StateLoad: `PS2X_STATE_LOAD_AT=0` loads before the first step,
  and `=mc` loads at the first memory-card read completion. Both change
  the frame anchor: the charselect state would progress from an earlier
  local frame, so battle entry (5501 replay / 5505 live) and the
  8300-8500 capture window would shift, breaking the
  "battle entry frame and battle captures match current" condition.
- Fast-forward pre-StateLoad: the deterministic scheduler
  (`PS2X_SCHED_DETERMINISTIC=1`) already gates stepping; presentation is
  only rendered at capture frames. Skipping or accelerating frames
  0-4200 would remove the menu evidence points at frames 1000 and 3000
  (gate requires a menu capture <=6000 and direct image review), so
  evidence strength would drop unless captures are kept.
- No-display progression: `PS2X_R013_MINIMAL_PRESENT=1` only skips the
  host-side frame copy/upload; the GS pipeline and stepping cost remain.
  No existing flag skips stepping while preserving captures.

## Condition for future adoption
Adopt only if battle entry frame, battle captures, and gate verdict all
match current results with determinism and evidence strength intact.
Until then, keep `StateLoadAt=4200` with `asset_vs2p_charselect_p2.bin`.

# Settled (rollback-completed) capture design (2027-01-01)

## Problem
Forward-step captures show a provisional presentation that a later rollback
rewrites. The B-option per-step predicted flag did not remove divergence
(32 confirmed-confirmed failures, commit `b33f7228`): GGPO fills predicted
inputs by repetition, so a filled slot does not mean the presented state is
settled.

## Design (chosen from actual code paths)
- `step()` already re-captures a tick during rollback re-simulation
  (`onAdvanceFrame` -> `step()` with `setResimMode(true)`), and the final
  PNG is the last write. Re-simulated steps use confirmed inputs only, so a
  capture whose final write was during re-simulation shows the settled
  (confirmed-input) presentation.
- Tag every capture with `resim` (from `PS2Memory::resimMode()`) in
  `capture_tags.json`, last entry per frame wins. Capture firing is
  unchanged (unconditional; forward + re-sim).
- Gate reference comparison only when both sides' final tag has
  `resim=true`. Minimum settled comparisons: `max(10, ceil(10% of capture
  points))` (207 -> 21). Missing tags count as unsettled.

## Rejected alternatives
- Delay capture until confirmation: the GS framebuffer has advanced past
  the tick; snapshot reads live GS only, so delayed capture cannot recover
  the tick's image without restoring saved state (which is exactly what
  re-simulation does).
- Capture only during re-sim: frames never rolled back would have no
  capture (missing -> gate failure). Unconditional firing plus
  last-write-wins avoids this.

## Implementation
- Nested: `ps2_memory.h` (`resimMode()` getter), `ps2_runtime.cpp`
  (tag gains `"resim"`; `[r013:capture]` logs `resim=`).
- Gate: `visual_gate_check.ps1` compares settled (resim) pairs only;
  `confirmed-comparison-count` now counts settled pairs.
- Tests: `test_visual_gate_check.ps1` ALL PASS (fixtures use resim=true;
  negatives: all-forward -> FAIL, missing tags -> FAIL, plus existing
  black/rollback/hash negatives).

## Hypothesis
Settled (re-sim) captures agree between runs; reference divergence
disappears. Changed condition: capture tagging and comparison criterion
only. Gate adoption/tagging remain user decisions.

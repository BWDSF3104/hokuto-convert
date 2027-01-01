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

## Refutation (2027-01-01, user decision A verification)
The "snapshot reads before GS raster completion" hypothesis does not
hold in the code:
- `pcsx2gs::snapshot()` enqueues a Snapshot work item and waits on
  `m_cv` until `m_snapshotDone` (gs_pcsx2_backend.cpp:326).
- The worker processes `m_queue` strictly FIFO (`pop_front`, line 521),
  so all GIF work submitted before the snapshot is processed first.
  Snapshot therefore already waits for GS raster completion of queued
  work; an additional completion wait would be a no-op.
- Empirically, both sides' final captures for divergent frames (e.g.
  f8394, f8334) were `resim=true`, yet the images differ (judge shows
  Counter Hit, ref shows idle). The divergence is in the game state at
  that tick (input history / hold-queue timing), not in raster timing.
No GS-completion-wait implementation was made. Reference comparison at
fixed frame numbers remains fragile for live P2P.

## Build (2027-01-01)
.114 precheck failed twice (recording-active); heavy runner aborted
(`no_start_task`); normal .104 build succeeded after a short build-dir
name (MAX_PATH). Exe 58,056,704 bytes, 2027-01-01 06:55:14 JST,
SHA256 `D720D8F8F8F6CD44CA263F477F52C7B50865BA32F6FED119E4660D28A96F8530`,
manifest `f47e3a685d7aaf8a` (flagcheck PASS; generated manually after a
transient `source_manifest.py` git failure). Deployed to .114 Release dir
and local `scratch/build/release_ltcg_settled/`; `check_run_exe`
RELEASE_OK on both sides. Reference retake launched simultaneously
(`vs2p-settled-ref-seat2-114`, `vs2p-settled-ref-seat1-104`, pid 18948).

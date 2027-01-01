# Real-controller divergence mechanism (2027-01-01)

## Evidence preserved
- `evidence/realctrl_114_run_preserved_20270101/` (seat1 5 files,
  seat2 1311 files, meta with launch script, AUTO script, profile).
- No processes remained on either host.

## Mechanism (measured from existing logs only)
- First final confirmed-input divergence: frame 5116.
  seat1 in0=0xffdf (RIGHT pressed locally), seat2 in0=0xffff.
- Final input divergence spans 622 frames (5116-6862).
- Root cause (corrected direction, measured): seat1 sends the
  HID input at frame N but applies it locally at frame N+8
  (exactly FrameDelay). `sent[N] == in0[N+8]` holds on all 506
  mismatch frames (sent != in0; seat2: only 8 boot frames).
  Example: frame 5108 sent=0xffdf, local in0 becomes 0xffdf at
  frame 5116. seat2 applies the sent value at frame N while
  seat1 applies it at N+8, so the two states diverge by
  FrameDelay permanently. seat1 never rolls back (0 rollbacks).
  Earlier wording ("applied locally one frame earlier than sent")
  was wrong and is corrected here.
- seat2 rolled back at loaded=5116 (depth 3) but its forward
  [ggpo:seat] entries are prediction-only; final checksums
  diverge for all frames >= 4200 (2664 frames), though per-frame
  checksums also diverge in scripted runs (1.6% match rate), so
  checksum divergence alone is not the proof — the sent-vs-local
  lag is.

## Why the gates passed
- The -ReplayDir gate compares deterministic LOCAL_PLAY replays
  of confirmed-input traces against reference replays. Both sides
  came from scripted-input runs (mash scripts), where sent and
  local inputs agree and replays reproduce the same presentation.
- Neither gate compared seat1's HID input against seat2's applied
  input, nor both seats' states at the same confirmed frame.
  Real-controller input was never gated.
- Correction to the PASS evidence scope: the tags
  `gate-pass-20270101-vs2p-replay-offset` and
  `gate-pass-20270101-live-p2p-wide-window` cover scripted-input
  determinism only. They do not cover real-controller input
  synchronization.

## Fix proposal (implementation after this record)
- Align the HID sampling with the GGPO send: sample the controller
  once per frame and use the same value for local step and send
  (no one-frame lag between stepped and sent).
- Verification conditions (must include real-controller input):
  1. Same-confirmed-frame direct comparison of both seats' inputs
     (sent vs stepped must agree on every frame).
  2. Battle entry and loop end inBattle=1 on both seats.
  3. Negative test: deliberately shift the HID input by one frame
     (sent lags local) and require the gate to FAIL.
- No weakening of evidence or gate criteria.

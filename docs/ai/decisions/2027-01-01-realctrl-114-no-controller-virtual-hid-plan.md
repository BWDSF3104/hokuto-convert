# Real-controller verification plan correction (2027-01-01, user instruction)

## Correction
- .114 has no controller attached. The earlier plan item "confirm on
  .114 that a real controller works" is cancelled. Do not search for
  a controller on .114.
- Verification shape:
  1. .104: launcher + real-controller operation.
     .114: launcher + virtual input given through the same HID
     sampling path. If virtual input does not go through the HID
     path (AUTO/script path), the alternative is not established;
     show the actual code path before using it.
  2. Both seats: sent and local application must agree (at the
     GGPO FrameDelay offset), and a 1-frame shift negative test
     must FAIL in both directions. Code-path symmetry between
     seats must be shown from the actual code.
  3. Physical-controller final confirmation for both seats cannot
     be done here; mark it as unchecked. Never write "both
     confirmed with real controllers" based on virtual input.
  4. Manual character select, second-battle rematch, and launcher
     diff washout remain valid. .114 character select uses
     virtual input giving a manual-equivalent input sequence.

## Re-analysis of preserved evidence (2027-01-01)
- `docs/ai/tmp/analyze_realctrl_lag.py` on
  `evidence/realctrl_114_run_preserved_20270101/`:
  - seat1: `sent[i] == in0[i+8]` on 6855/6855 (exactly
    `FrameDelay=8`, GGPO local-input delay). `sent == in0` same
    index only 6357/6863.
  - seat2: `sent == in1` same index 6855/6863, but the AUTO
    script is constant `0xFFFF` for most frames, so lag is
    indistinguishable from the seat log alone.
  - Cross-seat forward `in1` mismatch >=4200: 0. Forward `in0`
    mismatch >=4200: 622 (first 5116).
  - `[ggpo:seat]` is forward-only (`advanceOneFrame`); re-simulation
    (`onAdvanceFrame`) writes only the confirmed-input trace.
    The earlier "final confirmed-input divergence" wording
    compared forward entries, not confirmed traces.
- Suspect for visible divergence: `RemoteInputHoldFrames=8`
  delays the remote slot on the forward path only, while
  re-simulation uses raw confirmed inputs. The real-controller
  verification therefore uses `RemoteInputHoldFrames=0` on both
  seats (GGPO `FrameDelay=8` already provides the delay).

## Fix
- Virtual input mode `PS2X_ONLINE_LOCAL_INPUT=virtual`:
  `PS2X_ONLINE_VIRTUAL_INPUT_FILE` / `PS2X_ONLINE_VIRTUAL_INPUT`
  events are evaluated at the same HID-branch point in
  `onlineLocalButtons` as `readHidDirect`, i.e. through the HID
  sampling path, not the script priority path.
- Session phase samples local input once per `frameNo` and
  reuses it across peer-wait barrier retries (no re-sampling
  of HID/virtual input for the same frame).
- Verification gate: (a) `sent[i] == local[i+FrameDelay]` for
  every frame on both seats; (b) cross-seat confirmed-input
  traces equal for `in0` and `in1` from frame 4200 (last
  `confirmed` wins, `forward` fallback); (c) battle entry and
  loop end `inBattle=1` on both seats; (d) non-zero top-level
  window handles measured in the interactive session.
  Negative tests: `RemoteInputHoldFrames=8` on one seat only
  (both directions) must FAIL, and a 1-frame trace shift must
  FAIL the comparison.
- Unchecked here: physical-controller final confirmation on
  .114 (no controller) and on .104 after the virtual-input fix
  until a real-controller pair run is performed.

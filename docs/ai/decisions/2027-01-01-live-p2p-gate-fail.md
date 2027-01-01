# Live P2P gate FAIL (2027-01-01)

## Verdict
- `visual_gate_check.ps1 -EvidenceDir evidence\vs2p_live_p2p_replay
  -ReferenceDir evidence\vs2p_latest_ref_replay_offset
  -ReplayDir evidence\vs2p_live_p2p_replay_replay`:
  **RESULT=FAIL, failures=1, exit 1**.
- Only failing check: `depth7-strict-bracket`.
- All other checks PASS, including confirmed-comparison-count 414
  (minimum 21), depth4-strict-bracket, any-seat-strict-bracket,
  capture-points-rollback-bracket, nonblack/hash, loop end, inBattle.

## Evidence / conditions
- Exe (both seats): `99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A`
  (nested `85d4a2a`). Seat2 first attempt failed on the release-exe
  gate (sidecar manifest not copied to .114); full build dir copied,
  hash verified, rerun exit 0.
- Both seats: battle entry frame=5505, loop end frames=14000
  inBattle=1, exit 0, 207 captures each.
- Seat2 rollback: total 531, post-session 194, maxDepth 7,
  depth>=4: 69, depth7: 2 (loaded=7433 lastSaved=7440,
  loaded=8213 lastSaved=8220).
- Replay of the new seat2 trace (frames=8495, confirmed=1744):
  exit 0, battle entry 5501, loop end 14000 inBattle=1, 207 captures.
- Direct image review: seat1 f6000 battle intro, f13990 battle in
  progress (timer 32) — normal battle screens, not demo/CPU.

## Residual breakdown / mechanism
- The two post-session depth-7 events fall outside the dense capture
  window 8300-8500, so no capture exists at loaded-1 for either.
  This is a capture-window coverage artifact, not a determinism or
  display defect: replay-vs-reference comparisons all passed.
- Gate relaxation is forbidden; a same-condition rerun hoping a
  depth-7 event lands in the window is not a fix.

## Next correction
- Widen the dense capture window to 7200-8500 (covers the observed
  depth-7 range with margin) in the seat launchers, replay runner,
  and evidence assembly, then re-run live + replay + gate.
- No tag for this run. External NAT test remains gated on a live
  PASS.

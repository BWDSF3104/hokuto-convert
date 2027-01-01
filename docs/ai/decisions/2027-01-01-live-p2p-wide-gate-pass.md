# Live P2P wide-window gate PASS (2027-01-01)

## Verdict
- `visual_gate_check.ps1 -EvidenceDir evidence\vs2p_live_p2p_replay
  -ReferenceDir evidence\vs2p_latest_ref_replay_offset_wide
  -ReplayDir evidence\vs2p_live_p2p_replay_wide_replay`:
  **RESULT=PASS, failures=0, exit 0**.
- confirmed-comparison-count: 2614 (minimum 131). depth4 and depth7
  strict brackets PASS. any-seat-strict-bracket PASS (both seats).

## Evidence / conditions
- Dense capture window widened from 8300-8500 to **7200-8500**
  (capture points 1307) after the first live run failed only on
  depth7-strict-bracket (post-session depth-7 events at loaded 7433
  and 8213, outside the old window).
- Exe (both seats, .104 and .114): `99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A`
  (nested `85d4a2a`). Full build dir copied to .114; hash verified.
- Scenario: VS2P live P2P, StateLoadAt 4200,
  `asset_vs2p_charselect_p2.bin`, TargetFrames 14000,
  FrameDelay 8, RemoteInputHoldFrames 8, both seats input scripts.
- Both seats: battle entry frame=5505, loop end frames=14000
  inBattle=1, exit 0, 1307 captures each.
- Seat2 rollback: total 519, post-session 180, maxDepth 7,
  depth>=4: 161, depth7: 153.
- Replays (ref and live seat2 traces, offset 5505): exit 0,
  battle entry 5501, loop end 14000 inBattle=1, 1307 captures each.
- Direct image review: seat1 f6000 battle intro, f13990 battle in
  progress (timer 32); seat2 f13990 battle in progress (timer 31,
  Counter Hit!) — normal battle screens, not demo/CPU.

## Tag
- `gate-pass-20270101-live-p2p-wide-window` on the commit recording
  this result. Next: external NAT test feasibility check.

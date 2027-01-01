# Replay-offset gate PASS (2027-01-01)

## Verdict
- `visual_gate_check.ps1 -EvidenceDir evidence\vs2p_latest_114
  -ReferenceDir evidence\vs2p_latest_ref_replay_offset
  -ReplayDir evidence\vs2p_latest_114_replay_offset`:
  **RESULT=PASS, failures=0, exit 0** (checked 2027-01-01T17:51:12+09:00).
- confirmed-comparison-count: 414 (minimum 21). depth4 and depth7
  strict brackets PASS. any-seat-rollback-log PASS (both seats).

## Evidence / conditions
- Live evidence: `evidence/vs2p_latest_114` (seat1/seat2, 207 captures
  each, loop end frames=14000 inBattle=1, battle entry 5505).
- Replay evidence: `evidence/vs2p_latest_ref_replay_offset` and
  `evidence/vs2p_latest_114_replay_offset`, assembled from LOCAL_PLAY
  replays of the confirmed-input traces converted with `-Offset 5505`
  plus mash-script base frames below 5505.
- Replay exe: `scratch/build/release_ltcg_replay/ps2EntryRunner.exe`,
  SHA256 `99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A`,
  nested commit `85d4a2a`, manifest `a489da0dac933d01`.
- Scenario: VS2P, TargetFrames=14000, StateLoadAt=4200,
  FrameDelay 8, RemoteInputHoldFrames 8.
- Replay runs: ref exit 0 (loop end 14000 inBattle=1, battle entry
  5501, 207 captures); judge exit 0 (same). Gate compares replay
  captures against replay reference captures.

## Direct image review
- seat2 capture_f1000: intro explosion artwork, normal.
- seat2 capture_f6000: "DECIDE THE DESTINY" battle intro,
  Kenshiro vs Raoh, health bars — normal battle screen.
- seat2 capture_f13990: battle in progress, timer 31,
  "Counter Hit!", GOD FIST BLOW meters — normal.

## Tag
- `gate-pass-20270101-vs2p-replay-offset` on the commit recording this
  result. Next gate: external NAT test (premises recorded in
  decisions/2026-12-29-nat-stun-mqtt-design.md).

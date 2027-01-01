# Virtual pair / rematch result (2027-01-02)

Exe `PS2Recomp_unified_release_ltcg_114_virtual` (0AE115B7).
Both seats virtual input through the HID sampling path,
FrameDelay 8, hold 0, StateLoadAt 4200, VS2P asset.

## First pair (30000 frames)
- Confirmed-input traces: PASS (20296 common frames, 0 mismatches).
- State checksums: PASS (20296 common frames, 0 mismatches).
- Battle 1 entry: frame 5505 on both seats. Battle 1 ended
  before frame 29990 (capture shows PLAYER SELECT, 1 WIN).
  Battle 2 was not entered (virtual input ended at 29500).
- Defect found: the seat2 profile's CaptureFrames token was
  malformed (`{captures}` literal), so `-FrameDelay 8` did not
  take effect on seat2 (its lag was 2, not 8). Forward
  seat-log comparison FAIL (142 mismatches). This run is
  therefore not a clean FrameDelay-8 pair.

## Second pair (40000 frames, fixed profile)
- Battle 1 entry: frame 5505 on both seats.
- Battle 1 end: frame 17381 on both seats.
- Battle 2 entry: frame 18023 on both seats (rematch entry
  achieved identically).
- Session 2 continuity: FAIL. Seat1 stalled in
  charselect-sync peer-input waits (5s per frame) after
  battle end and timed out at 30 min; seat2 ran ahead
  (26112 seat entries vs seat1 24576). Confirmed traces and
  checksums diverge after session 2 (41 / 2236 mismatches in
  last-entry-per-frame comparison, which also mixes the two
  sessions' restarted GGPO frame counters).
- Conclusion: rematch entry is reproducible, but post-battle
  charselect-sync re-entry desyncs. This is a separate
  session-continuity issue, not an input-path issue.

## Checked / unchecked
Checked: virtual HID path on both seats, single-session
confirmed-trace and state agreement (first pair), negative
hold tests both directions, script regression replay PASS.
Unchecked: clean multi-session run with correct FrameDelay
on both seats; session-2 continuity; physical-controller
confirmation on both seats (.114 has no controller).

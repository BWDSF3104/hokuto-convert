# Negative hold tests, both directions (2027-01-02)

Exe: `PS2Recomp_unified_release_ltcg_114_virtual` SHA256
`0AE115B70B80FD18D9D60B65ED6E15E2A482A39309C4FADF2607928BB9330233`,
FrameDelay 8, StateLoadAt 4200, VS2P asset, TargetFrames 14000.
Both seats exit 0, loop end `frames=14000 inBattle=1`.

- Negative A (seat1 script hold 8 / seat2 virtual hold 0):
  `compare_seat_logs.py` FAIL (458 mismatches, first step 4223);
  `compare_state_checksums.py` FAIL (4296 mismatches);
  `check_seat_lag.py --delay 8` PASS (local delay is symmetric;
  hold affects the remote slot only, as designed).
- Negative B (seat1 script hold 0 / seat2 virtual hold 8):
  `compare_seat_logs.py` FAIL (3774 mismatches, first step 4200);
  `compare_state_checksums.py` FAIL (4296 mismatches);
  `check_seat_lag.py --delay 8` PASS.
- Historical check: the same tools FAIL on the preserved
  real-controller evidence (seat-log 479 mismatches,
  checksum 2664 mismatches), so detection is not new-run-only.
- Conclusion: the same-frame direct comparisons detect a
  one-seat hold asymmetry in both directions. Positive runs
  must use hold 0 on both seats.

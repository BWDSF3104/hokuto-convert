# Capture tagging judge result (2027-01-01 05:47-05:50 JST)

## Result
Gate FAIL, failures=33. No tag (gate adoption remains a user decision).

## Evidence (verified)
- Both seats exit 0 (05:50:03), battle entry frame=5505, loop end frames=14000
  inBattle=1, 207 fresh captures per seat.
- Judge tags (last entry per frame): seat1 predicted 100 / confirmed 107;
  seat2 predicted 57 / confirmed 150 (278 entries; rollback re-captures
  overwrite PNGs, last tag wins).
- Direct image review: seat1 f8300 and seat2 f8364 are normal battle screens
  (KENSHIRO vs RAOH, timers 40/39). Display is normal.
- seat1-rollback-bracket passed this run (events landed in the dense window).

## Failure composition
- seat2-reference x32 (confirmed-confirmed pairs only): f8364-f8371,
  f8380-f8383, f8424-f8434, f8484-f8497.
- depth7-strict-bracket x1 (no post-session depth>=7 event, as before).

## Hypothesis verdict
The hypothesis "confirmed-only comparison removes the 26 reference
divergences" is refuted: confirmed-confirmed pairs still diverge (32 frames,
worse than the previous run's 26). The tag measures only whether this step's
remote input slot was left at the 0xFFFF default by `synchronize_input` (or
the hold queue). GGPO fills predicted inputs by repetition, so a filled slot
does not mean the presented state is settled — a capture at a vsync boundary
shows the state as of the last forward step, which a later rollback may
rewrite. The relevant distinction (provisional vs settled presentation) is
not captured by this flag. Reference divergence is therefore a presentation-
timing artifact of rollback, not a per-step prediction artifact, and cannot
be removed by per-step tagging alone.

## Residual structural reasons (unchanged)
- depth7: post-session depth>=7 events are timing-dependent (0 in both
  revert runs; 107 in r15).
- seat1 bracket: local host, rare post-session rollbacks; passed this run
  only because events landed in the dense window.

## Next options (judgment material, not adopted)
1. Capture only after rollback settles (post-re-execution capture, as in the
   rollback-capture gate in onAdvanceFrame) — captures the settled state
   but changes capture timing semantics; needs a new reference retake.
2. Accept reference divergence as timing noise and relax the reference
   comparison (option C from judgment materials) — discards cross-run
   evidence.
3. Keep the gate as-is and accept timing-luck PASSes (r15 pattern).

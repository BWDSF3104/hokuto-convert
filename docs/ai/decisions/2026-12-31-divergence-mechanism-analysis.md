# Divergence mechanism analysis (2027-01-01, existing evidence only)

## Classification: (b) confirmed-input timing differs run to run

Evidence from seat err logs (judge `evidence/vs2p_latest_114/seat2_err.log`,
ref `evidence/vs2p_latest_ref/seat2_err.log`):

- Forward-path `[ggpo:seat]` inputs differ run to run: 62 of 80 frames in
  8320-8400 have different `sent`/`in0`/`in1`/`stepped`/`p2` values
  (e.g. frame 8334: judge in1=0x7fff, ref in1=0xffff; frame 8322-8326:
  judge sent=0x7fff, ref sent=0xffff). The hold queue feeds the remote
  slot with inputs from N calls ago, so forward presentation depends on
  network arrival timing.
- Rollback depths differ systematically: judge seat2 rollback events in
  8300-8450 are all depth 7 (8303/8318/8333/8348/8363/8378/8393/8408);
  ref events are depth 1-5 (8303:5, 8318:1, 8333:4, 8363:3, 8378:4,
  8393:1, 8408:1, 8423:2, 8438:1). The two runs correct inputs at
  different times.
- Both sides' final captures for divergent frames (f8394, f8334) were
  `resim=true`, yet the presented game state differs (judge f8394:
  Counter Hit by RAOH; ref f8394: KENSHIRO attacking with fire, timer
  39). A re-sim capture shows the presentation as of the re-simulation
  moment, which depends on when the correction arrived relative to
  presentation. It is not a deterministic function of the frame number.

## Ruled out
- (a) Determinism defect: re-sim uses confirmed inputs from GGPO; the
  settled state should be deterministic given the input scripts. No
  evidence of a simulation defect — the divergence tracks rollback
  timing, not simulation content.
- (c) Frame/state correspondence error: capture fires on vsyncTick after
  `run()` returns; both sides' captures are taken at the same vsyncTick.
  The correspondence is correct; the presented state at that tick is
  timing-dependent.

## Design proposal (not adopted; user decision required)

Compare captures aligned by confirmed-input state, not by fixed frame
number:
1. Record a per-frame state fingerprint at capture time (existing
   `[ggpo:state-checksum]` rdram hash, env-gated).
2. Gate matches judge captures to reference captures by fingerprint
   (same settled state), then compares PNG stats.
3. Minimum matched pairs: `max(10, ceil(10% of capture points))` —
   same floor as the settled comparison, so a hollow pass is prevented.
4. Negative tests to keep: black/missing/rollback-absent/hash-tampered
   captures FAIL; matched-pair count below minimum FAILs; missing
   fingerprint data counts as unmatched.

This preserves cross-run evidence without relying on fixed-frame
alignment. No gate change is made here.

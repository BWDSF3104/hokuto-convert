# Comparison design evaluation (2027-01-01, design only, not adopted)

## Fingerprint alignment: not viable on existing evidence

State-checksum data exists in seat err logs (`[ggpo:state-checksum]`,
judge seat2: 11453 entries / 8496 unique frames; ref seat2: 9678 /
8496). Measured match rates between judge and ref:

- Same-frame, last entry: 136/8496 (1.6%) overall; 0/196 in the dense
  capture window 8300-8500.
- Any-entry (hash appears in either run's entry list for that frame):
  136/8496 overall; 0/196 in the capture window.
- Hashes are unique per frame (0 collisions in both runs), so
  alignment by hash would be unambiguous — but there is nothing to
  align: the simulation states themselves diverge in the window.

Conclusion: fingerprint alignment cannot produce the required minimum
(`max(10, ceil(10% of capture points))` = 21) — it would find 0
matches. The minimum-count floor would correctly FAIL, but the method
itself is dead on this data. No instrumentation is needed to learn
this; the existing logs already show it.

## Confirmed-input replay comparison: feasible, moderate scale

Record the confirmed input sequence per frame (from `synchronize_input`
during rollback re-simulation in `onAdvanceFrame`, which uses confirmed
inputs only), replay deterministically from the StateLoadAt asset
using the existing rb-harness infrastructure (`run_rb_harness_114.ps1`,
already `pass=true, first_mismatch_frame=-1`), capture at fixed frames,
and compare replay-vs-replay. Both sides are deterministic replays, so
fixed-frame comparison becomes meaningful again.

- Implementation scale: moderate — input-sequence recording in
  `onAdvanceFrame` (new env-gated trace), replay driver reusing
  rb-harness, capture wiring into the replay loop. No GGPO or guest
  changes.
- Reference retake: required — replay reference must be taken from the
  same recorded input sequence (or the same live run's confirmed
  inputs), not from a live run.
- Hollow-pass risk: low — replay is deterministic; if inputs match,
  states match by construction, and PNG comparison then tests the
  presentation path only.
- Negative tests preserved: black/missing/rollback-absent/hash-tampered
  captures FAIL; replay determinism mismatch (`first_mismatch_frame`)
  FAILs; matched-pair minimum applies as before.
- Revert path: env-gated recording; replay driver is a separate tool;
  gate changes are confined to the comparison step.

## Recommendation (not adopted)

Replay comparison is the only option that restores cross-run evidence
without timing luck. Fingerprint alignment is dead on measured data.
Adoption is a user decision; no implementation is made here.

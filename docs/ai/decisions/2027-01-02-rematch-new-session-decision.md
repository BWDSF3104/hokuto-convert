# Rematch starts a new GGPO session (2027-01-02, user decision)

Design (supersedes session-continuity assumptions):

- Battle end closes the GGPO session.
- Rematch selection is synchronized with the same
  mechanism as charselect-sync (input sync, barrier
  + checksum).
- Battle 2 starts as a new GGPO session: frame
  numbers, input queues, and confirmed frames are
  initialized fresh; no carryover assumptions.
- Implementation reuses the existing charselect-sync
  mechanism; no new sync mechanism. The single-
  session PASS path (single sampling, sent=local)
  must not be broken.

Relation to the sema 4/10 stall: independent
(guest-side). Diagnostic iteration starts from just
before session 2 (new-session start point, i.e. the
resync barrier / new-session start), not from the
old continuity-based asset. Verification order:
LOCAL speed recovery -> pair run (battle 1 -> close
-> resync -> new session battle 2, same-frame direct
comparison only, session-boundary markers) ->
script regression + negative FAIL both directions ->
single final full run.

Unchecked: session-2 final state, 40000-frame
completion. Physical-controller final confirmation
on both seats is closed as impossible (single
person); final shape is .104 real controller +
.114 virtual input via the HID path
(2027-01-02-physical-controller-closure.md).

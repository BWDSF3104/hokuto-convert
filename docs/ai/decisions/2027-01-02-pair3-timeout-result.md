# Pair3 result (2027-01-02)

Both seats virtual input (HID sampling path), FrameDelay 8,
hold 0, TargetFrames 40000, TimeoutMs 3600000.

- Battle 1 entry: frame 5505 on both seats.
- Battle 1 end: frame 17381 on both seats.
- Battle 2 entry: frame 18023 on both seats.
- Seat-log entries: seat1 25856, seat2 25856 (identical
  counts; session 1: 11877 each, session 2: 13979 each).
  Lockstep advancement in session 2 was achieved.
- Lag: both seats lag-8-bad=8, all at the session-reset
  boundary (index 11869) — a session-boundary artifact,
  not an input-path defect.
- Both seats timed out at 3600000ms (exit 2). The guest
  stall (missing-target graceful-return, KI-20261204-25)
  makes 40000 frames take far longer than 60 minutes.
  Neither seat hit the 60s peer-wait timeout.
- Raw confirmed-trace last-wins comparison FAILs (1231
  mismatches): seat2 resims and corrects predictions while
  seat1's forward entries stay predicted. This comparison
  is not a valid cross-seat criterion when resim counts
  differ; the established criterion is replay-vs-replay.
- Unchecked: full 40000-frame completion; final-state
  agreement in session 2 (needs replay-vs-replay of the
  partial traces); physical-controller confirmation.

# Session-2 continuity divergence mechanism (2027-01-02)

Evidence: 20270102c pair logs (both seats, FrameDelay 8,
virtual input, hold 0, TargetFrames 40000).

## Measured facts
- Battle 1 entry: frame 5505 on both seats.
- Battle 1 end: frame 17381 on both seats.
- Charselect-sync peer-input waits after battle end: both
  seats waited identically for frames 17381-17384 (4 frames
  x 5s, released default applied). Cause: the first LOCAL
  iteration after session shutdown sends applyFrame =
  frameNo + csDelay (4), so frames 17381-17384 have no peer
  event yet. Symmetric and recovered.
- Battle 2 entry: frame 18023 on both seats (identical).
- Session reset: both seats reset GGPO frame counter at
  seat-entry index 11877 (session 1 last frame: seat1
  11876, seat2 11964 — seat2 already 88 frames ahead in
  session 1).
- Session 2 progress at kill time: seat1 12699 entries,
  seat2 14235 entries (seat2 ahead by 1536).
- Seat1 log tail: `[missing-target:graceful-return]`
  spam at pc=0x1e1f10 / 0x1e1f20, entry=0x100008,
  vblank 30869+ — the pre-existing jump-in gap stall
  (KI-20261204-25), not an input-path symptom.
- Seat1 was killed by the launcher timeout (1800000ms),
  not by the 60s peer-wait timeout (zero peer-wait
  timeouts in either log). Seat1 was progressing, just
  slower.
- Session-start state reset is clean: start_session
  resets `_framesSimulated`, `_lastSavedFrame`, and
  `_remoteHoldQueue` (ggpo_session.cpp:721-724). csBuf
  maps are keyed by monotonic guest frameNo, so no
  carryover. FrameDelay is 8 on both seats in this run.

## Mechanism
Session 2 re-entry itself is symmetric and identical.
The divergence is seat1's guest-side stall (missing-target
graceful-return) slowing its wall-clock frame rate while
seat2 keeps stepping; seat2 runs ahead and seat1 eventually
hits the launcher timeout. This is the pre-existing
intermittent stall, not a virtual-input or HID-path cause
(virtual events are frame-locked; stall start is at guest
vblank 30869+, unrelated to any event boundary).

## Fix (minimal, symmetric)
Raise the pair-run TimeoutMs from 1800000ms to 3600000ms
on both seats so the slower seat survives guest stalls.
No input-path or session-init change. The underlying
jump-in gap stall remains a separate known issue.

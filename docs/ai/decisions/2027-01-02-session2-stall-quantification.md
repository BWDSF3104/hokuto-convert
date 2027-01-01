# Session-2 stall quantification (2027-01-02)

Evidence: pair3 logs (both seats, FrameDelay 8, hold 0,
TargetFrames 40000, TimeoutMs 3600000). Both seats timed
out at 3600s with identical seat-entry counts (25856).

## Missing-target graceful-return counts
- seat1: 4288 events (0x1e1f10: 2144, 0x1e1f20: 2144),
  vblank 29846-32130.
- seat2: 4572 events (0x1e1f10: 2286, 0x1e1f20: 2286),
  vblank 29845-32146.
- Session 1 (vblank < 29845): zero events on both seats.
  The stall is session-2-specific and affects both seats
  equally — not a seat1-only defect.

## Wall-clock speed
- Session 1: 11877 entries in ~5-6 min (~35 entries/s).
- Session 2: 13979 entries in ~54 min (~4.3 entries/s),
  about 8x slower than session 1.
- Remaining 21977 entries at session-2 speed would take
  ~85 min more (~2.5 h total). A blind full rerun is not
  recommended; the known desync episode recovers, but
  slowly.

## Address classification
- 0x1e1f10 / 0x1e1f20 are known graceful-return stubs
  (word=0x03E00008, `jr $ra`; jumpin-autoop-resume task:
  registration unnecessary because ra-return is identical
  to execution). They are NOT KI-20261204-25's 0x1e1a70.
- The flood is a symptom of blocked wait (sema system),
  per existing classification (2026-12-04-main-run18):
  registering them would be symptom avoidance (prohibited).
  No registration is made here.
- The vblank 29845-32146 region matches the known
  battle-#2 desync episode signature (recovery possible).

## Session-2 final-state determination
Not determinable from existing traces alone: seat2's
confirmed-input trace is fragmented by resim re-saves
(288 frame-decrease segments), so a clean session split
is impossible; seat1's trace splits cleanly into 2
segments. Session-2 final state remains unchecked.

# Spin-diag: gate-clearer body confirmed (2027-01-02)

Run: `local-diag-spindiag-20270102` (LOCAL_PLAY,
PS2X_SPIN_DIAG=1, spin-diag exe). Snapshot at the
200th graceful-return event, vblank=29936:

- thread 1 (main): pc=0x1e1f10, ra=0x1d570c,
  entry=0x100008, status=0 (running, spinning).
- thread 2: pc=0x1027a8, ra=0x2984b4,
  entry=0x2984a0, status=2, waitReason=2 (sema),
  waitSemaId=4.
- thread 3: pc=0x1027a8, ra=0x29db1c,
  entry=0x29daf0, status=2, waitSemaId=9.
- thread 4: pc=0x1027a8, ra=0x29d7e8,
  entry=0x29d7b0, status=2, waitSemaId=10.
- sema 4: count=0, waiters=1, lastSignaler=1,
  signalCount=25487.
- sema 10: count=0, waiters=1, lastSignaler=1,
  signalCount=34.

## Determination
Threads 2 and 4 are in exactly the same wait
state as the 2026-12-04 main-run18 stop
(0x28a1cc, vblank 64006): WaitSema at pc=0x1027a8
on sema 4 and sema 10. The vblank-29837 stall is
the same stop family, reached in the battle-2
region instead of the earlier phase. Thread 1
signals both semas (lastSignaler=1) but is stuck
spinning in the sub_001D5720 handler dispatch,
so the record-manager destroy->create path that
should release threads 2/4 never completes.

## Consequence
This is the known main-run18 sema 4/10 stop, not
a new defect. Fixing it requires the record
manager lifecycle / signal-path investigation
already scoped in 2026-12-04-main-run18, not a
single-line change and not stub registration.
Session-2 speed and 40000-frame completion remain
unchecked. Physical-controller final confirmation
on both seats is closed as impossible
(2027-01-02-physical-controller-closure.md).

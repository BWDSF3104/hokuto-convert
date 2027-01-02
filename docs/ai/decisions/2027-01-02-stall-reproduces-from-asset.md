# Stall reproduces from the session-2 asset (2027-01-02)

Asset `asset_session2_18000.bin` (frame 18000,
state-dump ok=1). LOCAL load diagnostic:
- 1187 missing-target graceful-return events,
  last at vblank 30570.
- spin-diag at vblank 29936: identical thread
  states (thread 1 pc=0x1e1f10 spinning, thread 2
  sema 4, thread 3 sema 9).
- sema 10 signals at vblank 29822, 29824, then
  29959: signaling is thinned, not absent. Thread 1
  spends its time in the sub_001D5720 spin loop, so
  sema 10 signals (and the gate-clearing work they
  enable) are starved.

The asset captures the relevant state; no
battle-1 replay is needed for iteration. Next:
thread priorities (preemption gate) from the
spin-diag snapshot.

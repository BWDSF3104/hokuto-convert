# sema 10 signal stop (2027-01-02)

From the spin-diag snapshot (vblank 29936):

- sema 4: signalCount=25487, lastSignalVblank=29935,
  lastSignaler=1 — signaling continues.
- sema 9: signalCount=632, lastSignalVblank=29836.
- sema 10: signalCount=34, lastSignalVblank=29824 —
  signaling stopped 13 vblanks before the spin onset
  (29837).

Cross-reference with 2026-12-04 main-run18:
identical wait states (thread 2 sema 4, thread 4
sema 10, pc=0x1027a8), same record-manager
destroy->create gap hypothesis. Difference: main-run18
stopped at vblank 64006; the current stall is at
29837 in the battle-2 region. No rejected approach
(scheduler body 1-3) is revisited.

New evidence: sema 10 signaling stops while sema 4
signaling continues, so the missing event is
specific to the sema 10 signal path. PS2X_SEMA_DIAG
logging (signal/wait caller pc for sema 4/9/10)
was added to identify the signaler and the last
signaling event before 29824.

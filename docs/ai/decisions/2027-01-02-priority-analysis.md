# Priority analysis of the spin stall (2027-01-02)

spin-diag snapshot (vblank 29936, load-from-asset run):
- thread 1 (main): initPrio=0, curPrio=1 — highest.
- thread 2: prio 8 (sema 4 wait).
- thread 3: prio 4 (sema 9 wait).
- thread 4: prio 4 (sema 10 wait).

Preemption (`requestPreemptionIfHigher`) requires the
woken thread to have strictly higher priority (smaller
number) than the running thread. Thread 4 (prio 4)
cannot preempt thread 1 (prio 1) — by design, as on
real hardware. The stall is therefore not a
preemption bug.

Mechanism: thread 1 spins in the sub_001D5720
handler-dispatch loop while the gate
`[gp-0x7BA4][+0xC4]` is non-zero. Thread 1 signals
sema 10 only from a separate code path, so thread 4
runs rarely and the gate-clearing work is starved.
The next step is to trace thread 4's post-wake path
and what writes the gate — module-scale
investigation, not a single-line fix. Stub
registration remains prohibited (symptom avoidance).

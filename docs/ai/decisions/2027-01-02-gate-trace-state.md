# Gate trace state (2027-01-02)

.104 job stop re-imposed (user instruction);
running .114 rebuild (gate-diag-judge-114-20270102)
finishes normally.

Current reach:
- Stall reproduces from the session-2 asset
  (frame 18000); spin-diag states identical.
- Thread 1 (prio 1) spins in the sub_001D5720
  handler-dispatch loop; thread 4 (prio 4) cannot
  preempt. Sema 10 signals are thinned (29822,
  29824, 29959), not absent.
- PS2X_GATE_DIAG added: gate [gp-0x7BA4][+0xC4]
  value/pointer transitions sampled from the
  spinning thread; sema-signal log now includes
  caller ra. Rebuild running on .114.
- Next: from-asset diagnostic with GATE_DIAG to
  identify the gate writer and thread 4's post-wake
  path, then one minimal fix.

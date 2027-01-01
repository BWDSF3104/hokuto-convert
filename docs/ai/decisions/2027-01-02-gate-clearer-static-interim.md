# Gate-clearer static analysis, interim (2027-01-02)

- gp = 0x304070 (from 2026-12-04 main-run18 record).
  Gate pointer slot = gp - 0x7BA4 = 0x29C4CC; gate
  field = [slot] + 0xC4.
- 0x29C4CC is also a code address in generated code,
  so the pointer slot is a data word whose value is
  only known at runtime. Static enumeration of the
  writer is therefore not feasible from generated
  code alone; a runtime dump is required.
- Cross-reference with 2026-12-04 main-run18: that
  stop (0x28a1cc, vblank 64006) was classified as
  sema4/sema10 WaitSema waits (threads 2 and 4,
  pc=0x1027a8, wait=2 id=4 / id=10), with the
  record-manager destroy->create gap as the suspected
  cause. No new evidence yet shows the vblank-29837
  stall is the same stop; the r013 dump diagnostic
  (PS2X_R013_TARGET_VBLANK=31000) will decide.
- Rejected approaches (scheduler body 1-3) are not
  revisited without new evidence.
- Diagnostic running: `local-diag-dump31000-20270102`
  (LOCAL_PLAY, dump at vblank 31000).

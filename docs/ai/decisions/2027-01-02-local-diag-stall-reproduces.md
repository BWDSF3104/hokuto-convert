# LOCAL diagnostic: session-2 stall reproduces without GGPO

Run: `local-diag-32001b-20270102`, LOCAL_PLAY, mash/virtual
scripts, StateLoadAt 4200, TargetFrames 32001, TimeoutMs
1200000. Exit 2 (timeout kill at 20 min).

Result:
- 1249 `[missing-target:graceful-return]` events
  (pc=0x1e1f20, word=0x03E00008 `jr $ra`,
  ra=0x1d575c, entry=0x100008), first at vblank
  29837 — the same signature and onset as pair3
  (first vblank 29846).
- The stall reproduces in LOCAL mode with no GGPO
  session, no peer, no charselect-sync. The blocked
  wait is a pure guest-code issue: sub_001D5720's
  jalr to an unregistered stub spins through
  graceful-return.

Consequences:
- Session-continuity / GGPO initialization is not
  the cause. Fixing the input path cannot restore
  session-2 speed.
- Registration of 0x1e1f10/0x1e1f20 remains
  prohibited (symptom avoidance). The remaining
  candidate family is the generator-side jalr
  target (prior candidates 0x1e2150/0x1e2160,
  sub_001E20C0 family), which needs its own
  investigation.
- Unchecked: session-2 final state, 40000-frame
  completion, physical controller.

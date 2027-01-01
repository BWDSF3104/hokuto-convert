# Session-2 blocked wait body (2027-01-02)

Evidence: pair3 logs (both seats). Wait-type breakdown
by session (entry index 11877 = boundary):

- peer-wait: 0 in both sessions, both seats.
- charselect-sync: 7/6 (s1), 1/1 (s2) — the 4x5s
  peer-input waits at frames 17381-17384 only.
- sema/deadlock waits: 0.
- frames-ahead / rollback: present in both sessions,
  no session-2 excess (seat2: 49/39, 64/64).
- missing-target:graceful-return: 0 in session 1;
  4305 (seat1) / 4588 (seat2) in session 2.

## Body
The blocked wait is the guest-side missing-target
graceful-return spin loop itself (thread 1,
pc=0x1e1f10/0x1e1f20, word=0x03E00008 `jr $ra`,
ra=0x1d570c/0x1d575c, entry=0x100008), first at
vblank 29846, last at vblank 32130. Guest advances
only ~0.7 vblank/s in that range (2284 vblanks over
~54 min). No peer, charselect, or sema wait is
involved; both seats are equally affected, so the
slowdown is guest-side, not GGPO/input-side.

## Fix direction
Registration of 0x1e1f10/0x1e1f20 is prohibited
(symptom avoidance; graceful-return already handles
them). The candidate family is sub_001D5720's jalr
to an unregistered stub (prior candidates
0x1e2150/0x1e2160, sub_001E20C0 family). A
discriminating diagnostic (LOCAL single-seat run to
vblank 32000) decides whether the stall reproduces
without GGPO: if yes, it is a pure guest-code issue;
if no, it is GGPO/session-continuity related.

## Trace session boundary
`ggpo_session` now writes a `SESSION <n>` marker
line into the confirmed-input trace at every
startSession, so next runs can split sessions
reliably. Unchecked: session-2 final state,
40000-frame completion, physical controller.

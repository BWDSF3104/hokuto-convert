# VS2P revert judge result (2027-01-01 04:08-04:11 JST)

## Result
Gate FAIL, failures=28. No tag.

## Evidence (verified)
- Both seats: exit 0, battle entry frame=5505, loop end frames=14000 inBattle=1.
- 207 fresh captures per seat (04:08:39-04:11:23), min size 191729 bytes.
- Manifest exe SHA256 `2184AAF835D4116B292B69A2D0AE5B30F384B499C3EDFC9EC809945867C10A0E`, commit `305ee44`, FrameDelay 8, hold 8.
- Direct image review: seat1 f8300 and seat2 f8360 are normal battle screens (KENSHIRO vs RAOH, timers 40/39, mid-action). Display is normal; this is not a black-screen or presentation failure.

## Failure classification
1. seat2-reference x26 (f8360-f8384, f8497, f8498, f8500): judge frames are brighter / higher color counts than the same-numbered reference frames. This is capture-timing divergence (predicted vs confirmed state at the vsync boundary), not stale files: CaptureDirs were dedicated per run and cleaned before launch, and all 207 captures per seat were fresh. Rollback counts differ between runs (ref seat2 429, judge seat2 308; ref seat1 0, judge seat1 2) with identical exe and conditions — run-to-run confirmation-timing nondeterminism.
2. depth7-strict-bracket: no post-session (loaded > E=5505) depth>=7 event in either run. All depth>=7 events (ref 12, judge 9) occur at loaded<=5505 (char-select sync phase). The r15 run did produce post-session depth 7 at loaded 8393-8468, so post-session depth 7 is timing-dependent, not reliably reproducible in this harness configuration.
3. seat1-rollback-bracket: seat1 has only 2 post-session events, none strictly bracketed (dense captures cover only 8300-8500).

## Hypothesis verdict
The hypothesis "stale files in shared CaptureDir cause the divergence" is refuted. The changed condition (dedicated CaptureDir only) did not remove the divergence.

## Recommendation (judgment point)
Fixed-frame reference comparison is inherently fragile for live P2P because confirmation timing varies run to run. Options: (a) keep the gate and accept that a PASS requires timing luck (rerun until depth-7 post-session events land in the dense window); (b) revise the depth-7 post-session requirement to require depth>=4 post-session strict bracket plus depth>=7 observed anywhere (pre- or post-session) — this matches what r15 actually evidenced in spirit; (c) change capture strategy (e.g., capture only confirmed steps) — previously tried (confirmed-only capture, nested `51f5751`), which dropped captures to 104/98 and was reverted (`305ee44`). Option (b) is recommended: it preserves the depth-4 post-session strict bracket (the meaningful rollback-correctness evidence) and the depth-7 observation (structural-cap evidence), without requiring both in the same dense window. This is a gate-criteria change and needs a user decision; no identical-condition rerun is planned.

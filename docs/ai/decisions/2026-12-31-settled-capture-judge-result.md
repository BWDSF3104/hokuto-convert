# Settled (resim) capture judge result (2027-01-01 07:02-07:07 JST)

## Result
Gate FAIL, failures=30 (all seat2-reference, settled-settled pairs).
No tag (gate adoption remains a user decision).

## Evidence (verified)
- Both seats exit 0 (07:07:19), battle entry frame=5505, loop end
  frames=14000 inBattle=1, 207 fresh captures per seat.
- Exe SHA256 `D720D8F8F8F6CD44CA263F477F52C7B50865BA32F6FED119E4660D28A96F8530`,
  manifest `f47e3a685d7aaf8a`, nested commit `0a408a0`.
- Settled comparisons: 63 (minimum 21) — PASS.
- depth4-strict-bracket PASS, depth7-strict-bracket PASS this run
  (seat2 post-session events=184, unlike earlier runs with 0 post-session
  depth>=7). seat1-rollback-bracket PASS (post-session events=0, exempt).
- Direct image review: seat1 f8300 and seat2 f8394 are normal battle
  screens (idle stance / Counter Hit). Display is normal.

## Failure composition
- seat2-reference x30 (settled-settled): f8334-f8339, f8364-f8368,
  f8379-f8385, f8394-f8399, f8424-f8429.

## Hypothesis verdict
The hypothesis "re-sim (settled) captures agree between runs" is refuted:
settled-settled pairs still diverge in 30 frames. The most plausible
mechanism is GS raster lag during re-simulation: snapshot() reads the live
framebuffer after run() returns, but during fast re-simulation the GS may
not have redrawn for that vsync yet, so the capture shows a stale
framebuffer rather than the re-simulated state. The per-step predicted flag
(B option) and the resim flag both fail to remove divergence because the
divergence is a presentation-timing artifact, not an input-confirmation
artifact.

## Residual
Reference comparison at fixed frame numbers is inherently fragile for live
P2P: even settled captures diverge run to run. Bracket/depth checks are
timing-dependent as well (depth7 passed this run, failed in all previous
runs). The gate as currently written cannot PASS reliably on live P2P
evidence; only r15 ever passed (checkpoint exe, dense window).

## Next options (judgment material, not adopted)
1. Capture after GS settles (wait for vsync redraw completion before
   snapshot during re-sim) — needs GS-side quiescence signal.
2. Relax reference comparison (option C) — discards cross-run evidence.
3. Keep the gate and accept timing-luck PASSes.

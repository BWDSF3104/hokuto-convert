# Gate revision judgment materials (2027-01-01, existing evidence only)

No new runner runs. No gate change, no adoption, no tag. This file is judgment material only.

## Cross-run failure composition (re-derived from surviving gate_result.json)

| Run | Verdict | Failures | Dominant kinds |
|---|---|---|---|
| r15_p2p_capture | PASS | 0 | — (seat2 post-session depth>=7: 107 events) |
| r10_hold8 | FAIL | 333 | reference-divergence 330, depth4-bracket 1, rollback-bracket 1 |
| r11_fd8_judge | FAIL | 337 | reference-divergence 334, depth4-bracket 1 |
| r11_fd8_ref | FAIL | 1618 | reference-divergence 1614 (self-gated against wrong reference; do not use as a run quality signal) |
| vs2p_latest_114 (revert judge) | FAIL | 28 | reference-divergence 26, depth7-bracket 1, rollback-bracket 1 |
| r9_delay8 | FAIL | 5 | rollback-bracket 2, depth4-bracket 1 |
| r8/r7/r5/r3 | FAIL | 1-3 | rollback-bracket only (sparse capture sets, no dense window) |
| current_ggpo_evidence_20261226b | FAIL | 30 | nonblack 28 (display defect era) |
| r2 | FAIL | 30 | nonblack 30 (display defect era) |

Record-only runs (evidence overwritten by later runs sharing `evidence/vs2p_latest_114/`; counts from decision records, not re-derived):
- 149: seat1-reference 90, seat2-reference 58, seat1-rollback-bracket 1.
- 32: seat2-reference only (depth4/depth7 brackets PASS).
- 62: seat2-reference only (depth4/depth7 brackets PASS).
- 39: seat2-reference 38, depth7-bracket 1 (depth4 PASS).

## Depth distribution (pre-session = loaded <= E=5505, post-session = loaded > E)

- vs2p_latest_114 judge: seat2 total 308 (pre 257: d>=4 26, d>=7 9; post 51: d>=4 2, d>=7 0). seat1 total 2 (both post, depth 1-2, loaded 7358/7373).
- vs2p_latest_ref: seat2 total 429 (pre 294: d>=7 171 in r15-style counts — see r15 row; post 163: d>=7 107 for r15). For the revert ref: post d>=4 = 11, post d>=7 = 0.
- r15 (only PASS): seat2 post d>=4 136, post d>=7 107 — dense-window capture (8300-8500) plus checkpoint exe produced many post-session depth>=7 events. Revert runs produce post d>=7 = 0 in both seats.
- Conclusion: post-session depth>=7 is timing-dependent, not reliably reproducible in this harness configuration. Post-session depth>=4 is also sparse in revert runs (judge 2, ref 11).

## Reference-divergence correlation

Judge seat2 divergence frames: 8360-8384, 8497, 8498, 8500. Rollback events in 8300-8500: 7 (loaded 8303, 8333, 8378, 8393, 8423, 8468, 8483). Divergence frames 8360-8377 have no rollback event — divergence is predicted-vs-confirmed presentation state at the vsync boundary, not rollback-event-correlated at capture granularity. Identical exe and conditions give different rollback counts (ref seat2 429 vs judge 308), so fixed-frame reference comparison measures run-to-run confirmation timing, not correctness.

## Re-gate simulation (existing gate_result failures, no new runs)

- Option A (drop depth7-bracket requirement): vs2p_latest_114 28 -> 27; r10/r11 unchanged (they fail on depth4/reference, not depth7). No run becomes PASS.
- Option C (drop reference-divergence checks): r10 333 -> 3, r11_judge 337 -> 3, vs2p_latest_114 28 -> 2 (depth7 + seat1 bracket remain).
- A+C: vs2p_latest_114 -> 1 (seat1-rollback-bracket only); r10 -> 3, r11_judge -> 3.
- Negative tests (test_visual_gate_check.ps1, 2027-01-01): ALL PASS — black final frame, missing rollback log, tampered hash, missing menu capture, missing loop_end, no-reference, divergent reference all FAIL as required. Any relaxation must preserve these.

## Options

### A. depth>=7 observation pre/post agnostic; post-session depth>=4 strict bracket required
Proves: structural depth cap observed (anywhere) + post-session rollback correctness via bracket. Loses: proof that depth-7 rollback is bracketed in the battle phase. Evidence: post-session depth>=7 is 0 in both revert runs but 107 in r15 — the requirement is timing luck, not a stable property. Simulation: alone, changes nothing (27/28 remain).

### B. Tag captures with confirmation state; compare confirmed-state captures only
Proves: same-state comparison (no predicted-vs-confirmed mismatch). Loses: nothing in principle, but requires runner changes (capture must record whether the frame was predicted/confirmed at vsync boundary) and a new reference retake. Cannot be re-gated on existing evidence — captures do not record confirmation state. Previous attempt (confirmed-only capture, nested `51f5751`) dropped captures to 104/98 and was reverted (`305ee44`); a tagging approach (capture always, record predicted/confirmed flag) avoids that drop.

### C. Drop reference-divergence checks; keep nonblack + bracket/depth checks
Proves: display non-black + rollback bracket correctness. Loses: any cross-run state-equality evidence (the gate becomes a single-run sanity check). Simulation: r10/r11 collapse to 3 failures each; vs2p_latest_114 to 2. This is the largest single change in effect, but it discards the only cross-run consistency signal.

## seat1 rollback-bracket

Seat1 is the local host: peer input confirms immediately, so post-session rollbacks are rare (judge 2 events, ref 0, r15 0). Judge events are at loaded 7358/7373 — outside the dense capture window (8300-8500) and outside sparse points (1000, 3000, 4500, 6000, 13700, 13990), so strict bracket (capture at loaded-1 and in (loaded, lastSaved]) is structurally impossible for these events regardless of gate wording. The any-seat bracket check (seat2 passes) already covers this; the per-seat seat1 check is the only failure of this kind in vs2p_latest_114.

## Appendix: seat1 bracket / depth7 option numbers (2027-01-01, existing evidence)

Simulated from surviving seat err logs with the gate's strict-bracket rule
(capture at loaded-1 and in (loaded, lastSaved] or lastSaved+1, post-session
= loaded > E=5505):

- depth>=7 anywhere vs post-session only: vs2p_latest_114 seat2 has 9
  depth>=7 events, all pre-session (post-session: 0). r15 seat2 has 278
  anywhere / 107 post-session. r10 seat2: 1 anywhere / 0 post. Pre/post-agnostic
  depth>=7 observation would pass on vs2p_latest_114 (9 events) and r15, but
  not on r10/r11 (0-1 events).
- Post-session depth>=4 strict bracket: true only for r15 seat2 and
  vs2p_latest_114 seat2. Every other run is false — sparse capture sets
  (17 points) almost never catch loaded-1; the dense 8300-8500 window is
  what makes bracketing possible.
- seat1 any-bracket: false in every VS2P run (judge seat1 events at loaded
  7358/7373, outside the dense window). seat1 is the local host and rolls
  back rarely (0-2 events vs seat2 308-457), so a per-seat seat1 bracket
  requirement is structurally unsatisfiable in VS2P runs; the existing
  any-seat check already covers this.

## Recommendation (not adopted)

Option B (confirmation-state tagging) is the only option that preserves the cross-run comparison signal without depending on timing luck. Option A alone buys nothing measurable. Option C is the fallback if B proves too invasive, but it discards cross-run evidence. No gate change is made here; the user decides.

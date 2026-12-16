# C1 adoption: EE timer lazy evaluation default ON (flush mask 31) — 2026-12-16 user decision

## Decision

User decision 2026-12-16 (adoption): **C1 (lazy evaluation + flush mask=31) is adopted as the default behavior.**
- `PS2X_EE_TIMER_LAZY`: default **ON** (unset = ON). Disable path preserved: explicit `PS2X_EE_TIMER_LAZY=0`.
- `PS2X_EE_LAZY_FLUSH`: default **31** (READ|WRITE|QUERY|VBLANK|DEADLINE, all flush points). Env override preserved.
- `PS2X_EE_LAZY_SCOPE`: default `all` (0) unchanged.
- Shortfall vs the ~1.3ms/frame target (measured 0.95±0.16ms wall) is to be closed by separate candidates (pre-measurement first, one at a time, effect/risk order).

## Supersedes

- `docs/ai/decisions/2026-12-16-c1-ee-timer-lazy-evaluation-probe.md` §処遇: 「probe は既定化候補にしない。`PS2X_EE_TIMER_LAZY` は既定OFFのまま（env opt-in のみ・package は env OFF）」および「P1a drift 0 検証は moot」 — both superseded by this adoption (gate passed with the Build 2 flush mechanism; P1a verification is due again, see below).
- The historical probe-phase records (default OFF, env opt-in) remain valid as history; the current default is ON per this entry.

## Evidence basis (summary; details in task 2026-12-16-c1-pursue-determinism-fix.md)

- Isolation: divergence cause = timer deferral alone (scope=timers FAIL 0/16496 frame 0; scope=ipugif PASS 16496/16496 = IPU/GIF deferral determinism-neutral).
- Build 2 parameterized flush mechanism (vendor 95a27e9): mask=31 restores exact determinism.
- Matrix (dev exe): all-5-bit mask required (single bits insufficient; mask=0 reproduces the old divergent probe exactly).
- Absolute gate (Release LTCG, manifest 47d086b459d2ffab): OFF sanity + ON mask=31 both gate 0x15adf9999b186a51, cross-run 16496/16496, regression vs old exe OFF clean.
- A/B (3+3 interleaved): wall 256.3s → 235.3s = **0.95±0.16ms/frame (t≈6, significant)**; counter estimate 2.13ms/frame; gap ~1.18ms/frame unexplained (2-seat sync-wait masking is the leading candidate; per-frame instrumentation not yet present). Gate hash reproduced in all 6 A/B runs.
- R ≈ 18.7 MMIO/query flushes per frame, flush cost 3.7µs/frame (overhead negligible; R demoted to auxiliary metric per batch-5).
- H-BLNK/SBUS: no CLKS=3 usage observed in trace window; full match achieved without gate/SBUS implementation (not a divergence factor for this workload).

## Conditions attached to this decision

1. **Post-flip Release LTCG gate re-verification**: default-ON runs must reproduce gate 0x15adf9999b186a51 + cross-run exact match; env-disable path (`PS2X_EE_TIMER_LAZY=0`) must still reproduce the baseline.
2. **Package re-creation** with the default-ON configuration; report SHA256 + contents. Tonight's external-connection prep must not be disturbed; the actual external connection is NOT performed.
3. **P1a drift 0 verification** is due (adoption makes it non-moot): P1a (gsVram save-copy skip) is active in all judgment runs above (remainder sections gsVram=0) with drift 0 / rate 1.0 / cross-run exact match — recorded as verified by existing Release evidence; the post-flip gate re-run re-confirms it under the adopted default.
4. Shortfall candidates: pre-measurement first (save 3-way split, residual step profile, LLC/DTLB if needed); implement one at a time in effect/risk order with A/B; no planned values without measured evidence (rolling base / non-temporal store flagged optimistic by external review); IPU/GIF batching re-evaluated with the IPU naming fix (note: IPU/GIF advance is already deferred inside the adopted C1 scope=all configuration — ipu+gif ≈ 66% of the per-call cost).

## Status

- Flip implemented in scratch vendor tree (EeScheduler.cpp env parsers); Release LTCG flip build + gate re-verification + package re-creation tracked in task 2026-12-16-c1-pursue-determinism-fix.md (adoption execution section).
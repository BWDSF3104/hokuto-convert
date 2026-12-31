# Capture confirmation tagging (B option, provisional, 2027-01-01)

## Hypothesis
Reference divergence (26 frames in the revert judge run) disappears when
reference comparison only compares confirmed captures.

## Changed conditions (only these)
1. Capture tagging: `capture_tags.json` (JSONL, `{"frame":N,"predicted":bool}`,
   last entry per frame wins) written by the capture block in `step()`.
   `predicted` is set by the GGPO session before `step()`: true when the
   remote slot was left at the 0xFFFF released default by `synchronize_input`
   (or the hold queue); false on re-simulation (confirmed inputs only) and
   for solo sessions. Capture firing is unchanged (unconditional).
2. Gate reference comparison only compares confirmed-confirmed pairs.
   Minimum confirmed-confirmed comparisons: `max(10, ceil(10% of capture
   points))` (207 points -> 21). Basis: the dense window holds 201 of 207
   points and prediction bursts are transient, so confirmed captures should
   dominate; the floor prevents a hollow pass when most captures are
   predicted or tags are missing (missing tags count as unconfirmed).

## Implementation
- Nested commit `24e8bec`: `ps2_runtime.h` (`setStepPredicted`/`stepPredicted`),
  `ps2_runtime.cpp` (tag append + `predicted=` in `[r013:capture]` log),
  `ggpo_session.cpp` (flag set in `advanceOneFrame` and `onAdvanceFrame`).
- Gate: `tools/run/visual_gate_check.ps1` (`Get-CaptureTags`, confirmed-only
  reference comparison, `confirmed-comparison-count` check).
- Tests: `tools/run/tests/test_visual_gate_check.ps1` ALL PASS, including new
  negatives: all-predicted -> FAIL, missing capture_tags.json -> FAIL.
  Fixtures write all-confirmed tags.

## Build
Release LTCG on .114 (`release-ltcg-tag-114`, profile `release-ltcg-nat-114`):
exe 58,056,704 bytes, 2027-01-01 05:16:23 JST, SHA256
`C740249068DD9251ABEE4547DD9719507BC65E1E1A53BF9094C52CD6DC1616B1`,
copied to `scratch/build/release_ltcg_tag/` (hash verified locally).

## Jobs
- Reference retake: `vs2p-tag-ref-seat2-114` (profile `vs2p-latest-ref-seat2-114`)
  and `vs2p-tag-ref-seat1-104` (pid 19424, `release_ltcg_tag` exe).
  CaptureDirs cleaned before launch (local `kilo-safe-rmdir`; .114 via
  `vs2p-ref-clean-seat2-114` cleanup profile).
- After reference assembly (exe hash `C7402490...`, nested commit `24e8bec`),
  judge run with the same exe and per-run CaptureDirs, then gate against the
  new reference. PASS does not imply a tag: gate adoption/tagging remain
  user decisions.

## No gate adoption
This is a comparison-condition correction, not a gate relaxation. Depth7
and seat1 bracket checks are unchanged; residual failures are recorded with
structural numbers (seat1 events outside the dense window; post-session
depth>=7 = 0 in revert runs).

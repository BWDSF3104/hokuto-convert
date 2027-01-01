# Replay offset ref result (2027-01-01)

## Ref replay (offset 5505)
- Job `bgp_2cfbe70f8001Y3RoIPItFfS1Wv` (pid 4500) exited 0.
- `scratch/replay_offset_ref_err.log` (26,370 bytes):
  `[local] loop end frames=14000 inBattle=1`;
  `[local] battle entry frame=5501 (no session - local step continues)`.
- Captures: 207 PNG in `docs/ai/tmp/replay_offset_ref/captures`
  (frames 1000, 3000, 4500, 6000, 8300-8500, 13700, 13990).
- Exe `99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A`
  (nested `85d4a2a`); converted scripts from
  `evidence/vs2p_latest_ref/confirmed_input_trace_seat2.txt`
  (frames=8495, confirmed=1148).

## Push verification
- `git push origin experiment/r010-callback-stack-isolation`:
  `a2832cf7..4024fd8b`.
- `git ls-remote` shows remote HEAD
  `4024fd8bb455a016221c0d5f7aca954fbeaa2066`, equal to local HEAD.
- Branch is in sync (no ahead/behind).

## Uncommitted changes (not committed, by design)
- 395 entries total, none related to the interruption record:
  `runner_config/` 301, `docs/` 41, `tools/` 40, root-level files 13.
  The converter fix (`3ed1f717`) and interruption record (`4024fd8b`)
  are already committed and pushed; converted scripts under
  `docs/ai/tmp/` are gitignored.

## Next first move (on resume)
1. Start the judge replay with `-LogPrefix replay_offset_judge` and
   `docs/ai/tmp/replay_offset_judge/{p1,p2}.txt` (replay exe).
2. Assemble replay evidence into new dirs `vs2p_latest_ref_replay_offset`
   and `vs2p_latest_114_replay_offset`, then run
   `visual_gate_check.ps1 -EvidenceDir evidence\vs2p_latest_114
   -ReferenceDir evidence\vs2p_latest_ref_replay_offset
   -ReplayDir evidence\vs2p_latest_114_replay_offset`.
3. Record the verdict and residual breakdown; direct-image-review both
   seats plus contact sheet. Tag only on PASS.

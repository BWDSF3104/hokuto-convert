# Replay offset rerun interruption record (2027-01-01)

## Reached point
- Converter frame-alignment fix implemented and committed as `3ed1f717`
  (`tools/run/confirmed_trace_to_scripts.py`): `-Offset` adds the GGPO-to-local
  frame offset; `-BaseP1`/`-BaseP2` mash scripts supply pre-session frames
  clipped to `en <= Offset`.
- Traces converted with `-Offset 5505` (8495 + 5505 = 14000):
  - ref `evidence/vs2p_latest_ref/confirmed_input_trace_seat2.txt`:
    frames=8495, confirmed=1148, forward_only=7347.
  - judge `evidence/vs2p_latest_114/confirmed_input_trace_seat2.txt`:
    frames=8495, confirmed=2729, forward_only=5766.
  - Outputs: `docs/ai/tmp/replay_offset_ref/{p1,p2}.txt`,
    `docs/ai/tmp/replay_offset_judge/{p1,p2}.txt` (tmp, gitignored).
- Replay exe: `scratch/build/release_ltcg_replay/ps2EntryRunner.exe`,
  SHA256 `99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A`,
  nested commit `85d4a2a`, manifest `a489da0dac933d01`.

## Running job
- First ref-replay attempt `bgp_2cfbdd5b9001c0ef56a0KKRUfm` failed
  immediately: LogPrefix was given as a path and `launch_runner.ps1`
  resolved it under `scratch\docs\ai\...`.
- Restarted as `bgp_2cfbe70f8001Y3RoIPItFfS1Wv` (pid 4500, running) with
  plain `-LogPrefix replay_offset_ref`; log lands at
  `scratch/replay_offset_ref_err.log`, captures at
  `docs/ai/tmp/replay_offset_ref/captures`.

## Gate result
- Undetermined. The previous gate FAIL 222 was the pre-offset run
  (judge replay vs live reference, replay battle entry 4363 vs live 5505).
  No tag has been issued for the replay comparison.

## Uncompleted / next first move
1. On the ref-replay completion notification: verify exit code, 207
   captures, and `loop end` / battle entry in `scratch/replay_offset_ref_err.log`.
2. Start the judge replay with `-LogPrefix replay_offset_judge` and the
   `docs/ai/tmp/replay_offset_judge` scripts.
3. Assemble replay evidence into new dirs `vs2p_latest_ref_replay_offset`
   and `vs2p_latest_114_replay_offset` (do not overwrite the pre-offset
   replay evidence), then run
   `tools/run/visual_gate_check.ps1 -EvidenceDir evidence\vs2p_latest_114
   -ReferenceDir evidence\vs2p_latest_ref_replay_offset
   -ReplayDir evidence\vs2p_latest_114_replay_offset`.
4. Record the verdict and residual breakdown; direct-image-review both
   seats plus contact sheet. Tag only on PASS.
- Not yet done (prep for a future live rerun, not part of this cycle):
  `docs/ai/tmp/vs2p_confirmed_judge_seat1.ps1` still points at
  `release_ltcg_settled`; switch it to `release_ltcg_replay` before any
  live rerun.

## Uncommitted changes
- The working tree contains many pre-existing unrelated modifications
  (docs, tools, runner_config, etc.). None were touched for this cycle.
  Only `tools/run/confirmed_trace_to_scripts.py` (committed `3ed1f717`)
  and this record are part of the interruption state.

# Script-input regression (2027-01-02)

Exe `PS2Recomp_unified_release_ltcg_114_virtual` (0AE115B7).
Standard scripted conditions: both seats script mash, FrameDelay 8,
RemoteInputHoldFrames 8, StateLoadAt 4200, TargetFrames 14000.
Both seats exit 0, loop end `frames=14000 inBattle=1`.

- Each seat's confirmed-input trace was converted with
  `confirmed_trace_to_scripts.py` (Offset 5505, base mash scripts)
  and replayed with `replay_run.ps1` (LOCAL_PLAY).
- Replay-vs-replay capture comparison
  (`docs/ai/tmp/compare_replay_captures.py`, numpy MAD):
  1307 common frames, 0 frames with MAD > 10. RESULT=PASS.
- Known, not a regression: live-vs-replay captures differ
  (e.g. f6000, f13990), because the live forward state used
  held remote inputs while replay uses confirmed inputs.
  The established gate compares replay-vs-replay, not
  live-vs-replay.
- Cross-seat confirmed-trace comparison also FAILs under
  hold=8 (3176 mismatches), consistent with the negative
  tests: hold on either seat breaks same-frame agreement.
  Positive runs therefore use hold 0 on both seats.

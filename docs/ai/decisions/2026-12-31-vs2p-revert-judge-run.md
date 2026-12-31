# VS2P revert judge run (2026-12-31)

## Hypothesis
capture unconditional + per-run dedicated CaptureDir removes the divergence caused by stale files left in shared `scratch/runs/online_capture`.

## Changed condition (only this)
CaptureDir dedicated per run (`evidence/vs2p_latest_114/seat1|seat2`), both CaptureDirs cleaned before launch. No other condition changed: same exe (Release LTCG, SHA256 `2184AAF835D4116B292B69A2D0AE5B30F384B499C3EDFC9EC809945867C10A0E`, manifest `0dd64c5d8faf3555`, nested commit `305ee44`), FrameDelay 8, RemoteInputHoldFrames 8, VS2P (StateLoadAt 4200, `asset_vs2p_charselect_p2.bin`), TargetFrames 14000, CaptureFrames 1000,3000,4500,6000,8300-8500,13700,13990.

## Reference (verified 2027-01-01 03:46-03:49 JST)
`evidence/vs2p_latest_ref/` assembled from revert ref run: both seats loop end frames=14000 inBattle=1, battle entry frame=5505, seat2 rollback lines 429, seat1 0, 207 captures per seat, all fresh (min size 191729 bytes).

## Cleanup incident
Cleanup profile `vs2p-judge-clean-seat2-114` failed twice with `runonly-artifact-missing-config`: the profile lacked `runArtifacts`/`artifact`/`artifacts`, and the .114 `profiles.json` sync did not propagate the fix (sync only triggers when the profile is absent). After adding artifact fields and copying the local canonical `relay-profiles.json` to `\\192.168.2.114\Build\relay\profiles.json` directly, the cleanup ran: `run exit: 0`, .114 judge CaptureDir capture count 0. Local seat1 CaptureDir was moved to the Recycle Bin with `kilo-safe-rmdir`.

## Jobs
- `vs2p-revert-judge-seat2-114` (profile `vs2p-latest-judge-seat2-114`, detached, started 2027-01-01 04:08 JST).
- `vs2p-revert-judge-seat1-104` (pid 9160, revert exe, status running at launch check).

## Next
On completion: verify logs (loop end / battle entry / rollback), assemble `evidence/vs2p_latest_114/` (per-run CaptureDir sources, revert exe/commit), run gate against `evidence/vs2p_latest_ref/`, direct image review of both seats + contact sheet. Tag only on gate PASS. On FAIL, classify residual divergence and return to mechanism analysis; do not rerun identical conditions.

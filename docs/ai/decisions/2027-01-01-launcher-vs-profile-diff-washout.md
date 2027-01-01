# Launcher vs test-profile diff washout (2027-01-01)

Real-use path = `tools/run/online_seat_launch.ps1` seat launchers
(.104 seat1 HID / .114 seat2 virtual), not the GUI launcher
(`launcher_win32.cpp` sets only single-player/session env, no
online seat env). Compared against test profiles
(`vs2p-live-p2p-seat2-114`, `vs2p-realctrl-seat2-114`).

| Item | Test profiles | Real-use pair | Action |
|---|---|---|---|
| Exe | `release_ltcg_replay` (99E24A63, nested 85d4a2a) | `PS2Recomp_unified_release_ltcg_114_virtual` (0AE115B7, nested 0a6559f) | Pointed all seat2 profiles at the new exe (8199b6ee). |
| FrameDelay | 8 | 8 | Same. |
| RemoteInputHoldFrames | 8 (both seats) | 0 (both seats) | Difference. Real-use uses 0; hold=8 on one seat is the negative test (must FAIL). |
| StateLoadAt / asset | 4200 / `asset_vs2p_charselect_p2.bin` | Same | Same. |
| Nav | `-NoNav` | `-NoNav` | Same. |
| Input source | seat1 script mash, seat2 script/AUTO | seat1 HID, seat2 virtual (HID sampling path) | Virtual mode implemented (nested 0a6559f). |
| 60FPS cap / tick | seat1 launcher only (`PS2X_HOST_TARGET_FPS=60`, `PS2X_ONLINE_TICK_US=16667`); seat2 profiles unset (free-run) | Same asymmetry found | Fixed: seat2 profiles now set both envs (7c97c60b). |
| Connection | LAN direct PortBase 25500, charselect sync 25502 | Same | Same. NAT (STUN/MQTT) used by neither; external NAT remains deferred. |
| TargetFrames / timeout | 14000 / 900000ms | Same | Same. |
| Window | seat2 default (660,0) | `-WindowX 0 -WindowY 0` on .114 | Real-use fix already in place. |

Judgment rule: same-frame direct comparison only
(`compare_seat_logs.py` forward + `compare_confirmed_traces.py`
confirmed + `check_seat_lag.py`). Capture appearance, inBattle,
or "input reflected" never counts as OK. Both-seat physical
controller final confirmation is unchecked (.114 has no
controller).

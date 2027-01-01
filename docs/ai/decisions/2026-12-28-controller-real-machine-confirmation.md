# コントローラ実機確認（2026-12-28 17:22）

**Date**: 2026-12-28 17:22 JST
**状態**: 補足情報。104 控えは明示指示があるまで維持。

## 確認結果

- ユーザーが実機コントローラで操作し、「コントローラ操作が相手側にもちゃんと反映されて動作も一致していた」と確認した。

## 条件

- exe: Release checkpoint。`.114` の `C:\Build\HokutoConvert\scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe`（58,866,688 bytes、2026-12-28 05:52:37、SHA256 `703AD9AB073B3C8E5451E1202E78F9DC9CEDB109077B1D5804F0D8A7A975A0B5`、sidecar manifest vendor `ea776c29bf3bca6e3882d825bcbb4b0261838843`、flagcheck PASS、generated `2ec1896faa7e0339`）を `.104` の `scratch/build/checkpoint_ea776c29/` へコピーし、SHA256 一致を確認して使用した。DLL は `.104` の `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/*.dll` を同梱した。
- 2seat GGPO loopback。seat1 は実機コントローラ（DualSense Edge、VID:PID 054C:0DF2、`-LocalInput hid`）、seat2 は入力スクリプト側（`-LocalInput script`）。キャラ選択までは AUTO（nav）、対戦に入ってからは入力なし。
- VS2P は StateLoadAt 4200 + `scratch/runs/vs2p/asset_vs2p_charselect_p2.bin` で成立させた。asset なしの自然起動ではメニューが ARCADE に入り CPU 戦になるため、コントローラ確認ではこの形を使うこと。
- 60FPS 上限: `PS2X_HOST_TARGET_FPS=60` と `PS2X_ONLINE_TICK_US=16667` を両 seat に設定した。コントローラ操作時はこの上限を付けること。
- 起動は `.104` `scratch/runs/controller_launch_20261228.ps1`（デスクトップセッション・昇格タスク経由）。SSH の画面なしセッションでは GLFW がモニタを取得できず落ちるため使わないこと。firewall preflight は非昇格では権限不足で落ちる。

## 限界

- この結果は checkpoint exe での確認であり、最新ソースや未コミット scratch 状態での対戦確認ではない。depth 4／8 厳密 bracket は未充足のままである。

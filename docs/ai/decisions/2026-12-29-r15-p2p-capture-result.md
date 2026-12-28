# live P2P capture run r15 結果（2026-12-29）

**Date**: 2026-12-29

## 実行

- seat2: .114 relay profile `hist-current-ggpo-livegen-114-r15-p2p-capture-seat2`（CaptureFrames: 1000,3000,4500,6000,8300-8500,13700,13990・FrameDelay 8・hold 8・VS2P・StateLoadAt 4200）。status `exit:0`。
- seat1: ローカル checkpoint exe `scratch/build/checkpoint_ea776c29/ps2EntryRunner.exe`、PeerHost 192.168.2.114、FrameDelay 8、同 CaptureFrames。`loop end frames=14000 inBattle=1`、exit 0。

## depth 7 bracket

- seat2 post-session depth 7: loaded=8393 lastSaved=8400、loaded=8423 lastSaved=8430、loaded=8438 lastSaved=8445、loaded=8453 lastSaved=8460、loaded=8468 lastSaved=8475（計 5 件）。loaded と lastSaved の capture が全て揃っている（`evidence/hist_current_ggpo_livegen_114_r15_p2p_capture/seat2/`）。
- seat1 rollback は 0 件（ローカル seat は予測確認が速い）。
- depth>=4 は充足、depth 7 bracket は充足。depth>=8 は構造的上限（`GGPO_MAX_PREDICTION_FRAMES (8)`）で不可。

## 提示用 evidence

- `evidence/hist_current_ggpo_livegen_114_r15_p2p_capture/`：seat1 207 PNG・seat2 207 PNG・`contact_sheet.png` 7,238,637 bytes（2026-12-29 03:58:29 JST）。contact sheet は seat ごとに先頭 50 フレームのサンプリング（`Get-ContactSheetOrder`）。
- 代表フレーム例: `seat1/capture_f1000.png` 404,459 bytes、`seat2/capture_f8393.png` 486,652 bytes、`seat2/capture_f8400.png` 458,729 bytes。

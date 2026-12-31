# 最新ソースの VS2P 画面確認（2026-12-31・直接確認は正常、gate は FAIL）

**Date**: 2026-12-31

## 条件

- exe: Release LTCG（nested HEAD `ad41053`、manifest `a138b74f1e762495`、flagcheck PASS、SHA256 `94A14FF3EEB9E275E9F9B1D8E770919FB6DAA289461F59EDC69AA924245391B1`、58,056,192 bytes、2026-12-31 10:27:05 JST）。`check_run_exe` RELEASE_OK。
- シナリオ: VS2P 標準形（`asset_vs2p_charselect_p2.bin`、StateLoadAt 4200、FrameDelay 8、RemoteInputHoldFrames 8、TargetFrames 14000、CaptureFrames 1000/3000/4500/6000/8300-8500/13700/13990）。seat1 = .104 local、seat2 = .114 remote。
- 両 seat: session established、battle entry frame 5505、`loop end frames=14000 inBattle=1`、exit 0。capture 各 207 件。

## 直接確認（メインセッションで画像を直接読む）

- seat1 `capture_f8300.png`: KENSHIRO vs RAOH、タイマ 40、BOOST/AURA 表示、通常の対戦画面（静止ポーズ）。
- seat2 `capture_f8300.png`: Counter Hit! / GOD FIST BLOW、通常の対戦画面。
- 参照（r15 seat1 f8300）も通常の対戦画面（Counter Hit）。黒画面・デモ画面・CPU 戦ではない。

## gate 結果: FAIL（149 件）

- `seat1-reference` 90 件・`seat2-reference` 58 件: 同一 seat+frame での参照比較が乖離（戦闘フェーズのタイミング差。seat1 は予測フレーム、参照は確定フレーム）。
- `seat1-rollback-bracket` 1 件: seat1 の post-session rollback 3 件は strict bracket なし（既知の seat1 挙動）。
- depth4/depth7 strict bracket、capture-points-rollback-bracket は PASS。

## 判定

- 画面確認（直接確認）: 両 seat とも通常の対戦画面。表示欠陥ではない。
- 機械 gate: FAIL のためタグ付けしない（`gate-pass-20261229-vs2p-depth7` 等の過去 PASS を最新ソースの確認として読み替えない）。
- evidence: `evidence/vs2p_latest_114/`（seat1/seat2 各 207 capture、manifest、run_summary、seat logs、gate_result.json）。

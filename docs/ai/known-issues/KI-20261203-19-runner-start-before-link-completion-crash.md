# KI-20261203-19: 増分ビルド直後の runner 起動で access violation（exit -1073741819）と slug 再使用による watch lost

## 状態

Open（1 件観測・再現条件未確定。同一 exe の再実行は正常完走済み）

## 観測（実測）

- 増分ビルド `main_apply1fb510_build_1`（03:12:41 起動・**elapsed 1分3秒・exit:0**・unity_0 と part_008 再コンパイル + link・exe 56,746,496 bytes @03:13:42）。
- 検証 run `main_capture_fullenv_2_run` の 1 試行が **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。ログ末尾は raylib 5.5 初期化直後（`WARNING: GLFW: Failed to determine Monitor to center Window`）で、guest 起動・tick 進行の痕跡なし。
- 同一 slug を 2 回 `background_build.ps1 start` したため `scratch/main_capture_fullenv_2_run.log`（CreationTime 03:18:10）は 2 回目の分で上書きされ、1 試行目のログ証拠は残っていない。
- 2 試行目（runner pid 13104・03:20:09 起動）は同一 exe で正常完走し、`[r013:capture] reason=stall vblank=108300 elapsed_s=2575.36`・`Game thread returned. PC=0x1fb290`・`exit:0` 相当で終了（ダンプ 10 点・frame.png 516,935 bytes）。
- watch は `main_capture_fullenv_2_run` に `state=lost`（03:23:15 検知・elapsed 3分7秒）を報告し `<slug>.status` も残らなかったが、runner は生存して進行していた（03:24 vblank 6800 → 03:36 vblank 15000）。

## 暫定解釈

- 1 試行目の access violation の直接原因は未確定。link 完了 03:13:42 より約 2 分後のクラッシュなので「link 途中の exe 実行」では説明できない。候補は同一 slug の重複起動による競合、window/GPU 初期化の一時失敗（`Failed to determine Monitor to center Window`）。
- 単点適用（0x1fb510 の case+label+table）との因果は確認できない。guest 実行開始前のクラッシュであり、同じ exe の 2 試行目が 108300 vblank まで進行して完走している。
- `state=lost` は slug 再使用で watch 台帳が上書きされた結果と考えるのが自然（runner は生存して進行している）。

## 次の検証候補

- 運用（実効策）: **1 ジョブ 1 slug**。やり直しは新しい slug で行う。run 起動はビルド `exit:0` + exe の更新日時/サイズ確認後。
- `state=lost` の run は `<slug>.log` 末尾・ダンプ成果物・`Get-Process ps2EntryRunner`（1 本）で完了を確定し、`<slug>.status` の有無を根拠にしない。
- AV の能動的再現確認はしない。次に同一症状が出た場合のみ、`PS2X_R013_*` を落した単独起動で GLFW 経路の切り分けを行う。

## 関連

- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`・`scratch/r013_stall_dump_main_fullenv_2`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

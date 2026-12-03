# KI-20261203-19: 増分ビルド直後の runner 起動 access violation と slug 再使用による watch lost

## 状態

Open（1 件の access violation 観測・再現条件未確定。同一 exe の 2 試行目は正常完走。slug 再使用による watch lost は運用ルールで回避）

## 統合の注記

本ファイルは同一事象を扱っていた次 2 本を統合した。旧 `KI-20261203-19-run-start-accessviolation-after-1fb510-apply.md` は削除し、観測記録はここに保持する。

- 旧 1: `KI-20261203-19-run-start-accessviolation-after-1fb510-apply.md`
- 旧 2: `KI-20261203-19-runner-start-before-link-completion-crash.md`

## 観測（0x1fb510 適用後の増分ビルド直後）

- 単点適用（`0x1fb510` の case+label+table 1 行・audit PASS）後の増分ビルド `main_apply1fb510_build_1` は **elapsed 1分3秒・exit:0**（unity_0 と part_008 再コンパイル + link・exe `56,746,496` bytes @03:13:42）。
- 検証採取 run `main_capture_fullenv_2_run` の 1 本目（03:14 起動・pid 12964）は **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。
- 1 本目のログ末尾は raylib 5.5 初期化直後（`WARNING: GLFW: Failed to determine Monitor to center Window`）で、`[run:tick]`・`[r011:state-hash]` 出力前、すなわち guest 起動・tick 進行の痕跡なし。
- 同一 slug を 2 回 `background_build.ps1 start` した操作ミスで、2 本目（pid 13104・`scratch/main_capture_fullenv_2_run.log` CreationTime 03:18:10・03:20:09 起動）が同じログへ書き込み、1 本目のログ証拠は上書きされた。
- 2 本目は同一 exe で正常進行した。03:24 時点で vblank 6800、03:33 時点で vblank 13800、`missing-target` 0 件。local runner は同時に 1 本。
- 2 本目は最終的に正常完走し、`[r013:capture] reason=stall vblank=108300 elapsed_s=2575.36`・`Game thread returned. PC=0x1fb290`・`exit:0` 相当で終了（ダンプ 10 点・frame.png 516,935 bytes）。
- watch は `main_capture_fullenv_2_run` に `state=lost`（03:23:15 検知・elapsed 3分7秒）を報告し `<slug>.status` も残らなかったが、runner は生存して進行していた。

## 暫定解釈

- 1 本目の access violation の直接原因は未確定。link 完了 03:13:42 より約 2 分後のクラッシュなので「link 途中の exe 実行」では説明できない。
- 候補は、(1) 直前まで走っていた別 run（`main_capture_fullenv_1_run`・03:10 終了）との表示リソース競合、(2) 同一 slug の重複起動による同時ウィンドウ生成、(3) GLFW の monitor 判定失敗経路。`Failed to determine Monitor to center Window` は 1 本目のログにのみ出現。
- 単点適用（`0x1fb510` の case+label+table）との因果は確認できない。クラッシュは guest 実行開始前であり、同じ exe の 2 試行目は `vblank=108300` まで進行して完走している。
- `state=lost` は slug 再使用で watch 台帳が上書きされた結果と考えるのが自然（runner は生存して進行している）。

## 実効策

- 1 ジョブ 1 slug。やり直しは新しい slug で行う。
- run 起動はビルド `exit:0` + exe の更新日時/サイズ確認後。
- `state=lost` の run は `<slug>.status` の有無を根拠にせず、`<slug>.log` 末尾・ダンプ成果物・`Get-Process ps2EntryRunner`（1 本）で完了を確定する。
- AV の能動的再現確認はしない。次に同一症状が出た場合のみ、単独起動・新 slug で 1 本取り、`PS2X_R013_*` を落した起動で GLFW 経路の切り分けを行う。

## 関連

- `docs/ai/reference/r004-jump-in-gap-loop.md`（単点サイクル・1 ジョブ 1 slug・run 起動運用）
- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`・`scratch/r013_stall_dump_main_fullenv_2`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

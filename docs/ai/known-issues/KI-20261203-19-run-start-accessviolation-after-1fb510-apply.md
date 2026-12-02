# KI-20261203-19: 0x1fb510 適用後 run の 1 本目が起動直後に access violation（exit -1073741819）

## 状態

Open（1 件観測・再現条件未確定。runner 自体は同一 exe で正常進行しており、決定論的なクラッシュではない）

## 観測（実測）

- 単点適用（`0x1fb510` の case+label+table 1 行・audit PASS）後の増分ビルド `main_apply1fb510_build_1` は **elapsed 1分3秒・exit:0**（unity_0 と part_008 再コンパイル + link・exe 56,746,496 bytes @03:13:42）。
- 検証採取 run `main_capture_fullenv_2_run` の 1 本目（03:14 起動・pid 12964）は **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。ログ末尾は raylib 5.5 初期化直後（`WARNING: GLFW: Failed to determine Monitor to center Window`）で `[run:tick]` も `[r011:state-hash]` も出力前（vblank 到達前）。
- 同一 slug を 2 回 `background_build.ps1 start` した操作ミスで、2 本目（03:18 起動・`ps2EntryRunner` pid 13104）が同じ `scratch/main_capture_fullenv_2_run.log`（CreationTime 03:18:10）へ書き込み、1 本目のログ証拠は上書きされた。
- 2 本目は同一 exe で正常走行（03:24 時点で vblank 6800、03:33 時点で vblank 13800、`missing-target` 0 件）。local runner は同時に 1 本。
- 2 本目の watch は `state=lost`（03:23:15 検知・elapsed 3分7秒）となり `<slug>.status` も残っていない。完了通知は来ない見込み。

## 暫定解釈

- クラッシュは guest 実行開始前（raylib/GLFW のウィンドウ生成直後）。0x1fb510 の jump-in 登録が guest PC へ到達する前の段階なので、**単点適用との因果は現時点で確認できない**。
- 候補: (1) 直前まで走っていた別 run（`main_capture_fullenv_1_run`・03:10 終了）との表示リソース競合、(2) 同一 slug の重複起動による同時ウィンドウ生成、(3) GLFW の monitor 判定失敗経路。`Failed to determine Monitor to center Window` は 1 本目のログにのみ出現。
- `state=lost` は slug 再使用で watch 台帳が上書きされた結果と考えるのが自然（runner は生存して進行している）。

## 次の検証候補

1. 2 本目の走行完了後に終端観測（vblank・pc・`missing-target`）を確認し、`main_capture_fullenv_1` の 125100 終端から前進したかを判定する（前進すれば 1 本目のクラッシュはこの適用の回帰ではない）。
2. 再現する場合のみ、単独起動・新 slug で 1 本取り、`PS2X_R013_*` を落として起動し、GLFW 経路だけのクラッシュか切り分ける。
3. 運用（実効策）: **1 ジョブ 1 slug**。run 起動は `exit:0` + exe の更新日時/サイズ確認後。`state=lost` の run はログ末尾・ダンプ成果物・`Get-Process ps2EntryRunner`（1 本）で完了を確定し、`<slug>.status` の有無を根拠にしない。

## 関連

- `docs/ai/reference/r004-jump-in-gap-loop.md`（単点サイクル・候補状態表）
- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

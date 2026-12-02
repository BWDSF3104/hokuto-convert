# KI-20261203-19: 0x1fb510 適用後 run の 1 本目が起動直後に access violation（exit -1073741819）

## 状態

Open（1 件観測・再現条件未確定）

## 観測

- 単点適用（`0x1fb510` の case+label+table 1 行・audit PASS）後の増分ビルド `main_apply1fb510_build_1` は **1分3秒・exit:0**（exe 56,746,496 bytes @03:13:42）。
- 検証採取 run `main_capture_fullenv_2_run` の 1 本目（03:14 起動・pid 12964）は **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。ログ末尾は raylib 5.5 / GLFW 初期化まで進み、`WARNING: GLFW: Failed to determine Monitor to center Window` の直後。`[run:tick]` も `[r011:state-hash]` も出力前（vblank 到達前）。
- 同じ slug の 2 本目（03:18 起動・ps2EntryRunner pid 13104）は正常に走行し、`scratch/main_capture_fullenv_2_run.log` は 03:24 時点で vblank 6800 まで進行（`missing-target` 0 件）。
- 起動重複は側（agent）が同一 slug を 2 回 `background_build.ps1 start` した操作ミス。2 本目の watch は `state=lost`（wrapper 離脱）となったが、runner 自体は生存してログを書き続けている。

## 暫定解釈

- クラッシュは guest 実行が始まる前（raylib/GLFW のウィンドウ生成直後）で発生している。0x1fb510 の jump-in 登録が guest PC へ到達する前の段階なので、**単点適用との因果は現時点で確認できない**。
- 候補: (1) 直前まで走っていた別 run（`main_capture_fullenv_1_run`・03:10 終了）との表示リソース競合、(2) 同一 slug の起動重複による同時ウィンドウ生成、(3) GLFW の monitor 判定失敗経路。現状 (1)/(2) の混在が疑わしい（`Failed to determine Monitor to center Window` は 1 本目のログにのみ出現）。
- runner は同時に 1 本だけという約束を守る。slug 使い回しではなく新しい slug を使う。

## 次の検証候補

1. 2 本目の走行完了後に終端観測（vblank・pc・`missing-target`）を確認し、125100 からの前進有無を判定する（前進すれば 1 本目のクラッシュはこの適用の回帰ではない）。
2. 再現する場合のみ、単独起動・新 slug で 1 本取り、`PS2X_R013_*` を落として起動し、GLFW 経路だけのクラッシュか切り分ける。
3. `state=lost` になった run の完了確認は watch ではなく runner プロセス生存とログ末尾・ダンプ出現で行う。

## 関連

- `docs/ai/reference/r004-jump-in-gap-loop.md`（単点サイクル・候補状態表）
- `scratch/main_capture_fullenv_2_run.log` / `scratch/main_capture_fullenv_2_run.status`
- `scratch/main_apply1fb510_build_1.log`

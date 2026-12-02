# KI-20261203-19: 増分ビルド直後の runner 起動で access violation（exit -1073741819）と slug 再使用による watch lost

## 状態

Open（再現条件未確定。runner 自体は同一 exe で正常進行しており、決定論的なクラッシュではない）

## 観測（実測）

- 増分ビルド `main_apply1fb510_build_1`（03:12:41 起動・**elapsed 1分3秒・exit:0**・unity_0 と part_008 再コンパイル + link・exe 56,746,496 bytes @03:13:42）。
- 検証 run `main_capture_fullenv_2_run` の起動で、1 試行が **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。ログ末尾は raylib 5.5 初期化直後（`WARNING: GLFW: Failed to determine Monitor to center Window`）で、guest 起動・tick 進行の痕跡なし。
- 同一 slug を 2 回 start したため `scratch/main_capture_fullenv_2_run.log` は 2 回目（03:18:10 作成）で上書きされ、クラッシュ試行のログ証拠は残っていない。
- 生存している runner（`ps2EntryRunner` pid 13104・03:20:09 起動・同一 exe）は正常に進行（03:24 時点で vblank 6800、03:33 時点で vblank 13800、`missing-target` 0 件）。local runner は同時に 1 本。
- watch は `main_capture_fullenv_2_run` に対して `state=lost`（03:23:15 検知・elapsed 3分7秒）を報告。status ファイルは存在せず、完了通知は来ない見込み（ログ末尾・成果物・`Get-Process` で完了を判定する必要がある）。

## 暫定解釈

- 1 回目の access violation の直接原因は未確定。link 完了は 03:13:42 でクラッシュ（03:18:10 頃）より前なので、link 途中の実行では説明できない。候補は window/GPU 初期化の一時失敗（GLFW monitor 警告）、同一 slug の重複 start による競合。
- `lost` は slug 再使用で watch 台帳が上書きされた結果と考えるのが自然（runner は生存して進行している）。

## 次の検証候補

- 運用（本 KI の実効策）: **1 ジョブ 1 slug**。やり直しは新しい slug で行う（ログ上書きと watch 破損の回避）。run 起動は `exit:0` + exe の更新日時/サイズ確認後。
- `state=lost` の run は `<slug>.log` 末尾・ダンプ成果物・`Get-Process ps2EntryRunner`（1 本）で完了を確定し、`<slug>.status` の有無を根拠にしない。
- AV の再現確認は行わない（重複 start を意図的に再現しない）。

## 関連

- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

# KI-20261203-19: link 完了前の runner 起動で access violation（exit -1073741819）

## 状態

Open（運用起因。コードの欠陥とは確定していない）

## 観測

- 2026-12-03 03:13:45 起動の `main_capture_fullenv_2_run`（1 回目）が **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了。ログ末尾は raylib 5.5 初期化直後まで（`WARNING: GLFW: Failed to determine Monitor to center Window`）で、guest 実行の痕跡なし。
- 直前の増分ビルド `main_apply1fb510_build_1` は 03:12:41 起動・**elapsed 1分3秒・exit:0**・exe 更新 03:13:42。run 起動（03:13:45）は link 完了とほぼ同時で、`ps2EntryRunner.exe` の書き換え直後/最中に起動した形になった。
- 同一 slug で 2 回目起動（03:18・`scratch/main_capture_fullenv_2_run.log`・runner pid 13104）は正常に進行し、03:25 時点で vblank 11000。ただし watch は 1 件 `state=lost`（elapsed 3分7秒）を報告しており、この slug の完了通知は来ない可能性がある（status/log 直確認で代替）。

## 暫定解釈

- 直接原因の最有力は、link 途中（または直後）の実行ファイル起動。生成物が書き換わっている最中の exe 実行は access violation を起こしうる。
- 「lost」は slug 再使用による watch 状態の上書きが原因の可能性が高い。実行そのものは継続している。

## 次の検証候補

- 運用: 増分ビルドの `exit:0` と exe の更新日時/サイズを確認してから runner を起動する（run 起動を build 完了前にしない）。
- 検証 run 監視: slug を reuse せず、`<slug>.status` と `<slug>.log` 末尾、`Get-Process ps2EntryRunner` の 1 本確認で行う。`state=lost` の slug では通知を待たず status/log で完了を確定する。

## 関連

- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

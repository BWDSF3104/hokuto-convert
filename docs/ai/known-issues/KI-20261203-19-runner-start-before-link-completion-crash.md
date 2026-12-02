# KI-20261203-19: 増分ビルド直後の runner 起動で access violation・slug 再使用で watch が lost

## 状態

Open（再現条件未確定。現行 exe の決定論的欠陥とは未確認）

## 観測

- 増分ビルド `main_apply1fb510_build_1`（03:12:41 起動・**elapsed 1分3秒・exit:0**・exe 56,746,496 bytes 更新 03:13:42）→ 直後の runner 起動 1 回目が **elapsed 6 秒・exit:-1073741819**（0xC0000005 access violation）で終了（bg-build-notify 検知 03:18:15）。
- 1 回目のログ末尾は raylib 5.5 初期化直後まで（`INFO: Initializing raylib 5.5` → `WARNING: GLFW: Failed to determine Monitor to center Window`）。guest 起動（`Using argv boot path` 以降の tick）の痕跡なし。
- 同一 slug `main_capture_fullenv_2_run` で再実行（runner pid 13104・03:20:09 起動）は**同一 exe で正常進行**（03:25 時点で vblank 11000、03:36 時点で vblank 15000・`missing-target` 0 件）。
- 再実行側は watch が **`state=lost`（elapsed 3分7秒・notify 03:23:15）** を報告。プロセスは生存し続けており、slug 再使用（同一名で 2 度の start）で watch の台帳が壊れた可能性が高い。`scratch/main_capture_fullenv_2_run.log` の CreationTime は 03:18:10（1 回目）で、 raylib init は 1 回分のみ（再実行が同じログを上書き）。
- ローカル runner は常に 1 本のみ（`Get-Process ps2EntryRunner` で確認）。

## 暫定解釈

- クラッシュの原因は未確定。候補: (a) link 完了直後の exe 起動（生成物書換えとの競合）、(b) window/GPU 初期化の一時失敗（`Failed to determine Monitor to center Window`。Strata 稼働中の表示資源競合）。
- 同一 exe の再実行が 15000 vblank まで進行しているため、0x1fb510 適用（case/label + table 1 行）による決定論的なクラッシュではない。
- `state=lost` の slug では完了通知が来ない。status ファイル消失・notify-done の有無で判別し、ログ末尾・`Get-Process`・ダンプ.dir で完了を確定する。

## 次の検証候補

- 再現確認は能動的には行わない。次の run 起動では slug を使い回さず、build `exit:0` と exe 更新日時/サイズ確認後に 1 回だけ起動する。
- `state=lost` になった run は、ログ末尾・ダンプ出現・プロセス生存で完了を判定する（保険 wakeup で確認）。

## 関連

- `scratch/main_capture_fullenv_2_run.log`・`scratch/main_apply1fb510_build_1.log`
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（実行中 runner/build を理由なく停止しない・完了判定は status と成果物）
- `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`（増分ビルド＝通常経路）

# KI-20261128-17: R004 タイトル画面表示後の低FPSと入力受領未確認

## 状態

Open

## 観測

- ユーザーが `r004_gen_diag28_run70` の実行画面を目視で確認し、タイトル画面までは動いていたと報告した。
- ただし FPS は非常に低いと報告した。
- run70 集計: `scratch\r004_gen_diag28_run70_summary.txt`。`max_tick=63120`, `dma=5882`, `gif=5882`, `dispfb1=0x80000001400`, `display1=0x1dd9ff0182427c`, `activeThreads=4`。
- run70 では `STATUS_STACK_OVERFLOW` は再現しなかった。missing target は `pc=0x287010`, `branch_pc=0x197474`, `ra=0x28182c`。
- ログに `[padread]` は出ていない。これは `scePadRead` 側の診断ログであり、現在観測されている `0x29a3c8` / `0x29a4a0` / `0x29a570` は libpad2 相当の stub 入口だが、これらは asset completion wrapper 誤分類候補でもある。

## 暫定解釈

- タイトル画面相当の描画は到達している可能性が高いが、GS raster / CPU backend / display packet 処理が重く、実時間表示には届いていない可能性が高い。
- 入力自体は runtime 側に keyboard/gamepad mapping 実装がある。`Pad.cpp` は keyboard 矢印・Z/X/C/V・Q/E・Enter 等を PS2 ボタンへ変換し、gamepad があればそちらも読む。
- ただし本タイトルが実際にどの pad API 経路を使うか、現在 scratch generated の pad2 wrapper 誤分類が入力経路を正当に再現しているかは未確認。したがって「画面側で入力を受け付けているか」は logs からは確定できない。

## 次の検証候補

1. 低FPS診断: `[perf]` / `[frame:upload]` / GS primitive 数 / VBlank pacing を追跡し、EE・GS raster・host upload のどれが遅いかを切り分ける。
2. 入力診断: `scePadRead` / `scePad2Read` 呼び出しと戻り値を診断ログ化する。または asset wrapper 誤分類を skip 版へ置き換える実験を行い、本来の request completion 経路と pad 経路を分離する。
3. タイトル画面で Enter / gamepad Start を押したときに guest 状態へボタン値が反映されるかを debug panel または pad override で確認する。

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run70 集計
- `scratch\r004_gen_diag28_run70.log`
- `scratch\r004_gen_diag28_run70_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp`

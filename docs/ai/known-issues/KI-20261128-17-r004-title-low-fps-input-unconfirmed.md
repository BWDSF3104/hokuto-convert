# KI-20261128-17: R004 タイトル画面表示後の低FPSと入力受領未確認

## 状態

Open

## 観測

- ユーザーが `r004_gen_diag28_run70` の実行画面を目視で確認し、タイトル画面までは動いていたと報告した。
- ただし FPS は非常に低いと報告した。
- run70 集計: `scratch\r004_gen_diag28_run70_summary.txt`。`max_tick=63120`, `dma=5882`, `gif=5882`, `dispfb1=0x80000001400`, `display1=0x1dd9ff0182427c`, `activeThreads=4`。
- run70 では `STATUS_STACK_OVERFLOW` は再現しなかった。missing target は `pc=0x287010`, `branch_pc=0x197474`, `ra=0x28182c`。
- ログに `[padread]` は出ていない。これは `scePadRead` 側の診断ログであり、現在観測されている `0x29a3c8` / `0x29a4a0` / `0x29a570` は libpad2 相当の stub 入口だが、これらは asset completion wrapper 誤分類候補でもある。
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp` の `[padread]` は `scePadRead` 側でのみ出力し、しかも Start 相当が検出されたときだけである。`scePad2Read` には対応ログがない。したがって run70 に `[padread]` がないことは libpad2 入力が走っていない証拠にはならない。
- 現行 scratch generated では `sub_0029A570` / `sub_0029A3C8` / `sub_0029A4A0` がそれぞれ `ps2_stubs::scePad2GetState` / `scePad2Read` / `scePad2GetButtonProfile` へ直結されている。run70 の dispatch watch には `0x29a570 -> 0x29a3c8 -> 0x29a4a0` 遷移が多数あるが、`scePad2CreateSocket` は観測していない。socket が開かなければ `scePad2Read` は 0 を返す可能性が高い。
- 一方 `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` の `sub_0029A3C8` は `0x334` 要素 table を参照し、`func_29A808` / `func_29A860` を呼ぶ本来 code を持つ。`0x29a808`, `0x29a860`, `0x29a8c8`, `0x299570` は register 済み。この wrapper が pad2 stub へ誤分類されていることは、request completion 経路 bypass、低FPS、入力 polling 欠如の候補として残す。
- `docs\ai\tmp\r004_replace_asset_wrapper_stubs.py` の dry-run 再確認: `sub_0029A3C8_0x29a3c8` を 290 行、`sub_0029A4A0_0x29a4a0` を 282 行、`sub_0029A570_0x29a570` を 412 行の skip 版へ置換可能。run72 候補としては、dynamic entry 変更を加えずこの 3 関数の置換だけで差を出す単一原因実験が望ましい。
- 低FPS定量化のため run71 runner 起動時に `PS2X_PERF_LOG=1` を追加予定。runtime 側は host frame と `guest_vps` を `[perf]` で 5 秒ごとに出力する。
- `sub_002988D0` 現行 generated を追跡: `0x298940` で `func_29A570` を呼び、返り値を request object `+0x38` に保存して `1` と比較する。現行 stub `scePad2GetState` は pad2 socket が開いていなければ `0` を返す。run70 ログに `scePad2CreateSocket` 相当の痕跡がないため、この比較は socket 未開放による `0` 側の分岐へ進んでいる可能性が高い。
- `sub_0029A6B0` は guest dispatch target 0 件の bitfield 参照 helper で、`sub_002988D0` の 32 件 loop から繰り返し呼ばれている。trace の `0x29a6b0` 大量出現は未登録 child ではなく、request object scan loop 正常 part の可能性がある。

## 暫定解釈

- タイトル画面相当の描画は到達している可能性が高いが、GS raster / CPU backend / display packet 処理が重く、実時間表示には届いていない可能性が高い。
- 入力自体は runtime 側に keyboard/gamepad mapping 実装がある。`Pad.cpp` は keyboard 矢印・Z/X/C/V・Q/E・Enter 等を PS2 ボタンへ変換し、gamepad があればそちらも読む。
- ただし本タイトルが実際にどの pad API 経路を使うか、現在 scratch generated の pad2 wrapper 誤分類が入力経路を正当に再現しているかは未確認。したがって「画面側で入力を受け付けているか」は logs からは確定できない。

## 次の検証候補

1. run71 以降の dynamic entry chain 後も進行が止まる場合、asset / request wrapper 誤分類の分離実験を行う。ただし原因を混ぜないため、置換対象は `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` に絞り、skip 版へ差し替えた単一 run で比較する。
2. 入力診断: `scePad2CreateSocket` / `scePad2Read` 呼び出しと戻り値を診断ログ化する。現行 libpad2 stub には `scePadRead` 用の `[padread]` 相当ログがないため、libpad2 専用の低頻度ログを追加する。または pad override で socket 経由の入力を確認する。
3. 低FPS診断: `[perf]` / `[frame:upload]` / GS primitive 数 / VBlank pacing を追跡し、EE・GS raster・host upload のどれが遅いかを切り分ける。
4. タイトル画面で Enter / gamepad Start を押したときに guest 状態へボタン値が反映されるかを debug panel または pad override で確認する。

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run70 集計
- `scratch\r004_gen_diag28_run70.log`
- `scratch\r004_gen_diag28_run70_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp`

# Decision: クラッシュ調査ランナーの画面操作は runtime 内制御ファイル方式を検討する

**Date**: 2026-12-01
**Status**: 有効
**Supersedes**: なし

## 背景

ユーザー指示:

- 人間が操作するのは特定チェックポイントでの画面確認時のみ。
- 普段のランナーは自動操作またはエージェントによる操作が不可欠。

現行 `ps2EntryRunner` は raylib 画面とキーボード / ゲームパッド入力を持つが、エージェントが安全・決定論的に操作するための公式な制御経路はない。OS の SendKeys や外部 automation は window focus / raylib 入力取得 / 再現性の点で本流の candidate loop には不向き。

## 方針

基本方針は次とする。

1. 人間確認用には既存の foreground 起動を使う。
2. 普段の agent 運用には runtime 内制御ファイルを追加する。
3. OS automation は暫定 fallback に留め、恒久運用にしない。
4. candidate loop 通常モードの決定論性を変えないため、制御機能は `PS2X_CONTROL_FILE` 等の opt-in で有効化する。
5. 実装実験は Review 側 `scratch/vendor_review/PS2Recomp` から始め、main crash vendor へは安全 gate 後に反映する。

## 推奨制御方式

### `PS2X_CONTROL_FILE`

runtime 起動時に指定された text file を polling し、vblank/tick/PC で pad 操作を queue する。

例:

```text
press vblank=9000 button=start
press vblank=9005 button=cross
hold vblank=9500 button=square frames=30
screenshot vblank=9000 file=scratch/screens/review_visual_1/vblank_009000.png
stop vblank=13600
```

推奨コマンド:

- `press vblank=<n> button=<name>`
- `release vblank=<n> button=<name>`
- `hold vblank=<n> button=<name> frames=<n>`
- `screenshot vblank=<n> file=<path>`
- `stop vblank=<n>`
- `note vblank=<n> message=<text>`

ボタン名は PS2 論理名に寄せる。

```text
start select square triangle cross circle l1 r1 l2 r2 up down left right l3 r3
```

### Screenshot

raylib の `TakeScreenshot()` を利用する。`EndDrawing()` 後に呼ぶことで host 表示を PNG として保存できる。エージェントによる自動画面 checkpoint 確認の minimum として有用。

### Stop

既存の `PS2X_R004_DIAG_STOP` は missing target 回収用。画面観測用には `PS2X_CONTROL_FILE` 内の `stop vblank=<n>` か、専用の `PS2X_STOP_AT_VBLANK=<n>` を検討する。

## 実装候補場所

- `ps2_pad.cpp`: control queue を pad bit へ反映。
- `EeScheduler.cpp`: vblank 境界で control file を poll し、current vsyncTick と照合。
- `ps2_runtime.cpp`: screenshot / stop コマンドを host loop で実行。
- `main.cpp`: `PS2X_CONTROL_FILE` 等の env 読み取りは runtime initialize 前後で可能。

## OS automation fallback

やむを得ず既存 exe を変更しない必要がある場合のみ次を検討する。

- PowerShell `SendKeys`
- AutoHotkey
- Windows `keybd_event` / `SendInput`
- virtual gamepad

ただし window focus、入力遅延、raylib 側 polling 仕様、再現性に難があるため、本流の agent 制御にはしない。

## 次段階

1. Review runner build 完了後、まず既存 foreground 画面起動で人間 checkpoint 確認の可行性を確認する。
2. Review 版 scratch source に最小 control file / screenshot 追加を隔離実験として実装する。
3. state compare, heap margin, visual confirmation を超えて初めて main crash vendor / snapshot へ反映する。

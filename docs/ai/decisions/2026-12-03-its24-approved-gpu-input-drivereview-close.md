# その24 承認: GPU GS プロトタイプ調査 / 入力 observability gate / DriveReview v3 クローズ（2026-12-03）

**Status**: 承認反映
**Supersedes**: GPU GS の実装調査をユーザー判断前には開始しない、というその23時点の状態。入力項目7は observability gate 先行まで許可。

## 承認範囲

1. GPU GS プロトタイプ調査を FPS 系統 / 実験系統で開始する。
2. 入力項目7では A 案（Fixer SIO2 / DualShock 2）を本命に置き、まず observability gate を実験系統で実装する。
3. DriveReview v3 最終報告書ファイルを作成し、FPS 側 v3 を正式に閉じる。

## 禁止・境界

- main dispatch tree へは入れない。main scratch / main build へ混入させない。
- 主線 jump-in cycle は止めない。`main_capture_fullenv_17_run` を最優先で待機・処理する。
- GPU GS 本採用・mainline 反映・入力 full stack 実装着手は、今回の observability / prototype 結果報告後のユーザー判断を要る。
- FPS 系統の実行は `.114` remote job を既定とし、local FPS runner を使わない。

## GPU GS プロトタイプ判断ゲート

- 固定 control: LTO OFF deterministic control、gate2 同一ビルド構成、perf 窓 `demo:9000-13700`。
- 事前登録済みの閾値:
  - 同一 control の `host_avg` 11.3 に対して `+25%` 以上（目安 `14.1 fps` 以上）なら FPS 系統候補として採用評価。
  - `+10%〜+25%` なら visual / state / readback gate の成否で次判断。
  - `+10%` 未満なら「net cycle 効果は確認できない」と報告。
- 最終判定には `PS2X_GS_STATS` 診断負荷を切るための診断なし control との比較を含める。
- 代理指標（alone 率、GS thread category share だけ）を効果判定の主指標にしない。

## GPU GS プロトタイプ調査の進め方

- 対象系統: `scratch/vendor_fps` / `vendor/fps` 実験系統のみ。
- 接続方針: Fixer 型の raw GIF feed を参考にする。
  - `submitGifPacket` 直前 path-tagged raw tap。
  - vblank で `GSRegisters` を渡す。
  - SIGNAL / FINISH / LABEL / TRXDIR などの guest 可視 GS 制御封包は CPU scheduler 側に保つ。
  - local-to-host readback detector を必須診断として置く。
- まず full PCSX2GS integration ではなく、observability / skeleton / fallback gate までをプロトタイプ調査範囲とする。

## 入力 observability gate 設計範囲

- 実装は観測のみ。full SIO2 / DualShock2 スタックは行わない。
- env 既定 off。low-volume log。
- 観測対象:
  - SIO2 command write。
  - SIO2 FIFO。
  - IRQ17。
  - ch11 / ch12 DMA。
  - `padman` / `xpadman` load。
  - `scePad2` socket open。
- 分岐:
  - SIO2 command / IRQ / DMA が観測できるなら、full stack 前に B1 / B2 単一原因実験で足りるか評価する。
  - 全く観測できないなら IOP SIO2 不在として扱い、Fixer SIO2 / DualShock 2 スタック移植評価を本命に上げる。
- full stack 実装着手は observability gate 結果報告後のユーザー判断。

## DriveReview v3 クローズ

- 正典報告書ファイル: `docs/ai/decisions/2026-12-03-drivereview-v3-final-report.md`。
- 統合内容:
  - FPS v3 Step2 bounds batching 不統合判断。
  - RAM 分岐 owner mapping 最終判定。
  - 固定 control / GS 占有率実測と測定方法の反省。
  - FPS 側 v3 は DriveReview v3 として閉じ、以後は GPU GS プロトタイプ調査を別系統として扱う。

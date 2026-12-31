# capture 残留ファイルの機構（2026-12-31・数値で裏が取れた機構）

**Date**: 2026-12-31

## 残存 38 件の実態

- seat2 の `evidence/vs2p_latest_114/seat2/` は `.114` の共有 `scratch/runs/online_capture` からコピーしたものだった。
- `.114` の `online_capture` には前 run の残留ファイル 109 件（2026-12-31 12:48 以前）と今回の新ファイル 98 件が混在していた。`capture_f8315.png` は 12:48:18（前 run）で、今回の run（02:46 以降）では capture が発火していなかった。
- seat2 の `[r013:capture]` 発火は 129 回で、207 tick 全てではない。confirmed-capture 修正により予測ステップでは発火せず、re-simulation で再踏まれない tick は capture されない。
- seat1 は cutoff フィルタで新ファイルだけをコピーしたため失敗ゼロ。

## 結論

- 残存 38 件は表示欠陥ではなく、共有 CaptureDir の残留ファイルの混入。gate 基準は正しい。
- 対策: seat ごとに run 専用 CaptureDir を使い、run 前にディレクトリを空にする。capture 件数 207 を新ファイルのみで確認する。

# KI-20261208-37: stall dump の live GS read ハング＋ゲームスレッド EDEADLK 例外 — 強化で緩和済み・root cause 未特定

**Status**: 解決済み（2026-12-08 クローズ・root cause 特定（lost wakeup＋double-lock）・修正適用・gsfix_run1..5 5/5 clean・EDEADLK ゼロ。dump ハングは緩和維持（順変更＋watchdog hard-exit）・bp_target_2 は別機構でクローズを妨げない）
**Date**: 2026-12-08

## Symptom

r088_stall_instr_3（wrapper r088_stall_run3・2026-12-08 03:47 投入・wide window 60×300）:
stall 検出（reason=stall・vblank 457924）後、**dump ファイルが一切書されず**（meta.txt 等なし）。
host loop が captureR013DumpFrame（live GS read）内でハング。同時刻に game thread が
`Error during program execution: resource deadlock would occur: resource deadlock would occur`
（EDEADLK 系）例外 → gameThreadFinished=1。watchdog（ observation only）は watchdog.txt を書いたが
プロセスは終始せず **zombie 化**（log 34 分以上無音・CPU ~17%・手動 stop・exit:-1）。

## Evidence（scratch/runs/r088_stall_instr_3/・log 139.8MB・dump ファイル群不在）

1. **guest stall 特性（watchdog.txt）**: vblank=457924 凍結・完了フロー 457922 で停止
   （completion-sema log 末尾 id=254239 完結サイクル）。thread1 **status=0（Running）pc=0x293bd8**
   — sub_00293BA0 内（wrapper: func_1029E0(0)→func_100CA8(0,0)→func_1014E8(a0,a1)・
   0x293bd8 = func_1014E8 直後 epilogue）。sema 待機ではないのに request 投稿しない
   → **guest 側 spin/デッドロック疑い**（worker が立てる flag を待ち・worker は thread1 が
   signal する sema を待ち pattern）。thread2-4 Waiting（sema 4/9/10・定番 pattern）。
   dbgPc=0x297d98（sub_00297D80 内・run 1 tick_ring のハットパスと同一）。
2. **ハング位置**: dump ファイル全不在 → captureR013DumpFrame（pcsx2gs::readLocal /
   saveVram / snapshot の同期 DLL 呼び出し）内が最有力。s_r013HasFrame は未 primed のまま
   （upload キャッシュ 771-781 がObservation run 全通で primed になった実績なし —
   run 1/2/smoke は全て frame_source=live read）。
3. **EDEADLK 例外の発生源不明**: runtime/IOP ソースに throw site 無し
   （`resource deadlock|EDEADLK|system_error` broad grep ヒットゼロ）→ ライブラリ/STL
   （MSVC self-join 等）または pcsx2gs DLL 内部。ゲームスレッドは scheduler->run() 外へ伝播。
4. log 順序: 最終 completion-sema（457922）→ [r013:dump-start] reason=stall →
   Error（EDEADLK）→ watchdog host-loop-stale → watchdog-dump-done → 無音（zombie）。

## 緩和（実装＋build＋smoke 検証済み・2026-12-08・exe 58,785,792 B @ 04:52:26）

ps2_runtime.cpp:
1. **captureR013DumpFrame を frame.png snapshot 直前へ移動**（meta/scheduler/gp_watch/
   tick_ring/iop/rdram の全状態ファイルの後）→ live GS read がハングしても状態ファイル群は
   保全。meta.txt に `post_capture` 行（frame/source/snapshot_ok）追記。
2. **watchdog hard-exit**: one-shot dump 後、host loop が stale のまま追加 5 ラウンド
   （~10s）→ `std::quick_exit(93)`（デストラクタ/atexit 実行せず）→ zombie 防止。
   exit code 93 = watchdog kill の識別子。
- Smoke 1（target 600 回帰）: exit 0・全ファイル・post_capture frame_source=pcsx2-snapshot
  （live read が black/short → 最終 fallback・snapshot_ok=1・frame.png 10874 B）。
- Smoke 2（極小窓 2×10 で stall 経路強制）: reason=stall 発火（vblank 133）→ exit 0・
  全ファイル・capture が最後に実行（log 順 meta→rdram→iop→gpu-read-local→snapshot）・
  post_capture frame=1 640x478 gs-read-local:display1・watchdog 誤発火なし。

## Resolution（2026-12-08 クローズ・ユーザー決定）

- **root cause 特定**: `gs_pcsx2_backend.cpp` の enqueueWork backpressure 分岐に独立欠陥 2 つ — (B) m_mutex double-lock（waitLock 保持中に再ロック → 同一スレッド再入 → EDEADLK throw）・(A) lost wakeup（worker が GIF drain 後 m_cv を notify しない → 待ち手が ~55s block = stall 本体）。
- **修正**: A = drain 後 `m_cv.notify_all()`・B = unlock/waitLock/再ロック除去 → `m_cv.wait(lock, pred)` のみ（単ファイル・net -2 行）。設計: `docs/ai/reference/gs-queue-backpressure-fix-design.md`。
- **検証**: .114 並行 5 run（gsfix_run1..5・target 700000）全 clean — exit 0・crash マーカーゼロ・`reason=stall` ゼロ・vblank 700010〜701225（旧 stall 窓通過）。記録: commit `73dbc45`・`docs/ai/decisions/2026-12-08-gs-queue-backpressure-fix-verification.md`。
- **残るギャップ（記録済み・非 blocker）**: backpressure 発火の直接確認が不完全（queue_bytes サンプル peak 67,038,288 B = limit の 99.9%・above-limit サンプルゼロ）。targeted 16KB 発火実験の guest 凍結は別機構（EDEADLK ゼロ）→ `KI-20261208-38` として記録・本クローズを妨げない。
- **dump ハング部分**: 緩和（captureR013DumpFrame 順変更＋watchdog hard-exit・zombie 防止）として維持。live GS read ハング自体の root cause は未特定だが緩和で非 blocker 化済み。

## 未解明（root cause）（歴史的記録・Resolution 上で解決済み）

- live GS read がハングした理由（DLL 内部ロック? guest の GS アクティビティとの競合?）。
- EDEADLK 例外の発生源（runtime/IOP ソース外・ライブラリ/STL/DLL 内部）。
- guest stall 本体（thread1 spin）の真性 — 強化後 run（r088_stall_instr_4 以降）で
  full dump 再捕獲が必要。EDEADLK が強化後も再発するかの観察も兼ねる。

## Notes

- タスクファイル: `docs/ai/tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`
  （r088_stall_instr_3 結果セクション）。
- run 3 データ: `scratch/runs/r088_stall_instr_3/`（watchdog.txt＋log のみ・dump ファイル群不在）。
- KI-20261208-36（一時的ポーズ・検出器窓）とは別事象: あちらは自己回復する恒久でないポーズ、
  こちらは恒久型捕獲時の dump 喪失＋ハング。
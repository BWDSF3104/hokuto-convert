# scheduler delta 化の設計（設計のみ・未実装・2026-12-23）

対象: remainder 内訳で 3 番目に大きい `scheduler`（fixed2 judge 実測 10µs/save・§6.135）。iop delta 投入後に次点。`vuInterpreter` はバトル中 dirty 常時 true のため効果見込みなしと評価済み（`vu-interpreter-dirty-gate-draft.md`）で、次点は scheduler。

## 現行

- `ps2_runtime.cpp` `saveStateRemainder`: `m_eeScheduler->saveState(out.scheduler)` を毎回全量キャプチャ（delta ゲートなし）。
- `EeScheduler::saveState`（`EeScheduler.cpp` L662）: スカラー群（`m_eeCycle` 等約 25 フィールド）＋ `threads`／`semaphores`／`eventFlags`／`alarms`／`irqHandlers` のコンテナコピー。スカラーは安価で常時コピーし、コンテナのみ dirty ゲートする。

## 差分案（delta エントリ限定・iop delta と同型）

1. **コンテナ単位の dirty フラグ**: `m_threads`／`m_semaphores`／`m_eventFlags`／`m_alarms`／`m_irqHandlers` に対応する `mutable bool` を追加。入口で立て、capture で消す過剰近似方式（読取系 import でも立ててよい。取りこぼしは性能のみ）。
2. **入口一覧**（`ee_scheduler.h` の公開 mutator・全て入口で dirty を立てる）: `reset`、`postEvent`、`accountCycles`、`setupCurrentThread`、`createThread`、`deleteThread`、`startThread`、`exitCurrent`、`terminateThread`、`suspendThread`、`resumeThread`、`sleepCurrent`、`wakeupThread`、`cancelWakeup`、`changePriority`、`rotateReadyQueue`、`releaseWait`、`transferIfRequested`、`createSemaphore`、`deleteSemaphore`、`signalSemaphore`、`waitSemaphore`、`createEventFlag`、`deleteEventFlag`、`setEventFlag`、`clearEventFlag`、`waitEventFlag`、`setAlarm`、`cancelAlarm`、`queueInvocation`、`invokeCurrent`、`invokeCurrentSequence`、`addIrqHandler`、`removeIrqHandler`、`setIrqHandlerEnabled`、`setIrqCauseEnabled`、`dispatchIrq`、`setVSyncFlag`、`completeVSync`、`completeExternalWait`、`waitExternal`、`waitVSync`、`setGsVSyncCallback`、`bindMainContextForSyscall`。`run()` は内部で上記を呼ぶため入口は不要（内部直接書き換え箇所は実装時に grep で再確認）。
3. **skip 記録**: `EeSchedulerStateSnapshot` に `uint32_t deltaSkipMask`（bit: threads/semaphores/eventFlags/alarms/irqHandlers）を追加。delta エントリかつ `PS2X_SCHED_DELTA` ON かつ dirty でないコンテナはキャプチャせず、load 側は live を継承（restore は skip bit のみスキップ）。スカラー群は常時復元する。
4. **ゲート**: 新 env `PS2X_SCHED_DELTA`（既定 OFF・presence 方式）。full/base は従来どおり全保持。restore 時に dirty フラグは立て直す（state が外部から置換されたため）。

## 変更範囲

| ファイル | 変更内容 |
|---|---|
| `ps2xRuntime/include/runtime/ee_scheduler.h` | dirty フラグ・`deltaDirty()` アクセサ・`saveState` のゲート引数 |
| `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` | 入口 dirty マーク・capture/restore の skip 処理 |
| `ps2xRuntime/include/ps2_runtime.h` | `EeSchedulerStateSnapshot::deltaSkipMask` |
| `ps2xRuntime/src/lib/ps2_runtime.cpp` | `saveStateRemainder` の `PS2X_SCHED_DELTA` ゲート伝播 |

生成物は変更しない。

## 検証条件

- dev precheck → judge → harness delta/full（ON）→ 2-seat verify（battle・決定論・step）→ `save-breakdown-114`（ON）＋ `analyze_save_prof.py` で scheduler us/save の改善を確認（基準 10µs/save）。
- OFF は現行と bit 一致。効果が測定不能な場合は実装を進めない（`save-breakdown-design.md` の合格基準 (d)）。

## 効果見積もり

- delta −5〜−10µs/save（コンテナコピーのうち未変更コンテナの分）。depth 4 合計への寄与 −25〜−50µs。iop delta・stage 2 投入の後に優先度を再判定する。

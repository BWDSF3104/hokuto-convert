# KI-20261212-44: STATE_HASH 計測が run() mode + GPU GS context で ~800x boot crawl を誘発（~15秒/放出・原因未特定）

## Status

open（原因未特定・profiling/bisect 未実施）。切り分け Step 2（2026-12-09-ggpo-online-stage task）発見。workaround = coarse interval（250）で Step 2 実施可能（±250 vblank 解像度）。**online LOCAL boot 経路は STATE_HASH を呼ばない**（ggpo_session.cpp:655 の computeSaveStatePartsHash 呼び出しは `_synctestMode` 限定・ggpo_session.cpp:652）→ online 本体の stuck には無関係（別現象・paradox は未解明のまま）。

## Symptom

- `PS2X_STATE_HASH=5` + `PS2X_STATE_RAM_CHUNKS=1` 設定時、single mode（run()）boot が **crawl 0.22 vblank/s**（interval 5 run: vblank 65 @ 291s・timeout exit:2・CPU ~0.92 core）。
- **STATE_HASH 無し**の同一 exe・同一環境は健康（**178 vblank/s・exit:0・14秒**・vblank 1999 到達）。
- interval 250（coarse）では健康（**133秒・exit:0**・~1999 vblank 到達）→ crawl は放出数比例（per-放出 overhead）。
- crawl 中も guest は実行前進（ctx hash が vblank 5/10/.../65 毎回到着・eeCycle/vblank=4.92M 正しい）→ デッドロックではなく **compute-bound**。

## Evidence

- 対照 A/B（2026-12-12・同一 exe・同一環境・hash 変数のみ差分・`docs/ai/tmp/step2_ab_single{,_nohash,_h250}.ps1`）: interval 5 = crawl（timeout vblank 65）／hash なし = 健康（exit:0 14秒）／interval 250 = 健康（exit:0 133秒）。
- D（interval 250）hash 系列は健全: eeCycle@250=1,228,824,750（=250×4.92M 整合）・ram/ctx/sched/rng + parts（ram_0..1f chunk）全出力 → 放出機構自体は機能。
- per-放出 overhead ~15秒（interval 250: 133秒 - 健康 guest 作業 ~14秒 = ~119秒 / ~8放出）。

## Impact

- fine interval（5）STATE_HASH は run() mode + GPU GS context で実用不能（crawl）。
- Step 2/3（online vs single 分岐解析）は coarse interval（±250）で実施可だが解像度制限。fine 解像度は本 defect 修正（lightweight mode）or profiling 後。

## Hypotheses (unverified)

- ~15秒/放出 は hash 計算量（ramHash 32MB + RAM_CHUNKS 32MB + computeSaveStatePartsHash ~10-20MB ≈ 計 ~74MB ≈ 0.1-0.15 core-s）では説明不能 → 候補:
  - (a) **cache thrashing**: hash が 70MB+ を毎放出 read → guest recompiled code + GS working set が L2/L3 から evict → guest cold 実行。
  - (b) **lock contention**: `m_completedDmacMutex`（ps2_runtime.cpp:6056）・`captureRpcHostState`（:6104）・VU `captureState` の lock が GS/DMAC/VU スレッドと競合。
  - (c) **hash↔GS-DMA feedback loop**: hash が GS/DMA processing を遅延 → guest transfer 完了遅延 → transient queue（m_pendingGifTransfers 等・chainData）肥大 → 次 hash 遅延。
- **§14.3 context mismatch（有力手掛かり）**: `computeSaveStatePartsHash`（ps2_runtime.cpp:5902）は "gsVram is GS-thread owned ... GS raster writes are not concurrently active in the determinism context"（note 5907-5910）と **GS 非アクティブの決定論コンテキスト前提**。current run() mode は **GPU GS（pcsx2gs）スレッドアクティブ** → 前提違反（gsVram 4MB hash + lock + queue を GS raster 中に実施）。R011 決定論性テスト（D1/D2・STATE_HASH 使用・drift=0）は GS 非アクティブ or 別 context の可能性 → 現 context で未検証。

## Next actions

- profiling/bisect で host 時間消費元を特定（computeSaveStatePartsHash か ramHash か・lock wait か cache miss か）。
- 修正案候補: lightweight hash mode（ramHash+ctx+sched scalars のみ・computeSaveStatePartsHash/lock/gsVram skip）を env gate 追加、または GPU GS context で §14.3 依存 path を gate。
- workaround（採用済・進行中）: coarse interval 250（Step 2 は ±250 解像度で実施可）。

## Related

- task: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md` §「切り分け Step 2」（STATE_HASH crawl 記録・quick check D）。
- source: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp:3341-3613`（hash block）・`src/lib/ps2_runtime.cpp:5902-6131`（computeSaveStatePartsHash）。
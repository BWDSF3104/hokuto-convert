# KI-20261208-36: r013 stall 検出が一時的ポーズ（~0.3–0.5s・自己回復）で誤発火

**Status**: 未解決・非 blocker（ストール調査 r088_stall_instr_2 の回収分析中に発見）
**Date**: 2026-12-08

## Symptom

`reason=stall` で run が終了した（r088_stall_instr_2・vblank 30025・elapsed 100s）が、
分析上は **自己回復した一時的ポーズ** であり恒久 stall（r085/r086/r087 型）ではない。
ポーズは ~0.3–0.5s: vblank/DMA/GIF カウンタ凍結（tick_ring 14 サンプル）→ 凍結が
検知恰好に終わり vblank が 30025→30052+ へジャンプ（バックログ処理）→ 完了フロー正常再開。

## Evidence（scratch/runs/r088_stall_instr_2/・2026-12-08）

1. **dump で待機見えた sema は同一 vblank 内に解決**: thread1 が待機していた completion
   sema 16582 の lifecycle 全イベントが vblank 30025 内: create(ra=0x103828)→
   wait(ra=0x103880)→signal(thread=-1・interruptSafe=1・ra=0x103a28)→delete(ra=0x103888)。
   dump の `signalCount=0` は「signal 直前」の瞬間状態（waitAgeCycles=192）。
2. **dump 後の完了フロー健在**: completion-sema log 末尾に vblank 30052-30053 の
   sema 16609/16610 完全サイクル（create→wait→signal→delete）→ thread1 は停止していない。
3. **snapshot は回復瞬間を捕捉**: thread4 が vblank 30025 に sema9/7 を signal（ring）→
   thread3 Ready＋in_ready_queue=1（snapshot 一貫・live `ready_queues=none` は dequeue 瞬間）。
4. orphan_passes=0・orphan_invalid_prio=0・**missing-target=0（run 全体・0x1e1a70 不発生）**・
   IOP 健全（11 modules・13 threads・7 RPC servers・failed_version_replies=0）。
5. tick_ring 凍結 pc=0x1cd128 = sub_001CD000 内（登録関数・table[209990-209993]）。
6. **検出窓の感度**: 既定 20 samples × 120 ticks = 2400 loop ticks ≈ 0.26s
   （run 1 実測 9133 ticks/s）→ 0.26s を超える一時的ポーズで発火。

## 影響・範囲

- 恒久 stall 調査 against で false positive（run が早期終了し lottery 試行を無駄にする）。
- ユーザー可視の影響は未観測（attract mode の ~0.3–0.5s ポーズ。run 1 は 700k 全区間で
  0 回発生・ユーザーのフリーズ報告はすべて missing-target 系統で別個に修正済み）。
- ポーズ自体の原因は未特定（候補: ゲーム側シーン遷移/CD 読み込みの正当ポーズ・
  ホスト側一時的要因）。恒久 stall との区別基準は確立済み（下記）。

## 回避（採用済み）

- stall 調査 run は広い窓を使う: `-StallSamples 60 -StallSampleTicks 300`
  （18000 ticks ≈ 2s）— 一時的ポーズで run が終わらず、恒久 stall（>2s）は引き続き発火。
  r088_stall_instr_3 から採用。
- **恒久/一時的の判別基準**: 恒久 = dump 後も完了フロー停止＋対象 sema の signalCount=0 永続
  ＋ tick_ring 凍結が検知後も継続。一時的 = dump 後（log 末尾）に完了フロー継続（vblank ジャンプ）。

## 候補修正（未実施・記録のみ）

- 検出器に「進捗なし かつ completion sema signal も停止」条件を追加（発火精度向上）。
- 一時的ポーズの原因切り分け（host-loop タイミングログ / ETW）— 非 blocker・低優先。

## Notes

- タスクファイル: `docs/ai/tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`
  （r088_stall_instr_2 結果セクション）。
- run データ: `scratch/runs/r088_stall_instr_2/`（dump 10ファイル・log 8.8MB）。
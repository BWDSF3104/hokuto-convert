# KI-20261208-36: r013 stall 検出が一時的ポーズ（~0.3–0.5s・自己回復）で誤発火

**Status**: 解決（2026-12-08・stall 窓 800×120 = 96,000 ticks 拡大で誤検知解消・検証 run stallwin800_verify_1 が 1M vblank まで無発火確認）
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

## 解決（2026-12-08）

- **恒久対策**: r013 stall 検知窓を **800 samples × 120 ticks = 96,000 ticks** に拡大（`tools/analysis/r004/unified_line_run.ps1` StallSamples 既定 20→800・`ps2_runtime.cpp:4147` ランタイム既定 20u→800u・StallSampleTicks 120 据え置き）。観測 host loop レート全域（battle/join 5214 ticks/s・attract 9133 ticks/s）で ≈10.5–18.4s を覆盖 → 一時的ポーズ（~0.3–0.5s）＋数秒 CD 読みimax Stall を誤検知しなくなる。旧回避（60×300 = 18,000 ticks ≈ 2s）は superseded。窓値の根拠: ユーザー提供 CD 読み上限 10s ÷ 観測最速レート 9133 ticks/s = 91,330 ticks → 切り上げ 96,000。
- **検証（stallwin800_verify_1・2026-12-08・exit:0・57分52秒）**: 窓 800×120・target 1,000,000 vblank・exe r084 状態不変（差分は窓既定のみ）。**reason=stall 発火ゼロ**（`reason=stall`/`r013:dump`/`vblank-stall`/`host-loop-stale` マーカーなし・唯一の dump は `reason=target-vblank`）・vblank 201600（0x28a1b4 CD 読み一時ストール・r084 停止点）を通過し **vblank 1000022 まで前進**・クリーン終了（main-loop-exit → game-join-done → exiting loop・elapsed 3464.71s）。log: `scratch/runs/stallwin800_verify_1/stallwin800_verify_1.log`（10,074,685 B）。一時的ポーズ（CD 読み含む）が誤検知されずゲームが目標まで前進ことを実測確認。
- **残る任意項目（非 blocker・不実施）**: 検出器に「進捗なし かつ completion sema signal も停止」条件の追加（発火精度向上）・一時のポーズの原因切り分け（host-loop タイミングログ / ETW）。いずれも非 blocker・低優先。tick ベース窓のレート依存残存リスク（host loop が 9600 ticks/s を超えれば 10s 読みはなお誤発火しうる・観測最大 9133 を超出）は記録のみ。

## 候補修正（未実施・記録のみ）

- 検出器に「進捗なし かつ completion sema signal も停止」条件を追加（発火精度向上）。
- 一時的ポーズの原因切り分け（host-loop タイミングログ / ETW）— 非 blocker・低優先。

## Notes

- タスクファイル: `docs/ai/tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`
  （r088_stall_instr_2 結果セクション）。
- run データ: `scratch/runs/r088_stall_instr_2/`（dump 10ファイル・log 8.8MB）。
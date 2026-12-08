# GS queue backpressure: lost wakeup + double-lock 修正設計

対象: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`（Adapter クラス・hand-written runtime・generated guest code に非該当）
関連: KI-20261208-37（stall / EDEADLK）・task `2026-12-05-main-wall-sema-pump-scheduler-diag.md`「Root cause 確定」セクション
状態: **設計のみ・実装はユーザー承認待ち**（実装開始ゲート）

## 1. 概要（結論）

stochastic stall（EDEADLK crash + 長期 guest freeze）は GS queue backpressure 経路の**2つの独立欠陥**の合成:

| # | 欠陥 | 症状 | 証拠 |
|---|---|---|---|
| A | **lost wakeup**: worker が GIF drain（`updateQueueBytes` で m_queueBytes 減算）後 `m_cv` を notify しない | backpressure 待機者が queue が limit 以下に下がっても wake されず、spurious wakeup まで無期限 block | run6: dump 時 queue=51.9MB（limit 64MB 未満・predicate 成立可能）なのに待機者は dump 後まで block（~55s）|
| B | **double-lock**: `enqueueWork:432` が `waitLock`（:427・cv.wait 後も m_mutex 保持）が生存中に `lock = std::unique_lock(m_mutex)` で再ロック | 同スレッド m_mutex 再入 → MSVC `std::system_error(EDEADLK=36)` throw → game thread 死亡 → exit 93 | VECH throw-site chain（submitGif→enqueueWork→CRT）+ EDEADLK 二重メッセージ指紋（実測）+ code 読取り |

**両方とも修正が必要**（§7）。修正 A 単独 → promptly wake して :432 で即クラッシュ（頻繁化・悪化）。修正 B 単独 → クラッシュは消えるが lost wakeup による長期 stall（~55s）残存。

## 2. 背景（stall の因果チェーン）

par4c_run6（.114・計装 exe）で捕獲:
1. game thread が sceDmaSend stub（`sub_001014E8`）→ submitDmaSend → processPendingTransfers → submitGifPacket → `submitGif`（pcsx2gs Adapter）へ。
2. GS queue が 64MB（`kDefaultQueueBytesLimit`・:27）超 → `enqueueWork` backpressure 分岐（:424）進入。
3. `m_cv.wait` で block（**R1 native block**: gameCpuMs 0x678 横ばい・全 40 スレッド system wait・livePc=0x293bd8 凍結）。
4. worker は queue を drain するが **notify しない**（欠陥 A）→ 待機者は wake されず guest freeze 継続（~55s）→ stall 検出 + dump。
5. やがて spurious/incidental wakeup → predicate 成立 → cv.wait return → **:432 double-lock → EDEADLK throw**（欠陥 B）。
6. EeScheduler::dispatch catch（log）→ rethrow → game-thread catch → gameThreadFinished=1 → watchdog host-loop-stale → exit 93。

stochastic 性の機構: 分岐は **queue > 64MB の時のみ**実行 → GS worker の処理遅延／大型 GIF packet に依存（race/timing）→ 稀に発火（par4b build run1-4 clean・run6 のみ捕獲）。

## 3. 欠陥 A: lost wakeup（backpressure 待機者の wake 欠如）

### 現状の notify 経路（全数）
- `enqueueWork:440` `notify_one`（push 後・worker 用）
- worker 初期化 `:462/:471` `notify_all`、worker 終了 `:504` `notify_all`
- `process()` Snapshot/SaveVram/ReadFifo/ReadLocal 完了 `:715/:731/:752/:776` `notify_all`
- `process()` error `:788/:797` `notify_all`

**GIF work の process()（:678-691）は notify しない。worker ループ（:475-494）も `updateQueueBytes`（:488・m_queueBytes 減算）後 notify しない。** → 純 GIF/VSync/Reset トラフィックで m_queueBytes が limit 未満に下がっても待機者は wake されない。

### 待機者が wake される経路（正常 gameplay 中）
- spurious wakeup（信頼できない・秒〜分到）
- 他スレッドの enqueueWork push による `notify_one`（:440）— ただし backpressure 中は submitter（game thread）が block しており push しない。他 submitter が居なければ wake 源なし。
- Snapshot/Save/Read/error の `notify_all` — 通常 gameplay では発生しない。

→ **backpressure 待機者は spurious wakeup 頼み** = lost wakeup。run6 の ~55s block の主因。

## 4. 欠陥 B: double-lock（`enqueueWork:432`）

```cpp
424  if (m_queueBytesLimit != 0ull && m_queueBytes.load(...) + needed > m_queueBytesLimit)
425  {
426      lock.unlock();                                      // caller（submitGif:221 等）の m_mutex 解放
427      std::unique_lock<std::mutex> waitLock(m_mutex);    // waitLock が m_mutex 取得
428      m_cv.wait(waitLock, [this, needed]() { ... });     // 終了時 waitLock が m_mutex を再保有（cv.wait semantics）
432      lock = std::unique_lock<std::mutex>(m_mutex);      // ← waitLock 生存中＝m_mutex 保持のまま再ロック → 同スレッド再入
433  }
```

- `m_cv.wait(waitLock, pred)` は return 時に waitLock が m_mutex を再保有（release→wait→re-acquire）。waitLock は if ブロック末（:433 後）まで生存。
- :432 の temporary `std::unique_lock(m_mutex)` 構築が m_mutex を再ロック → waitLock が保持中の同スレッド再入 → MSVC `_Mtx_lock` 失敗 → `std::system_error(errc::resource_deadlock_would_occur=36)` throw（二重メッセージ「resource deadlock would occur: resource deadlock would occur」= 実測指紋・task file line 987）。
- **本ファイルの他の全 cv.wait（:139/:289/:319/:362/:404/:478）は caller の `lock` を直接使用**（waitLock + 再ロックなし）。:428/:432 が唯一の例外＝bug。

## 5. 修正設計

### 修正 B（double-lock）— `enqueueWork` :425-433 を置換

**Before:**
```cpp
        if (m_queueBytesLimit != 0ull && m_queueBytes.load(std::memory_order_relaxed) + needed > m_queueBytesLimit)
        {
            lock.unlock();
            std::unique_lock<std::mutex> waitLock(m_mutex);
            m_cv.wait(waitLock, [this, needed]() {
                return m_stop.load() || !m_active.load() || m_queueBytesLimit == 0ull ||
                       m_queueBytes.load(std::memory_order_relaxed) + needed <= m_queueBytesLimit;
            });
            lock = std::unique_lock<std::mutex>(m_mutex);
        }
```

**After:**
```cpp
        if (m_queueBytesLimit != 0ull && m_queueBytes.load(std::memory_order_relaxed) + needed > m_queueBytesLimit)
        {
            m_cv.wait(lock, [this, needed]() {
                return m_stop.load() || !m_active.load() || m_queueBytesLimit == 0ull ||
                       m_queueBytes.load(std::memory_order_relaxed) + needed <= m_queueBytesLimit;
            });
        }
```

- `lock`（caller が submitGif:221 等で locked 済み・owns_lock 充足）を cv.wait に直接渡す。cv.wait が m_mutex を解放→待機→再取得 → return 後 `lock` が m_mutex 保持。waitLock + 再ロック除去 = double-lock 解消。
- 後段（:435-441・m_queueBytes.fetch_add / m_queue.push_back / m_cv.notify_one）は m_mutex 保持で実行（net 効果は元の意図と同一）。
- 本ファイル既存パターン（:289/:319/:362/:404）と一致。コメントは追加しない（既存規約「求められない限りコメント追加しない」・説明は本設計書が担う）。

### 修正 A（lost wakeup）— worker ループ :488 の後に notify 追加

**Before（:486-491）:**
```cpp
            Work work = std::move(m_queue.front());
            m_queue.pop_front();
            updateQueueBytes(work);
            lock.unlock();
            process(work);
            lock.lock();
```

**After:**
```cpp
            Work work = std::move(m_queue.front());
            m_queue.pop_front();
            updateQueueBytes(work);
            m_cv.notify_all();
            lock.unlock();
            process(work);
            lock.lock();
```

- `updateQueueBytes`（:444-451・GIF のみ m_queueBytes を fetch_sub）の直後 = m_queueBytes が減った即時に `notify_all` → backpressure 待機者が wake して predicate を再評価 → limit 以下なら進行。
- `notify_all`（not notify_one）: 待機者は各自の `needed` で predicate が異なるため全 wake → 各自再評価（成立した者のみ進行・不成立は再待機）。notify_one は wrong-waiter wake のリスク。
- 呼び出し時点（:488・lock 保持中・worker は待機中ではない）で notify → 待機者は wake 後 lock 取得を :489 unlock まで待ち、その後 predicate 再評価。worker の process()（:490・lock 解放中）と並行して待機者が進行可能（render 待ちで block しない）。
- 非 GIF item（VSync/Reset・queueBytes 不変）でも notify は harmless（待機者は predicate 再評価後 not satisfied なら再待機）。waiter 0 時の notify_all は cheap no-op。
- 代替（notify を `updateQueueBytes` 内 GIF 分岐 :449 の後へ移動＝GIF のみ notify）も可だが、call-site 側が簡潔で predicate が正確性を担保するため unconditional を採用。

## 6. 影響範囲・正しさ

### 影響 caller（全 6・precondition 確認済み）
`enqueueWork` を呼ぶ全 caller は invoke 前に `lock`（unique_lock on m_mutex）を locked 済み = cv.wait precondition（owns_lock）充足:
- `submitGif:221`（GIF・needed>0・backpressure 主要経路）
- `vsync:234`、`reset:263`（needed=0・queue>64MB 時のみ分岐）
- `snapshot:271`、`save`、`read`/`readLocal`（needed=0・各所 lock 済み）

### 正しさArgument
- **修正 B**: cv.wait(lock, pred) は lock.owns_lock()==true を precondition とし、m_mutex を解放→pred 成立まで block→再取得して return。return 後 lock が m_mutex 保持 → 後段 :438-440（m_mutex 必要）安全。double-lock（同スレッド再入）不存在。
- **修正 A**: worker が m_queueBytes 減算後に notify_all → 待機者 wake → predicate（m_queueBytes atomic 読取り）再評価 → limit 以下なら進行。lost wakeup 解消。
- **両修正の相互作用**: 待機者は drain 時に promptly wake（A）→ predicate 成立 → cv.wait return → lock が m_mutex 保持（B・再入なし）→ push して進行。crash も長期 block も解消。
- **edge cases**:
  - wait 中に m_stop/m_active 変化: predicate に `m_stop || !m_active` 含む → wake → return → :435 で再 check → `return false`（GS 無効化を伝播）。既存 error 経路（process catch :784-797 が m_active=false/m_stop=true + notify_all）と整合。
  - spurious wakeup: predicate loop で吸収（既存 semantics・変更なし）。
  - 複数待機者: notify_all が全 wake → 各自 predicate 再評価で正確に進行/再待機。
  - `needed` が大型（GIF packet 巨大小）: predicate は `queueBytes + needed <= limit` を厳密 check → 大型 needed の場合も queue が十分空になるまで正しく待機（A の notify で promptly に再評価・B で crash なし）。
  - worker 自身 の cv.wait（:478・`m_stop || !m_queue.empty()`）: 修正 A の notify_all で wake されるが、queue 非空なら processing 継続・空なら再待機 = harmless（spin せず・:488 で worker は待機中ではないため自己 wake 影響なし）。

### 非退行性
- guest 状態（rdram/registers）に影響しない host-side concurrency 修正のみ（queue limit・work 内容・GC/heap 不変）。state hash 比較（§8）で非退行検証。
- `m_queueBytesLimit`（64MB）・work 処理ロジック（process）は不変 → backpressure のしきい値・GS 処理 semantics 維持。

## 7. なぜ両修正が必要か（片方では不完全）

| 修正のみ | 結果 |
|---|---|
| **B のみ**（double-lock 除去） | lost wakeup 残存 → 待機者は spurious wakeup まで block（run6 で ~55s）→ guest freeze（stall）は残るが crash は消える。stall 解決不完全。 |
| **A のみ**（notify 追加） | 待機者が promptly wake → :432 double-lock に即到達 → EDEADLK crash が**より頻繁/即時**化（悪化）。 |
| **A + B** | promptly wake（A）+ 再入なし（B）→ backpressure が設計どおり機能（queue full 時のみ待機・drain 時に進行・crash なし）。**完全解決**。 |

## 8. 検証計画（承認後・実装時）

1. **ローカル構文ゲート**: `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`（incremental・dev LTO OFF）→ 両変更の compile/link 確認。
2. **.114 build**: 修正ソースを .114 ビルドツリーへ同期（既存 unified workflow）→ `unified-buildonly`（共有ビルドディレクトリ・/MAP 更新・~35min LTCG）。完了は bg-build-notify + exe/map/pdb 更新日時/サイズ + build.log 末尾で実確認。
3. **.114 runner 並行検証**: `unified-runner-only` 並行 3-5 run（run5 の file-lock artifact は並行起動時の transient・再投入で回避）:
   - **crash 消滅**: run.log に `[ee-scheduler:system-error]` / `[throw-site]` / EDEADLK ゼロ。
   - **stall 消滅**: 全 run が clean 進行（vblank 高値到達・`reason=stall` dump 非発生・gameCpuMs 横ばい長期区間なし）。
   - **backpressure 正常動作**: 旧 stall 窓（vblank ~1200-1800）を通過し高 vblank へ到達（queue>64MB  scenario を踏んでも promptly 進行）。
4. **非退行**: `python tools/analysis/r011_state_hash_compare.py <known-good log> <fixed log>` → common vblank 範囲 `DETERMINISTIC` `fields_first_diff={}`（guest 状態不変）。
5. **確定判定**: 全項目通過 → root cause 確定（改修 + 再 run で stall 消滅）→ KI-20261208-37 クローズ候補（known-issue 更新 + archive 判断はユーザー）。

## 9. Rollback

両変更は `gs_pcsx2_backend.cpp` 単ファイル・~8 行。問題時は `git revert`（commit 単位）または手動で §5 の Before へ復元。共有ビルドディレクトリは再 build で整合回復。

## 10. 準拠確認（禁止事項・ゲート）

- **generated guest code / ELF / IRX 変更禁止** → 対象は hand-written runtime（`gs_pcsx2_backend.cpp`・Adapter）で非該当。編集可。
- **symptom-avoidance 禁止** → 両変更は genuine bug fix（lost wakeup + double-lock = UB/crash）。症状回避ではなく機構修正。
- **初期化順序変更禁止 / heap 増量禁止** → 不変（queue limit・初期化・heap 一切触らない）。
- **DMA/runtime 大規模改修禁止** → ~8 行の targeted 修正（単関数 notify 追加 + 待機ブロック置換）。大規模改修に非該当。ただし runtime 側因此**実装はユーザー判断ゲート**（本設計は報告のみ・未実装）。
- **言語規約** → ソースコメント追加なし（英語コメントも不要・既存規約遵守）。設計書・報告は日本語。

## 11. 残存リスク（修正後も残るもの・バグではない）

- **正当な backpressure block**: 大型/高負荷シーンで GS worker が render 遅延し queue が 64MB 超に達した場合、game thread は queue が drain するまで正当に待機する（設計どおりの backpressure）。drain 後に promptly 進行（修正 A）するため lost-wakeup による過剰 block は解消されるが、render 律速の block 時間そのものは GS 処理速度に依存（別問題・FPS 線は決着済みかつ local runner 禁止のため本修正スコープ外）。
- **run5 型 file-lock artifact**: 並行起動時のrelay job dir ファイル競合（transient・stall ではない）。検証時は再投入で回避。
- 0x1e1a70 / 0x1f9190 の missing-target graceful-return（KI-20261204-25 等）は本修正と無関係（jump-in 壁・graceful で継続）。

## 12. 実装状態

**未実装**（設計のみ・ユーザー承認待ち）。承認時: §5 の両変更を `scratch/vendor_unified/.../gs_pcsx2_backend.cpp` に適用 → §8 検証 → 完了後 task file「変更内容」更新 + decisions/ 記録 + KI-20261208-37 更新。

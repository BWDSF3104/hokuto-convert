# jump-in 調査再開（auto-op v1 使用・単点サイクル）

**Status**: 進行中
**Date**: 2026-12-08
**Next Action**: Phase 2 性格分け run 完了（autoop_charact_1・分岐 C）: discovery run の vblank 7883 sema 4/9/10 停止は旧窓（20×120）誤検知と確定。新窓 800×120 では target 20018 まで前進（reason=target-vblank・clean exit・missing-target 0 行）。battle 表面（auto-op・20018 まで）は clean・新規 jump-in 候補なし。default flow 1M も exhaustion 済み。探査済み両表面で jump-in 新規候補なし。GGPO 設計最終化完了済み。モジュール規模設計保留。

## 意図 / 背景

ユーザー指示（2026-12-08）: jump-in 調査を auto-op v1 を使って再開する。auto-op v1（状態検出・コントローラ・シナリオ）で attract → charselect → battle の各シーンへ自動操作で進め、jump-in target を観測・記録する。手順は正典 `docs/ai/reference/r004-jump-in-gap-loop.md`（止点分類 → 候補列挙 → 単点サイクル → 検証）。確認された欠落 target は常駐ルール「jump-in 修正は承認不要で即座に改修」により単点サイクル（1 件追加 → 増分ビルド → 採取 run）で即座に登録。範囲外: GGPO 設計最終化・v1.1 per-vblank フック・他フェーズの本実装。

## 調査結果 / 変更内容

**discovery run `jumpin_autoop_disc_1`（2026-12-08・local・auto-op v1 ＋ scenario START×3 @1500/2500/3500・`-Diag -SemaDiag`・target 20000）**:
- **auto-op 進行確認**: enum 0（observe-idle）→ 1@4958（start-press・charselect）→ 2@5320（observe-battle・対戦到達）。oscillation 2→1@6986（reverse-no-input）→ 2@7868（observe-battle）= run F と同一形状。
- **stall**: vblank 7883 で `reason=stall`（elapsed 28.9s・dma/gif 4224）。scheduler.txt: thread2/3/4 が sema 4/9/10 で wait（waitEnterVblank 7867-7871・waiters=1・lastSignaler=1）、thread1 停止（status=0・ready_queues=none・waitEnterVblank=7883）→ **wait 系統（sema 4/9/10 デッドロック pattern・0x28a1cc / main-run18 止点同類）**。jump-in missing-target 壁ではない。
- **missing-target = 0 行**（run F も 0 行）→ この run 形状では battle 表面に jump-in 候補ゼロ。deadlock capture 0・EDEADLK 0・allocFailCount=0。
- **分類（手順 step 1）**: wait → 手順 step 5 で wait 機構はユーザー判断事項 → 修正せず報告。battle 表面の jump-in 探索はこの stall で遮断（run F は 9007 まで stochastic 通過 → 非決定論的）。
- **次の入口**: 正典候補状態表の保留項目（0x21bd70 検証 run r084 待ち・0x1f9190 延期）と attract 深部表面（歴史的 wall 系統・vblank 30700+）の探索。
- **正典保留項目の投入**: r084 検証 run `r084_jumpin_21bd70_verify_1` を background 投入（`-Line main -Diag -SemaDiag -TargetVblank 1000000`・exe 58,791,936 B @15:30:04 に 0x21bd70 登録込み・見込み ~55 分）→ 完了通知で wall 移動／missing-target harvest を評価。
- archive_memory_bank.py: dry-run 確認（58 件・2026-11-30 の tmp）→ --apply 済み。

**r084 検証結果（2026-12-08・exit 0・11分48秒）**: `reason=stall vblank=201600 pc=0x28a1b4`・dma/gif 109691・**0x21bd70 missing-target ゼロ（登録有効・前進）**。止点 0x28a1b4 = wait/manager 系統（sema 4/10・ユーザー判断事項・jump-in ではない・手順により修正せず）。missing-target 残り: 0x1e1a70 ×15（登録禁止 KI-20261204-25・除外）+ 0x1f9190 ×1。

**0x1f9190 単点サイクル**: r084 harvest（2 candidates・0x1f9190 のみ適用・0x1e1a70 は NOT_INSTRUCTION_BOUNDARY＋登録禁止で除外）→ 恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_1f9190.txt` → pre-audit FAIL 期待 → apply（2 generated edits・1 register line）→ post-audit PASS → 増分ビルド exe 58,791,936 B @17:21:59 → 検証 run `apply_1f9190_verify_1` 起動。

**0x1f9190 棄却（退行・2026-12-08）**: 検証 run `apply_1f9190_verify_1`（exit 0・9秒）は missing-target 0（登録有効）だが**到達点退行**: vblank 644 stall・dma 509・pc=0x2840a8・thread1 READY_ORPHAN（ready_queues=none・running_thread=0）＋sema 4/9/10 待ち vs r084（vblank 201600・dma 109691）。手順 step 3 の退行基準により単点取り消し（`r004_revert_dispatch_entries.py`・gen 2 行＋register 1 行・post-audit PASS）＋増分再ビルド（exe は r084 状態復帰）。

**0x28a1b4 機構解析（2026-12-08・サブエージェント オフライン解析）**:
- **停止機構特定**: ゲームスレッド（thread1）が CD セクタ読み込みリトライループ（sub_0029AB80）内で **CD 読み込みスタブ（sceCdRead）の同期ファイル読みによりネイティブブロック**。livePc=0x29ac2c（スタブ事前設定 $ra・sub_00110180）を r084（vblank 201600）と対照 run（vblank 644）の両方で再現。単点の登録欠落でも READY_ORPHAN でも sema 4/9/10 自体のデッドロックでもない（sema 側の待ちは thread1 停止の下流症状: signal 停止 → thread2/3/4 餓死）。
- **裏付け**: 帰還先 0x149878 を stack 領域で検出（`jal func_29AB80` @0x149870 の帰還先 → 経路通過確認）・対照 run 終了ログ RA=0x29ac2c（スタブ帰還点）・全 42 スレッド RIP がシステム待ち・gameCpuMs flat（待ちで spin でない）・r084 ログに sceCdRead/unresolved 行ゼロ（未解決帰還なし・成功パス無言 → 「読みが一度も帰還していない」に整合）。
- **訂正**: r084 は orphan 計数 0 の Running 状態（READY_ORPHAN の疑いは成立しない）・対照 run の Ready+in_ready_queue は stale スナップショットのアーティファクト。
- **除外**: par4c_run6 の GS キューバグ（queue_bytes=0・gsfix 適用済み・停止スタブは sceCdRead で sceDmaSend ではない）・0x1e1a70 graceful spin（vblank 186012-186065 のみ・停止より遥か前に終了）・タイトルスピン（CPU flat）。
- **未確認（ブロック理由・最優先論点）**: 一時的 OS ブロック／ファイルロック／パス種別／読み量のどれか。一時的か恒久か（両 run ともディテクタ終了で回復未観測・KI-20261208-36 同型の誤検知か）。中間経路 0x28a1b4 → 読み込みループ（Ghidra caller 横断でオフライン追跡可能）。
- **分岐 = c（次調査）**: モジュール規模の設計（b）はブロック理由の確定まで保留。次調査候補: (1) WinDbg 添付で停止中ゲームスレッドのネイティブスタック確認（正典 windbg-ps2recomp-crash-analysis.md・コード変更なし・診断 run 要）、(2) ランタイムが実際に使う CD 画像パスと読み遅延の確認（offline: ISO パス／ドライブ種別）、(3) 上記で決まらなければ readHostRange 開く/読む前後の経過時間記録の単点観測計装提案（実装ゲート・別途判断要）＋より長い停止窓で一時/恒久判別の run。
- **モジュール規模見積り（参考・保留）**: スタブの同期 I/O の非同期/時限付き化（CD スタブ＋Support.h 読み経路・中規模）または長い host 呼び中のプリエンプト許可（ランタイム・大規模）。ブロック理由判明まで規模・リスク確定不可。
- **オフライン確認（2026-12-08・run 不要）**: ISO は D: に存在（4,610,785,280 B・2020-03-04・Archive）で **D: = DriveType 3（ローカルディスク）→ ネットワーク ドライブ遅延除外**。ISO 読みレイテンシ探针（`docs/ai/tmp/iso_read_latency.py`）: 8MB 読みが 4 オフセットとも **6.1-7.1ms → 低速メディア除外**。runner スクリプトに ISO パス直書きなし（unified_line_run.ps1 不在・run ログ "Using argv boot path"）→ ランタイムが実際に使う cdImage 解決経路は次調査項目。
- **ブロック理由の候補（洗練済み）**: 実行時の一時的 I/O 競合／AV スキャン／ファイルロック（アイドリング時は読みが速いので実行時限定）、または長い有界 I/O のディテクタ誤検知（KI-20261208-36 同型）。恒久デッドロックは読みが速い事実と矛盾しないが未確定。
- **次調査（分岐 c）**: (1) WinDbg 添付で停止中ゲームスレッドのネイティブスタック確認（診断 run 1 本許可・決定的手法・正典 windbg-ps2recomp-crash-analysis.md）、(2) より長い停止窓 run で一時/恒久判別、(3) ランタイムの cdImage 解決経路確認、(4) 上記で決まらなければ readHostRange 観測計装提案（実装ゲート・別途判断要）。モジュール規模設計はブロック理由確定まで保留。

**0x28a1b4 ブロック理由診断（2026-12-08・WinDbg 添付 ＋ stall 窓拡張診断 run）— 判定: 一時（恒久デッドロックではない）**:
- **診断 run `windbg_28a1b4_diag_1`**: `unified_line_run -Line main -TargetVblank 1000000 -Diag -SemaDiag -StallSamples 1000000`。stall ネットは正典スイッチ `-StallSamples` で実効無効化（env のみ・コード変更なし・`r013NoProgressSamples >= r013StallSamples`（ps2_runtime.cpp:4913）/`r013VblankFrozenSamples >= *3`（:4922）の両方不发火）。exe 58,791,936 B @17:25:31（r084 状態・0x21bd70 登録/0x1f9190 無し）。
- **結果: r084 停止点 201600 を通過し vblank 318300 まで freeze なく前進** → 一時的 CD 読みストールが解消しゲームが復旧・継続。log: `scratch/runs/windbg_28a1b4_diag_1/windbg_28a1b4_diag_1.log`。
- **WinDbg 添付（cdbX64・PID 13632・MS シンボルサーバー）**: **GameThread（thread 31・"GameThread" 説明）は guest コード実行中（`ucrtbase!fdrint` ← `ps2EntryRunner+…`）でファイル読みにはブロックされていない**。全 43 スレッド中 ReadFile/NtReadFile ゼロ → 復旧確認。log: `scratch/debug_logs/windbg_28a1b4_diag_attach1.txt`（55,055 B・gitignore・ローカルのみ）。
- run は vblank 318300 で終了（exit code -1073740972・クリーンシャットダウンマーカー無し）。WinDbg 添付/デタッチとタイミング一致だが原因は確定せず。判定には影響しない（復旧は 318300 までに完了）。
- **r084 裏付け**: r084 ログに `[run:game-join-start]`→`[run:game-join-done]`（14257-14258 行）。シャットダウンは `gameThread.join()` を伴う（ps2_runtime.cpp:5109）ため、join 完了＝ゲームスレッド終了＝**CD 読みが帰還**。r084 のブロックは一時。
- **判定の根拠（3点）**: (1) r084 join 完了→読み帰還。(2) 診断 run（stall 窓無効）→ 201600 超過し 318300 まで復旧前進。(3) WinDbg 添付→ GameThread 実行中（復旧）・ファイル読みブロック無し。
- **機構（オフライン確認）**: `sceCdRead`→`readCdSectors`→`readHostRange`（Support.h:402）は同期 `std::ifstream::read`（Support.h:430）→ネイティブブロック。guest CD パス（`\DATA\HK_B.BIN;1` 等）は cdRoot = elfDirectory = `scratch/extracted` の cd ファイル索引で解決。 Large file = `hk_b.bin`（611 MB）。cdImage フォールバック（`getCdImagePath`→`getIoPaths().cdImage`）は `configureIoPathsFromElf`（ps2_runtime.cpp:1415）が未設定→使用されず。全ドライブ（C/D/I/S）DriveType 3（ローカル）→ネットワーク遅延除外。
- **r084 wall の再解釈**: stall ディテクタ（窓 0.46s = 20 samples × 120 ticks）が**一時的な数秒 CD 読み I/O ストール中に発火し、run を早期終了**させた。KI-20261208-36（長い有界 I/O の誤検知）と同型。ゲームは停止点を超えて前進可能（復旧）。
- **未確認（後続・範囲外）**: CD 読みがローカルファイルで数秒を取る原因（AV スキャン／I/O 競合／Large read）。stall 窓（0.46s）が一時ストールに短すぎる問題。いずれもユーザー判断事項。

**stall 窓調整（2026-12-08・ユーザー指示多段プラン step 1-3・CD 読み上限 10s）**:
- **ユーザー提供上限**: CD 読み worst case ≈ 10s（2026-12-08指示「10s」）。
- **窓値決定（step 1）**: r013 stall ネットは連続 no-progress サンプルで発火（progressed = DMA/GIF/GS/VIF カウンタ変化・ps2_runtime.cpp:4906・sample 間隔 = r013SampleTicks host loop iteration・:4758）。窓 ticks = StallSamples × StallSampleTicks。host loop 実測レート: battle/join scene 5214 ticks/s（r084: loop_tick 3,664,920 / elapsed 702.915s）・attract scene 9133 ticks/s（KI-20261208-36）。ストール期間レートは直接未計測 → 観測最速レート 9133 ticks/s を設計点に adopt: 10s × 9133 = 91,330 ticks → **800 × 120 = 96,000 ticks**（9133 ticks/s で ≈10.5s・5214 ticks/s で ≈18.4s）→ 観測レート全域で 10s 上限をカバー。trade-off: 真 stall 検知遅延 ≤ 約18.4s（battle）/ 約10.5s（attract）— 診断 run には許容。vblank-stall ネット（3× samples = 2400 samples = 288,000 ticks）は vblank 凍結 + カウンタ進行時のみ発火で懸念なし。
- **変更（step 2）**: `tools/analysis/r004/unified_line_run.ps1` StallSamples 既定 20 → 800（canonical runner 設定・即時効力・commit 対象）+ `ps2_runtime.cpp:4147` ランタイム既定 20u → 800u（恒久・次回ビルドで効力・scratch ツリーは gitignore のため未 commit）。StallSampleTicks 120 据え置き。
- **残存リスク（記録）**: (1) ランタイム既定は次回ビルドまで非効力（直接 invocation は 20/120 のまま）。(2) `.114` remote profile は stall env 非明示 → remote run は次回ビルド前は 20/120。wide 窓が要る場合は profile 側 env 追加（別途判断）。(3) tick ベース窓はレート依存: ストール中 host loop レートが 9600 ticks/s を超えれば 10s 読みはなお誤発火しうる（観測最大 9133 を超出）。wall-clock ベース窓はレート依存を除去するがディテクタ再設計（スコープ外）。
- **検証 run（step 3・投入済み）**: `stallwin800_verify_1`（`-Line main -Diag -SemaDiag -TargetVblank 1000000`・stall override 無し → 新既定 800/120）。exe 58,791,936 B @17:25:31（r084 状態不変）→ r084 との差分は窓既定のみ。期待: 停止点 201600 を reason=stall 無しで通過し前進。background job `stallwin800_verify_run`（pid 14472・wrapper log scratch\stallwin800_verify_run.log・run log scratch/runs/stallwin800_verify_1/stallwin800_verify_1.log）。完了通知で評価: reason=stall 再発没有・201600 超過・state-hash 前進。

**Phase 2 harvest（stallwin800_verify_1・1M vblank・default flow・2026-12-08）**:
- **missing-target = exhausted のみ**: `[guest-branch:missing-target]` は 0x1e1a70（登録禁止 KI-20261204-25）・0x1f9190（棄却済み）の 2 住所。fatal なし。
- **graceful-return stub 12 種**: 0x1e0f80/0x1e0f90/0x1e0fa0・0x1e1f00/0x1e1f10/0x1e1f20・0x1f8e30・0x2135c0/0x2135d0・0x214820・0x1e1a70・0x1f9190。すべて先頭語 `0x03E00008`（`jr $ra`）で `EeScheduler.cpp:732-750` が `ra != pc` 条件で ra に返回＝non-fatal。graceful stub は登録不要（`jr $ra`＝ra 返回と実行結果が同一）。
- **結論**: default flow の jump-in 連鎖は **1M vblank まで exhaustion**（新規 fatal target なし）。0x28a1b4 は一時ストール（解決済み・窓拡大で前進確認）。
- **auto-op battle 表面**: discovery run（jumpin_autoop_disc_1・旧窓 stall_samples=20・target 20000）は vblank 7883 で sema 4/9/10 デッドロック（thread1 dormant・`Game thread returned. PC=0x1cd0b0`・missing-target 0 行・self-jump なし）→ wait 系統（手順 step 5・ユーザー判断事項）。battle 表面の jump-in 探索ははこの stall で遮断。run F は 9007 まで stochastic 通過（非決定論的）。
- **次**: jump-in 新規候補なし・battle は wait デッドロックで遮断 → 進行方向はユーザー判断（wait 機構解析 / 探索 scene 指定 / 連鎖 exhaustion 受容）。

**Phase 2 性格分け run `autoop_charact_1`（2026-12-08・新窓 800×120・auto-op v1 + scenario START×3・target 20000）— 分岐 C**:
- **構成**: discovery run `jumpin_autoop_disc_1` と同一（`-Line main -TargetVblank 20000 -Diag -SemaDiag`・`PS2X_AUTO_OP=1`・`PS2X_INPUT_SCENARIO=1500:START:75|2500:START:75|3500:START:75`・launcher `docs/ai/tmp/autoop_charact_1.ps1`）、**検知窓だけ新窓**（meta `stall_samples=800 sample_ticks=120` で確認・`-StallSamples` override なし）。exe r084 状態不変（58,791,936 B・0x21bd70 登録/0x1f9190 無し）。
- **結果: vblank 7883 は旧窓誤検知（恒久デッドロックではない）**: 新窓では discovery run の停止点 7883 を通过し **target 20018 まで前進**（`reason=target-vblank`・vblank=20018・elapsed 120.084s・clean exit: main-loop-exit → game-join-done → exiting loop）。旧窓（20×120≈0.3-0.5s）が一時的ポーズを誤検知していた。job elapsed 2分7秒・exit:0。
- **scheduler 裏付け（capture 時 vblank 20018）**: thread1 `status=1`（ready・`in_ready_queue=1`・dormant でない）・sema 4 `signalCount=15799`・`lastSignaler=1`（thread1 が actively signaling）・sema 4/9/10 `waiters=1` は battle 中の通常のスレッド同期（デッドロックではない）・sema_signal_ring active（vblank 19996 で signaler=1/2 継続）。
- **missing-target = 0 行・guest-branch = 0 行**: battle 表面（auto-op・20018 まで）に jump-in 候補なし。
- **auto-op 進行**: idle(vblank 0)→start-press(4958)→observe-battle(5318)→reverse-no-input(6988)→observe-battle(7870)→…→20018。
- **分岐判定**: **分岐 C**（一時停止のち通過・恒久デッドロック除外）。分岐 A は不成立（新 missing-target なし）。分岐 B は除外（恒久停止ではない・target 到達）。
- **結論**: vblank 7883 の sema 4/9/10 停止は旧窓（20×120）の誤検知。新窓（800×120）では battle が活性進行し target まで到達。battle 表面は clean。新規 jump-in 候補なし（default flow 1M は exhaustion 済み・battle 表面 20018 まで missing-target 0）。→ jump-in 調査は探査済み両表面で新規候補なし。

## Verification

**stall 窓検証 run `stallwin800_verify_1`（2026-12-08・exit:0・57分52秒・target 1,000,000 vblank・窓 800×120 = 96,000 ticks・exe r084 状態不変）**:
- **stall 再発なし**: `reason=stall` / `r013:dump-start` / `r013:capture` / `vblank-stall` / `host-loop-stale` マーカーゼロ。唯一の dump は `reason=target-vblank`（目標到達時の正常 capture・log 64151-64168）。
- **201600 大幅超過 → 目標到達**: vblank 1000022 まで前進（旧停止点 201600 = 0x28a1b4 CD 読み一時ストール scene を通過）。elapsed 3464.71s。
- **クリーン終了**: `[run:main-loop-exit]` → `[run:game-join-done]` → `[run] exiting loop`・exit:0。
- **成果物確認**: log 10,074,685 B @ 20:16:10・meta.txt `reason=target-vblank`・dump 成果物 20:16:07-10 更新。
- **副次確認**: 旧 diag run（windbg_28a1b4_diag_1）の 318300 異常終了（exit -1073740972）は WinDbg 添付/デタッチ起因と確認（WinDbg なしこの run は 1M までクリーン到達）。
- **結論**: stall 窓 800×120（96,000 ticks）は 0x28a1b4 CD 読み一時ストールの誤検知を解消し、ゲームが目標まで前進ことを実測で確認。KI-20261208-36 解決（archive 移動済み）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

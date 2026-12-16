# C1 系統追求: 乖離原因の証拠ベース切り分け→state透明性回復修正→判定ビルド→決定論ゲート再実施→性能A/B

**Status**: 完了
**Date**: 2026-12-16
**Next Action**: c1_flip_release_build 完了通知待ち → c1_flip_gate.ps1 投入（default×2＋env-disable×1・期待 全3本 gate 0x15ad…＋相互 cross-run 完全一致・P1a drift 0 再確認）→ 解析記録 → パッケージ再作成（hokuto_online_20261216_flip・SHA256＋内容報告・手順書更新・外部接続準備を妨げない・actual connection しない）→ vendor/unified 同期＋commit＋push（ソース含む）＋task_manager 経由 current-task 更新 → 完了報告（完了件数/総数・判断待ち推奨付き）→ 不足分候補は別タスクで pre 計測から（full base 間隔延長先頭・効果/リスク順・rolling base/non-temporal は実測根拠なしで計画値不入り）

## 意図 / 背景

ユーザー決定 2026-12-16: **C1 系統を追求**（断念案は不採用）。進行中の配布パッケージ化＋zip は前ターン完了済（11/11・commit fe0c271＋995aa2a）なので C1 追求に着手。実際の外部接続はユーザーのタイミング（未実施）。手順: (1) 乖離原因（cross-run matched 0/16496・frame 0 から全点乖離）を「EE timer MMIO read-flush 未実装」vs「IPU/GIF stale」vs 両方で**証拠ベース**に切り分け（推測で修正しない）。(2) 切り分け結果に基づき state 透明性回復修正を**既定OFF probe 範囲**で実装（既定挙動不変）。(3) Release LTCG 判定ビルドで再ビルド（.114 並行可・前景待ち禁止・通知受領）。(4) 決定論ゲート再実施（cross-run 全点一致＋drift 0＋rate 1.0＋gate hash OFF/ON 一致・1つでも欠けたら FAIL）。(5) 性能A/B 再測定（wall 削減 vs 目標 ~1.3ms/frame・counter 推算との差も報告）。(6) ゲート通過時のみ P1a drift 0 検証（既定化はユーザー判断・env フラグ有効化の形）。(7) VPU/GIF batching は C1 修正後の不足分を見てから着手判断を報告（自己判断で同時実装しない）。

## 調査結果 / 変更内容

### 切り分け用 scope isolation probe 実装（commit e695462・既定挙動不変）

- `advanceEeTimers`（ps2_memory.cpp）を **3成分に分割**（単一源・`advanceEeTimers`＝3成分の順序実行で非 lazy 経路は挙動同一・SAVE_PROFILE profiling 維持）: `advanceIpuCycles`（IPU advance＋serviceIpuDma・try/catch 維持）／`clearGifFqc`（GIF STAT 0x10003020 FQC mask 0x1F000000 clear）／`advanceTimerCounters`（4 timer ループ→mask）。
- 新 env `PS2X_EE_LAZY_SCOPE`（EeScheduler.cpp・**既定 all＝従来 probe・probe 既定OFF 不変**）: `timers`(1)＝IPU/GIF 毎 call 実行＋timer ループのみ遅延／`ipugif`(2)＝timer ループ毎 call 実行（mask 即時 OR＝checkpoint trigger も OFF 同一）＋IPU/GIF のみ遅延／`all`(0)＝全部遅延。scheduler の lazy 分岐（advanceGuestCycles）と flush（processPendingEvents）を scope 別に対応。
- 目的: 「timer 遅延単独」と「IPU/GIF 遅延単独」で OFF 基準との乖離を別々に計測し、原因成分を証拠で特定する。
- **ビルド投入**: `c1_scope_1_build`（正典 Release LTCG 判定・`vs_main_release_ltcg.ps1 -Mode build -Slug c1_scope_1`・.104・2026-12-16 09:17 JST・pid 9196・vendor clean gate PASS・bg-build-notify 受領・保険 wakeup JST 10:13）。投入前 exe＝c1_lazy_1（60,085,760B@8:43:46・manifest c1_lazy_1.json）。
- **ビルド完了（2026-12-16 10:00 JST）**: exit 0・43分16秒・exe 60,085,760B @ 10:00:56・manifest `fd4d8f3ca1b17316`（class release_ltcg・ltcg full・flagcheck PASS・iobj 396MB・vendor head e695462＝scope isolation・main head ed72e1a・dirty false・run-exe-gate RELEASE_OK）・ログ scratch/c1_scope_1_build.log。LNK4088/LNK4006 は既存警告（c1_lazy_1 と同一）。保険 wakeup キャンセル済。
- **切り分け run 投入**: `c1_scope_1_run`（scope=timers → ipugif 逐次・probe ON・SAVE_PROFILE=1・target 22000・他は c1gate_off ベースラインと同一 env・tags c1scope_timers/c1scope_ipugif・bg-build-notify 受領・保険 wakeup 設定）。

### サポート情報（外部調査）の原本確認＋採用判断（証拠ベース）

ユーザー提供の先行事例を原本確認し、採用可否を証拠で判断した（build 中は読み取り・調査のみ・ソース無変更）:

1. **PS2Recomp issue #423（原本確認済・OPEN）**: https://github.com/ran-j/PS2Recomp/issues/423 — 「全スレッド sleep 時、ホスト時刻が timer vs VBlank 順序を決め、同一ビルドでも run ごとに事件順序が変わりうる」。`EeScheduler::waitForEvent` の `timerHostDeadline = now() + eeCyclesToHostDuration(timerCycles); if (timerHostDeadline < hostDeadline)` が host 時刻依存（now() に wake 遅延混入）。提案修正は guest cycle 基準（`m_eeCycle + timerCycles < deadlineCycle`）。**PR #470（原本確認・title のみ本文未読）**: https://github.com/ran-j/PS2Recomp/pull/470 「EE scheduler: order timer and deadline events by guest time」（#423 対応・M-Rocchinotti・Dec 11 2026 OPEN）。
   - **重要（本ツリーでの確認）**: 現行 EeScheduler は**決定論モードで既に guest-time 順序を実装済**（EeScheduler.cpp:4034-4057・`schedulerDeterministicEnabled()` 時に `timerCycle = m_eeCycle + timerCycles` で guest cycle 比較＝#423 提案と同一）。host-time 比較は非決定論パスのみ。
   - **交絡評価**: 本切り分け run は **決定論モード**（`tools/run/online_seat_launch.ps1:137` で `PS2X_SCHED_DETERMINISTIC="1"` 設定確認）→ waitForEvent は guest-time 順序使用 → **#423 の host-time 非決定論は本 experiment の交絡でない**（OFF 基準が run 間再現するのと整合）。ただし probe は `cyclesUntilNextEeTimerInterrupt()`（4025）を stale にし、決定論パスの guest-time 比較にも stale timerCycles が流入する経路あり（Build 2 で read/deadline-flush がここで有効）。
2. **遅延評価の決定論条件（item2・Build 2 修正設計にmap）**:
   - sync-on-access（MMIO read/write時 catchUp）→ **Build 2 候補: readIORegister の timer 分岐（ps2_memory.cpp:2730-2750）で pending を flush してから読取**（read-flush）。
   - 次期限を越えて進めない → flush を次 IRQ 期限で clamp（waitForEvent 4025 の期限計算と整合）。
   - guest time 順＋決定的 tie-break → **決定論モードで既存**（4034-4057・sequence tie-break 済）。probe が壊さないよう read/deadline-flush で timerCycles を fresh に保つ。
   - scheduler 状態を save に含める → **既知ギャップ確認**: `EeScheduler::saveState`（591-618）は `m_pendingEeTimerCycles`（遅延分）を**保存しない**（restore は 862 で pending=0）。→ rollback 時に遅延分Lost→timer 状態 stale。**Build 2 で snapshot への pending 追加または save 前 flush が必要**（frame-0 乖離の原因ではないが、決定論ゲートの rollback 経路に必須）。
3. **PCSX2式 nextEventCycle（item3・原本確認＋現行構造評価）**: 原本 https://github.com/PCSX2/pcsx2/blob/master/pcsx2/R5900.cpp（`cpuRegs.nextEventCycle`・`cpuSetNextEvent`/`cpuTestCycle`・rcntUpdate が counter イベントを nextEventCycle へ投影）＋設計 blog https://pcsx2.net/blog/2009/events-plenty（"decremental delta time"・事件をスケジュール順に実行・相対サイクル維持・事件テスト高速化）。
   - **現行 EeScheduler 構造との対応**: -timeslice ベース（kDefaultTimeSliceCycles=65,536）＋ dispatch 毎 `accountCycles→advanceGuestCycles→advanceEeTimers`（36,500回/frame）。`nextEventCycle`/`m_nextDeadlineCycle` フィールドは既存（saveState 595 で保存）＋`waitForEvent`（事件駆動 sleep）＋`processDueDeadlines`（VBlank 等）あり。→ **「次イベントまで CPU を走らせる」ための基盤（nextEventCycle・waitForEvent・deadline）は既にある**が、advanceGuestCycles が dispatch 毎に timer を進めるモデル（timeslice）で、イベント境界まで停止するモデルではない。
   - **適用可否**: 可能だが**中核実行ループの改修**（dispatch ends を nextEventCycle で bound＋イベント処理を割り込ませる）。probe 調整ではなく scheduler 再構築。
   - **工数**: **高**（dispatch ループ・timeslice・事件スケジューリング・waitForEvent 相互作用の改修＋決定論 baseline 全再確立（D-test・gate hash が shifting））。
   - **決定論リスク**: 方式自体は決定論に**より適**（guest-time 事件順序・host-time 依存なし・スケジュール順実行）。ただし**移行リスク高**（変換中の事件発火タイミング変化で baseline が shift する）。
   - **C1 との関係**: nextEventCycle は lazy 評価と**同一目標（36,500回/frame 評価の削減）の別アプローチ**。lazy（C1）は batching で call 減だが stale を導入（今回切り分けている決定論問題）。event-driven は per-dispatch 評価を消し（イベント境界でのみ進め・stale なし）。**C1 lazy が決定論不成立なら（read-flush が read 頻度で効果を消すなら・item4）、event-driven（nextEventCycle＋guest-time 順序）がより本質的な修正**。
   - **推奨（判断待ち・自己判断で実装しない）**: 今夜は切り分け（原因成分）＋read 頻度（item4）で「C1 lazy の生存可否」を確定。read-flush が不採用（read 過多）なら、**C1 lazy 断念→event-driven（nextEventCycle）を別途プロジェクトとして評価**（工数高・決定論リスク高・ユーザー判断）。nextEventCycle は今夜は実装しない（probe 範囲外・中核改修）。
4. **EE timer MMIO read 頻度計測（item4・Build 2 に組込・build 中のため未実装）**: `readIORegister` の timer 分岐（ps2_memory.cpp:2734-2750）に read counter（例 `gEeTimerMmioReads`・SAVE_PROFILE 系または軽量 atomic・frame 正規化）を追加し、Build 2 run で read/frame を計測。**read が多ければ read-flush＝per-call advance となり batching 効果を消す→C1 lazy 断念材料**。build 実行中のためソース変更不可→Build 2 で実装。
5. **ゲート強化候補（item5・Orca）**: Dolphin fork Orca の「巻き戻し再実行 vs 通常実行の全状態比較」検証手法を決定論ゲート強化候補として記録（現行ゲート＝checksum 系列比較＋drift/rate/gate hash。Orca 手法は rollback 経路の全状態比較でより厳密）。**将来候補・今夜は実装しない**（現行ゲートで切り分けは十分）。

### .114 並行ビルド: 不使用（理由記録）

- .114 判定ツリー（`PS2Recomp_unified_release_ltcg_114`）は初回＝フル configure＋フル LTCG（増分ではなく）→ .104 増分ビルド（~40分） against 時間優位なし。
- 切り分け run・決定論ゲートは local runner ページ（GUI/GPU GS）必須＝.104 でしか動かない → .114 製 exe の帰送＋再検証は複雑性增加で利点なし。
- .104 増分ビルドは実績済み経路。.114 判定プロファイル（`unified-release-ltcg-judge-114`）は将来の並行ビルド用に用意済みのまま。

### 並行候補（C1 以外・記録＋評価済・着手判断待ち）

ユーザー提供の外部調査（C1 以外の性能改善候補）を `docs/ai/reference/perf-candidates-beyond-c1.md` に記録＋評価し、backlog に着手判断待ち項目として登録した。**自己判断で simultaneous 実装しない**（ユーザー指示: 着手判断は C1 修正後の不足分を見てから報告）。要点: 前提計測3点（save 約2.05ms の内訳分解・残余 step 約3.87ms プロファイル・LLC/DTLB カウンタ）が未計測で最大不確実性。候補合算見積り ~1.28ms（low-risk のみ 0.88-1.08ms で目標 ~1.3ms 不足→決定論リスク中候補至少 one 必要）。**VPU/GIF batching は本 task の C1 切り分け（scope=ipugif の乖離有無）が直接の材料**（＋VPU vs IPU 名称確認要）。C1 修正のゲート結果＋A/B で不足分が見えてから着手判断を報告する。

### サポート情報第3弾（設計レビュー観点）の取り込み — 仮説は根拠なし・トレース実測優先

ユーザー指示: 事前確率は根拠のない推定 → **トレース実測（Rカウンタ＋初回分岐トレース）を優先**。実施中切り分け（c1_scope_1 scope isolation）に取り込む。

**仮説順位（参考・実測で検証）**:
1. MMIO read-flush 欠落: 起動時時刻基準取得・初期化遅延ポーリングが古い Tn_COUNT/Tn_MODE を読み entry 前に別軌道化。
2. `cyclesUntilNextEeTimerInterrupt` stale＋MMIO write 未flush **複合**: チェックポイント発火位置自体がずれ、**read-flush 単体では直らない**。
3. compare/overflow 境界・大デルタ一括・reset 順序・VBlank 位相・IPU/GIF・save/restore（主因として弱い）。

**flush 必須ポイント（設計反映）**: Tn_COUNT/Tn_MODE read（READ）／write 前 flush＋締切再計算（WRITE）／`cyclesUntilNextEeTimerInterrupt` 前（QUERY）／VBlank・HOLD・save 前（VBLANK）。**Tn_COMP read は不要と推定**。→ EeScheduler.cpp:4025 の QUERY flush・ps2_memory.cpp:2730-2750 read 分岐の READ flush・writeIORegister write 前 flush＋期限再計算・saveState 前 flush（＋item2 の saveState pending 保存ギャップ）が対応点。**決定論モードの guest-time 順序（4034-4057）は QUERY flush で timerCycles fresh 化して維持**。

**効果モデル（R/frame＝強制flush回数＝判定材料）**:
- counter 推算 2.06ms 基準: 1.3ms 維持に **R≤約6,333回/frame**。
- **wall 実測 1.0ms 基準: 1.3ms は R=0 でも不可**・0.65ms 維持に **R≤約2,917回/frame**。
- 対戦中 R が数百なら無視・数千超なら効果消滅。**真の軌道上（決定論修正後）で R を計測**（乖離 run は別ワークロードを測っていた可能性 → 決定論修正後の再計測が判定材料）。
- ⚠ **含意**: wall 実測 basis では C1 lazy の削減は ~1.0ms/frame 頭打ちで目標 1.3ms 未達的可能性（R=0 でも）→ **決定論修正後の wall 再計測が決定的**。もし 1.3ms 到達不可なら event-driven（nextEventCycle・前ターン評価・工数高/リスク高）または C1以外候補（perf-candidates-beyond-c1.md）へ転換是否をユーザー判断へ。

**切り分け実験案（再ビルド最小化・採用）**: **パラメータ化 Devビルド1回**に env スイッチを仕込む:
- flush モード bitmask（READ/WRITE/QUERY/VBLANK）／flush-every-N／lazy 開始フレーム／trace＋Rカウンタ。
- 手順: **Dev OFF vs Release OFF 一致確認** → 初回分岐トレース → flush マトリクス（bitmask 組合せを env で回す・再ビルド不要）→ every-N 二分探索 → R 計測。**Release LTCG は有望時の最終1回のみ**。
- 本 task の scope isolation（c1_scope_1・timer vs IPU/GIF 一巡帰属）は**第一orden の切り分け**として有効（実行中）。そのあと**パラメータ化 flush 機構（bitmask＋every-N＋lazy開始＋trace＋Rカウンタ）を Dev build** で実装し flush マトリクス＋R を高速反復 → 有望構成だけ Release LTCG 最終検証。

**続行条件の目安（ユーザー）**: 16,496F cross-run 一致＋対戦中 R≤2,000〜3,000＋Release LTCG 再計測で削減≥1.5ms。乖離で別ワークロードを測っていた可能性→**決定論修正後の再計測が判定材料**。

**改訂実験シーケンス（build 完了後）**:
1. c1_scope_1（Release・scope switches）完了 → scope run（timers/ipugif）→ 一巡帰属（timer vs IPU/GIF）。
2. パラメータ化 flush 機構実装（READ/WRITE/QUERY/VBLANK bitmask＋every-N＋lazy開始frame＋trace＋Rカウンタ・scope switches 維持・既定OFF不変）→ **Dev build** → Dev OFF vs Release OFF 一致確認 → 初回分岐トレース → flush マトリクス（env のみ・再ビルドなし）→ R 計測（真の軌道上）。
3. 有望構成（決定論回復＋R≤閾値）→ **Release LTCG 最終1回** → ゲート再実施（16,496F cross-run 一致＋drift0＋rate1.0＋gate hash 一致）＋性能A/B（wall 削減 vs 1.3ms／R 実測）。
4. 続行条件未達（wall 削減 <1.5ms or R>閾値）→ event-driven/他候補転換をユーザー判断へ報告（自己判断で進めない）。

### サポート情報第4弾（EE timer 仕様＋frame 0 乖離仮説）の取り込み — 外部検証未実施・依拠時に照合

ユーザー提供の EE timer 仕様調査（外部調査4系統の最終弾）。**出典（EE User's Manual／PS2Tek／PCSX2 Counters.cpp）の実物裏取りは未実施** → 依拠する時点で裏取りしてから使う（検索規約: 未確認の仕様を確定扱いにしない）。

1. **frame 0 乖離仮説（A/B・本 experiment の観測と整合度が高い）**:
   - **候補A**: チェックサム取得時点の**未flush lazy残留** — 実行パスが同一でも frame 0 から不一致。
   - **候補B**: frame 0 初期化の **timer MMIO write で初期化前サイクルが持ち越される恒久ズレ**（write-flush 欠落）。
   - どちらも read/write-flush 未実装から直接導ける → **IPU/GIF stale を持ち出す必要なし**。
   - **切り分け第一手**: (a) チェックサム取得タイミングと lazy 残留の有無、(b) frame 0 内の timer MMIO 読み書きの有無の確認。→ **scope run 解析手順に追加**（c1_scope_1 timers/ipugif 結果＋初回分岐トレースと照合）。
   - 現行実装との接点: checkpoint trigger＝timer mask OR（advanceTimerCounters 経路）→ チェックサム取得タイミングが timer 状態と直結。仮説Aは gate 観測（frame 0 からの乖離・OFF 基準は再現する）と整合する。
2. **修正優先順位（ユーザー提供）**: **write-flush ≒ read-flush（共通MMIO入口）＞ 端数位相 ＞ ゲート/HBLNK ＞ save/restore（比較基盤が snapshot を使うなら最優先）**。割り込み期限がイベントキュー未登録ならそれも最優先。
   - → Build 2 計画（read-flush＋write-flush 並実装）と整合。
   - save/restore: saveState の pending ギャップ記録済（item2）。決定論ゲートは checksum ベースだが**ゲーム rollback（GGPO）は snapshot を使う** → save/restore は C1 修正範囲内でも最優先級（write 前 flush＋期限再計算とセットで実装）。
   - 「割り込み期限がイベントキュー未登録」は Build 2 で確認項目に追加（waitForEvent/deadline 経路の期限登録有無）。
3. **flush必須ポイントの拡張（第3弾4点＋α・パラメータ化 flush 機構の設計に反映）**:
   - 第3弾で計画済: READ（Tn_COUNT/Tn_MODE）／write 前 flush＋reschedule／QUERY（`cyclesUntilNextEeTimerInterrupt` 前）／VBLANK（HOLD・save 前）。
   - 第4弾の追加候補: 割り込み配送前・EI/mtc0/ERET 前後／restore 直後（rollback 時 sCycle 端数位相含む完全復元）／DMA 開始・完了・ストール区間／HSync/VSync エッジ（ゲート精算）／スレッド切替・syscall 境界／GIF/IPU/VIF/SIF/INTC_STAT read・INTC_MASK write／COP0 Count・アイドルスキップ・ブロック途中例外。
   - **実装方針（過剰実装を避ける）**: Build 2 の bitmask は **READ/WRITE/QUERY/VBLANK の4点＋save/restore flush** を実装。追加候補は**トレースで必要と確認されたもののみ**後から追加（parametric bitmask に乗る設計を維持）。
4. **EE timer 仕様（裏取り待ち・flush 実装時の照合項目）**: 16bit×4・BUSCLK=EE/2・CLKS /1・/16・/256・H-BLNK・**EQUF/OVFF は Write-1-to-Clear**・割り込み INTC bit9-12 経由。→ writeIORegister の Write-1-to-Clear 処理と H-BLNK 分周の扱いを flush 実装時（Build 2）に原典と照合してから実装。
5. **PCSX2方式の核（event-driven＋遅延評価の定石）**: sCycle と count だけ保持し必要時に分周比で追いつく・**端数位相を捨てない**・次イベント絶対時刻をスケジューラ登録。→ Build 2 の lazy 残留保持（sCycle 端数位相）と deadline 登録の設計指針として反映。
6. **性能面の注意（第3弾の wall 基準 R モデルと整合）**: calls -99.66%＋wall ~1.0ms 削減は、元の実コストがその程度だった可能性（deep分解 ~2.3ms は **probe dev exe 値で Release LTCG とは別物**）と、**乖離した別ワークロード比較**である点に注意 → 目標 ~1.3ms に C1 単独で届くかは**決定論修正後の再測定まで不明**。→ 続行条件（真の軌道上の再計測が決定的）と整合。追加の転換判断材料として記録。

### サポート情報第5弾（外部レビュー精査・公開HEAD 0043e82 照合）の取り込み — 最重要指摘はコード照合で確認済

ユーザー提供の外部レビュー（ChatGPT精査・公開HEAD照合・scope probe 未監査）。**最重要指摘2点を実コードで照合して確認**（EeScheduler.cpp 読み取り・build/run 中のためソース無変更）:

1. **タイマー期限↔checkpoint 連携喪失（最重要・採用）**: 照合結果＝指摘どおり。
   - OFF 経路: `advanceGuestCycles` で `m_pendingEeTimerInterrupts |= advanceEeTimers(elapsed)` → mask != 0 で `m_checkpointPending=true`（EeScheduler.cpp:1786-1792）。
   - lazy 経路（1760-1783）: **scope=timers/all では timer loop が遅延 → mask 未計算 → checkpoint 要求自体が flush まで消える**。**scope=ipugif は timer loop 毎 call 実行・mask 即時 OR（1776）→ checkpoint trigger は OFF 同一に保持**（＝ipugif は IPU/GIF stale の純粋な対照群になる）。
   - flush 時（processPendingEvents 3369-3399）: mask は flush 時点で消費・IRQ 配送される → **MMIO read/write flush だけでは IRQ 配送 cycle のずれが残る**（配送が真の期限 cycle ではなく flush cycle になる）。
   - 追加の照合事項（Build 2 で検証）: 3410-3415 の `m_checkpointPending.store(pendingWork)` 再計算が **timer IRQ pending を考慮しない**（pendingWork = events/cycleEventDue/stop のみ）。OFF 経路でも同じ再計算があるため既存挙動との相互作用を Build 2 で確認。
   - **Build 2 修正要素（最優先）**: 次タイマー期限を scheduler deadline（`m_nextDeadlineCycle`/`checkpointDue` 機構・1699-1723）へ統合し、lazy 下でも checkpoint が真の guest cycle で発火するようにする。
2. **flush 位置（採用）**: 現行は `processDueDeadlines()`（3368）の**後**が timer flush（3369-3389）。指摘は **processPendingEvents 冒頭・processDueDeadlines の前**を要求 → Build 2 で移動（同一 cycle の tie-break 順序は保持）。
3. **MMIO 詳細（記録・Build 2 実装時の照合項目）**: COUNT/MODE read flush 必要／**COMP read 不要**（第3弾と整合）／**HOLD read 原則不要（SBUS ラッチ値）**（新規）／COUNT/MODE/COMP **write 前 flush 必要**。**GATE/GATS/GATM（H-BLNK/V-BLNK ゲート）は現行コード未実装**＝CLKS=3 固定周波数処理は既存 model の精度制約 → **record only・probe 範囲でゲートは実装しない**（model 変更は別判断）。
4. **複数イベント跨ぎ（採用）**: COMP到達→W1C→再到達 の途中状態は一括進行で再現不能 → write 前 flush が必須（WRITE flush 計画と整合）。

**数値精査の取り込み（A/B 計測計画に反映）**:
- counter 削減 2.065ms と wall 削減 1.0ms の差 ~1.065ms は未説明 → 同一条件で **exclusive CPU time・seat別 CPU time・peer 待ち時間・p50/p95/p99** を並行計測（2seat同期・並列実行・SAVE_PROFILE・計測窓差［9.6ms baseline は別run約1,500frame］が候補）。
- R 閾値 6,333/2,917 は **120ns/flush 前提**。64ns 前提では 11,875/5,469 → R だけでなく **flush 実時間（pending 0/有り別・処理 cycle 数分布）**を計測して閾値を再計算。
- dev exe 内訳 2.3ms の Release LTCG 外挿は不可（第4弾の注意と整合）。

**実験設計の取り込み**:
- **scope 4条件（OFF×2 再現性・timers・ipugif・all）を同一 exe・同一入力で**。実施中 run は新 exe で timers＋ipugif。完了後、結果次第で **OFF 再実行（probe build の regression 対照）**と **all（scope 分割リファクタの対照・c1_gate_1 ON 結果の再現確認）**を同一 exe で追加（各 ~4分・低コスト）。timer と IPU/GIF の相互作用に注意。
- **切り分け記録項目（Build 2 trace 設計に反映）**: m_eeCycle／pending cycles／timer全4本 COUNT/MODE/COMP/HOLD／clockRemainder／EQUF/OVFF／pending IRQ mask／最初の timer MMIO read/write の cycle・アドレス・値／次期限と実 checkpoint cycle／processPendingEvents 入口理由／最初に異なる RDRAM page と直前 event。
- **Dev OFF と Release OFF の checksum 一致を確認しない限り Dev 結果を Release 判定に使わない**（第3弾シーケンスの該当ステップを強制 gate として再確認）。

**代替候補精査の取り込み**: → `docs/ai/reference/perf-candidates-beyond-c1.md` へ反映済み（VPU/IPU 名称は**IPU で確定**・0.40ms 裏付け不足／rolling base は spike 平滑化・single-core 負荷移動・楽観的／non-temporal は cache 汚染実測なし＝計画値／full base 延長は rollback 復元 chain 長＋load p95/p99 計測必須／save 分解は exclusive time・単純加算不可）。

**合格条件の修正案（採用・最終ゲート設計に反映）**:
- **決定論**: cross-run 完全一致＋run内 drift 0＋entry gate 一致＋**OFF 再実行一致**＋**timer 内部 state digest 一致（COUNT/MODE/COMP/HOLD/clockRemainder/pending IRQ/pending cycles）**＋**rollback save/restore 含む一致**。
- **性能**: Release LTCG 同一条件で **steady ≥1.5ms/frame 改善**＋**p95/p99 悪化なし**＋**2seat 待ちが効果を打ち消していないこと**。
- **R≤2,000〜3,000 は補助指標に格下げ**。実測 flush コストで閾値再計算。**R 少なくても wall 削減 <1.5ms なら不採用・R 多くても実測時間が小さければ即不採用にしない**。

**nextEventCycle 転換時の落とし穴（記録・将来の scheduler 改修向け）**: 生成コード実行途中で期限を跨ぐ（safe point 精度との整合）／同一 cycle event 順序／IOP 協調（gate 依存）／event queue・次期限・sequence・pending IRQ・端数位相の snapshot 包含。**C1 の延長でなく独立した scheduler 改修として扱う**（第1弾の「工数高・移行リスク高」評価と整合・今夜は実装しない）。

### 切り分け結果（c1_scope_1_run・2026-12-16 10:09 JST 完了）— **乖離原因＝timer 遅延単独（IPU/GIF は exonerate）**

c1_scope_1 exe（manifest fd4d8f3ca1b17316・vendor e695462）で scope=timers → ipugif を逐次実行（各 seat exited=True・wall 243s/245s）。OFF 基準＝c1gate_off（旧 exe・gate hash 0x15adf9999b186a51・scenetrace run と再現性確認済）。

| 条件 | run内（seat1 vs seat2） | cross-run vs OFF | entry gate hash |
|---|---|---|---|
| **scope=timers**（timer loop のみ遅延・IPU/GIF 毎call） | PASS（drift 0・rate 1.0000・common 16496） | **FAIL 0/16496・frame 0 から乖離**（off=9cd0f3401e7e5322 vs on=8dd231895f4c7024・両 seat 同一値） | 0xd6d1716f2f2e07e7（OFF と不一致） |
| **scope=ipugif**（IPU/GIF のみ遅延・timer loop 毎call・mask 即時OR） | PASS（drift 0・rate 1.0000・common 16496） | **PASS 16496/16496 完全一致・gate 一致・entry 一致** | 0x15adf9999b186a51（**OFF と同一**） |

**結論（証拠ベース）**:
1. **乖離原因＝EE timer 遅延単独**。IPU/GIF 遅延は決定論的に**完全中立**（checksum 系列が OFF と完全一致＝frame 0 仮説の「IPU/GIF stale を持ち出す必要なし」と整合・第4弾の読みを裏取り）。
2. **frame 0 仮説A/B を支持**: timers run は frame 0 のチェックサムから乖離（entry 5505 の gate hash も不同）→ 乖離は初期化フレームから存在。仮説A（取得時点 lazy 残留）/B（初期化時 write でサイクル持ち越し）の切り分けは Build 2 trace（第5弾記録項目）で確定させる。乖離 run 内は両 seat 同一軌道（内部整合的）→ race ではなく**機構的なsystematic乖離**。
3. **scope 分割リファクタの対照確認**: timers run の gate hash（0xd6d1716f2f2e07e7）＝旧 probe（scope=all・c1_gate_1 ON）の gate hash と**同一** → 分割リファクタは乖離挙動を変更していない・IPU/GIF 遅延は timer 遅延之上乗で乖離に寄与しない。
4. **cross-run 再現チェーン**: scenetrace OFF（旧exe）＝ c1gate_off（旧exe）＝ c1scope_ipugif（新exe・lazy ON ipugif）全て 0x15adf9999b186a51。
5. **性能面的観察（参考・exclusive 計測待ち）**: wall＝OFF 258s（旧exe基準）／timers 243s（-15s ≈ -0.68ms/F）／ipugif 245s（-13s ≈ -0.59ms/F）／all 236s（-22s ≈ -1.0ms/F）。**ipugif のみ遅延でも ~0.6ms 圏の wall 削減且つ決定論中立** → 新 exe の OFF 再実行（対照 run 投入済）で exe 間 wall 比較の妥当性を確認後、**IPU/GIF 遅延は性能分の即採用候補**（timer 遅延の Build 2 修正と独立に積める）。SAVE_PROFILE phase（旧 probe all）: flush 1 call 156ns の内訳 ipu=66/gif=35/loop=54 → timer loop は flush コストの ~35%。scope run の logs は eeTimers calls=0（counter が advanceEeTimers 内蔵のため timers/ipugif では未計装）→ phase 内訳は Build 2 で計装修正。

**対照 run 投入**: `c1_scope_controls`（第5弾の同一exe4条件設計・OFF×2 再現性＋all×1 リファクタ対照・pid 6392・2026-12-16 10:12 JST 投入・SAVE_PROFILE=1・他は baseline と同一 env・tags c1ctl_off_a/c1ctl_off_b/c1ctl_all）。期待: OFF×2 が互いに一致且つ旧 exe 基準 0x15adf9999b186a51 再現（regression なし）・all が 0xd6d1716f2f2e07e7 再現。

**Build 2 への反映（修正対象の確定）**: 乖離は timer 遅延の state 透明性欠落のみ → Build 2 の修正範囲は **timer 成分に限定**: (1) 次タイマー期限の deadline 統合（第5弾最重要・checkpoint 連携回復）＋flush 位置前倒し、(2) READ/WRITE/QUERY/VBLANK flush bitmask＋every-N＋lazy開始frame＋trace＋Rカウンタ（第5弾記録項目）・save/restore 透明性（pending 保存＋save 前 flush）。**IPU/GIF 成分は決定論中立確認済 → flush 機構の対象外**（性能用に遅延維持可能・Build 2 の scope 引数は残す）。

### サポート情報第5弾補足（最終推奨・判断順序）の取り込み — Build 2 検証順序として採用＋コード照合済

ユーザー提供の外部レビュー最終推奨。**進め方の定型**＝「read/write flushを入れて再ゲート」ではなく「**timer deadlineをschedulerのcheckpoint条件に統合し、flush規則をMMIO・deadline・save/restore・H-BLNK/SBUSまで広げたうえで再ゲート**」→ Build 2 計画（期限-deadline 統合最優先＋flush bitmask拡張）と整合。判断順序1-6を **Build 2 の検証順序**として採用し、各項目をコード照合した:

| # | 判断項目 | 照合結果（コード証拠） | Build 2 対応 |
|---|---|---|---|
| 1（最重視） | timer IRQ 発火べき EE cycle と実 checkpoint cycle の一致 | **欠落確認済**（前section・1786-1792 vs lazy 1760-1783・flush時点配送 3391-3399） | **期限-deadline 統合**（m_nextDeadlineCycle/checkpointDue 1699-1723 へ次タイマー期限を登録）＋trace「次期限と実 checkpoint cycle」で一致検証 |
| 2 | COUNT/MODE read・COUNT/MODE/COMP write 直前 flush で状態が戻るか | read 分岐 2756-2762／write 分岐 1258-1264 は stale 状態を直接読書/書込（flush なし） | READ/WRITE flush bitmask（write 前 flush＋締切再計算） |
| 3 | `cyclesUntilNextEeTimerInterrupt()` が pending cycles＋clockRemainder 込みで正しい次期限を返すか | **不備確認済**（ps2_memory.cpp:574-600 は stale な timer.count/compare/mode を直接読取・pending/remainder 未込み）→ EeScheduler.cpp:4025 の決定論 guest-time 順序（4034-4057）に stale 値が流入 | QUERY flush（pending cycles＋remainder 換算を込みで返す） |
| 4 | processPendingEvents 冒頭 flush で deadline callback の観測状態が正しくなるか | 現行は processDueDeadlines（3368）**後**が flush（3369-3389） | flush 位置前倒し（冒頭・deadline 処理前・同一 cycle tie-break 保持） |
| 5 | save/restore で pending cycles/pending interrupt の消失・二重加算 | **memory 側は透明**（count/mode/compare/hold/clockRemainder 全5字段 save 6113-6120／restore 6245-6252 完備）→ ギャップは **scheduler 側**: m_pendingEeTimerCycles 未保存（591-618・restore 862 で pending=0）＋**m_pendingEeTimerInterrupts の save 状況は未検証** | save 前 flush（または pending 両字段の save への追加）＋二重加算なしの検証 |
| 6 | IPU/GIF 遅延の別評価 | **切り分け済・完了**（scope=ipugif cross-run 16496/16496 完全一致＝決定論中立・前section）→ 再評価不要 | 性能分は timer 修正と独立に即採用候補（OFF 再実行対照で exe 間 wall 妥当性確認後） |

**H-BLNK/V-BLNK gate・SBUS HOLD latch のゲーム側使用有無＝実測で切り分け（ユーザー指示）**:
- 実施方法: Build 2 trace の timer MMIO 読み書き記録（cycle・アドレス・値・CLKS フィールド・HOLD read 有無）で、run 中に GATE/GATS/GATM 相当の設定書込と HOLD read が発生するかを確定する（第5弾記録項目に既に含む）。
- **分岐と implications**: (a) 不使用なら gate/SBUS HOLD 実装不要（現行 CLKS=3 固定周波数 model の精度制約は record only のまま・非問題化）。(b) 使用しているなら **gate 実装は OFF ベースライン自体を変更する**（GATE/GATS/GATM 現行未実装 → 実装で OFF の軌跡/gate hash が shift → baseline 再確立＋全比較基盤の作り直し）→ **自己判断で実装せずユーザー判断へ上げる**。
- SBUS HOLD: HOLD read は原則不要（SBUS ラッチ値・第5弾）だが、ゲームが HOLD read でラッチ値に依存するかが同上の切り分け対象。

**追加コード照合所見（Build 2 設計の根拠強化）**:
- **advanceTimerCounters の clockRemainder は分割可結合性を持つ**（誘導: ticks = floor((eeCycles×clockHz + remainder)/kEeClockHz・rem' = 同 mod・線形 congruential 構造 490-494）→ **一括進行でも端数位相は失われず、counter 計算自体は分割前後で厳密一致**。乖離は計算ではなく **flush 間の stale 観測**（read/write/query・判断順序2/3/4）由来 → flush 規則拡張アプローチの正しさを裏取り。
- **複数イベント跨ぎの観測可能性**: 一括進行で COMP 2回到達でも EQUF は1度set・IRQ edge は1つ（EQUF set 中の2(match)は新 edge 不作 529-538）→ guest の W1C（write-flush 捕捉）を挟まない限り観測差なし → READ/WRITE flush で判断順序4（複数跨ぎ）をカバー。
- EQUF/OVFF の Write-1-to-Clear 処理は write 分岐（1258-1264）に実装済みの想定 → Build 2 で write-flush と併せて原典仕様（第4弾・裏取り待ち）と照合。

### 対照 run 結果（c1_scope_controls・2026-12-16 10:23 JST 完了）— 4条件同一exe設計完備・regression なし・wall 分散が噪声 range を実証

対照3本（OFF×2＋all・同一 exe fd4d8f3ca1b17316・全 seat exited=True code=0・wall 268s/253s/238s）を6比較:

| 比較 | 結果 | gate hash |
|---|---|---|
| OFF-a run内 | PASS（drift 0・rate 1.0・common 16496） | 0x15adf9999b186a51 |
| OFF-b run内 | PASS | 0x15adf9999b186a51 |
| all run内 | PASS | 0xd6d1716f2f2e07e7 |
| **旧exe OFF vs 新exe OFF-a（regression）** | **PASS 16496/16496・gate 一致** | 両方 0x15ad… |
| **OFF-a vs OFF-b（再現性）** | **PASS 16496/16496・gate 一致** | 両方 0x15ad… |
| OFF-a vs all（リファクタ対照） | FAIL 0/16496・frame 0 乖離（乖離値も timers run と同一: off=9cd0f3401e7e5322 / on=8dd231895f4c7024） | 0x15ad… vs 0xd6d1… |

**確定事項**:
1. **ベースライン鎖**: 0x15adf9999b186a51 は**独立4 run で再現**（scenetrace 旧exe・c1gate_off 旧exe・c1ctl_off_a/b 新exe）＋ ipugif（新exe）も同一。乖離軌道 0xd6d1716f2f2e07e7 は**3 run で再現**（旧 all・新 timers・新 all）且つ frame 0 チェックサムが完全一致 → 乖離は決定論的・機構的管理（race でない）最終確認。
2. **regression なし**: scope 分割リファクタ＋probe build の OFF 経路は旧 exe OFF と完全一致（新 exe の OFF は基準として無傷）。
3. **wall 分散是正（前section point 5 の訂正）**: OFF-a 268s vs OFF-b 253s（**同一 exe・同一 env で Δ15s ≈ 0.68ms/frame**）→ single-run wall A/B は噪声 range 内。前sectionの「ipugif -13s ≈ 0.59ms／timers -15s ≈ 0.68ms／all -22s ≈ 1.0ms 削減」観察は **「OFF wall 分散（σ≈7s）と同オーダー＝噪声 range 内」に格下げ**（第5弾の指摘が実測で実証された）。性能判定は **exclusive CPU time＋反復 run＋p50/p95/p99＋flush 実時間**が必須（Build 2 の A/B 計測計画に反映・counter 推算 2.06ms は依然有効な材料）。
4. **IPU/GIF 遅延の性能分**: 決定論中立は確定（checksum 完全一致）→ 採用可否は wall ではなく **exclusive CPU time 計測**で判定（噪声 range を超える削減を実証できれば即採用候補のまま）。

### Build 2 設計（パラメータ化 flush 機構・判断順序1-6 対応・実装に着手）

**env パラメータ**（probe 系列・lazy OFF では全無効＝既定挙動不変）:
- `PS2X_EE_LAZY_FLUSH`（bitmask・**既定 0＝旧 probe 再現＝0xd6d1… 対照維持**）: **READ=1**（COUNT/MODE read 前 flush）／**WRITE=2**（timer 全レジスタ write 前 flush＋deadline 再計算 dirty）／**QUERY=4**（`cyclesUntilNextEeTimerInterrupt` 前 flush＝pending+remainder 込み・判断#3）／**VBLANK=8**（processPendingEvents 冒頭＝processDueDeadlines 前 flush・tie-break 保持・判断#4）／**SAVE=16**（saveState 前 flush＋pending mask save/restore・判断#5）／**DEADLINE=32**（次タイマー期限を checkpointDue 条件に統合・判断#1 最重視）。
- `PS2X_EE_LAZY_FLUSH_EVERY_N`（既定 0＝無効・N 回ごとの強制 flush＝二分探索用）。
- `PS2X_EE_LAZY_START_CYCLES`（既定 0＝最初から・m_eeCycle ≥ C で遅延開始＝**frame 0 仮説B（初期化時 write の持ち越し）の切り分け代理**・frame 番号は scheduler 非保持のため cycle threshold で代理）。
- `PS2X_EE_LAZY_TRACE`（既定 OFF・第5弾記録項目: m_eeCycle／pending cycles／timer全4本 COUNT/MODE/COMP/HOLD／clockRemainder／EQUF/OVFF／pending IRQ mask／最初の timer MMIO read/write の cycle・アドレス・値／次期限と実 checkpoint cycle／processPendingEvents 入口理由・rate-limit 付き）。

**ownership 設計**: timer 遅延分（deferred cycles）と flush 済み未配送 mask は **PS2Memory が owning**（MMIO read/write から直接 flush 可能にするため・`m_eeTimerDeferredCycles`／`m_eeTimerFlushedMaskUndispatched`）。scheduler の `m_pendingEeTimerInterrupts` は配送キューとして維持（**OFF 経路は不変**）。IPU/GIF 遅延分は scheduler 側まま（scope=2・現行維持）。flush＝`advanceTimerCounters(deferred)` 実行→mask を flushed mask へ追加→deferred=0（clockRemainder は分割可結合確認済で厳密）。

**DEADLINE 統合の仕組み（判断#1）**: deadline＝m_eeCycle＋cyclesUntilNextEeTimerInterrupt()（flush 後の fresh state から）。再計算タイミング＝flush 後・timer MMIO write 後（write は memory 側なので **dirty flag** 経由: checkpointDue が dirty を見て再計算＝MMIO write の rare のみ・per-step は比較1回）。checkpointDue（1699-1723）に `m_eeCycle >= m_nextEeTimerDeadlineCycle → checkpointPending` を追加 → **真の期限 cycle で yield → processPendingEvents 冒頭 flush → IRQ 配送**（OFF の checkpoint 粒度と同一: advanceGuestCycles と checkpointDue は 1:1［753M≈753M］確認済）。MMIO flush 由来の match も flushed mask != 0 → checkpointPending（**checkpoint 連携の回復**）。

**Rカウンタ＋flush 実時間**: trigger 別 flush カウント（READ/WRITE/QUERY/VBLANK/SAVE/DEADLINE/EVERY_N/PROCESS＋total・atomic・run 末尾 summary 行）＋flush 実時間（pending 0/有り別・処理 cycle 数分布・trace/prof 時）→ 第5弾の「R だけでなく flush 実時間」要求と 64ns/120ns 閾値再計算に使用。

**検証順序＝判断順序1-6**（trace で #1 期限↔checkpoint cycle 一致を最重視・#2 read/write・#3 QUERY・#4 冒頭 flush・#5 save/restore 二重加算・#6 は切分済中立でクローズ）。flush マトリクスは bitmask 組合せを env で回す（再ビルドなし・Dev build）。**有望構成確定後のみ Release LTCG 最終1回**。既定 flip（mask 0→有望値）は adoption 時ユーザー判断。

### Build 2 実装記録（パラメータ化 flush 機構・2026-12-16 実装完了・Dev build 投入）

**実装範囲**（7 files・+385/-26・vendor ツリー未コミット→build 成功後コミット）:
- `ps2_memory.h`: flush bitmask 定数（READ=1/WRITE=2/QUERY=4/VBLANK=8/DEADLINE=16）＋ EeTimerFlushTrigger enum（read/write/query/vblank/everyN/process）＋ defer/peek/set/flush/take/has/version メソッド＋メンバ（m_eeTimerFlushMask/m_eeTimerDeferredCycles/m_eeTimerFlushedMaskUndispatched/m_eeTimerStateVersion）。
- `ps2_memory.cpp`: `flushEeTimerCycles`（deferred 適用→mask 蓄積→version bump→Rカウンタ・prof 時 flush ns 計時）＋`takeEeTimerFlushedMask`＋**READ flush**（COUNT/MODE read 前・COMP/HOLD 除外＝第5弾仕様）＋**WRITE flush**（全 timer write 前→write 後 version bump＝deadline 再計算 trigger）＋trace（最初の128 MMIO access・256 flush・stderr rate-limit）＋resetEeTimers version bump。
- `ps2_runtime.h`: EeSchedulerStateSnapshot に eeTimerDeferredCycles/eeTimerFlushedMaskUndispatched/eeTimerPendingInterrupts 追加（判断#5・as-is save/restore）。
- `ee_scheduler.h`: 新メンバ（flush mask/every-N/start-cycles/trace/defer count/next deadline/version seen/trace lines・mutable）＋recomputeEeTimerDeadline/eeTimerTracef 宣言。
- `EeScheduler.cpp`: env parser×4（PS2X_EE_LAZY_FLUSH/FLUSH_EVERY_N/START_CYCLES/TRACE・cached static 既存パターン）＋reset() 初期化（memory へ mask push＋deferred/mask clear）＋advanceGuestCycles lazy 分岐再構築（scope=1: IPU/GIF 毎call＋memory timer defer／scope=2: timer 毎call＋scheduler IPU/GIF defer／scope=0: 両方 defer・START_CYCLES gate＝仮説B切り分け・EVERY_N 強制flush）＋**checkpointDue**（flushed mask→checkpoint 連携回復＋DEADLINE bit: version 変化→recompute→真の期限で yield）＋**processPendingEvents 再構築**（VBLANK bit=processDueDeadlines 前 flush／否則 legacy 位置＋IPU/GIF flush＋mask drain）＋**waitForEvent QUERY flush**（判断#3・pending+remainder 込み）＋saveState/loadState（deferred 状態 as-is・restore 後 deadline 再計算強制）＋recomputeEeTimerDeadline（stateCycle = m_eeCycle − deferred・deadline = stateCycle + dist）＋eeTimerTracef（256行 cap）。
- `ps2_frame_prof.h/cpp`: gEeLazy* Rカウンタ（ps2FrameProf namespace・定義は frame_prof.cpp・既存 gEeTimer* と同パターン）＋ `[save-prof] eeLazyFlush` summary 行（total/empty/applied_cycles/flush_ns/trigger別 read-write-query-vblank-everyN-process）。

**実装前レビュー是正（design 照合で発見・修正済）**:
1. scope=0 が初期案で IPU/GIF 遅延を取りこぼしていた → 修正（m_pendingEeTimerCycles 併積・flush 順 IPU→GIF→timer 維持＝元 advanceEeTimers 順序と同一）。
2. gEeLazy* 定義場所の namespace 不一致 → ps2_frame_prof.cpp（ps2FrameProf namespace）へ移動。
3. reset() 後 stale deferred（m_eeCycle=0 restart 不整合）→ reset() で memory deferred/mask clear。
4. **mask=0 旧 probe 再現確認**: flush bit 無し→PROCESS 位置 legacy flush＋dr＝旧 probe と等価（0xd6d1… 対照再現維持）・hasEeTimerFlushedMask は drain 後常に false→余分な checkpoint なし。

**Build 投入**: `c1_build2_dev_build`（ninja dev LTO OFF ツリー・pid 16636・2026-12-16 10:31 JST 投入・header 変更あり→大規模 TU 再ビルド想定・bg-build-notify 受領・保険 wakeup 設定）。**build 成功後**: vendor ツリー commit → **Dev OFF vs Release OFF checksum 一致確認**（c1ctl_off_a 基準 0x15adf9999b186a51・不一致なら Dev 結果を Release 判定に使うな＝第5弾 gate）→ flush マトリクス（bitmask 組合せ env のみ・同一 Dev exe・tags c1b2_m<mask>）＋R/trace 計測（判断順序1-6・H-BLNK/SBUS 使用有無も trace で確定）→ 有望構成のみ Release LTCG 最終。

### Build 2 Dev build 完了＋vendor commit＋Dev OFF gate run 投入

- **c1_build2_dev_build 完了（2026-12-16 10:40 JST）**: exit 0・10分57秒・[69/70] Linking 成功・dev exe 60,367,872B @ 10:40:50（scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe・実確認済）→ **Build 2 は初回コンパイルで成功**。
- **vendor ツリー commit**: `95a27e9`（7 files・+385/-26・実装記録どおり）。
- **harness 拡張**: vs2p_fight_run.ps1 に -ExePath 引数追加（指定時 launcher へ -ExePath＋-DevExe 転送＝release-exe gate の文書化済 dev エスケープ）。
- **Dev OFF gate run 投入**: `c1_build2_dev_off`（dev exe・lazy OFF・SAVE_PROFILE=1・他は c1ctl_off と同一 env・tag c1b2_off・10:43 JST 投入・期待: gate hash 0x15adf9999b186a51 再現。不一致なら Dev exe の OFF 基準が別ハッシュになるため、マトリクスは **Dev-ON vs Dev-OFF 同一 exe 内比較**に切替・第5弾 gate 遵守）。
- **Dev OFF gate 結果（10:45 JST 完了・4分20秒・両 seat exited=0）**: run内 **PASS**（drift 0・rate 1.0・common 16496・**gate hash 0x15adf9999b186a51＝Release 基準と同一**・entry 5505 一致）。一方 **cross-run（Dev-OFF vs Release-OFF-a）は FAIL**: 7982/16496（rate 0.484）・**frame 597 から乖離**（series は frame 0..16495・frame 0 は両 exe 同一 0x9cd0f3401e7e5322・final frame 16495 は異なる）。**解釈**: Dev exe と Release exe は codegen/fp 差で対戦中軌道が乖離（dev exe は性能比較禁止ルールと同源の制約）。entry gate hash（5505）は一致 → gate チェックサムは rdram series より狭い範囲と推測（確定は未・Gate 実装確認は Build 2 後続）。**第5弾 gate の厳密条件（Dev OFF == Release OFF series）は不成立** → **Dev 絶対値を Release 判定に使うな**を遵守: マトリクスは **Dev exe 内（Dev-ON vs Dev-OFF）の隔離比較**のみ行い、絶対判定（0x15ad… 再現＋16496F 一致）は**有望構成の Release LTCG 最終ビルド**で実施。乖離は timer 系でない（lazy OFF 同士での乖離＝codegen 由来）ため、同一 exe 内の isolation 論理には影響しない。
- **flush マトリクス投入**: `c1_build2_matrix`（dev exe・lazy ON・scope=all 既定・`PS2X_EE_LAZY_FLUSH` = **0/1/2/4/8/16/3/31** の8条件逐次・TRACE=1・SAVE_PROFILE=1・tags c1b2_m\<mask\>・10:47 JST 投入・想定 ~40分・保険 wakeup 設定）。期待: m0＝旧 probe 再現（Dev-OFF から乖離）／単独 bit＋組合せで Dev-OFF 一致が回復する bit を特定（判断順序1-6・R/trace/flush 実時間は save-prof eeLazyFlush 行＋trace から計測）／**H-BLNK/SBUS 使用有無は trace の timer MMIO 記録で確定**。

### flush マトリクス結果（c1_build2_matrix・11:19 JST 完了・32分58秒・全 seat exited=0）— **mask=31（全 bit）で Dev-OFF 完全一致＝修正機構検証 PASS**

同一 dev exe 内隔離判定（Dev-OFF 基準 c1b2_off・gate 0x15adf9999b186a51）:

| mask | run内 | gate hash | cross-run vs Dev-OFF | 初回乖離 | R: read/write/query |
|---|---|---|---|---|---|
| 0（旧 probe） | PASS | 0xd6d1…（乖離） | **FAIL 0/16496** | frame 0 | 0/0/0（process 5.14M） |
| 1（READ） | PASS | **0x15ad…＝基準** | FAIL 2330/16496（0.141） | frame 299 | 254,555/0/0 |
| 2（WRITE） | PASS | **0x15ad…** | FAIL 2182/16496（0.132） | frame 8 | 0/109,147/0 |
| 4（QUERY） | PASS | 0xd6d1…（乖離） | FAIL 0/16496 | frame 0 | 0/0/47,191 |
| 8（VBLANK） | PASS | 0xd6d1…（乖離） | FAIL 0/16496 | frame 0 | 0/0/0/vblank 5.13M |
| 16（DEADLINE） | PASS | **0xef5a…（新規軌道）** | FAIL 1/16496 | frame 0 | 0/0/0 |
| 3（READ+WRITE） | PASS | **0x15ad…** | FAIL 2330/16496（0.141） | frame 299 | 254K/109K/0 |
| **31（全5bit）** | PASS | **0x15ad…＝基準** | **PASS 16496/16496 完全一致** | — | 255K/109K/47K/vblank 5.16M |

**結論（第5弾「deadline 統合＋flush 規則拡張で再ゲート」アプローチ検証 PASS）**:
1. **mask=31（READ+WRITE+QUERY+VBLANK+DEADLINE）＝ Dev-OFF と 16496/16496 完全一致・gate 基準ハッシュ 0x15ad… 再現** → 修正機構は決定論を完全回復（dev exe 内隔離判定）。**有望構成＝mask 31**。
2. **単独 bit はすべて不可**: READ/WRITE 単独は entry gate まで基準回復だが mid-run 乖離（frame 299/8・READ と READ+WRITE は軌跡同一＝write flush は read が先に flush 済みのため単独乗せで変更不要を示唆）／QUERY・VBLANK 単独は frame 0乖離のまま／DEADLINE 単独は新規軌道 0xef5a…（deadline 統合は挙動を変えるが単体では OFF 同一にならない）。**全 bit 必要**（部分集合の最小構成は未検証・性能上不要と判断し追跡しない＝R が小さいため）。
3. **mask=0 は旧 probe を完全再現**（gate 0xd6d1…・frame 0 乖離値も同一 9cd0…/8dd2…）→ 対照維持確認。
4. **R は閾値を大幅に下回る**: MMIO+QUERY flush ≈ **18.7回/frame**（read 11.6/write 5.0/query 2.1・22000F 正規化）→ R≤2,000-3,000 閾値（第3弾）の **1/100 未満**・flush 実時間 **3.8µs/frame**（flush_ns 84.2M/22000）→ **flush  overhead による効果消滅の懸念は解消**（第5弾「R 少なくても wall 削減 <1.5ms なら不採用」の wall 側は Release A/B で判定）。empty flush（pending=0・2.86M）は早期 return で無視できるコスト。
5. **判断順序1（最重視）確認**: deadline trace（mask 16/31）＝「deadline checkpoint: eeCycle=… deadline=… overshot=4-21」→ **次タイマー期限が checkpoint 条件に統合され真の期限 cycle（overshoot 数〜21 cycle）で発火**（OFF の mask→checkpoint 連携と同等の粒度）。
6. **H-BLNK/SBUS HOLD 使用有無（実測）**: trace 窓（最初の128 access・全て TIM2: base 0x10001000・COUNT/MODE/COMP）で MODE write 値 0xf82/0x382 → **CLKS=2 のみ・CLKS=3（H-BLNK）使用観測なし**・HOLD read なし（TIM2 は HOLD decode 対象外）。**かつ mask=31 は gate/SBUS 実装なしで 100% 一致** → 既存 CLKS=3 固定周波数 model の精度制約は**本ワークロードでは乖離原因でない**（empirically exonerate・恒久の record only 記録は維持）。
7. **trace は cap（MMIO 128・flush 256・deadline 256）内・ observation only** で挙動に影響なしを確認（mask=31 の乖離値が frame 0 から基準と一致＝trace 有無で軌道不変）。

**次工程（投入済）**: **Release LTCG 最終ビルド** `c1_build2_release_build`（vendor 95a27e9・vs_main_release_ltcg.ps1 -Slug c1_build2_release・11:21 JST 投入・~40分想定・保険 wakeup 設定）→ 完了後: **(a) Release OFF sanity**（build 2 code の OFF 経路が基準 0x15ad… 再現＝regression gate）→ **(b) Release ON mask=31**（lazy=1・scope=all・FLUSH=31・期待: gate 0x15ad…＋cross-run 16496/16496＋drift0＋rate1.0＝**絶対判定ゲート**）→ **(c) 性能A/B**（反復 run＋exclusive CPU time・wall 噪声 σ≈7s 考慮・steady ≥1.5ms 判定・R/flush 実時間は counter で確認済）。絶対判定通過時のみ「C1 採用可否」をユーザー判断へ報告（既定 flip・VPU/IPU 名称・次候補は adoption 後）。

### Release LTCG 最終ビルド完了＋絶対判定ゲート run 投入

- **c1_build2_release_build 完了（2026-12-16 12:02 JST）**: exit 0・41分6秒・exe 60,088,832B @ 12:02:32・manifest `47d086b459d2ffab`（class release_ltcg・ltcg full・flagcheck PASS・**vendor head 95a27e9＝Build 2・dirty false**・main head ccbc81d・exe sha256 1f767523…・run-exe-gate RELEASE_OK・実確認済）。LNK4088/LNK4006 は既存警告。保険 wakeup キャンセル済。
- **絶対判定ゲート run 投入**: `c1_build2_rel_gate`（12:04 JST 投入・新 Release exe 既定・逐次2本: **(a) c1b2_rel_off**（lazy OFF・regression gate・期待 0x15adf9999b186a51 再現）→ **(b) c1b2_rel_m31**（lazy=1・FLUSH=31・scope=all・期待 gate 一致＋(a) との cross-run 16496/16496）・SAVE_PROFILE=1・TRACE=1 はオフ（判定 run は変数最小化）・他 env は baseline と同一・保険 wakeup 設定）。判定: (a) が基準ハッシュ再現＝build 2 の OFF 経路は無傷、(b) が gate 一致＋cross-run 完全一致＝**C1 mask=31 の絶対判定ゲート通過**。

### 絶対判定ゲート結果（c1_build2_rel_gate・12:11 JST 完了・8分3秒・全 seat exited=0）— **通過: C1（lazy＋mask=31）決定論修正は Release LTCG で確立**

| 検証 | 結果 |
|---|---|
| (a) Release OFF sanity（regression gate） | **PASS** — gate 0x15adf9999b186a51 再現・run内 drift0/rate1.0/common16496 |
| (b) Release ON mask=31 run内 | **PASS** — gate **0x15adf9999b186a51＝基準と同一**・drift0/rate1.0/common16496 |
| **絶対判定: rel_off vs rel_m31 cross-run** | **PASS 16496/16496 完全一致・gate 一致・entry 一致** |
| regression: 旧 exe OFF（c1ctl_off_a）vs 新 exe OFF（rel_off） | **PASS 16496/16496** — Build 2 の OFF 経路は旧 exe と完全一致（無傷） |

- **ベースライン鎖拡張**: 0x15adf9999b186a51 は現在 **独立7 run で再現**（scenetrace 旧exe・c1gate_off 旧exe・c1ctl_off_a/b scope exe・c1b2_off dev exe・c1b2_rel_off 新Release exe）＋**修正構成 ON（rel_m31）も同一** → 乖離軌道 0xd6d1…（3 run）とは完全に分離。
- **R/flush 実測（Release・rel_m31）**: read=254,799／write=109,183／query=47,249 → MMIO+QUERY ≈ **18.7回/frame**（dev と一致・補助指標として十分小）／vblank=5,142,698（processPendingEvents 毎・大半 empty=2,852,843）／applied_cycles=108.28G／**flush_ns=81.4M＝3.7µs/frame**（overhead 無視できる）／eeTimers calls=0（完全遅延）／checkpointDue n=752.5M（OFF と同粒度）。
- **wall 予備観察（噪声 range）**: rel_off 249s vs rel_m31 234s（**-15s ≈ -0.68ms/frame・σ≈7s に対し ~2σ**）→ 目標 steady ≥1.5ms には未達の見込み（第3弾 wall 基準モデルの警告と整合）※単発 wall は判断材料にしない。
- **性能A/B 投入**: `c1_build2_rel_ab`（12:14 JST 投入・**交互反復 3+3**（OFF×3／ON mask=31×3・round ごとに交互＝ドリフト相殺）・同一 Release exe・SAVE_PROFILE=1・TRACE=1 オフ・tags rel_ab_off_{1,2,3}/rel_ab_on_{1,2,3}・~25-30分・保険 wakeup 設定）。**per-frame p50/p95/p99 は現行ログに無し**（state-load のみ）→ A/B は pair wall＋save-prof counter（eeTimers calls/flush_ns）で判定・per-frame 計装は adoption 判断時の別作業として記録。
- **判定基準（第5弾修正案・記録）**: 性能合格＝steady ≥1.5ms/frame 改善＋p95/p99 悪化なし＋2seat 待ちが効果を打ち消さない。現行データでは wall -0.68ms（2σ）→ **counter 推算 2.06ms と wall の乖離（~1.065ms）の解明が adoption 判断の焦点**（exclusive CPU time 計装 or 反復統計で）。**C1 採用可否は A/B 結果を添えてユーザー判断**（自己判断で既定 flip しない）。

### 性能A/B 結果（c1_build2_rel_ab・12:36 JST 完了・24分38秒・全6本 exited=0）— **wall 削減 ~0.95ms/frame（有意）・目標 1.5ms 未達・counter乖離 ~1.18ms/F 未解明**

**wall（交互反復・pair 比較）**:

| round | OFF wall_s | ON mask=31 wall_s | Δ pair | Δ ms/frame |
|---|---|---|---|---|
| 1 | 257 | 234 | 23s | 1.05 |
| 2 | 257 | 231 | 26s | 1.18 |
| 3 | 255 | 241 | 14s | 0.64 |
| **平均** | **256.3** | **235.3** | **21s** | **0.95** |

- OFF σ≈1.2s・ON σ≈5.0s（ON の wall 分散が大きい点も記録）→ pair Δ 平均 21s・SEM≈3.5s・**t≈6（有意・ノイズではない）**→ **wall 削減 ≈0.95±0.16ms/frame**。
- **gate hash: 全6本 0x15adf9999b186a51**（ON×3＋OFF×3 で再現追加 → ベースライン鎖はさらに強化・A/B 中の決定論維持確認）。
- **counter**: OFF eeTimers calls=752.5-754.1M @ avg 62-63ns（ipu 25-26/gif 16-17/loop 20）／ON calls=0・eeLazyFlush total≈5.56M・flush_ns 81-83M＝**3.7µs/frame**・read≈254.6K/write≈109.1K/query≈47.2K/vblank≈5.15M・**checkpointDue n は OFF/ON 同粒度**（deadline 統合による checkpoint 増なし）。
- **counter 推算 vs wall**: counter 削減 ≈ 753.4M×62.3ns/22000F ≈ **2.13ms/frame**・wall 実測 **0.95ms/frame** → **乖離 ≈1.18ms/frame 未解明**（第5弾の単発値ベース指摘 ~1.065ms を 3+3 反復で確認・より確実に）。候補説明: **(1) 2seat 同期待ちが効果を打ち消し**（第5弾合格条件3の懸念そのもの・GGPO 同期律速で CPU 削減が wall に非線形）／(2) 計測窓・SAVE_PROFILE オーバーヘッド／(3) nowNs サンプラー補正残差。**per-frame 計装（p50/p95/p99・seat別 CPU time・peer 待ち）が現行ログに無い**ため切り分け不能 → 解明には計装作業が必要。
- **目標評価（第5弾基準）**: steady ≥1.5ms/frame → **wall ベースで未達（0.95±0.16）**・p95/p99 未計測・2seat 待ち効果は未計測（乖離の最大候補）。counter ベースでは 2.13ms 相当の CPU 削減が存在し、wall 化されていない。
- **確定事項**: **決定論修正は確立**（絶対判定ゲート通過＋A/B 6本 gate 再現＋regression 無傷）＝C1 の主成果は性能目標とは独立に確定。**性能は「実在する有意な削減（~0.95ms/F wall・~2.13ms/F counter）あるが目標未達・乖離未解明」**。
- **adoption 判断材料（ユーザー判断へ・自己判断しない）**: (a) **C1 mask=31 機構を adopted（既定 OFF 維持）＋乖離解明の per-frame 計装を別作業で実施** → 乖離が同期待ちなら online P2P での実益は別評価・counter 削減はそのまま有効／(b) 乖離解明を先にしてから adoption 判断／(c) 不採用→転換（event-driven・他性能候補）。**推奨: (a)**（理由: 決定論修正は検証済みで性能目標に依存しない・~0.95ms/F wall は有意な実益・既定 OFF のため adopt は挙動リスクゼロ・flip は乖離解明後に個別判断）。

### adoption 実施（ユーザー決定 2026-12-16 12:38 JST: C1 既定化＋不足分は別候補）

**ユーザー決定**: C1（lazy＋mask=31）を**既定ON化**。不足分（目標 ~1.3ms に対し実測 0.95±0.16ms・不足 ~0.35ms）は別候補で埋める。実施事項: (1) flip（env 無効化経路維持）→ flip 後 Release LTCG ゲート再確認 → zip 再作成（SHA256＋内容報告）→ 今夜の外部接続準備を妨げない（実際の外部接続は行わない）。(2) P1a drift 0 検証。(3) 不足分候補: **着手前.pre計測**（save 3分解・残余 step プロファイル・必要なら LLC/DTLB）→ 効果とリスクの順に1つずつ実装＋A/B（full base 間隔延長は rollback 復元 chain 長＋load p95/p99 計測含め・remainder 差分化等）→ rolling base/non-temporal は実測根拠なしで計画値に入れない → IPU/GIF batching は名称修正を踏まえ再評価。(4) per-frame 計装は候補判定に必要なら着手可。(5) 完了条件: ドキュメント整合チェック・commit＋push 同時（ソース含む）・current-task.tsv は task_manager 経由のみ・完了件数/総数＋全完了か＋判断待ちに推奨と理由を報告。

**実装記録**:
- **decisions 新エントリ**: `2026-12-16-c1-adoption-default-on.md`（C1 probe decision の処遇を supersede: 既定OFF→既定ON／P1a moot→due 復活／証拠要約＋条件4項目）＋旧 decision file に supersede ポインタ追記。
- **flip 実装**（scratch vendor・EeScheduler.cpp・build 投入前に commit 済→post-build manifest が clean tree を記録）: `eeTimerLazyEnabled()` **既定ON**（unset=ON・明示 `PS2X_EE_TIMER_LAZY=0`=OFF・無効化経路維持）＋ `eeTimerLazyFlushMask()` **既定31**（明示 env 優先・mask 0=legacy probe 挙動のデバッグ経路維持）。scope 既定 all・EVERY_N/START_CYCLES/TRACE 既定 0/off は不変。
- **Build 投入**: `c1_flip_release_build`（Release LTCG・-Slug c1_flip_release・pid 17528・12:44 JST 投入・~40分想定・bg-build-notify 受領・保険 wakeup 設定）。**1回目失敗（12:39 JST 検知・exit 1・0秒）**: vendor clean gate が flip 編集未コミット（M EeScheduler.cpp）を検出 — build 投入と vendor commit の順序逆転が原因。**vendor commit（0ab0a64）後に再投入**（pid 13464・12:47 JST）→ **完了（13:18 JST）**: exit 0・37分16秒・exe 60,088,832B @ 13:18:49・manifest `81c6e23af9f9501b`（class release_ltcg・ltcg full・flagcheck PASS・**vendor head 0ab0a64＝flip・dirty false**・run-exe-gate RELEASE_OK・実確認済）。LNK4088/LNK4006 は既存警告。保険 wakeup キャンセル済。
- **flip ゲート run 投入**: `c1_flip_gate`（13:20 JST 投入・flip exe 既定・逐次3本: **default×2**（c1flip_def_a/b・lazy/flush env 未設定＝flip 既定ON・mask 31）＋**env-disable×1**（c1flip_off・`PS2X_EE_TIMER_LAZY=0`・無効化経路確認）・SAVE_PROFILE=1・期待: 全3本 gate 0x15adf9999b186a51＋def_a/def_b/flip_off 相互 cross-run 完全一致＋P1a drift 0 再確認（gsVram=0 活性）・~15分・保険 wakeup 設定）。
- **ゲート script 準備済**: `c1_flip_gate.ps1`（**default×2＋env-disable×1** 逐次・期待: 全3本 gate 0x15adf9999b186a51＋def_a/def_b/flip_off 相互 cross-run 完全一致＋P1a drift 0 再確認（gsVram=0 活性））。
- **P1a drift 0 検証**: P1a（gsVram save copy skip）は全判定 run で活性（remainder sections gsVram=0）且つ drift 0/rate 1.0/cross-run 完全一致が成立済（c1_build2_rel_gate＋A/B 6本＋control 群）→ **証拠ベースで検証 PASS**・flip 後ゲート run で既定ON構成下を再確認。
- **パッケージ準備**: `package_online.ps1 -OutName hokuto_online_20261216_flip`（新規名＝午前 zip（c1_lazy_1 exe・flip 前）と混同防止・旧 zip は documentation 上 superseded）→ flip exe で gate 通過後投入 → SHA256＋内容報告 → `dist-packaging.md`＋`tonight-external-connection-procedure.md` 更新。**今夜の外部接続準備を妨げない**（actual connection はユーザー・未実施）。
- **vendor/unified 同期**: adoption milestone として scratch→vendor/unified 同期（tracked 339 files 範囲・generated/third_party 除外）を gate 通過後・push 前に実施。
- **IPU/GIF batching 再評価（名称修正・記録）**: advanceEeTimers の IPU/GIF 成分（ipu 25-26ns＋gif 16-17ns / 計 62ns ≈ **66%**）は adopted scope=all 構成で**既に遅延済み** → 別候補としての独立価値は「C1 を採用しない場合のみ」に縮小。不足分候補からは**除外**（C1 に内含済）として perf-candidates-beyond-c1.md に反映。

**不足分候補の着手前.pre計測（次タスク・gate＋packaging＋push 後）**: save 3分解（copy/checksum/alloc・save-prof の remainder sections に partly 既在: iopSubsystem 640-656us/save 支配・saveFull ~4.1-4.3ms・saveDelta ~1.0-1.1ms）／残余 step プロファイル（~3.87ms 見積り・deep decomposition 既往 run7/8b 参照）／LLC/DTLB（non-temporal 判断材料・ただし同候補は実測根拠なしで計画値不入り）→ **full base 間隔延長**（rollback 復元 chain 長＋load p95/p99 計測含め）を最初に（効果/リスク順・工数S）→ remainder 差分化。per-frame 計装（p50/p95/p99・seat別 CPU・peer 待ち）は候補判定に必要なら着手（A/B wall 噪声 σ≈7s＋counter乖離 ~1.18ms/F 解明にも効く）。

### flip ゲート結果＋パッケージ再作成＋vendor/unified 同期（adoption 条件1〜3 完了・2026-12-16 13:35 JST）

- **flip ゲート結果（c1_flip_gate・13:31 JST 完了・12分29秒・全3本 exited=0）— 全 PASS**:
  - default×2（c1flip_def_a/b・flip 既定ON・env 未設定）: run内 PASS（drift0・rate1.0・common16496・**gate 0x15adf9999b186a51 基準同一**）×2。
  - env-disable（c1flip_off・`PS2X_EE_TIMER_LAZY=0`）: run内 PASS・gate 同一・**無効化経路確認**（eeLazyFlush total=0・遅延なし）。
  - cross-run: **def_a vs def_b 16496/16496 完全一致**・**def_a vs flip_off 16496/16496 完全一致** → 既定ON の再現性＋無効化経路の軌道同一性を実証。
  - default run counter: eeLazyFlush total=5.56M・read=254.5K/write=109.1K/query=47.2K/vblank=5.14M・flush_ns=84M（3.8µs/F）→ **flip が既定で活性**（A/B ON run と一致）。
- **adoption 条件充足**: 条件1（flip 後 Release LTCG ゲート再確認）＝**PASS**／条件2（pkg 再作成・SHA256＋内容報告・外部接続準備を妨げない・actual connection しない）＝**完了（下記）**／条件3（P1a drift 0 検証）＝**PASS**（P1a gsVram=0 活性・全 flip ゲート run で drift0/rate1.0/cross-run 完全一致＝証拠ベース検証＋flip 後再確認）。
- **パッケージ再作成（hokuto_online_20261216_flip・13:33 JST）**: flip exe（sha 524E7E86…＝build exe 一致実測・manifest 81c6e23af9f9501b）＋ 62 ファイル（29 DLL＋pcsx2gs.dll＋resources＋data 12 files 1169MB＋settings.ini＋README＋bat＋collect）＋ **zip 1071.3MB・SHA256 `A5345026AF7B95A2DE8CA1884C3353E1F41A06EDC7168A902C6511EB167925D2`**・**展開同一性 62/62 ALL_MATCH**。README は adopted 状態（既定ON・無効化経路・ゲート証拠）に更新。午前 pkg（BCF8…・flip 前 exe）は superseded（保持・整理はユーザー判断）。verify_zip_identity.ps1 に **Resolve-Path 修正**（相対パス指定時 false-FAIL: 全ファイル MISSING/EXTRA 報告→絶対解決で解消・tools/dist commit 対象）。dist-packaging.md §3＋tonight-external-connection-procedure.md A.1 更新（現行持ち出し pkg 指定）。temp 抽出物は kilo-safe-rmdir がプロジェクト外削除を拒否 → %TEMP% 残留（OS cleanup 任せ・docs 反映）。
- **vendor/unified 同期（milestone）**: scratch→vendor/unified（tracked 339 files 範囲・generated/third_party 除外）＝**copied 21・unchanged 318・src-missing 0**（12-07 snapshot 以降の scratch 変更: C1 probe/build2/flip＋rdram-dump＋VS2P/pad/GS/ggpo_session 等）。同期スクリプト: docs/ai/tmp/vendor_unified_sync.ps1（throwaway・git ls-files 駆動）。
- **commit＋push（ソース含む）**: 本コミット＋push に runner_sources（tracked 55 files）＋vendor/unified 同期 21 files＋tools/dist 修正＋docs を含む（push scope 決定 2026-12-14: ソースは除外しない・ゲームデータ/build 生成物のみ除外）。
- **残項目（別タスクへ）**: 不足分候補（~0.35ms・item 3）＝pre 計測（save 3分解・残余 step プロファイル・LLC/DTLB 要否）→ 効果/リスク順に1つずつ（full base 間隔延長先頭・rollback 復元 chain 長＋load p95/p99 計測含め）→ rolling base/non-temporal は実測根拠なしで計画値不入り・per-frame 計装は判定に必要なら着手。新規タスクとして登録（task_manager add）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

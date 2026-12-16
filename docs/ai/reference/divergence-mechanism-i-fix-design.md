# 乖離機構(i) 修正設計（rollback 再シミュレーションが unfilled 入力 slot を消費）

状態: **設計案（未確定・実装ゲート待ち・コード変更なし）**
作成: 2026-12-17（深夜監視モード・build 待ち並行作業1・ユーザー指示 2026-12-17 00:43 JST）
関連: 主線 `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（乖離機構は別トラック未解決維持・本設計は設計のみ・実装は主線区切り後）／INPUT_TRACE 計装 vendor `23884a6`（`PS2X_GGPO_INPUT_TRACE=1`・既定 OFF）
目的: 乖離機構(i)「rollback 再シミュレーションが unfilled 入力 slot 0xFFFF を消費」の修正設計。仮説の支持／反証・修正候補・最小変更案・検証 run 設計をまとめ、未確定を確定と書かない。

## 1. 仮説と証拠状態

**仮説(i)**: GGPO が rollback 後フレームを再シミュレーション（`onAdvanceFrame`）するとき、peer 入力 slot が unfilled なら `ggpo_synchronize_input` は 0xFFFF（released default）を残す。再シミュは 0xFFFF を消費するが、元フレーム（forward）は非 released mask を使っていた → 再シミュ state ≠ 保存 state → 再 save が ring を汚染 → 永続乖離。

**証拠状態（確認済事実）**:
- INPUT_TRACE 弁別解析（`docs/ai/tmp/itrace_analysis.py`・NEAR=±100・ログ `scratch/itrace_104_a1_seat{1,2}_{out,err}.log`・2026-12-16 19:30:44）: **(i) SUPPORTED**。
  - resim が onset 近傍で unfilled slot を消費: seat1 resim unfilled=60/76（near onset 6）＋resim-vs-fwd btn mismatch=38（near onset 4）／seat2 resim unfilled=2/76（near onset 2）＋mismatch=38（near onset 3）。
  - sample: lframe 1383-1385 slot=1 fwd=0x7fff(filled) vs resim=0xffff(unfilled)（seat1）／lframe 1368-1369 slot=0 fwd=0xffff vs resim=0x7fff（seat2）— 同一 (lframe,slot) で fwd/resim 不一致。
- 機構(ii)（入力 prediction/confirmation timing race）: **収束信号なし** — cross-seat fwd same-(lframe,slot) mismatch の onset window rate 52.0% が overall 72.2% より高くない → 支持証拠なし（反証も確定ではない）。
- 機構(iii)（slot 割当反転）: (i) に信号ありのため residual 判定不要（(iii) は guest 側入替＝帰結である task file 記録あり）。

**caveat（未確定・確定と書かない）**:
- near-onset mismatch 行は少量（7 行）。統計的有意性は未確認。
- seat1/seat2 の resim unfilled 比率が非対称（60/76 vs 2/76）。原因未確定。
- overall resim-vs-fwd mismatch 38/76（50%）は host 側信号として強いが、onset との相関は近傍 7 行のみ。
- `st=filled/unfilled` は近似（0xFFFF は genuine released と兼用・同一 lframe fwd 行で cross-check 済み）。
- **GGPO ライブラリ内部の入力管理（なぜ resim の synchronize_input が 0xFFFF を返すか）は未確定**。GGPO ライブラリの header（ggponet.h 相当）は repo 同梱ではなく（glob 不在・外部/prebuilt 依存）、内部を直接読めない。library 内部の input history / prediction 挙動は推測で確定しない。

## 2. コード事実（確認済・ggpo_session.cpp）

- **forward**（`advanceOneFrame`:599-691）: `ggpo_add_local_input`（609）→ `inputs[i]=0xFFFF` 初期化（620-624・"Released default for slots synchronize_input does not fill"）→ `ggpo_synchronize_input`（626）→ 2P path `fi.buttons=inputs[0]`／`fi.buttons2=inputs[1]`／`useButtons2=true`（644-646・per-port model item 1 2026-12-14）→ `_runtime.step(fi)` → `ggpo_advance_frame`（691）。
- **resim**（`onAdvanceFrame`:1240-1302）: `inputs[i]=0xFFFF` 初期化（1249-1253）→ `ggpo_synchronize_input`（1255）→ 同一 per-port mapping（1268-1270・"rollback re-simulation must use the same full input set as the forward frame ... or the re-simulated state would not match the saved one"）→ `_runtime.step(fi)`（1279）→ `ggpo_advance_frame`（1286）。
- 両パスの入力 mapping は完全対称（task file line 377 確認済・欠陥なし）。失敗パス（add_local_input/synchronize_input/step 失敗）は state-neutral（step 前 return）。
- **prediction callback 不在（確認済）**: GGPO callbacks は `beginGame/saveState/loadState/logState/freeBuffer/advanceFrame/onEvent` のみ（`ggpo_session.cpp`:227-276・trampoline）。`advance_predict`／`ggpo_predict`／`poll_input` は header 全域 grep ヒットなし → 本コードベースは GGPO に peer 入力の prediction を提供していない。
- INPUT_TRACE 計装点（resim）: `writeInputTrace("resim", lframe, slot, inputs[slot])`（1294-1299）— `lframe = _lastSavedFrame`（resim save callback が運ぶ GGPO frame）／`st=(btn==0xFFFFu ? "unfilled" : "filled")`（867-874）。forward 側も同一 lframe space で記録（整合キー）。

## 3. 機構の二解釈（未確定・弁別が必要）

resim の `synchronize_input` が 0xFFFF を返すことには二解釈ある:

- **(a) gap（バグ）**: そのフレームの peer 入力が受信されていない／rollback 後にクリアされ、synchronize_input が埋めない → 0xFFFF。これは入力損失であり、修正対象。
- **(b) 再確認（正常補正）**: forward の prediction に対し、peer 入力が後から「released として再確認」された → resim は正しく 0xffff を使う（rollback の補正挙動）。これはバグでない。

**弁別の根拠（確認済の傍観）**:
- (b) なら resim 再 save が ring state を「補正後 state」に更新し、後続 rollback も正しくなる → 永続乖離のはずがない。しかし観察は **onset 後 100% 永続乖離**（task file line 311・ミラー入替ラッチ）→ (a) gap を支持。
- INPUT_TRACE cross-check: 同一 lframe の fwd 行が 0x7fff（filled）。resim の 0xffff が genuine released 再確認なら、そのフレームの peer 入力は 0x7fff→0xffff に変化した（prediction 誤）ことになる。これは可能だが、再確認 run を出さないと (a)/(b) を確定できない。
- **未確定**: GGPO library 内部の input history 管理（rollback 後、confirmed 入力を保持するか）。これが (a)/(b) を決定するが、library header が repo になく直接読めない。

**current 結論（task file line 484 と同じ）**: 機構候補は **(i) を支持**するが、(a)/(b) の弁別と onset 近傍少量（7 行）の caveat により **確定ではない**。

## 4. 修正候補（統合レイヤー・トレードオフ）

- **A. 入力履歴キャッシュ（本命推奨）**: 統合層が「forward で実際に使った入力」を lframe 単位でキャッシュ（lframe → inputs[2]）。resim で `synchronize_input` が 0xFFFF（unfilled）を返したが当該 lframe のキャッシュ入力がある slot は、キャッシュ値を使う。
  - 得るもの: 0xFFFF gap（解釈 (a)）を直接埋め、resim が元フレーム入力へ復元する。変更最小（統合層・約 20-30 行）。「resim は forward と同一入力集合を使え」という既存コードコメント（1265-1267）の意図と整合。
  - 失うもの・リスク: 解釈 (b)（genuine 再確認）の場合、元入力キャッシュは正しい補正を妨げる → **先に (a)/(b) を弁別する必要がある**。メモリコスト（lframe×2slot×4B・retention window 共有で eviction）。
  - 前提: 検証 run（§6）で (a)/(b) を弁別し、(a) と確定してから採用。
- **B. prediction callback 提供（次点・実現性未確認）**: GGPO ライブラリが `advance_predict` 相当をサポートするなら、peer 直近入力による prediction を提供し、GGPO 側で未来フレームの peer slot を埋める（0xFFFF を防ぐ）。
  - 得るもの: 根本（prediction 欠如 → unfilled）への対応。GGPO 標準方式。
  - 失うもの・リスク: **本 GGPO ライブラリ／header で prediction API が確認できない**（grep ヒットなし・ggponet.h 不在）→ 実現性未確認。library API 確認が先。非対応なら不採用。prediction の質（peer 直近入力の複製）は (ii) timing race と相互作用し得る。
- **C. peer 入力待ち（blocking・非推奨）**: `onAdvanceFrame` の synchronize_input を peer 確認までブロック。
  - 得るもの: resim が必ず confirmed 入力を使う。
  - 失うもの・リスク: GGPO の非同期 rollback モデルを壊す → stall リスク。**peer-wait 嵐は既に存在**（rc=4 連発・N=10 でも n10_2=1157・task file line 523）→ 悪化の見込み。非推奨。
- **D. 乖離検出＋再同期（post-hoc・併用のみ）**: resim 乖離（checksum vs 保存 state）を検出し、clean base へ rollback。既存 `[ggpo:dbg] load match`（1196-1206・DEBUG のみ）が同方向。
  - 得るもの: 乖離 state の compound を抑制（_damage 限定_）。
  - 失うもの・リスク: 根本を直さない（乖離は発生・限定のみ）。性能コスト（checksum 比較）。単独では不十分・A/B の併用。

**推奨は A です。理由は、機構(i)（0xFFFF gap）を直接埋め、変更が最小で、GGPO の rollback モデルを壊さず、かつ既存コードコメント「resim は forward と同一入力集合を使え」の意図と一致するためです。ただし A は解釈 (a)（gap）と確定した場合のみ有効であり、(b)（再確認）なら補正を妨げるため、検証 run（§6）での弁別を前提とします。B は prediction API がライブラリで確認できなければ不採用（次点）。C は peer-wait 嵐既存在で非推奨。D は根本を直さないため併用のみ。**
**推奨が変わる条件**: §6 の弁別で (b)（再確認）と確定した場合 → A は補正妨害となるため B（prediction・API 確認後）または D（再同期）へ。GGPO library header/API を確認して prediction callback が判明した場合 → B が本命に昇格し得る（根本対応のため）。

## 5. 最小変更案（A 確定後・実装ゲート待ち・主線区切り後）

**重要（ユーザー制約 2026-12-17 00:43）**: 主線（remainder delta 検証）の build／カウンタ／ゲート対象 exe とソース同一性を壊さないため、**runner／vendor のコード変更は主線の区切り後**に実施する。以下は実施項目の記録であり、今後は変更しない。

A の最小変更案（**本命方式＝自前 resim カウンタ方式・ユーザー決定 2026-12-17**／実装は主線区切り後の判断事項）・**変更箇所具体化**:

- **`ggpo_session.h`（メンバ追加）**: `std::unordered_map<uint32_t, std::array<uint32_t,2>> m_inputHistory`（キー → forward 使用 inputs[0]/inputs[1]）＋ eviction（ring retention window と共有・window 外破棄）＋ **`uint32_t _resimCounter`（自前 resim カウンタ・sentinel 初期化）**。`m_inputTraceBuf`（:218）近傍に配置。
- **counter 初期化点（`onLoadGameState`）**: `onLoadGameState` は loaded frame を handle から既取得済（`ggpo_session.cpp:1128` `const uint32_t frame = reinterpret_cast<const GgpoStateHandle *>(buffer)->frame;`・`GgpoStateHandle{uint32_t frame}` :45-48・save 時 `new GgpoStateHandle{f}` :1115）。ここで **`_resimCounter = frame`（＝loaded frame B）** に初期化。**これが初回 resim フレーム（B+1）のキーを計算可能にする**（旧 `_lastSavedFrame+1` 方式の初フレーム hole を解消・`LoadFrame` は save を発火しないため `_lastSavedFrame` は stale だったのに対し、loaded frame は handle で確実取得）。rollback depth 計算（:1129-1138 `lastSaved - loaded`）も同一 frame を使用＝load 時フレーム既知の傍証。
- **`advanceOneFrame`（forward 記録）**: `ggpo_advance_frame`（:691）の後・INPUT_TRACE fwd 箇所（:699-703）で `m_inputHistory[記録キー] = {inputs[0], inputs[1]}` を記録。**記録キーは resim 参照キーと整合させる必要あり（off-by-one 校正必須・後述）**。inputs[0]/inputs[1] は synchronize_input（:626）戻り値（fi.buttons/buttons2・per-port mapping :644-646）。
- **`onAdvanceFrame`（resim 参照・置換・進行）**: `ggpo_synchronize_input`（:1255）の後・**`_runtime.step(fi)`（:1279）の前**に、各 slot について `inputs[slot]==0xFFFFu` かつ `m_inputHistory` に該当キーのエントリがある場合、キャッシュ値で置き換え。**参照キーは `_resimCounter` 由来**（数式は off-by-one 校正で確定・例 `_resimCounter + 1 + offset`）。`ggpo_advance_frame`（:1286）の後で **`_resimCounter++`（進行点・その resim フレーム完了を示す）**。置き換え時 INPUT_TRACE に `st=cached-fill`（または別 kind）追加し observation で gap 埋め回数を数える。
- **env ゲート**: `PS2X_GGPO_INPUT_CACHE=1`（**既定 OFF＝挙動ゼロ変更**・INPUT_TRACE と同パターン・static 一度だけ parse）。既定 OFF は dc20313 と bit-identical（検証: counter run OFF arm＝修正前 baseline 一致）。
- **変更前後の挙動**: 変更前（既定 OFF）＝resim は synchronize_input の 0xFFFF（unfilled）をそのまま消費→fwd と乖離しうる（機構(i)）。変更後（ON）＝resim は 0xFFFF gap を forward 記録入力へ置換→forward と同一入力集合を再現（既存コメント :1265-1267「rollback re-simulation must use the same full input set as the forward frame」の意図と整合）。

**リセット条件（forward 経路との干渉回避）**:
- **session 開始**: `_resimCounter` を sentinel（例 `0xFFFFFFFFu`）で初期化。初 rollback まで未使用。guard: counter が sentinel の間は参照キーを使わない（onAdvanceFrame が onLoadGameState より先に来ないことを想定するが防御的に）。
- **干渉回避**: counter は **rollback 経路でのみ触る**（初期化＝onLoadGameState／参照＋進行＝onAdvanceFrame）。**forward 経路（advanceOneFrame）は `_resimCounter` を触らない**（forward 記録は `_lastSavedFrame`／入力フレームキーで `_resimCounter` と別）。onAdvanceFrame／onLoadGameState は GGPO が rollback 時のみ呼ぶ（online: `AdjustSimulation`→`LoadFrame`・sync.cpp:143-171／synctest: `LoadFrame` synctest.cpp:131）→ forward との干渉なし。
- **rollback 跨ぎ**: onLoadGameState が毎 rollback で loaded frame から再初期化→counter は rollback ごとに正しく再同期（跨ぎの蓄積エラーなし）。

**off-by-one（save frame と入力 frame の対応）＋ INPUT_TRACE 校正（校正前に offset を確定と書かない）**:
- **可能性（静的解析・未確定）**: sync.cpp `IncrementFrame` は `_framecount++` → `SaveCurrentFrame`（`state->frame=_framecount`・:137-141/210-211）。SyncInput は `input.frame=_framecount`（模擬中フレーム F・sync.cpp:71）。よって **save frame は入力フレーム F より F+1 の可能性**（「フレーム F 実行後の状態＝フレーム F+1 の冒頭状態」を F+1 とラベル）。INPUT_TRACE fwd/resim の lframe は `_lastSavedFrame`（＝save frame）であり、実入力フレームとの対応は未校正。
- **校正手順（INPUT_TRACE）**: 既存 `PS2X_GGPO_INPUT_TRACE=1` run（§6）で、同一の論理 resim イベントに対する fwd lframe／resim lframe を整列し、ゲーム側既知入力フレーム（コントローラ入力・INPUT_TRACE の fi.buttons 値）と照合して **save frame と入力 frame の offset を確定**する。これにより forward 記録キー（save frame か入力 frame か）と resim 参照キー数式（`_resimCounter + 1 + offset` の offset・forward 記録キーとの整合）を確定する。**校正前に offset を確定と書かない**。

**synctest load/save 経路検証（カウンタが壊れないか・コード経路確認済・`scratch/ggpo_build_test/src/lib/ggpo/backends/synctest.cpp`）**:
- **synctest も onLoadGameState＋onAdvanceFrame の同一パターンを実行**: rollback トリガー（`frame - _last_verified == _check_distance`・synctest.cpp:128）時 `LoadFrame(_last_verified)`（:131→onLoadGameState・loaded frame 設定＝counter 初期化）→ `_rollingback=true`（:133）→ `while(!_saved_frames.empty()) _callbacks.advance_frame(0)`（:134-135→onAdvanceFrame・counter 進行）。**counter ロジックは成立**（load 時初期化＋onAdvanceFrame ごと進行・online と同一経路）。
- **synctest resim 入力は `_saved_frames.front().input` からリプレイ**（SyncInput:87-88 `_last_input = _saved_frames.front().input`）＝**0xFFFF gap ではない** → cache 置換（gap 埋め）は synctest で発火せず（入力は既埋め）。counter は計算されるが置換に使われず **無害**。
- **毎 rollback で LoadFrame により counter 再初期化**（:131）→ 跨ぎで壊れない。
- **結論: synctest の load/save パターンで counter は壊れない**（同一経路が成立＋リプレイにより gap 不在で置換非発火＝無害＋毎 rollback 再初期化）。※ synctest は決定論検証（checksum 比較）が目的で gap 埋めの対象外だが、counter 初期化経路（onLoadGameState）は共有のため整合維持。

**予備方式（本命＝自前 resim カウンタへの再位置づけ・ユーザー決定 2026-12-17）**:
- **GGPO `_framecount` accessor 小パッチ（`ggpo_get_frame()`）＝予備**（本命ではない）。理由: ユーザー決定により GGPO ライブラリ内部調査・改変を本命とせず、自前 resim カウンタ方式（runner 側・library 変更なし・onLoadGameState の `GgpoStateHandle.frame` で loaded frame 取得済）を本命とする。accessor 方式は自前 counter で不具合が出た場合（例: off-by-one 校正が確定できない・counter が期待動作しない）のフォールバックのみ。
- **旧 `_lastSavedFrame+1`（ステップ2以降のみ・初回 B+1 が hole）は superseded**: 自前 resim カウンタ方式（load 時 counter＝loaded frame B 初期化）が初回フレーム B+1 のキーも計算可能となり hole を解消。

**実装の切り分け**: 実装自体は **主線区切り後の判断事項**（本文書は設計準備のみ・コード変更なし・実装ゲート待ち）。

**コード変更が必要と判断した理由と影響範囲（記録）**: 機構(i)の修正は統合レイヤー（`ggpo_session.cpp/h`）の入力処理に限定される。guest コード／ELF／IRX／allocator／runtime の大規模改修ではない。影響範囲は GGPO セッションの入力経路（forward/resim）のみ。ただし主線 build 進行中のソース変更は exe↔ソース同一性を壊すため、主線区切り後に実施する。

## 6. 検証 run 設計

**目的**: 解釈 (a) gap ／ (b) 再確認 の弁別＋修正（A 採用時）の有効性検証。

**再現条件**:
- 乖離再現 run: N=60・target 14000・`PS2X_GGPO_INPUT_TRACE=1`（既存 `docs/ai/tmp/itrace_104.ps1` パターン・GPU retry×1・約 8 分・.104）。既存 `itrace_104_a1` ログは onset 近傍（lframe 1368-1385）の unfilled 消費を既に記録済み。
- 再発散確認: 同一条件で onset が再現する run を最低 1 本（onset frame の run 毎可変・9494/12614 等の記録あり）。

**判定基準**:
- **(a) gap の判定**: resim unfilled 行の lframe について、forward 入力履歴に「peer 入力到達・確認イベント」が**欠落**している（peer 入力が一度も確認されていない）→ gap。キャッシュ埋め（A）が有効。
- **(b) 再確認の判定**: resim unfilled 行の lframe について、forward 履歴に「peer 入力が 0x7fff→0xffff に再確認された」記録がある（prediction 誤の補正）→ 再確認。A のキャッシュ埋めは補正妨害（B/D へ）。
- **弁別の手段（未実施・コード変更要）**: 既存 INPUT_TRACE は resim/fwd の**入力値**のみ記録し、「peer 入力到達／確認イベント」は記録しない → (a)/(b) を直接弁別するには **INPUT_TRACE 拡張**（peer 入力 arrival/confirmation イベント＋lframe 整列）が必要。これはコード変更（計装・約 30-50 行・実装ゲート待ち・主線区切り後）。
- **修正有効性（A 実装後）**: ON vs OFF cross-run（決定論ゲート・**.114 必須**・OFF vs ON 全点一致・drift 0・rate 1.0・entry hash 0x15adf9999b186a51 基準）＋ INPUT_TRACE で resim unfilled 行が消失（cached-fill に置換）＋ onset 再現率の低下。

**所要見込み（wall-clock time（実時間））**:
- 再現 run（既存 pattern・INPUT_TRACE）: 約 8 分／本。
- INPUT_TRACE 拡張計装: 約 30-50 行＋build 約 40 分（Release LTCG・background_build 通知駆動）。
- 修正（A）実装: 約 20-30 行＋build 約 40 分。
- 検証 run: 再現 8 分×2（ON/OFF）＋決定論ゲート（.114・4 run・約 40 分・.114 利用可能後）。
- 合計見込み: 計装＋修正＋build で wall-clock time（実時間）約 1.5-2 時間＋run 約 1 時間（.114 ゲート含む・直列化しない）。

**注意**: 上記は設計見込みであり、いずれも**実装ゲート待ち・主線区切り後**。未確定項目（GGPO library 内部・(a)/(b) 弁別・onset 統計的有意性）は確定と書かない。

## 7. 未確定一覧（何が分れば確定するか）

1. **GGPO library の resim synchronize_input が 0xFFFF を返す理由（gap vs 再確認）**: GGPO library ソース／header の読み、または INPUT_TRACE 拡張計装（peer 入力 arrival/confirmation イベント記録）で確定。→ §6 弁別 run。
2. **GGPO library が prediction callback（advance_predict 相当）をサポートするか**: library header／API ドキュメントの確認（ggponet.h 相当を入手）。→ 方向 B の実現性を確定（本命昇格の可否）。
3. **near-onset mismatch（7 行）の統計的有意性**: run 数増加・再現 run で onset frame の unfilled 消費再現を確認。
4. **seat1/seat2 resim unfilled 比率非対称（60/76 vs 2/76）の原因**: INPUT_TRACE 拡張（slot 別 arrival イベント）で確認。

## 8. 位置づけ（別トラック・主線との関係）

- 乖離機構(i)は **別トラック未解決維持**（task file line 523・ユーザー決定「根本修正は別トラック未解決維持・本指示では着手しない」）。
- 本設計は**設計のみ**（コード変更なし）。実装は主線（remainder delta 検証）区切り後＋ユーザー承認後。
- peer-wait 嵐（rc=4 連発・N=10/60 両 Occurrence）は候補#1 と無関係だが、乖離機構(i)の根本修正と関連（peer-wait は GGPO 同期層・機構(i)は入力層）。機構(i)修正が peer-wait 嵐も軽減するかは未確認。
- 決定論ゲート（remainder delta・mainline）と乖離機構(i)修正ゲートは別検証。両方とも .114 決定論ゲート（OFF vs ON cross-run）を共有する。

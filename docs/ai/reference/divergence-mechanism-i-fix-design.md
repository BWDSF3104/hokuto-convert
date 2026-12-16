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

A の最小変更案（実装は主線完了後・ユーザー承認後）・**変更箇所具体化（2026-12-17 実装準備）**:

- **`ggpo_session.h`（メンバ追加）**: `std::unordered_map<uint32_t, std::array<uint32_t,2>> m_inputHistory`（lframe → forward 使用 inputs[0]/inputs[1]）＋ eviction（ring retention window と共有・window 外破棄・state ring と同一 window）。`m_inputTraceBuf`（:218）近傍に配置。
- **`advanceOneFrame`（forward 記録）**: `ggpo_advance_frame`（:691）の後・INPUT_TRACE fwd 箇所（:699-703）で `m_inputHistory[_lastSavedFrame] = {inputs[0], inputs[1]}` を記録。**lframe 整合キー確認済**: fwd（:699）も resim（:1294）も `lframe = (_lastSavedFrame == 0xFFFFFFFFu) ? 0u : _lastSavedFrame`（＝save callback が運ぶ GGPO frame・`onSaveGameState:982` `_lastSavedFrame = f`・advance_frame 後設定）。inputs[0]/inputs[1] は synchronize_input（:626）戻り値（fi.buttons/buttons2 = inputs[0]/inputs[1]・per-port mapping :644-646）。
- **`onAdvanceFrame`（resim 参照・置換）**: `ggpo_synchronize_input`（:1255）の後・**`_runtime.step(fi)`（:1279）の前**に、各 slot について `inputs[slot]==0xFFFFu` かつ `m_inputHistory` に当該 lframe のエントリがある場合、キャッシュ値で置き換え。置き換え時 INPUT_TRACE に `st=cached-fill`（または別 kind）追加し observation で gap 埋め回数を数える。
- **env ゲート**: `PS2X_GGPO_INPUT_CACHE=1`（**既定 OFF＝挙動ゼロ変更**・INPUT_TRACE と同パターン・static 一度だけ parse）。既定 OFF は dc20313 と bit-identical（検証: counter run OFF arm＝修正前 baseline 一致）。
- **変更前後の挙動**: 変更前（既定 OFF）＝resim は synchronize_input の 0xFFFF（unfilled）をそのまま消費→fwd と乖離しうる（機構(i)）。変更後（ON）＝resim は 0xFFFF gap を forward 記録入力へ置換→forward と同一入力集合を再現（既存コメント :1265-1267「rollback re-simulation must use the same full input set as the forward frame」の意図と整合）。

- **実装課題（lframe キー）の機構確認済（ggpo.cpp `sync.cpp` 読取・2026-12-17）**: 置換は resim の step（`_runtime.step(fi)` :1279）の前に行う必要があり、その時点では再シミュ対象フレーム F が未確定。**確認済み（sync.cpp・ggponet.h・`scratch/ggpo_build_test`）**: (1) GGPO 内部の current frame ＝ `Sync::_framecount`（sync.cpp:14/139/194）、**public API 非公開**（`GGPONetworkStats` に frame フィールドなし・ggponet.h:286-297／`ggpo_get_frame` なし）。(2) resim（`AdjustSimulation` sync.cpp:143-171）: `LoadFrame(seek_to)` が `_framecount=B` 設定＋`load_game_state(buf,cbuf)`（frame 引数なし・:190）後、`_callbacks.advance_frame(0)` を count 回呼ぶ（:163-164）— **ループは _framecount を increment せず・increment はクライアントが onAdvanceFrame 内で `ggpo_advance_frame` → `IncrementFrame`（`_framecount++`＋`save_game_state(frame=_framecount)`・sync.cpp:137-141/210-211）で発生**。(3) よって resim frame F の synchronize_input 時点で GGPO 内部 `_framecount=F-1`（初回再シミュフレーム B+1 は B）。runner の `_lastSavedFrame` は **ステップ2以降 F-1**（前ステップの save が設定）だが **初回再シミュフレーム B+1 では stale**（`LoadFrame` は save を発火しない・:190 は load_game_state のみ）。**解決（推奨＋理由）**: **(a) 推奨 — GGPO 小パッチで `_framecount` を公開（`ggpo_get_frame()` accessor）**: runner は既に GGPO ライブラリパッチ（NAT ソケット公開・候補A 本命）を計画中で、frame accessor 追加は数行・synchronize_input 時点で厳密な resim frame（`_framecount+1`）を**初フレーム含め堅牢に**取得でき・NAT パッチと同一路線（library 改変の受け入れ可否はユーザー実装時判断）。 **(b) library パッチ却下時 — runner 側 `_lastSavedFrame+1` キー**: ステップ2以降は成立するが **初回再シミュフレーム B+1 が coverage hole**（キー計算不能・B+1 が gap frame なら埋められない。ただし B は直近フレームで B+1 入力が埋まっていることが多いため hole は稀ではゼロではない）。**推奨は (a)（hole 解消・NAT パッチと同路線・resim frame の正確キー）／(b) は次点（hole 残存）。実装前に確定させること（未確定を確定と書かない）**。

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

# semantic state capture/restore/再導出 実装設計（ホスト側／ゲストコード改変の分割）

**Date**: 2026-12-18
**性質**: 設計＋判定基準 事前固定済・**実装完了＋検証完了（design §7 全 PASS・rollback test PASS・既定＝新形式・2026-12-18）**。scheme (b) 再導出方式本命採用（条件付き・`docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`）の設計正典。【stale 訂正 2026-12-20: 旧「実装未着手」は superseded】。
**ユーザー設計要件（2026-12-18）**: 変更箇所を「ホスト側（runner の capture/restore/再導出）」と「ゲストコード改変」に明示分割。ゲストコード改変が必要な場合は理由・差分・決定論影響・切り戻し・env ゲートをパッチとして追跡可能な形で含める。既定化は都度判断のまま。

## 1. 変更箇所一覧（ホスト側／ゲスト側）

| 機構 | 内容 | ゲストコード改変 |
|---|---|---|
| capture | ホストが guest rdram を読取（full-slot 11seg/16,947B＋semantic hash） | 不要 |
| restore | 依存順書戻し（slotptr→band→timer→record・structures-first） | 不要 |
| 再導出（scheme (b) 核心） | 静的 table＋action id から導出し guest slot へ書込（＋0x68 state base 4B＋entry content・＋0x70 は 0B 再導出可 21/21） | 不要 |
| bone 再導出 | capture 済み entity 状態（tick/gF18 駆動）から forward 再シミュレーション | 不要 |
| rollback harness | save@T→restore→同一入力再実行→判定（byte-identical／連言発火率 ≤1%） | 不要 |
| 漏れ検出・安全網 | semantic hash ∥ full checksum 並行照合＋周期 full snapshot（N≥300・D3 推奨）＋連言トリガー fallback | 不要 |
| env ゲート | `PS2X_SEMANTIC_STATE`（2026-12-18 既定 ON・`=0`＝旧形式）等 | 不要 |
| 旧/新形式切替 | env `PS2X_SEMANTIC_STATE`（2026-12-18 既定＝新形式・`=0`＝旧形式）・セッション開始時解決・save/load dispatch（§6） | 不要 |

**現状の期待: ゲストコード改変＝0。全変更はホスト側（runner／ps2xRuntime）に収まる。**

## 2. ホスト側（runner）変更

### 2.1 capture（計装→量産化）

- 既存: `PS2X_SEMANTIC_EVIDENCE` 証拠計装（main.cpp ev block・バッファ化済・env 既定 OFF）— 証拠 run 専用であり量産 capture ではない。
- 量産 capture: full-slot 11seg/16,947B（semantic task 項目2 第四批具体化＋`semantic_capture_validator.py` segment manifest・restore 順序依存 slotptr<band<record・hash 入力=capture 範囲・bone/secondary ページを hash に含めない）。
- per-frame semantic hash（full-slot concat・16,929B unique）＋ full checksum（32MB rdram）並行照合＝漏れ検出器（連言: full crc 変化 ∧ semantic hash 不変 → uncaptured 変化の検出）。

### 2.2 restore

- 依存順書戻し: slotptr→band 0x2020×2→timer→record（structures-first・validator manifest `depends_on`／`contained_in` 準拠・health/p64 は band 内）。
- restore fidelity 判定: restore 後 semantic hash' == snapshot hash（rollback test 判定 (c)）。

### 2.3 再導出パイプライン（scheme (b) 核心）

- 入力: action id（rec+0x12・u16）＋静的 table（action table=`*(type_sub+0x40+action*4)`・bounds 231(P1)/243(P2)・mapping:876）＋capture 済み entity 状態（tick/gF18 等）。
- 出力: guest slot 書込（＋0x68 state base 4B＋entry content・＋0x70 は 0B 再導出可）。
- 証拠: E4 SUCCESS × 6 run（tsig 一定 `0xf74a92d4`＋54 群 ssig stable・coverage 第一批）→ 導出関数＝static template＋action id で再現可能（対戦到達可能部分集合で確認・全面は条件 1）。
- bone/secondary: capture 済み entity 状態から forward 再シミュレーションで再導出（第五批 prior favourable: gF18/tick static で bone 変化 0/253）— **確定は rollback test（条件 2）**。

### 2.4 rollback harness（bone 再導出 rollback test・条件 2）

- 手順: frame T で full-slot capture 書戻し→同一入力列で k frame forward 再シミュレート（決定論 scheduler・同一 exe/recipe）→T+k の bone ページ＋full crc'＋semantic hash' を実 T+k スナップショットと判定。
- 事前固定基準（第五批・変更しない）: bone ページ byte-identical（per player・per class・16+ frame 全件）／full crc'==実 full crc／semantic hash'==snapshot hash／漏れ連言発火率 ≤1%（>1% → uncaptured driver → bone capture 追加 or full-snapshot fallback・いずれかの実装時判断）。
- 詳細設計: semantic task file「bone/secondary 再導出 rollback test 設計」 subsection。

### 2.5 env ゲートと既定

- `PS2X_SEMANTIC_STATE` 既定 ON（semantic 新形式・2026-12-18 既定化・ユーザー決定）。`=0`＝旧形式（inert＝既存挙動不変・判定 exe/録画影響なし）。
- mode 候補（実装時確定）: observe（capture＋hash のみ・restore/derive  なし）／derive（再導出有効・rollback 経路込み）。
- **既定化決定（ユーザー決定 2026-12-18）**: semantic 新形式を既定（ON）・旧形式へは `PS2X_SEMANTIC_STATE=0` で即時戻し可。切替はセッション構築時一度のみ解決（hot path per-frame overhead なし・ユーザー条件2 維持）。回帰検証済み（`semev_defaultreg`・2026-12-18・.114 build manifest `29d943ba2ecfdf23`・vendor `b446f36`）: Mode A 既定 ON faithful（fidelity=1/leakConj=0/invalid=0）／Mode B `=0` 旧形式 clean・semantic 非存在／ON vs OFF state hash **DETERMINISTIC**（両 seat・85 vblank 100..8500・全30 field 一致＝既定反転はゲーム状態不変）／性能 step ~8ms/frame・semantic load avg ~9.0ms/max 13.7ms（汚染級 651/1901ms でない・flush 修正実効）・stall なし。詳細: decision「既定化決定」節＋task file 回帰結果節。

### 2.6 周期 full snapshot 安全網

- D3 推奨（11e・decision 待ち）: sparse periodic N≥300＋漏れトリガー（amortized ~0.011 ms/F・0.12 ms/F budget 比無視可）＝hash collision 失敗への二重安全網。N 最終値は実装 parameter（制約 amortized ≤~0.01-0.02 ms/F → N≥300）。

## 3. ゲストコード改変（期待:  none・必要時パッチ追跡）

**現状の期待: ゲストコード改変は不要。** capture/restore/再導出はすべてホスト側での guest メモリ読書込であり、guest は派生値を意識しない（ホストが slot を直接書き・guest は次の自然な読取点で消費）。

ゲスト改変が必要になりうるケース（実装時遭遇ならパッチとして追跡）:

- (i) guest が派生値を独自に再書込し host 導出値を上書きする場合（競合）→ guest 側書込抑制または host 側書込タイミング調整が必要。
- (ii) 派生値が guest の次の自然読取点より早く消費必要がある場合 → 注入点が必要。
- (iii) 再導出が guest 内部計算を要求する場合 — **(b) の前提は host 側再計算なので発生しないはず**（発生すれば (b) 前提の再検討＝条件 1/2 失敗扱い・(a) fallback）。

**パッチ追跡テンプレート（ゲスト改変 1 件につき 1 行・実装時に埋める）**:

| patch ID | 理由（(i)-(iii) いずれか） | 差分（file/function/行・パッチファイル保全先） | 決定論影響（state hash 期待＋ゲート必須） | 切り戻し手順（env OFF／patch revert／vendor checkout） | env ゲート（既定 OFF） | 検証（ゲート run＋受入基準） |
|---|---|---|---|---|---|---|
| （該当なし・0 件） | — | — | — | — | — | — |

**現行パッチ数: 0。**

## 4. 決定論影響とゲート

- 変更ごと: `tools/analysis/r011_state_hash_compare.py` ON/OFF 比較（DETERMINISTIC = `fields_first_diff={}`）— 不一致変更は採用しない。
- 第一批の証拠: 既存計装 ON/OFF 5/5 DETERMINISTIC（C1-C5・全 30 field 一致）→ 証拠経路の nonimpedance 確認済。
- 量産 capture/restore/derive は変更ごとに同ゲート通過が採用条件（受入条件 (a) 決定論・item2 full-slot 仕様）。

## 5. 実装ゲート

- **実装着手承認済（ユーザー指示 2026-12-18）** — 条件: (1) 旧/新形式切替（env/設定・既定＝旧形式・新形式は env OFF 既定・既定化は別判断・タグ `checkpoint/old-format-ggpo-20261218`＝旧形式保持点・§6）(2) 切替機構／旧経路保持が新旧いずれの実行でも余分な per-frame overhead を持ち込まない（分岐は起動時／セッション開始時確定・hot path なし・§7 A/B 判定基準 **実装前に事前固定済**）(3) rollback test を実装とセットで実施（§8・第五批 事前固定基準）＋採用確定条件の充足判定更新。
- ゲストコード改変は 0 件見込みを維持（ユーザー条件・§3）。必要化した場合は理由・差分・決定論影響・切り戻し・env ゲートを明示してから進める。
- 決定論ゲート（ON/OFF state-hash 一致等）を各段階で確認（§4）。
- 採用確定への残条件: 条件1 全面 static 確認（**static 側（全 id 側）は充足済** — 全 231/243 id entry 有効＋frame 間不変＋4 run 横断 byte-identical＋rec+0x70 直接照合全 MATCH＋.114 cross-host IDENTICAL・semantic task 検証準備節参照。runtime 側 class coverage＝P1 13.0%/P2 13.2%・scope 裁定 確定 2026-12-18 ユーザー決定＝条件1 確定（対戦到達可能 class 全称＋全 id 静的補完・採用確定条件 1＋2 両方充足・decision「条件1 scope 裁定の確定」節参照））＋条件2 rollback test（**充足** — 2026-12-18 実施・verdict=PASS・全項目一致（restoreOk/fidelityOk/resimOk/boneMatch/crcMatch/semMatch=1・conjRate=0 ≤1% 基準・refSem==resimSem・refCrc==resimCrc）・harness §8（nested 89bc332・env `PS2X_SEMANTIC_ROLLBACK_TEST` 既定 OFF・T=7100 K=16）・詳細: semantic task 検証結果節参照。A/B 測定も完了: C-b/c/d/e PASS（B-old 非劣化）／C-a FAIL（guest inertness 実証・sched 相違＝host 側 sampling 構成要素・ゲート修正は判断待ち）／C-f contaminated（観測ログ stall・fix 判断待ち））。
- 現状態: **実装＋検証完了**（design §7 C-a〜C-f 全 PASS・rollback test PASS・既定＝新形式）。【stale 訂正 2026-12-20: 旧「コード変更は未着手」は superseded】。

## 6. 旧/新形式切替機構（実装設計・ユーザー承認 2026-12-18・条件1）

**env**: `PS2X_SEMANTIC_STATE` — unset/empty＝**semantic（新形式・2026-12-18 既定）**／`0`＝**旧形式（即時戻し）**。既定化＝ユーザー決定 2026-12-18（ON 既定・`=0` で旧形式へ即時戻し・セッション構築時一度のみ解決＝hot path per-frame overhead なし・回帰検証済み ON vs OFF state hash DETERMINISTIC・vendor commit `b446f36`・詳細 §2.5）。

**解決点（起動時／セッション開始時確定）**: `Ps2GgpoSession` コンストラクタ（`ggpo_session.cpp:404`）で env を一度だけ読取 → bool メンバ `_semanticMode` にキャッシュ。per-call getenv なし・**frame loop / step path（hot path）に切替判定を置かない**（ユーザー条件2）。

**dispatch**: `onSaveGameState`／`onLoadGameState` 入口で `_semanticMode`（cached bool・predictable branch 1）により旧経路／新経路へ分岐。save/load は操作自体であり追加チェックではない。`ggpoSession_saveState/loadState` free 関数（:310/:317）と GGPO callback 登録（:395-396）は変更しない。

**mode=old（`PS2X_SEMANTIC_STATE=0`・2026-12-18 以降は非既定）**: 既存経路を **byte-identical** に維持 — ring slot／base-delta chain／checksum defer／timing stats（`ggpo_session.cpp:1040-1369`）は変更なし、semantic 構造は確保しない、semantic code は触らない。**inertness 証明＝§7 C-a（B-old vs A state hash DETERMINISTIC）**。

**mode=semantic（新形式）**: 新 save/load 実装 — full-slot capture（11seg/16,947B・§2.1）を主保存＋semantic hash ∥ full checksum 並行照合（漏れ検出器）＋周期 full snapshot 安全網（N≥300・§2.6）＋連言トリガー fallback。restore＝依存順書戻し（§2.2）＋再導出（§2.3）。実装モジュール: 新規 `runner/semantic_state.h/cpp`（capture/restore/hash/再導出）＋semantic ring slot variant（ring 64 × 16,947B ≈ 1MB＋full snapshot 1-2 × 32MB vs 現行 64 × 32MB ≈ 2GB → **メモリ削減が新形式の目的**）。

**旧形式保持点**: タグ `checkpoint/old-format-ggpo-20261218`（タグオブジェクト `5d69c48`・commit `c64e205`・origin push 確認済 2026-12-18）＝semantic 実装導入前の旧形式状態。切り戻し＝タグ復元（または env 既定旧形式＝既存経路無変更）。**タグの指すコミットは変更しない**。

## 7. 効率 A/B 判定基準（実装前 事前固定・ユーザー条件2）

**目的**: 切替機構＋旧経路保持が、新形式・旧形式いずれの実行時にも余分な per-frame overhead を持ち込まないことの証明。

**比較 arm**:
- **A（baseline・旧形式単独）**: semantic code を含まない release LTCG build。統制比較のため**現行 vendor ツリー（`3de11b3`）ベースの再 build を既定とする**（B との差分＝semantic code の有無のみ）。既存判定 exe の sidecar manifest（`build-manifests/`）が同一 vendor base を示す場合はそれを使用可（build 0・確認必須）。
- **B（切替機構込み・mode=old）**: semantic code 入り新 build・**既定 env**（`PS2X_SEMANTIC_STATE` unset）で実行。
- **C（切替機構込み・新形式 reference）**: 同一 B build・`PS2X_SEMANTIC_STATE=1`。新形式特性の reference（pass/fail なし）。

**build**: すべて release LTCG（**dev exe は性能比較禁止**・2026-12-01 rule）。B/C は同一 build（env 切替）。D1 判定（release ツリー増分上書き vs 別出力・11e）が前提 — D1(a) なら build 前 exe copy backup。

**測定チャネル（既存）**: `[ggpo:timing]` summary（`printTimingSummary` `ggpo_session.cpp:1473-1499`: save/saveState/checksum/load/step の n/min/avg/max us）＋ demo host_avg（run log）＋ プロセス peak working set（peakWS・run 中 host 側 sampling）。

**プロトコル**: battle 窓＝asset 4400 vs2p・target 22000・loopback 2seat（post-c1 §2.0 protocol）．**.104 のみ**（性能判定・AGENTS 並行使用方針）．各 arm ≥2 サンプル．録画プロセス非接触・判定 exe 非上書き。

**基準（事前固定・結果を見てから動かさない）**:
- **C-a inertness（correctness gate・最重要）**: B-old vs A の state hash **DETERMINISTIC（guest 可視フィールド）** — `r011_state_hash_compare.py --exclude sched`・`fields_first_diff={}`（sched 除外）・同一入力同一設定 → 切替機構＋旧経路保持が inert。不一致 → timing を問わず **FAIL**（旧経路への漏えい）。
  - **sched 除外＋根拠（2026-12-18 修正・ユーザー承認）**: top-level `sched`（fp.schedHash・`EeScheduler.cpp:1175-1233`）は **host 側 scheduler の過渡 fingerprint** で **save/restore 対象でない** — semantic capture＝11 guest RDRAM segment のみ（`semantic_state.h:48-73`・slotptr/timer/health/record/bone/slotBase/p64/typeTable・16,947B）、host scheduler 状態（m_threads/m_semaphores/m_readyQueues 等）は capture 対象外・`fp.schedHash` は emission 専用（`:4037`）で save/restore consumer ゼロ。A vs B の相違＝**per-exe 決定論的 stage/state ずれ** — A_s1==A_s2・B_s1==B_s2（arm 内 2 サンプル完全一致）→ wall-clock noise でない・「race」（非決定論を示唆）でもなく決定論的サンプリング点 stage ずれ、本命仮説 m_currentThreadId（サンプル時点の host current マーク・guest 不可視）。**behaviorally inert の証拠（guest 可視フィールド全項目 IDENTICAL）**: vblank=100 A_s1 vs B_s1 — eeCycle=491529900・heapEnd=0x1fcb180・ram=0x3a1f300ee7ee1cc0・ctx=0x7d2dca8fd0b1c27a・rng=0x89cd31291d2aefa4 全一致・**state-parts 行 byte-identical**（parts_cpu/gpr128/cop0/cop1/cop2/vu0/delay/sched/ready/pending/alarm/deadline/save/tctx/sextra/saveIopGs/saveMemRegs/saveVuCode/saveHeap/saveTr/saveSub/rng/ram 全一致）・対戦進行一致・rollback resim（bone/crc/sem）一致。よって inertness 判定は **guest 可視フィールド＋parts_* に限定**、top-level `sched` を除外。parts_* はゲートに保持（一致済・guest CPU 状態の coverage＋安全余白）; 将来 parts_sched/parts_sextra 等に同種の artifact が出れば根拠付きで追加除外。
- **C-b step**: B-old − A の step avg Δ ≤ **+0.05 ms/F PASS**／≤ +0.19（step budget 3%・runbook §2.5 先例）上限帯／> +0.19 **FAIL**。host_avg Δ も同帯域。
- **C-c save**: B-old − A の saveState avg Δ ≤ +0.05 ms PASS／≤ +0.10 上限／> +0.10 FAIL。
- **C-d load**: B-old − A の load avg Δ ≤ +0.05 ms PASS／≤ +0.10 上限／> +0.10 FAIL。
- **C-e メモリ**: B-old − A の peakWS Δ ≤ **+10 MB PASS**／≤ +30 MB 上限／> +30 MB **FAIL**（mode=old は semantic 構造を確保しないため Δ≈0 期待）。
- **C-f 新形式 reference（pass/fail なし）**: C（mode=semantic）の save/load/step/メモリを報告 — 期待: save/load 大幅減（KB級 capture・目的）／step 不変／メモリ減（semantic ring＋full snapshot 安全網）。
- **FAIL 時処理（ユーザー条件）**: 基準超過 → **原因＋対策案を報告・既定化しない**。上限帯は追加サンプル（≥2）再測定後に判定。

**閾値の根拠**: runbook §2.5 事前固定先例（overhead ≤3% of step ≤0.19 ms/F・目標 ≤1%）＋ noise band 0.68 ms/F（perf-candidates-beyond-c1）＋ C1 性能 A/B wall variance ±0.16 ms/F。絶対値 0.05/0.10 ms は step 6.25 ms の ~1%／save ~3.5 ms の ~1.4% 規模。

## 8. rollback test harness（条件2・bone 再導出・実装とセット実施）

**基準（第五批 事前固定・変更なし）**: bone ページ（0x01E76000-0x01E76FFF ×2P）**byte-identical**＋full crc 一致＋semantic hash 一致＋漏れ連言発火率 **≤1%**・必要 frame ≈16 以上（全 action/位相クラス × 2P・k=1＋transition）。

**harness 設計（localplay self-contained・GGPO 不要）**: env `PS2X_SEMANTIC_ROLLBACK_TEST=1`（既定 OFF）＋テスト入力シナリオ:
1. frame T: semantic capture（full-slot 11seg）→ test buffer 保存。
2. T+k まで継続 → 参照 dump: bone ページ ×2P＋full crc＋semantic hash（実 T+k）。
3. semantic state を T へ restore（依存順 §2.2）→ 同一入力で T..T+k 再実行（決定論 scheduler・同一 exe）。
4. 再シム T+k の bone/crc/hash を参照と判定: (a) bone byte-identical?（per player・per class）(b) full crc 一致? (c) semantic hash 一致（restore fidelity）? (d) 連言発火率（再シム窓）。
5. `[semantic:rollback]` 行出力（per class/frame/verdict）→ 判定＝第五批基準。
- 参照集合: 既存 23 sparse dump（v5）＋harness 参照 dump（密/連続望ましい）。クラス: idle/walk/jump-prep/airborne/apex/descent/landing/hit-onset/hit-recovery＋第二批新クラス（boost id 30／knockdown 連鎖 71-77-79-94/96／コマンド id 156/158/161/162）。
- 乖離時 fallback 分岐: 発火率 >1% または bone 不一致 → bone/secondary capture 追加（dynamic 413B／ページ 4KB）or full-snapshot fallback 許容 — いずれも実装時判断（ここでは決定しない）。

## 関連

- `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`（本命採用決定・条件・タグ記録）
- `docs/ai/tasks/2026-12-17-semantic-state-extraction-probe.md`（検証準備節・rollback test 設計・第一批 coverage run 結果）
- `docs/ai/reference/semantic-evidence-probe-runbook.md` §1.7（全面 static 確認設計＋判定基準 事前固定）
- `docs/ai/reference/semantic-state-mapping.md`（field 機構・action space bounds・補足 14x/14y）
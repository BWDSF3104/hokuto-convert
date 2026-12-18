# jump-in 調査用 自動操作システム設計（2026-12-08）

**Status**: 設計のみ・未実装（実装は設計確定後のユーザー指示で判断）
**Date**: 2026-12-08
**Scope**: タイトル画面→キャラ選択→対戦→アーケード進行までゲームを自動で進行させ、jump-in 調査（missing-target / wall 探索）を前進させるための自動操作システムの設計。入力スタックの本格移植（Fixer SIO2 / DualShock2 full stack）は始めない。
**関連**: `decisions/2026-12-03-crash-auto-input-scenario-stages.md`（Stage 0-3 入力検証）／`decisions/2026-12-03-input-b1-experiment-design.md`／`reference/r004-jump-in-gap-loop.md`（jump-in 単点サイクル）／`tasks/2026-12-04-crash-auto-input-scenario.md`／`tasks/2026-12-04-input-line-controller-114.md`

---

## 1. 目的とスコープ

### 目的

- jump-in 調査は、ゲームを進行させて**新しい jump target（missing-target / wall）に到達させる**必要がある。現行の自動実行はタイトル放置／アトラクト観察中心で、到達範囲が限られ調査が進まない。
- 本設計は、ゲームを自動で進行させ（タイトル→メニュー→キャラ選択→対戦／アーケード）、その過程で発生する wall を clean に記録・報告し、jump-in candidate loop へ供給する仕組みを設計する。

### スコープ（含む）

- ゲーム状態の検出、状態に応じた入力シーケンス生成、既存 auto-input 基盤の活用・拡張、jump-in 調査との連携、対戦／アーケードの扱い、停止条件。
- 設計のみ。実装は本設計確定後のユーザー指示で判断する。改善案は記録だけを行い、実装しない。

### スコープ（含まない／境界）

- 入力スタックの本格移植（Fixer SIO2 / DualShock2 full stack）は始めない。
- IOP DMA ch11/ch12、padman / xpadman load 実装へ拡大しない。
- 初期化順序の変更、症状回避だけの修正、heap 容量の根拠なき増量、DMA / runtime の大規模改修は禁止（AGENTS.md 禁止事項）。自動操作は **additive・env ゲート付き** の範囲に収める。
- 主線 jump-in cycle 中に vendor / generated を同時に変更しない。
- PCSX2 での手動プレイテストは自律的に不能 → 状態検出は**自動化可能**（log / RAM / frame 差分ベース）でなければならない。

### 前提条件（実装・運用の先后関係）

- 自動操作で長時間 run を回すには、runner が安定している必要がある。現行の最優先 blocker は EDEADLK stall（KI-20261208-37・par4 診断計装で throw 点 / block 点を確定中）。**stall の root cause が解消し runner が安定するまで、自動操作の実装・長時間 run は進めない**（本設計は設計のみで先行記録する）。

---

## 2. 背景と前提（確定事実）

以下は確認済みの事実。設計はこれ之上に構築する。

### 入力経路（確定）

- host 入力 → `PSPadBackend::readState(port, slot, ...)` → `PS2IopHostAdapter::readPadState` → `IopDualShock2::pollData`（`iop_sio2.cpp`）→ reply 保護 → guest `sio2man` → `ds2u` → `dbcman` → DMA で EE `0x360980` へ配送。
- 入力線タスク（`tasks/2026-12-04-input-line-controller-114.md`）で配送トリガの欠如（per-frame IOP→EE push 非発火）が module 規模問題として確定済み。jump-in 3 件（`0x1e0ea0` / `0x1e0ea0` 系統・`0x1e0e90` / `0x1e0e80`）と reply 保護で run 60000 vblank 完走・missing-target ゼロ・対戦画面反応確認済み。

### キーマッピング（確定・`ps2_pad.cpp`）

- `Enter` = `PAD_START`、`Tab` = `PAD_SELECT`、`W/A/S/D` または矢印 = 方向キー。
- `Z/X/C/V` = Square/Cross/Circle/Triangle、`Q/E`・`Shift` = L1/R1/L2/R2。
- コントローラマップ: `runtime/ps2_controller_map.h`（`hokuto_input::ControllerMap` / `EffectiveControllerMap()`・構築時に一度ロード）。

### scenario provider（確定・`ps2_pad.cpp:128-250, 284-353`）

- env `PS2X_INPUT_SCENARIO="<start_vblank>:<BUTTON>:<duration>|..."` + `PS2X_INPUT_SCENARIO_TIMING=vblank` で有効化。
- 形式 `<start_vblank>:<button>:<duration_vblank>`・区切り `|`・vblank 基準でタイミング固定（決定論再現向き）。
- **制限（確定）**: scenario は**単一マスク**（`m_scenarioMask`・port によらず `readState` 全ポートへ同一 `btns` を返す・`:320-325`）。→ **versus の P1/P2 独立入力は現状未対応**。
- HID 経路（`:326-353`）は port 対応（`readController(port, ...)`）。P2 に物理コントローラ非接続時は `disconnected` を返し P1→P2 mirror を回避（`:344-352`）。
- 診断: `PS2X_PAD_FORCE_KEYBOARD=1` / `PS2X_PAD_READ_DIAG=1` で `[padread] btns` 変化を観測。scenario 変化は `[input-scenario] status=change vblank=... old_mask=... new_mask=... buttons=...`（上限 4096 件）。

### ゲーム状態検出（確定：未実装）

- runtime 内に状態検出（scene / game_state 構造）は**存在しない**（grep で確認）。項目2は新規設計。
- 既知の wall / scene 候補: scene handler table `0x2F9140`（未登録入口あり・backlog）。現行 wall: `0x1fb510` / `0x1fcee0` / `0x1e15a0` 系統、`0x1e1a70` は再投入禁止（KI-20261204-25）。

### 検証基盤（確定）

- 決定論比較: `tools/analysis/r011_state_hash_compare.py`（state hash・first diff）。
- jump-in wall 記録: `[guest-branch:missing-target]` ログ、`tools/r004/r004_harvest_run_targets.py`（harvest）、`tools/r004/audit_register_symbols.py`（audit）、`tools/r004/pipeline/r004_apply_dispatch_entries_v2.py`（apply）。
- stall 検出: R013（`PS2X_R013_STALL_DUMP` 等・dump Capture）。runner: `tools/analysis/r004/unified_line_run.ps1`。

---

## 3. 項目1：自動操作の全体像

### ゴール

タイトル画面→キャラクター選択→対戦（versus）→アーケードモード進行まで、ゲームを自動で進行させる。進行中に発生する wall（missing-target / stall / error）を clean に記録し、jump-in 調査へ供給する。

### 提案アーキテクチャ：状態機械駆動の自動操作層

```
[状態検出器] → [状態機械コントローラ] → [入力シーケンス生成] → [scenario provider（拡張）] → guest
      ↑                                                                              |
      └────────────────── frame.png / RAM / log による状態確認 ←───────────────────┘
                                      |
                          [停止条件判定] → dump / wall 記録 → jump-in 調査へ
```

1. **状態検出器**（項目2）: 現在のゲーム状態（タイトル／メニュー／キャラ選択／対戦中／アーケード進行中／エンディング等）を推定する。
2. **状態機械コントローラ**（項目3）: （現在状態・ゴール）から次の入力アクションを決定する。例: タイトル→START、キャラ選択→移動＋確定。
3. **入力シーケンス生成**（項目3）: 決定した入力を vblank 基準の scenario 形式（ボタン・開始 vblank・継続）へ変換する。
4. **scenario provider（拡張）**（項目4・6）: 既存 provider を入力配送手段として再利用。versus は per-port マスクへ拡張。
5. **停止条件判定**（項目7）: wall / stall / error / 目標 vblank / 状態遷移タイムアウトで停止し、dump と wall 記録を生成する。

### 動作モード（提案）

- **固定シナリオモード（決定論・再現向き）**: 状態パスごとに事前計算した入力スクリプトを投入。state hash 比較が可能。再現・デバッグの主流手段。
- **適応モード（状態ゲート・頑健向き）**: コントローラが検出状態を読み、状態一致時のみ次入力を送る。未知のパス・分岐に頑健。
- **推奨**: ハイブリッド。適応モードを基本にしつつ、vblank タイミングは決定論的に固定。再現が必要な区間は固定シナリオに落とす。

### 実装形態（提案・additive）

- 適応モードは、host loop（または制御スレッド）が状態検出器を読み、検出状態に基づき pad backend へ目的マスクを描き込む仕組み。既存の静的 env pattern（`PS2X_INPUT_SCENARIO`）を上書きする **env ゲート付き新経路**（例: `PS2X_AUTO_OP=1`）として追加。
- マスク更新は既存の vblank アンカー時点（`updateScenario` が `m_currentVblank` を使うのと同じ点）で行い、タイミングを決定論的に保つ。
- 既存の静的 scenario provider はそのまま残す（後方互換・Stage 0 検証用）。

---

## 4. 項目2：ゲーム状態の検出

### 課題

タイトル／キャラ選択／対戦中／アーケード進行中／エンディング等の現在状態を、**人手なしで**判定する。PCSX2 手動プレイテストは自律的に不能なため、log / RAM / frame 差分による自動判定が必須。

### 提案：階層的検出（優先度順）

**一次（特定できれば最優先）: guest RAM の scene / mode 変数**

- 本作（北斗の拳 PS2）は RAM 内にシーン／モード enum を持つ可能性が高い（例: タイトル=0・メニュー=1・キャラ選択=2・versus=3・アーケード=4 等）。
- 特定手法:
  - **runtime RAM diff**: 無入力 run で各 vblank の RAM を dump・diff し、状態ごとに安定する変数を探索。
  - **Ghidra**: scene 変数への書き込み元・scene handler table `0x2F9140`（未登録入口あり）を逆アセンブルして状態遷移構造を把握。
  - **frame.png との照合**: title / menu / char-select の各画面と RAM 値を対応付け。
- 変数が特定できれば、状態検出は RAM 読取り 1 点に縮約し、最も低コストかつ決定論的になる。

**フォールバック（clean な RAM マーカが無い場合）: ヒューリスティック合成**

- vblank 進行 + dma / gif / vif カウンタ（状態ごとに特徴的な値・増加パターン）。
- 特定 guest 関数の呼び出しシグネチャ（scene handler dispatch 等）。
- frame.png のピクセル差分（title / menu / char-select / fight の参照画面との比較）。参照画面の取得は自動 baseline run または手動キャプチャ。

### 検証要件（提案）

- 状態検出は **frame.png（ground truth）と必ずクロスチェック**する。検出状態と実画面の一致検証ステップを設計に組み込む（例: 状態遷移時に frame.png を保存し、検出状態と突合）。
- 状態遷移の判定は 2 run 以上の再現を確認してから次段へ進む（Stage 0-3 設計の「遷移確認后方可り」と整合）。

### 未確定（要調査）

- scene / mode 変数の**実アドレスとエンコーディング**は未確定。上記の特定手法で確定させる（§10）。
- 状態分類の閾値（カウンタ／RAM のどの値で title か menu かを切り分けるか）は未確定。baseline run のプロファイリングで決める。

---

## 5. 項目3：入力シーケンス

### 課題

各状態で必要な入力（ボタン押下・方向入力・タイミング）をどう生成するか。

### 提案：状態別入力スクリプトの合成

- 状態ごとに**入力スクリプト**（ボタン + 開始 vblank + 継続 vblank）を定義し、full-operation シナリオへ合成する。
- タイミングは **vblank 基準で固定**（`PS2X_INPUT_SCENARIO_TIMING=vblank`・決定論比較が成立する形）。
- 入力セットは確定済みのボタン群（START / SELECT / 方向 / face / shoulder）を使用。

### 状態別の入力方針（暫定・要画面確認）

| 状態 | 入力方針 | 備考 |
|---|---|---|
| タイトル | `START` 短く複数回 | アトラクト／デモから menu へ（Stage 1） |
| メニュー | `START` / `SELECT` で entry、方向で移動 | **確定（2026-12-08）**: 確定ボタンは 〇（Circle）または START |
| キャラ選択 | 方向で選択肢移動 + **〇（Circle）または START で確定** | Stage 2・確定ボタンは確定済み（2026-12-08）。移動方向／ステップ数は観測実測待ち |
| 対戦中 | 移動 + 攻撃 + guard 候補 | Stage 3・基本入力 |
| アーケード進行 | ステージ間Transition 待ち + 戦闘入力 | 構造は未確定（§10） |

- 具体的な vblank 窓は、無入力 baseline run で各状態が安定する区間を観測してから決める（Stage 0-3 設計の方針）。
- 未確定入力による誤選択を失敗と誤認しないよう、各入力窓に「期待画面状態」を添える。

### 固定 vs 適応（提案）

- **固定シナリオ**: 事前計算スクリプト。再現・state hash 比較向き。
- **適応（状態ゲート）**: 検出状態に基づきコントローラが入力を発行。未知の分岐に頑健。vblank タイミングは決定論的に固定したまま。
- 推奨は §3 のハイブリッド。

### 残りの入力詳細の決定方法（観測実測・2026-12-08 確定）

確定ボタン（〇／START）を除く残りの入力詳細は、**観測 run ＋ frame.png による実測**で決める。**前提訂正（2026-12-08）**: 観測 run は短 run（メニュー／キャラ選択／vblank 窓の観測）であり長時間 run ではない。ストールは確率的で短 run は完走率が高いため、ストール解消前でも実施できる（§1 の「stall 解消まで観測 run は進めない」は長時間の自動操作 run に対する前提のみ）。ストールした場合は再投入する。

| # | 決定すべき詳細 | 決定方法 |
|---|---|---|
| 1 | **方向入力と移動量**（メニュー項目の移動・キャラ選択の移動に必要な方向とステップ数） | 無入力 baseline run＋方向入力 run で、frame.png のカーソル移動を観測して決める |
| 2 | **vblank 窓**（各入力の開始 vblank・継続 vblank） | 無入力 baseline run で各状態が安定する区間を観測して決める |
| 3 | **versus モードの P1／P2 入力** | P2 を駆動した観測 run で、versus 入力が反映されるか確認する |
| 4 | **アーケードモードのステージ遷移** | 観測 run＋状態検出器のプロファイリングで決める |

- これらは §10 の未確定事項 #2（vblank 窓）／#3（versus 2 ポート配送）／#4（アーケード構造）／#5（状態分類閾値）の決定手段に対応する。
- 各観測 run は Stage 0-3 設計の slug 分離方針（`main_input_stage*_run`）に従い、log / status / dump dir を docs に記録する。
- 改善案は記録だけを行い、実装しない（設計確定後のユーザー指示で判断）。

### 観測 run 実測結果（2026-12-08・.104 ローカル・修正後 exe）

`scratch/runs/observe_*`（dump + frame.png + tick_ring + all_thread_stacks）。診断計装の dump ハング（StackWalk64/dbghelp）は context-only 版に修正済み（observe_baseline_2 で dump 完走検証）。

| run | 入力 | target | 観測状態（frame.png） |
|---|---|---|---|
| observe_baseline_2 | なし | 5000 | **アトラクト**（キャラ紹介デモ「THOUTHHER」）vblank 0-5014 安定・gameCpuMs 進行（活性実行）・他スレッドは DLL 待ち |
| observe_start_1 | START×27（300 間隔連打） | 8000 | **対戦シーン（KENSHIRO vs RAOH）＋ポーズメニュー**（RETURN/KEY CONFIG/COMMAND LIST/EXIT） |
| observe_charselect_1 | START×3（1500/2500/3500） | 5000 | **キャラ選択/VS 画面**（KENSHIRO・技一覧・"STAGE 1/PLAYER 1/PUSH START"） |
| observe_dir_1 | START×3 + RIGHT@4200 | 5000 | charselect と同一画面・**RIGHT でキャラ変化なし**（背景アニメのみ差） |

**確定した事実**:
- **scenario 入力はゲームに届く**（START が認識され進行・ポーズメニューopen）。
- **START 進行深度**: 約 3 回 → キャラ選択/VS、連打（27）→ 対戦。対戦中の START = ポーズメニュー。
- **vblank 窓（部分）**: アトラクト 0-5014 安定・キャラ選択 ~5000（START 3 回）・対戦 ~8000（連打）。

**未観測（残課題）**:
- **方向移動量**: キャラ選択/VS 画面（KENSHIRO/PUSH START）で RIGHT がキャラを変えない → この画面は非インタラクティブまたは方向/timing 未反映。**インタラクティブメニュー（ポーズメニュー・キャラグリッド）での方向移動は未実測**。
- **〇（Circle）確定**: 未実測（START のみ確認）。
- **versus P1/P2・アーケード構造**: 未観測。

### RAM diff: scene/mode 変数候補（2026-12-08・系統B 状態検出器準備）

既存観測 run の rdram.bin（32MB guest RAM・attract/charselect/charselect+RIGHT/battle の 4 dump）を `docs/ai/tmp/rdram_scene_diff.py`（4KB block diff＋3-way enum 抽出）で比較。同一 scene 安定性は `docs/ai/tmp/rdram_candidate_check.py`（charselect_1 == charselect+RIGHT）で検証。rdram.bin offset == guest address（RAM base 0・32MB）前提・AGENTS.md guest アドレス（allocator 0x3088D0 等）と整合。

**主力候補: `0x30bfc1` stride-0x10 enum（0x30bfc1 / d1 / e1 / f1・4 entry）**
- 値: attract=0 / charselect=1 / charselect+RIGHT=1 / battle=2 → **シーン進行 enum（0=attract・1=charselect・2=battle）の可能性**。
- 同一 scene で安定（charselect_1 == charselect+RIGHT）。検証候補 16/16 が同一 scene 安定。
- stride 0x10（16 byte）× 4 entry が同値 → struct 配列または 4 slot の scene state の可能性。1 点（0x30bfc1）読取りで状態検出に使える見込み。

**他の安定候補**（scene 依存・エンコーディングは各々異なる）:
- `0x30c141` 系（stride 0x10）: 0 / 2 / 2 / 11
- `0x30c22f` 系（stride 0x10）: 0 / 7 / 7 / 3
- `0x2fc11c`: 1 / 6 / 6 / 3・`0x2fc120`: 2 / 7 / 7 / 5
- `0x30892e`（allocator 0x3088D0 近傍）: 13 / 8 / 8 / 1
- `0x367360`（ELF 領域）: 0 / 1 / 1 / 0（battle で 0 へ戻る → charselect 固有 flag の可能性）
- `0x1e500ec`（high RAM）: 0 / 0 / 0 / 1（battle 固有 flag の可能性）

**未確定（要確認）**:
- 試行 scene は 3 種（attract/charselect/battle）のみ。menu / versus P1・P2 / アーケード / エンディング等への拡張で full enum mapping が必要。
- 0x30bfc1 への書き込み元・読取り元の Ghidra 確認（scene state 変数かどうか）未実施。scene handler table `0x2F9140` との対応も未確認。
- frame.png（ground truth）とのクロスチェック未実施。
- 各 dump は scene ごと 1 点（診断 stop 時・vblank が異なる）。同一 scene 2 点（charselect_1 vs dir_1）で安定は確認したが、vblank 横断の安定性は未確認。

---

## 6. 項目4：既存 auto-input との関係

### 既存基盤（活用対象）

- **scenario provider**（`PS2X_INPUT_SCENARIO`・vblank アンカー・単一マスク）: 入力配送手段としてそのまま再利用。
- **pad backend**（port 対応 HID・`PSPadBackend::readState`）: 入力受領の基盤。
- **Stage 0-3 設計**（`decisions/2026-12-03-crash-auto-input-scenario-stages.md`）: 入力検証の基礎（Stage 0 入力受領ゲート→Stage 1 title→menu→Stage 2 キャラ選択→Stage 3 戦闘入力）。案A（host 外部入力）/ 案B（runtime scenario provider）。
- **診断**: `[padread]` / `[input-scenario]` ログ、`PS2X_PAD_FORCE_KEYBOARD` / `PS2X_PAD_READ_DIAG`。

### 拡張関係（提案）

自動操作システムは既存基盤の**上位層**として構築し、入力 plumbing を再実装しない。

1. **入力配送**: 既存 scenario provider を再利用。versus のため per-port マスクへ拡張（項目6）。
2. **状態検出器**: 新規追加（項目2）。既存基盤には状態検出无いため新設。
3. **状態機械コントローラ**: 新規追加（項目1）。検出状態→入力アクションの変換。
4. **停止条件**: 既存 runner の停止機構（`requestStop` / target-vblank / stall dump）を再利用 + 状態遷移タイムアウトを新設（項目7）。
5. **Stage 0-3 との関係**: Stage 0-3 は**入力検証**（入力がゲームに届くか・状態遷移するか）の基盤。自動操作はその上の**操作システム**。Stage 0 の入力受領確認が通らないかぎり自動操作には進まない（Stage 0-3 設計の許可条件を継承）。

### 非重複の原則

- 既存の静的 scenario provider は残す（Stage 0 検証・固定再現用）。自動操作は別 env ゲート（`PS2X_AUTO_OP` 等）で追加し、既存経路を破壊しない。
- 入力変更は単点変更案としてのみ扱う（Stage 0-3 設計の境界を継承）。

---

## 7. 項目5：jump-in 調査との連携

### 課題

自動操作中に新しい missing-target（jump-in 壁）を検出したら、どう記録・報告して jump-in candidate loop へ供給するか。

### 提案：wall の clean 記録と供給

1. **検出**: 自動操作中の missing-target（`[guest-branch:missing-target]`）/ stall（R013）/ error は既存 runner ログで捕捉される。
2. **自動操作の追加記録**: wall 時に以下を記録する。
   - wall PC（missing-target の address）。
   - **wall 発生時のゲーム状態**（状態検出器の出力・title / menu / char-select / versus / arcade 等）。
   - **その wall に到達したいた	input シナリオ**（どの状態・どの入力で到達したか）。
   - run slug / log path / dump dir。
3. **停止と帰属**: 自動操作は**最初の wall で停止**する（wall を超えて進めない）。これにより wall が「その入力パスで到達したもの」だと clean に帰属できる。
4. **供給**: 記録を `tools/r004/r004_harvest_run_targets.py` へ_feedし、candidate loop（`r004-jump-in-gap-loop.md` の単点サイクル）へ渡す。audit（`audit_register_symbols.py`）を経て apply 判断。

### 報告形式（提案）

```
wall_pc=0x......
state=<title|menu|char_select|versus|arcade|...>
scenario=<到達までの入力シナリオ>
vblank=<wall 発生 vblank>
run_slug=<...>
log=<...>  dump=<...>
```

- 状態 + 入力パス + wall PC のセットで報告することで、jump-in 調査は「どの操作でどの wall に到達したか」を再現できる。
- wall が stall（EDEADLK 系統）の場合は KI 記録へ、missing-target の場合は candidate loop へ振り分ける。

### jump-in 欠落系統との接続

- scene handler table `0x2F9140` の未登録入口は jump-in 欠落系統（backlog）と関連。自動操作でアーケード／対戦が進行するほど未踏の scene handler に到達し、新規 missing-target が得られやすなる。
- 既知の再投入禁止候補（`0x1e1a70`・KI-20261204-25）は自動操作のシナリオからも除外する。

---

## 8. 項目6：対戦モードの扱い

### 課題

versus 対戦の自動操作（両キャラクターの操作）と、アーケードモードの自動操作の違い。

### 確定した制限

- 現行 scenario provider は**単一マスク**（全ポート同一 `btns`・`ps2_pad.cpp:320-325`）。→ **versus の P1/P2 独立入力は現状未対応**。
- HID 経路は port 対応だが、P2 に物理コントローラ非接続時は `disconnected`（`:344-352`）。versus で P2 を動かすには scenario または仮想コントローラで P2 を駆動する必要がある。

### versus とアーケードの違い（提案）

| 観点 | versus 対戦 | アーケードモード |
|---|---|---|
| 操作キャラ | P1 + P2（両方） | P1 のみ（P2 は CPU） |
| 入力チャネル | 2 チャネル（P1/P2 独立） | 1 チャネル（P1） |
| 自動操作 | P1 をスクリプト、P2 をスクリプトまたは idle | P1 のみ駆動、CPU が P2 |
| 観測 | 試合結果（勝敗）・両キャラの状態 | ステージ進行・Stage 進行 |
| 拡張要否 | **per-port マスクが必須** | 不要（単一マスクで可） |

### 提案：per-port scenario 拡張（additive・env ゲート）

- scenario を per-port 化: 例 `PS2X_INPUT_SCENARIO_P1` / `PS2X_INPUT_SCENARIO_P2`、または port 前置記法（`P1:10000:START:10|P2:10000:CROSS:10`）。
- `readState(port, ...)` で port に対応するマスクを返すよう拡張。既存の単一マスク経路は後方互換として残す。
- versus 自動操作: P1（スクリプト）+ P2（スクリプトまたは idle）。試合結果（勝敗）は状態／frame で観測。
- アーケード自動操作: P1 のみ駆動。ステージ進行を観測。CPU は P2 を自動制御（game 側）。

### 未確定（要調査）

- **game の versus モードが 2 ポートを読み、runtime が両方を配送するか**は未確定。観測 run（P2 を駆動して versus 入力が反映されるか）で確認が必要。
- 対戦画面の正確な選択ボタン・キャラ確定フローは未確定（Stage 2 の画面確認が必要）。

---

## 9. 項目7：停止条件

### 課題

自動操作を止める条件（missing-target 到達／ストール／エラー／指定 vblank 到達等）。

### 提案：停止条件と対応アクション

| 停止条件 | 検出 | アクション |
|---|---|---|
| **missing-target 到達**（jump-in 壁） | `[guest-branch:missing-target]` | 停止 + dump + wall 記録（§7）→ candidate loop へ |
| **ストール** | R013 stall 検出 | 停止 + dump（既存）→ stall 解析へ |
| **エラー / クラッシュ / 例外** | 例外ログ / 終了コード | 停止 + ログ記録 |
| **指定 vblank 到達** | `PS2X_R013_TARGET_VBLANK` | 停止（clean 終了・既存） |
| **状態遷移タイムアウト**（新設） | 状態が N vblank 不変 | 停止 + stuck 記録（状態検出器の出力付き） |
| **手動中止** | ユーザー指示 | 停止 |

### 設計方針

- 既存の停止機構（`requestStop` / target-vblank / stall dump・`unified_line_run.ps1`）を**再利用**する。
- **状態遷移タイムアウト**を新設: 状態検出器の出力が N vblank 変化しない場合（操作が進まない＝stuck）、停止して記録する。これにより「入力は送っているが状態が進まない」_path_ を clean に検出できる。
- 各停止条件は dump / 記録を伴い、jump-in 調査または stall 解析へ接続する。
- **最初の wall / stall で停止**する原則（§7）: 自動操作は wall を超えて進めず、wall を clean に帰属させる。

### 停止時の記録（提案）

- 停止理由（停止条件の種別）。
- 停止時のゲーム状態（状態検出器の出力）。
- 停止までの入力シナリオ。
- wall PC / stall 情報 / エラー情報。
- run slug / log / dump dir。

---

## 10. 未確定・要調査事項

以下は**未確定**であり、確認済みのように扱わない。各項目に調査手法を添える。

| # | 未確定事項 | 調査手法 |
|---|---|---|
| 1 | guest RAM の scene / mode 変数の実アドレス・エンコーディング | **主力候補検出済み（2026-12-08・§5 RAM diff）**: `0x30bfc1` stride-0x10 enum（0=attract/1=charselect/2=battle・同一 scene 安定・16/16 候補安定・**2026-12-19 訂正: VS 2P 実測は charselect グリッド=0・1=VS intro/staging・正典 semantic-state-mapping.md §scene enum 訂正**）。残: 他 scene（menu/versus/アーケード）への拡張・0x30bfc1 書き込み元の Ghidra 確認・frame.png クロスチェック |
| 2 | メニュー／キャラ選択の **vblank 窓・方向移動量**（確定ボタンは確定済み: 〇（Circle）または START で確定・2026-12-08） | **部分観測済み**（2026-12-08・§5 観測結果）: アトラクト 0-5014 安定・キャラ選択 ~5000（START 3 回）・対戦 ~8000（連打）。**方向移動量未観測**（KENSHIRO/PUSH START 画面で RIGHT 非反映 → インタラクティブメニューでの方向実測が残課題） |
| 3 | game の versus モードが 2 ポートを読み runtime が両方配送するか | P2 を駆動した観測 run（versus 入力の反映確認・§5 決定方法 #3） |
| 4 | アーケードモードのステージ構造（stage 数・遷移条件） | 観測 run + 状態検出器のプロファイリング（§5 決定方法 #4） |
| 5 | 状態分類の閾値（カウンタ／RAM のどの値で状態を切り分けるか） | baseline（無入力）+ 入力 run のカウンタ／RAM プロファイリング（§5 決定方法） |
| 6 | scene handler table `0x2F9140` の未登録入口 | jump-in 欠落系統（backlog）・Ghidra |
| 7 | 自動操作の長時間 run における runner 安定性 | **stall root cause 解消が前提**（KI-20261208-37・par4 診断計装で確定中） |

- 調査で得た先行事例や仕様はプロジェクトの記録置き場（reference / decisions）に残し、同じ検索を繰り返さない。
- 検索しても確定できない場合は「要調査：<問い>」と明記して上げる。

---

## 11. 境界と禁止事項

- **設計のみ**。実装は本設計確定後のユーザー指示で判断する。改善案は記録だけを行い、実装しない。
- 初期化順序の変更・症状回避だけの修正・heap 容量の根拠なき増量・DMA / runtime の大規模改修は**禁止**（AGENTS.md 禁止事項）。自動操作は additive・env ゲート付きの範囲に収める。
- 入力スタックの本格移植（Fixer SIO2 / DualShock2 full stack）は始めない。
- IOP DMA ch11/ch12、padman / xpadman load 実装へ拡大しない。
- main dispatch tree へ一括入力変更を入れない。
- 主線 jump-in cycle 中に vendor / generated を同時に変更しない。
- 入力変更は単点変更案としてのみ扱う。
- Stage 0（入力受領確認ゲート）合格なしでは自動操作の Stage 1 以降を実運用しない（Stage 0-3 設計の許可条件を継承）。
- 既知の再投入禁止候補（`0x1e1a70`・KI-20261204-25）は自動操作シナリオから除外する。
- 自動操作の長時間 run は、runner が安定（stall root cause 解消）した後にのみ実施する。

---

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（該当する場合）
- [ ] 解決した `known-issues/` を `known-issues/archive/` へ（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
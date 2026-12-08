# 自動操作コントローラ設計 v1（系統B・実測3シーン限定）

**Status**: 設計のみ・未実装（実装はユーザーの明示指示が要る — 実装ゲート対象）・2026-12-08 v1 スコープ確定（attract = 観測／無入力・Option A・ユーザー確認）・2026-12-08 v1 確定（closed-loop 決定論豁免・ユーザー決定・v1.1 per-vblank フックは不実施・再現可能な自動操作シナリオが必要になった時に別タスクで検討）
**Date**: 2026-12-08
**Scope**: 設計書（`docs/ai/reference/jump-in-auto-operation-design.md`、以下「設計書」）§3〜§5 の枠内での状態検出駆動・自動操作コントローラ具体設計（v1）。実測観測 run でシーン映射が確定済みの 3 シーン（attract / charselect / battle）に限定する。
**設計書との関係**: 自動操作システム全体の正典設計は設計書。本ファイルはその §3（自動操作の全体像）／§4（状態検出）／§5（入力シーケンス）の範囲を v1 として具象化したものであり、設計書を supersede しない（設計書の broader ゴール — アーケード進行・versus P1/P2・停止条件・jump-in 連携 — は有効のまま）。
**読み方の約束**: 「確定」はコード引用・ドキュメント引用・実測に基づく事実、「推測」は明示した推論、「未計測」は未検証。

---

## 1. 目的とスコープ

### 目的

- guest RAM から現在のゲーム状態（シーン）を検出 → シーン別コントローラ規則を適用 → 入力を出するか観測のみを行う、という状態検出駆動の自動操作コントローラを具体化する。
- v1 は実測でシーン映射が確定済みの 3 シーンに限定し、状態検出＋コントローラ規則＋検証の closed loop を確立することを目標とする。

### スコープ（含む）

- 状態検出層（`0x30bfc1` enum 主力＋補助候補・frame.png クロスチェック）。
- シーン別コントローラ規則（v1）: attract / charselect / battle。
- 遷移とタイミング規則（vblank 窓・guest poll 間隔・duration 指針・窓境界粒度）。
- 実装機構候補と推奨（設計のみ・ゲート対象・ファイル位置付きコード変更項目）。
- 検証計画（シーン別観測 run＋frame.png クロスチェック＋state hash 比較）。

### 非目標（含まない）

- 未計測シーン: ポーズメニュー（独立 scene 値）／インタラクティブメニュー方向入力／versus P1/P2（per-port）／アーケード構造／その他未観測シーン（メモリーカード確認・intro・エンディング等）。
- 実装（コード変更）。本ファイルは設計のみで、実装はユーザーの明示指示が要る（実装開始ゲート・設計書 §11）。
- 入力スタックの本格移植（Fixer SIO2 / DualShock2 full stack）、IOP DMA ch11/ch12・padman / xpadman load 実装への拡大（設計書 §1 継承）。
- 初期化順序の変更・症状回避だけの修正・heap 容量の根拠なき増量・DMA / runtime の大規模改修（AGENTS.md 禁止事項）。

### 前提

- 長時間の自動操作 run の前提条件: runner 安定性（stall root cause KI-20261208-37 の解消・par4 診断計装で検証中）。短 run は stall 時再投入で対応可能（設計書 §5 前提訂正）。
- 入力配送 chain は確立済み（Phase 1・§8 参照）。

---

## 2. 状態検出層

### 2.1 主力: `0x30bfc1` stride-0x10 enum（確定）

- アドレス `0x30bfc1`・stride 0x10（16 byte）× 4 entry（`0x30bfc1` / `0x30bfd1` / `0x30bfe1` / `0x30bff1`）・4 entry 同値（実測確定）。
- 値: attract=0 / charselect=1 / battle=2 → シーン進行 enum（0=attract・1=charselect・2=battle）。
- rdram.bin offset == guest address（RAM base 0・32MB）前提。AGENTS.md の guest アドレス（allocator `0x3088D0` 等）と整合。
- 同一 scene 安定: 検証候補 16/16 が同一 scene 安定（charselect_1 == dir_1 で値一致）。

**v1 検出規則（設計）**: 4 つの stride entry を読み、すべて同値のときにのみ状態确定とする（相互クロスチェック）。1 つでも不一致なら「検出不信頼」として frame.png クロスチェックへフォールバックする。4 entry 同値は実測事実であり、これを整合性チェックに使うのは設計選択（推測）。

### 2.2 補助候補と scene 別実測値（確定・記録 §1.2 値表）

4-dump 順は attract / charselect / charselect+RIGHT / battle。各候補のエンコーディングは異なり、クロスチェックまたは将来の映射材料として用いる。

| アドレス | attract | charselect | charselect+RIGHT | battle | 備考 |
|---|---|---|---|---|---|
| `0x30bfc1` 系（stride 0x10 × 4） | 0 | 1 | 1 | 2 | 主力（§2.1） |
| `0x30c141` 系（stride 0x10） | 0 | 2 | 2 | 11 | |
| `0x30c22f` 系（stride 0x10） | 0 | 7 | 7 | 3 | |
| `0x2fc11c` | 1 | 6 | 6 | 3 | |
| `0x2fc120` | 2 | 7 | 7 | 5 | |
| `0x30892e` | 13 | 8 | 8 | 1 | allocator `0x3088D0` 近傍 |
| `0x367360` | 0 | 1 | 1 | 0 | ELF 領域。battle で 0 へ戻る → charselect 固有 flag の可能性 |
| `0x1e500ec` | 0 | 0 | 0 | 1 | high RAM。battle 固有 flag の可能性 |

- 未確定: `0x30bfc1` の write source / read source（Ghidra 確認未実施）。scene handler table `0x2F9140` との対応も未確認。

### 2.3 frame.png クロスチェック要件（確定・設計書 §4 検証要件 / 記録 §5 手順 4）

- 状態検出は **frame.png（ground truth）と必ずクロスチェック**する。検出状態と実画面の一致検証ステップを設計に組み込む。
- v1 規則: 各シーンの確定（enum 値）は、対応 run の frame.png を local read（vision）で確認して裏付け取る。検出状態と frame が乖離してはならない。

### 2.4 安定性の caveat（確定）

- rdram.bin は run につき 1 回だけ dump される（one-shot ガード・`ps2_runtime.cpp:4190-4198`）。per-vblank 定期 dump は存在しない。
- vblank 横断の安定性は未検証（各 dump は診断 stop 時 1 点）。同一 scene 2 点（charselect_1 vs dir_1）での安定は確認済みだが、vblank を横断しても安定とは限らない。
- ポーズメニューは独立映射されていない: observe_start_1 で `0x30bfc1=2` がポーズメニュー表示中に dump された 1 点 → overlay が値を変えない可能性あり（推測・1 点観測）。v1 ではポーズメニューを battle（enum 2）として扱う（§3.3）。

---

## 3. シーン別コントローラ規則（v1）

実測 3 シーンに限定。入力は確定済みボタン（START）を使用。CIRCLE / 方向キーは除外（below 参照）。

### 3.1 attract（enum 0）

- v1 規則: **観測／無入力**。
- charselect への既知遷移 recipe（実測確定・observe_charselect_1）: START×3 @ vblank 1500 / 2500 / 3500・duration 75。この recipe は固定シナリオ run への参照として記録するものであり、v1 closed-loop の既定アクションではない（attract は既定で観測／無入力）。
- アトラクト序列（observe_circle_1 の新観察）: タイトル ~0-5012 → キャラデモ ~5012-。いずれも enum 0（CIRCLE は両 run で no-op）。

### 3.2 charselect（enum 1）

- v1 規則: **START による進行／確定**。
- 確定: charselect 画面は "PUSH START" 表示。START 連打で対戦への進行（observe_start_1）。観測済み画面での確定／進行入力 = START。
- CIRCLE 除外: タイトル（observe_circle_1）と charselect（observe_circle_select_1）の両方で実測 no-op（frame 不変・RAM 候補 11 オフセットすべて charselect baseline と一致）。設計書 §5 の「〇（Circle）または START で確定」は実測により supersede（記録 §5: CIRCLE は no-op）。
- 方向移動 未計測: observe_dir_1 で RIGHT@4200 duration 150 がキャラを変えない（背景アニメのみ差）。誤画面（非インタラクティブ）か誤タイミングか不明 → v1 では方向入力を組み込まず、デフォルトキャラ KENSHIRO のままとする。

### 3.3 battle（enum 2）

- v1 規則: **観測のみ・記録のみ・操作しない**。
- 理由: 対戦中の入力は未検証。START = ポーズメニュー open が incidental に確認されたのみ（observe_start_1 frame: KENSHIRO vs RAOH＋ポーズメニュー RETURN/KEY CONFIG/COMMAND LIST/EXIT）。ポーズメニューの独立 scene 値は未映射（§2.4）。versus の P1/P2 独立入力は scenario 単一マスク制限により未対応（§8）。
- ポーズメニューの扱い: v1 では battle（enum 2）として扱う（1 点 incidental 観測に基づく・推測）。専用 run は未取得。

### 3.4 未映射シーン

- ポーズメニュー（独立値）／versus P1/P2／アーケード／その他未観測シーン: v1 では操作せず、遭遇時のみ記録する（enum 値と frame を v2 映射の材料として残す）。

---

## 4. 遷移とタイミング

### 4.1 シーン変化検出 → 次アクションの規則（v1 設計）

- 各 vblank サンプル点（§5 Option A のアンカー）で `0x30bfc1` を poll する。値変化（0→1 または 1→2）で次シーンの規則をトリガする。
- v1 のシーン遷移パスは実測確定のものに限る: attract(0) → charselect(1) は START×3 recipe（§3.1）、charselect(1) → battle(2) は START（§3.2）。battle(2) は v1 では終端（観測のみ）。
- 状態遷移の判定は 2 run 以上の再現を確認してから次段へ進む（設計書 §4 検証要件・Stage 0-3「遷移確認后方可り」と整合）。

### 4.2 vblank 窓と粒度（確定＋推測）

- scenario の基準 vblank は `m_currentVblank` で、更新単一箇所が `ps2_runtime.cpp:4728` の R013 サンプルブロック内（host loop の `PS2X_R013_STALL_SAMPLE_TICKS` 回ごと・既定 120）。窓判定は `startVblank <= m_currentVblank < startVblank + durationVblank`（`ps2_pad.cpp:228-229`）。
- 窓は per-vblank 分解能ではなく「サンプリングされた vblank 値」に対して評価される。窓境界の実効粒度 = サンプル間隔。
- サンプル間隔 120 host loop tick は scene 負荷で vblank 換算が変わる（推測・観測 run 実測から）: charselect ~7 vblank（84480 tick / 5010 vblank）・attract ~15・battle ~4（230760 tick / 8008 vblank）。→ 窓開始の設定はこの粒度を考慮する。

### 4.3 guest poll 間隔と duration 指針（確定＋推測）

- 押下の捕捉は guest の poll 頻度が律速: 実測 2003 sio2 poll / 60000 vblank（port0/1 交互）≈ ~30 vblank/poll。
- **duration は poll 間隔（~30 vblank）超を推奨**（推測・実績に基づく指針）。duration 75 の押下窓は捕捉実績あり（mash run で buttons=0xf7ff 検知 532-542 件）。
- duration を poll 間隔未満にした場合の捕捉率は未計測（記録 §6）。v1 は duration ≥ 30（実績のある 75 を推奨）とする。

### 4.4 既知の vblank 窓（部分確定）

- アトラクト: 0-5014 安定（observe_baseline_2）。
- キャラ選択: ~5000（START×3・observe_charselect_1）。
- 対戦: ~8000（連打・observe_start_1）。

---

## 5. 実装機構（設計のみ・ゲート対象）

### 5.1 候補 option

**Option A: runner 側 closed-loop フック（推奨）**

- 機構: 新 env ゲート経路（例 `PS2X_AUTO_OP=1`）を追加。既存の vblank サンプル点（`ps2_runtime.cpp:4725-4728`・`setCurrentVblank` を呼ぶ R013 サンプルブロック）で `m_memory.getRDRAM()` により guest RAM `0x30bfc1` を読み → シーン enum へ映射 → 状態機械規則（§3）を適用 → 目的マスクを `PSPadBackend` へ書き込む（scenario と並列の新マスク注入経路）。
- 利点: 確立済み入力配送 chain（Phase 1）と scenario マスク semantics（active-low・vblank アンカー）を再利用。additive・env ゲート。決定論的 vblank タイミングを保つ → state hash 比較が可能。設計書 §3 の推奨ハイブリッド（適応モードを基本＋vblank タイミング決定論固定）と §3「実装形態」提案（vblank アンカー時点でマスクを描き込む）と整合。
- 欠点/注意: host loop が guest RAM を live 読取りする — 1 byte enum の読み書き同時は実用上問題ないがスレッドセーフティは未検証（推測・caveat）。状態機械ロジックは新規コード。

**Option B: state-triggered scenario 拡張**

- 機構: scenario env 構文を拡張し、RAM 値トリガを許す（固定 vblank ではなく `0x30bfc1 == 1` のような条件で窓が発火）。
- 必要変更: `parseScenario()`（`ps2_pad.cpp:146-216`）の構文拡張、`updateScenario()`（`:223-246`）での RAM アクセス付きトリガ評価、pad backend への RAM 露出（現状 pad backend は RAM アクセスを持たない）ための新 interface。
- 利点: 宣言的。既存 scenario ログ／診断に載る。
- 欠点: 新構文＋評価の複雑性。窓配置の決定論が条件付きになる（トリガ発火は guest のペース依存で固定 vblank でない）→ state hash 比較向けの正確なタイミング再現が困難。Option A より侵襲的。→ 必要なら v2 へ延期。

**Option C: 外部 HID コントローラ**

- 機構: 既存 HID 経路（`ps2_pad.cpp:326-353`・port 対応）経由の物理ゲームパッド。
- **自律観測 run には不可**: リアルタイムの人間操作者要る。run は headless／決定論的で、人間の入力タイミングを vblank 窓に対して保証できない。決定論再現要件とも矛盾。手動／live プレイは可能だが自動観測には不向き（設計書 §1: PCSX2 手動プレイテストは自律的に不能）。→ v1 自動操作には不可と明記。

### 5.2 推奨: Option A

理由（要点）:

1. 設計書 §3 の推奨ハイブリッド構成と「実装形態」（env ゲート付き新経路・vblank アンカー時点でマスク描き込み）と整合する。
2. 新規コードが最小: 既存 vblank サンプル点（`ps2_runtime.cpp:4725-4728`）と rdram ポインタ（`m_memory.getRDRAM()`・dump 用途で `:4552-4563` で使用済み）を再利用。状態機械＋マスク注入のみでよい。
3. 決定論性: vblank アンカー タイミングを保つ → state hash 比較（§6）が成立する。
4. Option B のトリガ基準窓は絶対タイミングの決定論を犠牲にし、新構文＋pad backend の RAM アクセスを要する — 侵襲的なので v2 へ延期。
5. Option C は自律 run に不可。

注: 純粋な v1 固定窓再現には既存 `PS2X_INPUT_SCENARIO` env でコード変更ゼロが済む（観測 run がこれ used）。closed-loop フック（Option A）は状態ゲート付き適応操作のための v1 設計対象であり、固定シナリオは検証用のゼロコード baseline として残る（§6）。

### 5.3 必要コード変更（ゲート項目・ファイル位置付き）

実装はユーザーの明示指示が要る（実装ゲート）。以下は Option A のゲート項目（設計のみ）:

- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`（~`:4725-4728`）: サンプル点で RAM enum 読取り（`m_memory.getRDRAM()` 経由の `0x30bfc1`＋stride entry）と状態機械ステップを追加。
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp`（~`:320-353` `readState`）: auto-op マスク source を追加（scenario と並列／上書き）。単一マスク制限は v1 のまま（per-port は v2・§7）。
- rdram 読み取り経路: `m_memory.getRDRAM()` は既存（`ps2_runtime.cpp:4552-4563`）。直接ポインタ読取りで新経路は不要。
- 新 env ゲート（例 `PS2X_AUTO_OP`）: additive。既存 scenario 経路を破壊しない（設計書 §6 非重複の原則）。
- 診断: `[input-scenario]` / `[padread]` と並けて `[auto-op]` ログ（状態・enum 値・適用マスク）を追加（設計提案）。

境界: additive・env ゲート付き。初期化順序の変更・runtime 大規模改修はしない（AGENTS.md 禁止事項・設計書 §11）。

---

## 6. 検証計画

### 6.1 シーン別観測 run

- 正典 runner `tools/analysis/r004/unified_line_run.ps1` を再利用。記録 §3.2 / §4 の既知シナリオ:
  - attract baseline: 無入力・target 5000（observe_baseline_2 形）。
  - charselect: START×3 @1500/2500/3500・duration 75（observe_charselect_1 形）。
  - battle: START 連打（observe_start_1 形・target 8000）。
- 起動後、log 先頭の `[input-scenario] status=parse ... entries=N invalid=0` と `unified_line_run:` ヘッダで条件を確認。`[input-scenario] status=change` 行で注入窓を確認。

### 6.2 frame.png クロスチェック

- 各 run の frame.png（640x478）を local read（vision）で確認し、検出 enum 値とシーンが一致することを裏付け取る（§2.3）。ground truth を記録（例: 「THOUTHHER」デモ=attract・「KENSHIRO/PUSH START」=charselect・「KENSHIRO vs RAOH」=battle）。

### 6.3 state hash 比較

- `tools/analysis/r011_state_hash_compare.py`（state hash・first diff）。再現 run（同一シナリオ）を比較し決定論的 prefix を確認する。注: 観測 run 系列では state hash 比較は未実施（記録 §6）— Stage 0-3 の到達確認項目。

### 6.4 成功条件（客観的）

1. **状態検出**: `0x30bfc1` 値が各シーン（attract/charselect/battle）で frame.png ground truth と ≥2 run 一致し、誤分類がない。
2. **シーン遷移**: START×3 recipe で enum が 0→1（charselect 到達）へ遷移し、frame.png で「KENSHIRO/PUSH START」を確認。
3. **タイミング**: 入力注入窓が guest poll に捕捉される（`[input-scenario] status=change` 行＋frame でのボタン反応の証拠）。duration ≥ 30 指針が守られている。
4. **決定論**: 再現 run 間の state hash 比較で同一 prefix（期待分岐点までに first diff なし）、または逸脱を文書化。
5. **battle 観測のみ**: run が enum=2 に到達し、記録済みの START 連打以外の操作なしで完走。target vblank までに crash/stall しない。

### 6.5 実測結果（2026-12-08・実装検証）

- **run F/N/G 全 PASS**（task file `2026-12-08-auto-op-controller-v1.md` Verification 参照）: enum 遷移 0→1→2・frame ground truth 一致・crash/stall ゼロ・AUTO_OP 未設定時 byte-identical。
- **決定論ペア**: scenario 経路（AUTO_OP 未設定）= DETERMINISTIC（common vblank 50 点・fields_first_diff={}）。**closed-loop 経路（AUTO_OP=1）= NON_DETERMINISTIC**（first diff vblank 5000・press anchor = charselect 検出 vblank が host タイミング依存で run 間変動）→ §5.2 の「決定論維持」claim は closed-loop 経路で実測により否定。§6.4 条件 4 は closed-loop 経路では未達 → **ユーザー決定（2026-12-08）: 豁免採用・v1 確定**（v1 の目的は ground-truth 検証であり再現性のあるシナリオ実行ではない。press 着弾のずレは数 vblank で到達シーン不変。G3 の決定論は固定入力でのゲーム本体の話であり対象外のため豁免しても G3 は弱まらない）。v1.1 per-vblank 検出フックは不実施・再現可能な自動操作シナリオ（回帰テスト等）が必要になった時に別タスクで検討。
- **enum 発振観察**: run F で対戦中に enum 2→1（vblank 6988・reverse-no-input）→2（7867）→ §7 ポーズメニュー独立値 / overlay 映射の候補証拠。

---

## 7. v2 拡張枠

- **ポーズメニュー独立 scene 値**: 専用 run＋enum 映射が要る（記録 §4 部分 ready・§6 未計測）。現状は battle（enum 2）として扱い（推測）。
- **インタラクティブメニュー方向入力**: ポーズメニュー／キャラグリッドでの移動量・タイミングを実測（observe_dir_1 で RIGHT 非反映・誤画面か誤タイミングか不明）。
- **versus P1/P2（per-port 拡張）**: 設計書 §8 案 — `PS2X_INPUT_SCENARIO_P1` / `PS2X_INPUT_SCENARIO_P2`、または port 前置記法（`P1:10000:START:10|P2:10000:CROSS:10`）。`readState(port, ...)` で port 対応マスクを返す。game の versus モードが 2 ポートを読み runtime が両方配送するかは未確定（設計書 §10 #3）。
- **アーケード**: 構造未観測（stage 数・遷移条件・到達 path とも未確定・設計書 §10 #4）。path 確定後の観測 run＋状態検出器プロファイリングが要る。
- **vblank 横断安定性**: per-vblank 定期 dump、または同一 scene・異 target vblank の複数 run 比較（現状 rdram は run につき 1 dump・§2.4）。
- **`0x30bfc1` write source**: Ghidra 確認（scene state 変数かどうか・scene handler table `0x2F9140` との対応）。
- **state-triggered scenario（Option B）**: 絶対タイミングの決定論を要求しない宣言的状態ゲートが望ましい場合に v2 で検討（§5.1）。

---

## 8. 制約と前提

- **ローカル runner 同時 1 本**: `ps2EntryRunner.exe` は同時 1 本のみ（AGENTS.md）。`.114` リモート job（gsfix_build ビルド中）には触れない（記録 §3.2）。
- **長時間 run の前提条件**: KI-20261208-37（EDEADLK stall・dump ハング / GS read ハング・par4 診断計装で throw 点 / block 点確定中）の解消が長時間自動操作 run の前提条件。短 run は stall 時再投入で対応可能（設計書 §5 前提訂正）。
- **scenario 単一マスク制限**: `ps2_pad.cpp:320-353` — scenario 経路は `readState(port, ...)` の `port` 引数を参照せず全ポート同一 `btns` を返す → P1/P2 mirror、versus 独立入力は v1 未対応（per-port は v2・§7）。
- **入力配送 chain は確立済み**（Phase 1・確定）: guest SIO2 0x42 poll → `IopDualShock2::transfer`（`iop_sio2.cpp:464`）→ `pollData` → `m_host->readPadState`（`iop_sio2.cpp:483`）→ `PS2IopHostAdapter::readPadState`（`ps2_iop_host.cpp:525`）→ `PSPadBackend::readState` → DS2 応答フレーム（active-low）→ guest。reply 保護＋jump-in 3 件（`0x1e0ea0` / `0x1e0e90` / `0x1e0e80`）で run 60000 vblank 完走・missing-target ゼロ・対戦画面反応確認（記録 §2.7）。
- **実装ゲート**: 本ファイルは設計のみ。コード変更はユーザーの明示指示が要る（global AGENTS.md 実装開始ゲート・設計書 §11）。
- **主線 jump-in cycle 中に vendor / generated を同時に変更しない**（設計書 §11）。自動操作は additive・env ゲート付きに収める。

---

## 9. 参照

- `docs/ai/reference/auto-op-scenario-setup-record.md` — 系統B 観測 run / 状態検出記録（§1.2 RAM diff 値表・§1.3 観測 run・§2 scenario 機構・§4 シーン映射計画表・§5 手順・§6 未計測項目）。
- `docs/ai/reference/jump-in-auto-operation-design.md` — 設計書正典（§3 自動操作の全体像 / 推奨ハイブリッド・§4 状態検出 / frame クロスチェック要件・§5 入力シーケンス / RAM diff・§8 versus per-port・§10 未確定事項）。
- `docs/ai/decisions/2026-12-03-crash-auto-input-scenario-stages.md` — Stage 0-3 入力設計（env 文法案の由来）。
- `docs/ai/tasks/2026-12-04-input-line-controller-114.md` — 入力線決着（Phase 1 完了: reply 保護＋jump-in 3 件・60000 vblank 完走・対戦画面反応確認・poll 間隔実測）。
- `docs/ai/rules/unified-line-runner-canonical.md` — 正典ランナー方針（全 run は unified_line_run.ps1・RunName 集約）。
- `docs/ai/known-issues/KI-20261208-37-stall-dump-gs-read-hang-deadlk-exception.md` — dump ハング / EDEADLK stall（参照のみ）。
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp` — scenario provider（`:35-70` button mask・`:146-216` parse・`:223-246` update・`:320-353` readState/port 単一マスク・`:441-446` data layout）。
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` — R013 dump/sample（`:4190-4198` one-shot guard・`:4552-4563` rdram.bin・`:4725-4728` setCurrentVblank サンプル点・`:4762-4787` トリガ）。
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_iop_host.cpp:525` — `PS2IopHostAdapter::readPadState` ブリッジ。
- `scratch/vendor_unified/PS2Recomp/ps2xIOP/src/emulator/core/iop_sio2.cpp:464-517` — `IopDualShock2::transfer` / `pollData`（port routing・ds2_poll 診断）。
- `tools/analysis/r004/unified_line_run.ps1` — runner wrapper（param・env・-Line input 自動 scenario・RunName 派生）。
- `tools/analysis/r011_state_hash_compare.py` — state hash 比較（first diff）。
- `scratch/runs/observe_baseline_2|charselect_1|start_1|dir_1|circle_1|circle_select_1` — meta.txt / log ヘッダ / scenario parse 行（起動条件の再構成根拠）。
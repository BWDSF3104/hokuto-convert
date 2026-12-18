# semantic state capture/restore/再導出 実装設計（ホスト側／ゲストコード改変の分割）

**Date**: 2026-12-18
**性質**: 設計のみ（実装未着手・実装着手は明示ユーザー指示待ち）。scheme (b) 再導出方式本命採用（条件付き・`docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`）の設計正典。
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
| env ゲート | `PS2X_SEMANTIC_STATE`（既定 OFF）等 | 不要 |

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

- `PS2X_SEMANTIC_STATE` 既定 OFF（OFF 時 inert＝既存挙動不変・判定 exe/録画影響なし）。
- mode 候補（実装時確定）: observe（capture＋hash のみ・restore/derive  なし）／derive（再導出有効・rollback 経路込み）。
- **既定化は都度判断**（ユーザー指示 2026-12-18）: derive を既定挙動にするかは別ユーザー判断。本設計では既定 OFF を維持し、有効化は明示 env のみ。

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

- scheme (b) 本命採用（条件付き）は決定済だが、**実装着手は明示ユーザー指示待ち**（共通規約・実装開始ゲート）。
- 採用確定への残条件: 条件 1 全面 static 確認（部分充足・class gap）＋条件 2 rollback test（未実施・本設計 §2.4 harness）。
- 実装順序の推奨（参考・判断はユーザー）: rollback test 実装（host 側 capture/restore＋harness・§2.1/2.2/2.4）が条件 2 を直接満たす最短経路。全面 static 確認の補完（C6+ 入力拡張・静的 table 列挙）は条件 1 側并于行不可能（run 直列制約あり）。

## 関連

- `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`（本命採用決定・条件・タグ記録）
- `docs/ai/tasks/2026-12-17-semantic-state-extraction-probe.md`（検証準備節・rollback test 設計・第一批 coverage run 結果）
- `docs/ai/reference/semantic-evidence-probe-runbook.md` §1.7（全面 static 確認設計＋判定基準 事前固定）
- `docs/ai/reference/semantic-state-mapping.md`（field 機構・action space bounds・補足 14x/14y）
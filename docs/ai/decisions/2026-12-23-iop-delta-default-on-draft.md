# iop delta 既定化判断材料（暫定・2026-12-23・朝の最終確認待ち）

背景: `PS2X_IOP_DELTA`（既定 OFF・presence 方式）は delta エントリで変更のなかった sub-captureState（kernel・rpc・intrman・timrman・ioman・imports・moduleManager）をスキップする。iop delta 判定（§6.171）で全ゲート PASS・効果確認済み。既定化は別途判断（本材料は判断待ち・自己判断で既定化しない）。

## 1. 何を決めるか

`PS2X_IOP_DELTA` の既定値を OFF から ON にするか。

## 2. 選択肢

- **A. 既定 ON にする**（推奨）: delta エントリで dirty でない sub-captureState をスキップする。rollback は `PS2X_IOP_DELTA=0`。
- **B. 既定 OFF のまま**（現状維持）: 効果は得られないが、変更ゼロで最も安全。

## 3. 根拠実測（§6.171・judge nested `7d5f6b9`／generated `8f37a60d…`）

| ゲート | 結果 |
|---|---|
| harness delta（ON） | PASS・d1 7,412.9µs／d8 17,089.5µs・mismatch −1 |
| harness full（ON） | PASS・d1 5,274.8µs／d8 32,921µs・mismatch −1 |
| harness delta/full（OFF） | PASS（d1 7,453／5,268µs・mismatch −1） |
| battle 成立（ON） | PASS（両 seat `inBattle=1`） |
| 決定論（ON） | mismatch=0（3,002 frames） |
| step 比較（ON） | verify p50 210/209µs はメニュー支配で inconclusive・harness burst は ON/OFF 等価水準 |
| save 効果（ON・save-breakdown） | `iopSubsystem` 53→37.5µs/save・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs・saveFull 3,881.5→3,233µs |

## 4. リスクと戻し方

- リスク: dirty フラグの入口取りこぼしは restore 不整合につながる。入口は過剰近似（読取系 import でも立てる）で設計し、harness 両モード＋決定論で検証済み。残存リスクは未使用の mutator への直接書き換え（実装時に grep で再確認済み）。
- 戻し: `PS2X_IOP_DELTA=0` で現行挙動と bit 一致（env 既定変更のみ・コード差し戻し不要）。

## 5. 推奨

**A（既定 ON）を推奨する。** 理由: 全ゲート PASS・saveDelta 削減が大きく（210.5→96.0µs・remainder 117.0→83.0µs）・rollback が env 1 つで即時可能。判断はユーザー（朝の最終確認）。

## 6. 既定化した場合の手順

1. `iopDeltaEnabled()` の既定を presence 判定から「`0` のみ OFF」へ変更する（`PS2X_REMAINDER_DELTA` と同型）。
2. dev precheck → judge → harness delta/full（ON）→ 2-seat verify → `save-breakdown-114`（ON）の再検証。
3. `docs/ai/decisions/` に既定化決定を記録する。

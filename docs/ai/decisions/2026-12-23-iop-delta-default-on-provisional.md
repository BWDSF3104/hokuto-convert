# iop delta 既定 ON の暫定判断（2026-12-23・深夜監視モード）

## 判断

`PS2X_IOP_DELTA` の既定値を OFF から **ON（`0` のみ OFF・presence 判定から `remDeltaEnabled` と同型の「`0` のみ無効」へ）** にする暫定判断を下す。朝の最終確認で確定するまで暫定とし、朝報告に回す。

## ゲート通過状態（§6.171・すべて実測済み）

| ゲート | 結果 |
|---|---|
| harness delta（ON） | PASS・d1 7,412.9µs・d8 17,089.5µs・mismatch −1 |
| harness full（ON） | PASS・d1 5,274.8µs・d8 32,921µs・mismatch −1 |
| harness delta/full（OFF） | PASS・mismatch −1 |
| battle 成立（ON） | PASS（両 seat `inBattle=1`） |
| 決定論（ON） | mismatch=0（3,002 frames） |
| save 実測改善（ON） | `iopSubsystem` 53→37.5µs/save・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs |

## 適用手順

1. `docs/ai/tmp/apply_iop_delta_default_on.py` を実行（`iop_subsystem.cpp` の `iopDeltaEnabled()` を「`0` のみ OFF」に変更・1 箇所のみ）。
2. nested commit → dev precheck → judge（manifest 確認）→ harness delta/full（既定 ON のまま env 未設定で投入）→ 2-seat verify → `save-breakdown-114`（ON・既定）で再検証。
3. 判定結果を task ファイルに記録し、朝報告に確定判断として回す。

## 戻し手順

- 即時戻し: `PS2X_IOP_DELTA=0`（env 1 つで現行挙動と bit 一致・コード差し戻し不要）。
- 恒久戻し: 適用 commit を revert し、dev precheck → judge → harness 両モードで再検証する。

## 影響範囲

- 変更は `ps2xIOP/src/iop_subsystem.cpp` の env 既定判定 1 箇所のみ。生成物・`ps2_runtime` は変更しない。
- 既定化は `PS2X_REMAINDER_DELTA` の delta エントリ限定条件（`skipOwned`）の内側でのみ効くため、full/base は従来どおり全保持。

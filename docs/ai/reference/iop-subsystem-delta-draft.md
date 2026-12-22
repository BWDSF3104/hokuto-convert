# iopSubsystem delta 化の差分案（設計のみ・未実装）

対象: save 内訳で最大の `iopSubsystem`（fixed2 judge 実測 53µs/save・remainder の 50.0%・§6.135）。page-diff 再測の判定後に着手する。実装は本案の承認後・1 PR 単位。

## 現行

- `ps2_runtime.cpp` `captureRemainderState`: `m_iopSubsystem->captureState(out.iopState, remDelta)`（`remDelta = PS2X_REMAINDER_DELTA && rdramDeltaEncoded`）。
- `iop_subsystem.cpp` `captureState`: `emulator.captureState(out.emulator, skipOwned)` + `moduleManager.captureState(out.moduleManager)`。`skipOwned=true` のとき owned bitmap のみ省略（delta エントリ限定・full/base は anchor として全保持）。
- `remDeltaMask` bit0 で owned スキップを記録し、load 側で live bitmap を継承する。

## 差分案（delta エントリ限定）

1. **エミュレータ状態の dirty トラッキング**: `emulator` の CPU レジスタ・メモリページに dirty フラグ（ページ単位ビットマップ）を追加し、delta エントリでは変更ページのみを `IopStateSnapshot` に詰める。full/base は従来どおり全保持（anchor）。
2. **moduleManager**: ロード／アンロード時のみ dirty。変更なしの delta では `moduleManager` 部分を省略し、load 側は live 状態を継承（`remDeltaMask` の bit1 で記録）。
3. **ゲート**: 新 env `PS2X_IOP_DELTA`（既定 OFF・cached bool）。ON のときのみ delta エントリで dirty 経路を使う。OFF は現行挙動と bit 一致。
4. **安全性**: dirty フラグは保存・復元しない（load 時にクリア）。restore は anchor（full/base）から再構築してから delta を適用する既存モデルを維持。

## 検証条件

- harness 両モード PASS（`rb-harness-114`／`rb-harness-full-114`・1200 frames・mismatch −1）。
- battle 成立ゲート PASS・同レシピ judge 間 `checksum_seat_compare` mismatch=0。
- `PS2X_SAVE_PROFILE` 同レシピ比較で delta 平均の改善を確認（現行 delta 210.5µs・remainder 117.0µs を基準）。
- `PS2X_IOP_DELTA` OFF と ON で決定論が一致すること（env 既定 OFF・既定化は別途ユーザー判断）。

## リスク

- dirty フラグの取りこぼしは restore 不整合（決定論崩壊）につながるため、harness 両モード＋決定論を必須とする。取りこぼしが疑われる場合は即時 OFF に戻す。
- 効果見積もり: delta −20〜−40µs、full −200〜−300µs（`save-breakdown-design.md` の優先順位表 #2）。

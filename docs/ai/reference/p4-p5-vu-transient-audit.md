# P4 VU interpreter／P5 transient 監査（2026-12-24・コード実査・未実装）

対象: `PS2Runtime::restoreStateExceptRdram`（`ps2_runtime.cpp:7308`）の
`m_vu0/m_vu1.restoreState`（7416-7417）と `restoreTransientState`（7497）。

## P4: VU interpreter 復元

- `VU1Interpreter::restoreState`（`ps2_vu1_core.cpp:136`・VU0 も同型）は
  構造体メンバー約 25 個の直接代入のみで、大きなコピーは無い。
  decode cache はスナップショット外で `m_decodedCodeCacheValid = false` に
  設定し、次回 `run()` で `rebuildDecodedCodeCache` を再実行する。
- 寄与見積もり: 復元そのものは数 µs 以下。decode cache の再構築は
  次フレームの step 側にコストが移るため、load を削減しても step が悪化する
  トレードオフ。**load 削減候補として不採用**。
- 測定方法: 復元区間は `remainder` の内訳計装で確認できるが、上限自体が
  数 µs のため計装不要（上限で除外）。

## P5: transient state 復元

- `restoreTransientState`（`ps2_runtime.cpp:7497`）は pending GIF/VIF0/VIF1
  転送ベクタの clear＋全件再構築、`completedDmacCauses` の代入（mutex 下）、
  スカラー数個の代入、`gifArbiterQueue` の再構築のみ。
- 件数は通常数十件規模の見込み（実測未取得）。上限は数 µs で、
  depth 2 残差 -361µs への寄与は構造的に不可能。
- 差分化・遅延化の余地: pending 転送は次フレームの DMA/GIF 処理が即参照する
  ため遅延化は load から step へのコスト移転。差分化でも削減上限は数 µs。
  **実装しない**（列挙のみ）。

## 優先順位の位置づけ

`load-other-components-enumeration.md` の P4・P5。P1（`remainder` 内訳実測）が
両者のコストが数 µs を超えることを示した場合のみ再評価する。

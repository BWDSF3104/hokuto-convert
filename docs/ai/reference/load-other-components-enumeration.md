# load 構成要素（gsVram／iopRam 以外）削減候補列挙（2026-12-24・コード実査・未実装）

対象: `PS2Runtime::restoreStateExceptRdram`（`ps2_runtime.cpp:7308`）の残りと
`loadState`／`loadStateDelta`。寄与は `load-decomp-verify-114` の分解実測
（`[load-decomp]` の `remainder avg_us`）が出るまで未確定。

## 列挙（優先順位つき・推奨は P1 の内訳実測から）

| 優先 | 構成要素 | 実査 | 寄与見積もりの根拠 | 測定方法 |
|---|---|---|---|---|
| P1 | `remainder` 全体（gsVram／iopRam 除く restoreStateExceptRdram） | ~548µs 推定（3,900 − 2,819 − 355 − 178・実測未確定） | 単独で -361µs 埋めるには -65.9% が要るため現実性は低いが、内訳が分からなければ削減対象を特定できない | `PS2X_LOAD_DECOMP` の `remainder avg_us`（分解実測で確定） |
| P2 | IOP サブシステム復元（`m_iopSubsystem->restoreState`） | `iop_emulator.cpp:1090`（memory＋kernel／cdvd／rpc／intrman／timrman／ioman／imports／modules 再構築） | IOP delta 既定 ON（save 側で iopSubsystem 53→37.5µs/save）は load 側の復元を軽くするわけではない。`deltaSkipMask` で一部スキップ可能な構造がある | `remainder` の内訳を IOP restore の区間に分ける追加計装（診断のみ・未実装） |
| P3 | TLB／codeRegions／guestHeapBlocks の再構築（clear＋reserve＋push_back ループ） | `ps2_runtime.cpp:7374-7400`／heap blocks ループ | 件数は通常数十件規模で数 µs 以下の見込み。上限も小さい | 件数と区間計測（P2 と同型の診断計装） |
| P4 | VU interpreter 復元（`m_vu0/m_vu1.restoreState`・decode cache 無効化） | `ps2_vu1_core.cpp:136` | cache 再構築は次フレームの step 側にコストが移る可能性があり、load 削減＝step 悪化のトレードオフ | load 区間計測＋step window p50 の同時確認 |
| P5 | transient state 復元（`restoreTransientState`） | `ps2_runtime.cpp:7497` | ベクタのコピー中心で数 µs 以下の見込み | 区間計測のみ |
| P6 | scratchpad（1KB）／VU code・data（16KB）／GS・VIF・DMA・タイマ・IO レジスタ | `ps2_runtime.cpp:7320-7389` | 合計数十 KB の memcpy＋レジスタ代入で < 2µs。削減しても depth 2 残差に無関係 | 計測不要（上限で除外） |
| P7 | rdram 全量 memcpy の高速化（AVX-512 等） | 11.3 GB/s（32MB／2,819µs） | libc memcpy の正常域で改善上限は小さい。P1 の内訳確定後に再評価 | ON/OFF の rdramMemcpy avg 比較 |

## 優先順位の根拠

- P1 が最優先: `remainder` ~548µs は gsVram／iopRam 次に大きい塊で、内訳が
  未計測のため削減候補の実在が不明。分解実測（judge 投入済み）で確定するまで
  P2 以降の実装はしない。
- P2 は IOP delta の save 側実績（53→37.5µs/save）があるため load 側にも
  構造上の余地があるが、復元側の `deltaSkipMask` 活用は決定論ゲート要。
- P3–P6 は上限が小さく、depth 2 残差 -361µs への寄与は構造的に不可能
  （P3–P6 合計でも数十 µs）。P7 は現行 memcpy が正常域のため最後。
- gsVram／iopRam の部分復元は `gsvram-iopram-dirty-concretization.md` の
  BLOCKED 条件 1（書き込み観測フック）のため、この表の対象外。

## 実装しない

本書は列挙と見積もりの根拠のみ。実装は分解実測（P1）の結果と
別途判断を経てから行う。

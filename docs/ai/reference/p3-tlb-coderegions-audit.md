# P3 TLB／codeRegions 再構築監査（2026-12-24・コード実査・未実装）

対象: `PS2Runtime::restoreStateExceptRdram`（`ps2_runtime.cpp:7308`）の
TLB（7374-7380）／codeRegions（7390-7400）再構築と、save 側キャプチャ
（`ps2_runtime.cpp:6977-7026`）。

## load 毎に何を再構築しているか

- **TLB**: `mem.m_tlbEntries.clear()` → `reserve(in.tlb.size())` →
  `in.tlb` の全件を `push_back` で再構築。件数は TLB エントリ数
  （通常数十件規模の見込み・実測未取得）。
- **codeRegions**: `in.remSectMask & 32u` のときだけ
  `mem.m_codeRegions.clear()` → `reserve` → 全件 `push_back`。
  save 側は `PS2X_CODEREGION_DELTA`（既定 ON・2026-12-20 決定）で
  modified ビット遷移が無い場合は `out.codeRegions.clear()`＋`remSectMask` から
  32 ビットを外すため、その場合は復元側も再構築をスキップする
  （`coderegion_judge_ab_1` 実測で skip 発火を確認済み）。

## 差分化・遅延化の余地

- **TLB**: エントリは 16 バイト程度の構造体（vpn／pfn／mask／valid）で、
  件数が少ないため再構築コストは数 µs 以下の見込み。差分化（変更エントリのみ
  更新）でも削減上限は数 µs で、depth 2 残差 -361µs への寄与は構造的に不可能。
  遅延化（次フレーム使用時まで再構築を先延ばし）も、TLB 参照は guest 実行の
  恒常経路であり遅延しても step 側にコストが移るだけ。
- **codeRegions**: 既に save 側で dirty フラグによるスキップが実装・既定 ON。
  復元側も `remSectMask` でスキップする。残る余地は遷移時の全件再構築のみで、
  件数が少ないため上限は数 µs。差分化の利得はさらに小さい。
- **共通の制約**: どちらも「次フレームの step が即参照する状態」であり、
  遅延化は load から step へのコスト移転に過ぎない（`load-other-components-enumeration.md`
  P6 と同型）。決定論ゲート要。

## 測定方法

- 件数の実測: save 側 `ps2FrameProf` の `kRemTlb`／`kRemCodeRegions` 区間
  （既存計装・`PS2X_REMAINDER_PROF`）で save 側コストを確認し、load 側は
  `remainder` の内訳計装（P2 と同型・診断のみ）で確認する。
- 削減を主張するには load 区間計測で数 µs の削減を実測する必要があるが、
  上限自体が残差の 1% 未満のため、**実装はしない**（列挙のみ）。

## 優先順位の位置づけ

`load-other-components-enumeration.md` の P3。P1（`remainder` 内訳実測）が
TLB／codeRegions のコストが数 µs を超えることを示した場合のみ再評価する。

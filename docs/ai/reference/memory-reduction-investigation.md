# 消費メモリ削減の内訳調査（計測計画・削減候補）（展望・未実装）

状態: **調査＋計測計画（本次は計画記録のみ・実測未実施・ソース変更なし・実装ゲート待ち）**
作成: 2026-12-16（ユーザー指示 21:51・.114 judge build 待ち並行作業・候補3）
関連: 主線 `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（remainder delta化・メモリ実測を共有）

## 要件（ユーザー指示 2026-12-16 21:51）

- プロセス約 2.24GB/instance の内訳実測計画・削減候補。
- パフォーマンス悪影響は原則避け、削減量と性能影響量のトレードオフを数値で並べてユーザー判断を仰ぐ。
- **自己判断で採用も却下もしない**。

## 判明しているメモリ消費源（コード調査・2026-12-16）

1. **GGPO state ring（主消費源・可変）**: `_stateRing`（`ggpo_session.cpp:343-362`）。slot 数 = `baseInterval<=30 ? 64 : 2N+8`（`ggpoStateRingSlotsFor`:122-124・N=10→64・N=60→128）。各 slot = GameState（rdram バッファ付き・"persistent rdram buffers (warm saves)":343）。
2. **rdram バッファ**: 各 slot の GameState.rdram は 32MB（`PS2_RAM_SIZE`・"already-32MB vector":913-915・`rdram.size() == PS2_RAM_SIZE`:1030）。
3. **guest heap**: 上限 32MB（`kGuestHeapHardLimit = 0x02000000`:148・`m_guestHeapLimit = min(hardLimit, PS2_RAM_SIZE)`:901）。guest（エミュレート PS2 RAM 内）heap。
4. **rdram 本体**: 32MB（PS2 RAM ミラー）。
5. **その他**: frame buffer / texture / audio / PCSX2GS バッファ（詳細未調査）。

## 重要な未解決（key open question・実測で解消）

**ring slot あたりの実効メモリがコードと実測で食い違う**:

- コードコメント: slot ごと 32MB rdram バッファ（persistent・warm saves）。
- 候補#1 計測（2026-12-16）: "ring128 ~1.0GB" → slot あたり ~8MB 実効。
- 64 slot × 32MB = 2GB（N=10）だが実測プロセス ~2.24GB と ring 単独で説明しきれない／128 slot × 32MB = 4GB はプロセスMemory 超過の筈。
- → delta encoding（`rdramDeltaEncoded`:1029）／バッファプール／計測時 config（delta save on/off）により実効サイズが異なる可能性。**実測で解消必要**（本次は計画のみ・断定しない）。

## 内訳実測計画

1. **ring メモリ**: `[ggpo:cfg] ring_slots=`（:349-350）と slot あたり実効サイズを計装（saveState 後の GameState.rdram actual size・delta encoding 後サイズ）で計測。N=10/60 両方。
2. **プロセス全体**: run 中 process memory（private bytes）を lightweight poll でサンプリング。ring/rdram/guest heap/その他に按分。
3. **delta encoding の効果**: `rdramDeltaEncoded` on/off の slot あたりサイズ比較（remainder delta 主線と共有）。
4. **seat 数影響**: 1seat/2seat のプロセスMemory 比較（候補#1 の +0.4GB/instance・2seat +0.8GB を検証）。

## 削減候補（トレードオフは数値で並べてユーザー判断・自己判断しない）

| 候補 | 削減量 | 性能影響 | 備考 |
|---|---|---|---|
| ring slot 数削減（rollback window 縮小） | 線形（slot×実効サイズ） | rollback 深度減→resim 増・gameplay 影響 | N 低下。候補#1 と逆方向 |
| **remainder delta化（主線）** | remainder ~6.75MB→変化分のみ | 実測済: resident≈0（N=60 ON 2.28GB 対 OFF 2.25GB・ring ~0.13-0.26GB は理論値のみ）・**2026-12-17 非既定化決定** | 本調査と主線が直接接続 |
| rdram delta encoding 強化 | slot あたり実効サイズ減 | encoding/decoding コスト（主線計測） | `rdramDeltaEncoded` 経路 |
| rdram バッファプール化／lazy allocation | cold slot 分 | 初回 save コスト | warm saves 既存（:913） |
| guest heap 上限見直し | 32MB 上限内 | ゲーム要求量依存 | G1 恒久定数（変更禁止領域・要相談） |

※ 削減量・性能影響の「数値」は実測計画出（上記1-4）で確定させる。本表は候補の列挙であり推奨ではない（並び順は推奨を意味しない・global 規約）。

## 主線（remainder delta化検証）との接続

- 主線は内存実測（delta エントリ size・ring 合計・プロセス実測）を行うため、本調査の内訳実測は主線の計測と共有できる。
- remainder delta化自体が削減候補（表2行目）。主線の結果が本調査の削減量推定に直結。
- 順序: **主線（remainder delta）のメモリ計測 → 本調査の内訳表確定 → 削減候補のトレードオフ数値化 → ユーザー判断** — 状態（2026-12-17）: 主線メモリ計測完了（resident≈0）・remainder delta化は非既定化決定（decisions/2026-12-17-remainder-delta-not-default.md）・本順序のユーザー判断の remainder delta 分は決着済。

## 未解決・判断待ち

1. ring slot あたり実効メモリ（コード 32MB vs 実測 ~8MB）— 実測で解消（主線計測と共有）。
2. その他消費源（frame buffer/texture/audio/PCSX2GS）の内訳 — 未調査。
3. 削減候補のトレードオフ数値 — 主線メモリ計測＋追加実測待ち。
4. 採用/却下はユーザー判断（自己判断しない・ユーザー指示）。

## 調査証拠（2026-12-16）

- ring: `src/runner/ggpo_session.cpp:95-124,343-362,517-536,892-901,903-919,1029-1035,1233-1237`。
- guest heap: `src/lib/ps2_runtime.cpp:147-149,900-902,1423-1429`・`include/ps2_runtime.h:616-618,904-911,1044-1046`。
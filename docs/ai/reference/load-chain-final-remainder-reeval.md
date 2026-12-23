# delta チェーン remainder 省略 再評価（2026-12-24・未実装・実測未実施）

実測根拠: `load_decomp_verify_on_r2`（nested `c8bfb94`）で
`restore` n=534–569・`remainder` avg 80／73µs・delta n=501–532・load n=32–36。
つまり load 1 回あたり delta チェーン ~17 本で `restoreStateExceptRdram`
が毎回走り、~1,269µs が `[ggpo:timing] load` avg（4,402／4,070µs）の大半。

## 既存実装（既定 OFF・測定未実施）

- `PS2X_LOAD_CHAIN_FINAL_REMAINDER`（presence・cached・`ggpo_session.cpp:1585`）:
  中間 delta は rdram ページのみ適用し、最終 delta で全 remainder 復元。
- `PS2X_LOAD_CHAIN_IOP_FINAL`（presence・cached・`ggpo_session.cpp:1586`）:
  中間 delta は IOP RAM のみ（`restoreIopRamOnly`・逐次適用）で、
  その他の IOP 状態は最終 delta のみ復元。
- 既存記録の「無効」は probe overhead 測定（`probe_offcost_1`・step avg
  ON 6924-6957µs vs OFF 7164-7174µs）のみで、**load 寄与の測定は未実施**。
- 注意: `FINAL_REMAINDER` 単独では中間 delta が `restoreIopSubsystemOnly`
  （IOP 全復元）を行うため削減効果は限定的。両 env の併用が前提。

## 設計判定

- remainder は絶対状態であり、最終 delta の全復元が中間 delta の値を
  上書きするため、省略は原理的に正しい（§6.12-6.13 の設計記録どおり）。
- IOP RAM の page-diff は逐次適用が収束条件のため、中間 delta では
  `restoreIopRamOnly` が必須（`IOP_FINAL`）。
- 寄与見積もり: 中間 delta の `restoreStateExceptRdram`（~76µs × ~16 本）
  ≒ **-1,200µs/load**。depth 2 残差 -361µs を単独で埋められる。
- 決定論リスク: 中間 delta の省略で一時的に古い remainder が残るが、
  最終 delta の全復元で収束する。IOP RAM の逐次適用が崩れると
  決定論崩壊するため、harness 両モード＋2-seat verify（mismatch=0）が必須。

## 検証手順（事前固定）

1. 両 env ON（`PS2X_LOAD_CHAIN_FINAL_REMAINDER=1`＋`PS2X_LOAD_CHAIN_IOP_FINAL=1`）
   で `rb-harness-delta-114`／`rb-harness-full-114`（`run_rb_harness_114.ps1`
   に `-FinalRemainder`／`-IopFinal` フラグを追加する）。
2. 必須ゲート: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`・
   全 depth count ≥ 8。決定論崩壊は即時 OFF 復帰。
3. `load-decomp-verify-114`（ON・両 env 有効）で `remainder avg_us` が
   ほぼ 0（最終 delta のみ）・`[ggpo:timing] load` avg が ON 前比 -1,000µs
   以上改善することを実測で確認する。
4. 既定化は別途ユーザー判断。

## 現行結論

実装は既存（env ゲートのみ）。次候補として最優先で実測する。
rdram dirty 部分復元（監査前提・実装条件未達）より先に、既存機構の
寄与を実測で確定する。

## 実測結果（2026-12-24・`finalremainder_verify`・両 env 有効）

- 両 seat loop end・exit 0・seat 間 checksum **mismatch=0／3,002**（決定論 PASS）。
- `[ggpo:timing] load` avg: seat1 **3,396µs**（ON r2 4,402µs 比 -1,006µs・-22.9%）／
  seat2 **3,303µs**（ON r2 4,070µs 比 -767µs・-18.8%）。
- `restore` n: 534→42／569→33（最終 delta のみ）。`remainder` avg 216／219µs
  （最終 delta の全復元を含むため ON の ~76µs より大きいが、回数が ~13 分の 1）。
- `rdramMemcpy` avg 2,921／2,809µs・`delta pages avg` 4／3（変化なし）。
- 判定: 必須ゲート PASS かつ load 改善 -767〜-1,006µs → **採用候補**。
  既定化は別途ユーザー判断（現状両 env 既定 OFF）。

## harness 測定の無効性（2026-12-24・実査）

`rb-harness-finalremainder-delta-114`（`PS2X_LOAD_CHAIN_FINAL_REMAINDER=1`＋
`PS2X_LOAD_CHAIN_IOP_FINAL=1`）は PASS（d1 7,469.1µs／d8 17,098.2µs・
mismatch -1）だが、基準（baseskip delta d1 7,344.7／d8 16,922.2µs）より
悪化している。原因: harness の `rbLoad`（`main.cpp:542`）は
`loadStateDelta(ds->state)` を `applyRemainder=true`（既定）で直接呼び、
GGPO chain ロジック（`ggpo_session.cpp:1585` の `finalRemainder`／`iopFinal`
分岐）を使わないため、両 env は harness では無効。寄与の実測には
2-seat verify（`load-decomp-verify-114` 相当・両 env 有効）が必要。
harness への反映は `rbLoad` に同一の finalRemainder／iopFinal 分岐を
追加してから行う（未実装）。

# unify 生成物（fixed2）の既定化（暫定判断・深夜監視モード）

## 決定

生成器一本化の生成物 `f2bc5729…`（fixed2）を本流の基準生成物として既定化する（暫定判断・朝の報告で最終確認）。

## 根拠

- 全ゲート PASS（§6.132）: harness delta/full・battle 成立・決定論 mismatch=0・step p50 4,183µs（stage 1 の 4,028µs と ±4% 以内）・等価性ゲート PASS（ドリフト +1/−3/+1 は entry エイリアス差として説明済み）。
- stage 2 変換 `sub_0021D6F0`（generated `8f37a60d…`）も harness 両モード・battle・決定論 PASS で、fixed2 上で後続作業が進められることが実証済み。
- 戻し手順は `unify-default-on-decision-draft.md` §4 の実コマンド列で、stage 1（`d69fed95`）へ差し戻し可能。

## 影響

- live generated は既に `f2bc5729…`／`8f37a60d…`（変換後）のため差し替えは不要。
- `vendor/new-ggpo/PS2Recomp` への同期はマイルストーン時に実施（同期方向: scratch → vendor/new-ggpo）。`vendor/unified` は凍結のまま変更しない。
- stage 2 変換 `sub_001F6290` は性能棄却（§6.161）で復旧済み。

## 取消条件

- fixed2 上で決定論崩壊や step 悪化が再現した場合は、戻し手順で stage 1 へ差し戻す。

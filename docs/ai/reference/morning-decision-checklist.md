# 朝報告の判断事項一覧・暫定判断最終確認材料（2026-12-23）

## 判断事項一覧（決着済みは除外）

| # | 判断事項 | 推奨 | 理由 | 期限・条件 |
|---|---|---|---|---|
| 1 | unify fixed 生成物（`f2bc5729…`）の既定化確定 | **確定する** | 全ゲート PASS（§6.132）・stage 2 変換 3 件がその上で実証済み・戻し手順は実コマンド列で検証済み | 朝の最終確認 |
| 2 | iop delta 既定 ON 確定 | **確定済み**（§6.174・全ゲート PASS） | 全ゲート PASS（§6.171・§6.174）・saveDelta 210.5→96.0µs・戻しは env `=0` 即時・bit 一致 | 記録の確定のみ残存 |
| 3 | PGO 既定化 | **投入しない** | BLOCKED（§6.94・計装 exe 即死で `.pgc` を書かない） | instrumented exe の起動不能が解消されるまで |
| 4 | ホールパンチ（NAT 外部接続）実装時期 | **性能主線完了後** | 設計済み・実装はゲート待ち・性能主線（stage 2／pc-shadow／インライン化）が先 | 性能主線完了後 |
| 5 | stall 乖離機構の個別調査 | **弁別結果で特定してから** | 機構未解消（§6.64）・restore fidelity か forward nondeterminism か未判別 | FULL_CRC 弁別 run 後に判断 |
| 6 | `vendor/new-ggpo` 同期 | **マイルストーン時** | 同期方向 scratch → vendor/new-ggpo・`vendor/unified` は凍結 | マイルストーン時 |

## 暫定判断 1: unify 既定化（`decisions/2026-12-23-unify-default-on-provisional.md`）

最終確認材料:

- 全ゲート PASS（§6.132）: harness delta/full・battle 成立・決定論 mismatch=0・step p50 4,183µs（stage 1 の 4,028µs と ±4% 以内）・等価性ゲート PASS（ドリフト +1/−3/+1 は entry エイリアス差として説明済み）。
- stage 2 変換 `sub_0021D6F0`（`8f37a60d…`）・`sub_0028DAA0`（`8ecd9ad4…`）・`sub_0023C8A0`（`5d362f5f…`）が fixed2 上で harness 両モード・battle・決定論 PASS。
- live generated は既に unify ベースのため差し替えは不要。
- 戻し手順: `docs/ai/tmp/restore_stage1_parts.ps1`（明示 restore・stage 1 `d69fed95` へ）。`install_unify_parts.ps1 -Restore` は battle FAIL 版 `838515bf` を拾う欠陥があるため使わない。
- 取消条件: fixed2 上で決定論崩壊や step 悪化が再現した場合のみ差し戻す。

確認してほしいこと: 「暫定」を「確定」に切り替えるか（推奨: 確定）。切り替えは記録のみ（生成物の差し替えは不要）。

## 暫定判断 2: iop delta 既定 ON（`decisions/2026-12-23-iop-delta-default-on-provisional.md`）

最終確認材料:

- ゲート通過状態（§6.171・すべて実測済み）: harness delta/full（ON・OFF 両方）PASS・battle 成立・決定論 mismatch=0／3,002 frames・save 実測改善（`iopSubsystem` 53→37.5µs・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs）。
- 適用済み: nested `e69dd7d`（`iop_subsystem.cpp` 1 箇所のみ・`PS2X_IOP_DELTA` を「`0` のみ OFF」へ）・dev precheck PASS（48 秒）・judge 進行中。
- 既定 ON judge 判定: **PASS（§6.174）** — judge（vendor `e69dd7d`・generated `5d362f5f…`）→ harness delta/full（env 未設定）→ verify（env 未設定・mismatch=0／3,002 frames）→ save-breakdown（env 未設定・saveDelta 102/103µs・`iopSubsystem` 41/40µs）。
- 戻し手順: 即時戻しは `PS2X_IOP_DELTA=0`（env 1 つで bit 一致）・恒久戻しは `git revert e69dd7d`。
- 影響範囲: 変更は env 既定判定 1 箇所のみ・生成物・`ps2_runtime` は変更しない・delta エントリ限定条件の内側でのみ効く。

確認してほしいこと: 「暫定」を「確定」に切り替えるか（推奨: 確定）。判定は PASS のため、切り替えは記録の確定のみで生成物・コードの差し替えは不要。

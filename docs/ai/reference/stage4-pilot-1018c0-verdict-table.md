# 段 4 pilot `sub_001018C0` 判定表（2026-12-23・実測前確定）

測定計画: `stage4-pilot-1018c0-measurement-plan.md`。ベースライン: fixed2（step p50 4,183µs／p95 4,837µs・save 加重 194µs・load 3,900µs・harness delta d1 7,524.4µs／d8 17,084.2µs・full d1 5,256µs／d8 32,592.4µs）。対象は live part_000 の `sub_001018C0` 影化のみ（aggregate `11a334f2…`・`pc_local`/境界 materialize は測定対象外）。

## 合否基準

| 指標 | 合格 | 不合格 |
|---|---|---|
| judge | manifest PASS（vendor/generated/flagcheck・exe 更新確認） | manifest 不一致・buildExit 非 0 |
| harness delta/full | `pass: true`・frames 1200・`first_mismatch_frame: -1`・`load_failed: false`・depth count 9 以上（d1 は 10） | いずれか不成立 |
| 2-seat verify | 両 seat `inBattle=1`・決定論 mismatch=0（3,002 frames） | mismatch >0・inBattle 欠落 |
| burst p50 | fixed2 ベースラインに対して同方向（悪化なし） | 悪化（原因分類必須） |
| p95 | 悪化 ≤100µs | 悪化 >100µs |
| step 寄与 | depth 4 モデル (a) 残差 −1,043µs／(b) −1,823µs に対する寄与を定量記録（400〜500µs 削減が pilot 成功基準） | 寄与が測定不能（数値を主張しない） |

## 結果パターンと次手

| パターン | 次手 |
|---|---|
| 全ゲート PASS かつ step 寄与 ≥400µs・p95 悪化なし | pilot 成功と記録し段 5 へ（`stage5-next-candidates-prep.md` の手順・1 件ずつ） |
| 全ゲート PASS だが寄与 <400µs | pilot 継続判定（機構は有効・性能寄与は小さい）。段 5 は exclusive-share ゲート通過関数のみで再評価 |
| harness/verify 不成立（mismatch >0 等） | 段 5 へ進まず原因分類。対象関数を除外して切り戻し（対象集合から除去＋judge） |
| p95 悪化 >100µs | 不合格。spill/コードサイズ/命令キャッシュの原因分類後、設計見直しとして判断提示 |
| burst 悪化（p50） | 原因分類必須。load 優先（`load-reduction-implementation-prep.md`）との切り分けを記録してから次工程へ |
| judge manifest 不一致 | 実測を主張しない。投入を止めて同期・素性を再確認 |

## 記録様式

- task ファイル §6.185 へ judge slug・manifest・harness delta/full 各 depth の p50/p95/count・2-seat verify・depth 4 モデル (a)/(b) 換算・判定を併記する。
- pilot 成功と目標達成（depth 4・8 burst 16.67ms 内）は分離する（設計書 §3）。既定化は別途ユーザー判断。

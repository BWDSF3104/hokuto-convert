# 段 4 step 実測設計（2026-12-23・judge 前確定）

## 同条件の定義

- ベースライン（step p50 4,183µs／p95 4,837µs）は `unify-fixed-verify-114`（fixed2・aggregate `f2bc5729…`）で測定された。pilot は同一レシピで測る: `unify_verify_114.ps1`（StateLoadAt 4400・target 8500・mash 入力・ObsChecksum・judge exe）＋生成物 aggregate ピン（`11a334f2…`）。
- ホストは `.114` のみ。dev exe・.104 での性能比較は禁止。
- step の数値は `[ggpo:timing] step` 行の抽出に限る。per-frame 分布が取れない場合は p50 を主張せず、min/avg/max のみ記録し「p50 未測定」と明記する。

## 投入順序

1. judge manifest 確認（`pilot_1018c0_judge_114`）。
2. rb-harness delta → full（決定論ゲート・burst）。
3. `stage4_pilot_1018c0_verify_114.ps1`（2-seat・決定論 mismatch=0）で step/save/load の timing 行を採取。
4. 採取結果を `depth-budget-table.md` のモデル (a)/(b) に代入し、depth 4 残差（(a) −1,043µs／(b) −1,823µs）に対する寄与を定量記録する。

## 判定への接続

- 判定は `stage4-pilot-1018c0-verdict-table.md` の表に従う。step 寄与が 400〜500µs 未達でも harness/verify が PASS なら「機構有効・寄与小」として段 5 は exclusive-share ゲート通過関数のみで再評価する。
- 再測再現: 段 4 の結論は 1 回の実測で確定しない。再測（同一レシピの再投入）で同方向を確認してから pilot 成功と呼ぶ。

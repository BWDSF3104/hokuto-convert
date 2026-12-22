# depth 残差候補優先順位（2026-12-23・現行実測基準）

**主線は切り替わった（2026-12-23・`decisions/2026-12-23-strategy-pivot-localized-state.md`）。** 本表は旧主線の記録であり、現行の主線は「load 診断 probe → hot cluster 再測定 → 生成器レベル pilot」の順。pc-shadow 次点群・scheduler delta・stage 2 予備は格下げ／停止扱い。以下は切り替え前の順序表（履歴）として残す。

整合確認（2026-12-23・追加分4）: 本表 1〜9 と `injection-precheck-checklists.md` の節 1〜9 が一致し、`stage2-injection-plan.md` の #3 `sub_00239440`／#4 `sub_001F7AD0` が本表の #1／#2 に対応すること（stage2 plan の #1/#2 は採用済みの `sub_0028DAA0`／`sub_0023C8A0`）を確認済み。

現行実測（live `5d362f5f…`）: step 4,183µs・save 194µs（iop delta ON）・load 3,900µs。depth 4 model (a) 残差 −1,043µs（−24.9%）、model (b) 残差 −1,823µs（−43.6%）。算出: `depth-budget-table.md`・`depth_recalc.py`。

## 判定更新（2026-12-23・§6.177）

インライン化 1 件目（`sub_0020D340`）は「効果なし」と判定された（harness delta d1 −2.45%・d8 −1.54%、full d1 −0.4%・d8 +0.12%・モード間で一貫しない・回帰なし）。**残り 7 件のインライン化は投入停止**。優先順位表の #3（インライン化 1 件目）は完了・#5（インライン化 2 件目以降）は停止扱い。次は #4 pc-shadow pilot（`sub_002ACB20`・投入済み・judge 進行中）→ #6 pc-shadow 次点 → #7 stage 2 予備 → #8 scheduler delta → #9 load 診断 probe の順で継続する。「効果あり」の場合の順序再確認は不要になった（判定結果が「効果なし」のため）。

## 結論（先に読む）

- **depth 4 model (a) は現行候補の積み上げでも到達圏外の見込み。** stage 2 次点 2 件＋pc-shadow 5 件＋インライン化 8 件の楽観合算でも −300〜−900µs 程度で、残差 −1,043µs を単独では埋めない。優先順位は「証拠が強い順」ではなく「回帰リスクが低く、判定コストが安い順」に並べ、1 件ごとに実測で止める。
- **model (b)（load 包含）は load 削減なしでは depth 2 ですら届かない**（−361µs）。load 診断 probe の帰属分析が depth 4 model (b) の前提条件。
- 既定化判断は各候補の実測後に別途。暫定判断の既定 ON（iop delta）は judge 判定待ち。

## 優先順位表

| 順 | 候補 | 対象 | 寄与見積もり（depth 4 合計） | 根拠の強さ | 停止条件 |
|---:|---|---|---|---|---|
| 1 | stage 2 `sub_00239440` | step | −100〜−200µs | preconvert PASS・chain 実証済み | harness/verify FAIL・step 悪化で取り消し |
| 2 | stage 2 `sub_001F7AD0` | step | −100〜−200µs | exclusive 最大（12.9–14.8%）・preconvert PASS | 同上。direct 144・spill 多発で効果不確実 |
| 3 | インライン化 1 件目 `sub_0020D340` | step | −30〜−100µs | 834 sites・staging PASS | **1 件目で step 効果なしなら残り 7 件は投入停止**（候補群の前提見直し） |
| 4 | pc-shadow pilot `sub_002ACB20` | step | 未実測（消去 3,126・sync 0.5%） | staging PASS・drift 0 | pilot で harness FAIL・step 悪化なら pc-shadow 群停止 |
| 5 | インライン化 2 件目以降（7 件） | step | −100〜−300µs 合算 | staging 全件 PASS | 1 件目 PASS が前提・1 件ずつ判定 |
| 6 | pc-shadow 次点（`1d64b0`/`1e5ac0`/`15db10`/`1faff0`） | step | 未実測（消去 2,293〜13,643） | staging 全件 PASS | pilot PASS が前提・`15db10` は sync 比率 44.3% で最後寄り |
| 7 | stage 2 予備（`sub_001E3480`/`sub_002920A0`） | step | 数 µs | preconvert PASS・本体小 | 効果はほぼ無い見込み・余力がある場合のみ |
| 8 | scheduler delta | save | −5〜−15µs | 準備完了・アンカー PASS | save-breakdown で改善不能なら不採用（合格基準 (d)） |
| 9 | load 診断 probe | load（診断） | 0（診断のみ） | 準備完了 | 結果で分岐（`load-probe-result-branches.md`）・実装は帰属分析後 |

## 順序の理由

1. stage 2 は変換チェーン（spill 監査・preconvert・force-rebuild・harness・verify）が 3 件実証済みで、判定コストが最も安い。`sub_001F6290` の棄却事例があるため、監査 PASS だけでは採用しない。
2. インライン化は呼び出し除去のみの寄与で、1 件目で効果が出なければ残りは投入しない（`inline-injection-plan.md` の停止条件）。
3. pc-shadow は静的消去数が大きいが sync 同期規則の妥当性は pilot で初めて検証できる。`15db10` の return 同期 6,573 件は最大の不確実性。
4. scheduler delta の天井は −15µs（depth 4 合計）までで、depth 残差への寄与は小さいが決定論リスクが低く、save 側の最後の実効候補。
5. load 削減は model (b) の前提だが、page-diff の失敗（§6.155）とチェーン契約の再確認により、実装前に診断 probe で帰属を確定する必要がある。

## depth 4 到達の現実評価

- model (a): stage 2 次点 2 件（−200〜−400µs）＋インライン化（−100〜−400µs）＋pc-shadow（未実測・−100〜−300µs 楽観）＋scheduler delta（−15µs）でも楽観合算 −515〜−1,115µs。**到達は楽観シナリオの上限に依存する。**
- model (b): load 削減（−361µs で depth 2 到達・depth 4 には −1,823µs 相当の step+load 削減）なしでは到達しない。load 診断 probe の帰属分析で部分上書きの設計が可能になって初めて現実味が出る。
- 目標水準は下げない。残差が埋まらない場合は、step の支配項（hot cluster・`sub_0015DB10` 等）の生成器側恒久化（pc-shadow・インライン化の生成器組み込み）という次の段位を別途設計する。

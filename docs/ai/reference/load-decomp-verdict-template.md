# load_decomp verify 判定テンプレート（実測後に記入・2026-12-24）

判定基準: `load-decomp-verdict-criteria.md`（実測前に事前固定）。
judge: `load_decomp_judge_114`（vendor `c8bfb94`・generated `11a334f2…`・exe 58,824,192B・03:02:08 JST・manifest_id `c139d5ccb483e969`）

投入経緯: 初回 `load_decomp_verify_on`（03:08 JST）は runExit=-196608 で失敗
（`relay/profiles.json` が 163 vs canonical 165 で DRIFT ＋ `docs/ai/tmp/` が
sync 対象外で脚本未配置）。canonical publish（MATCH 確認）＋ SyncOnly
（03:09:09 完了・LastTaskResult=0・所要 ~1 分・ただし `docs/` は sync 対象外）
＋ 脚本の手動コピー（SHA256 `A9BA7CE9…` 一致確認）後に再投入成功。

## 必須ゲート

| 項目 | ON seat1 | ON seat2 | OFF seat1 | OFF seat2 | 判定 |
|---|---|---|---|---|---|
| loop end frames=8500 | ☐ | ☐ | ☐ | ☐ | |
| checksum mismatch=0／3,002 | ☐ | ☐ | ☐ | ☐ | |
| probe 行の有無（ON: 有／OFF: 無） | ☐ | ☐ | ☐ | ☐ | |

## 8項目判定表

| # | 項目 | 実測値（ON seat1／seat2） | 閾値 | 判定 | 分岐先 |
|---|---|---|---|---|---|
| 1 | rdramMemcpy avg_us | ____／____ | 2,500–3,200µs | ☐範囲内 ☐範囲外 | 範囲外なら推定訂正・次候補再評価 |
| 2 | gsVram avg_us | ____／____ | 300–400µs | ☐ | |
| 3 | iopRam avg_us | ____／____ | 150–200µs | ☐ | |
| 4 | remainder avg_us | ____／____ | < 500µs | ☐ | ≥ 500µs ならレジスタ系・IOP restore 内訳調査追加 |
| 5 | delta pages avg | ____／____ | 記録のみ | — | 次候補設計の入力 |
| 6 | GS dirty 率（gsVram／iopRam） | ____／____ | 両方 < 20% | ☐ | 20% 以上なら部分復元自体を不採用確定 |
| 7 | baseSkip n／loadState n | ____／____ | < 5% | ☐ | ≥ 5% なら harness 寄与再評価 |
| 8 | step_window p50（forward／resim） | ____／____ | 3,765–4,601µs | ☐ | 1,000µs 未満なら予算表 STEP superseded・中間値なら §6.132 確認 |

## OFF 対照

| 項目 | ON load avg | OFF load avg | 差 | ±5% 以内 |
|---|---|---|---|---|
| `[ggpo:timing] load` avg_us（seat1／seat2） | ____／____ | ____／____ | ____ | ☐ |

## 総合判定

- [ ] 分解推定を実測で確定（項目 1–4 全て範囲内）
- [ ] 推定訂正が必要（範囲外の項目あり・実測値で訂正記録）
- [ ] depth 2 閾値（load ≤ 3,539µs）の達成／未達: ____
- [ ] 次手: ____

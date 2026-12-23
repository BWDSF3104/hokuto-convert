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
| loop end frames=8500 | ✓（summary 到達・exit 0） | ✓ | 未実施 | 未実施 | |
| checksum mismatch=0／3,002 | 未確認（summary に無し・OFF 対照で確認） | 未確認 | 未実施 | 未実施 | |
| probe 行の有無（ON: 有／OFF: 無） | ✓（`[load-decomp]`／`[gs-dirty]` 出力） | ✓ | 未実施 | 未実施 | |

## 8項目判定表（ON 実測・2026-12-24 03:17 JST）

| # | 項目 | 実測値（ON seat1／seat2） | 閾値 | 判定 | 分岐先 |
|---|---|---|---|---|---|
| 1 | rdramMemcpy avg_us | 3,051／2,952 | 2,500–3,200µs | ✓範囲内 | |
| 2 | gsVram avg_us | 1／1 | ~0µs（GPU モード訂正後） | ✓ | |
| 3 | iopRam avg_us | 1／0 | ~0µs（GPU モード訂正後） | ✓ | |
| 4 | remainder avg_us | 76／75 | < 500µs | ✓ | |
| 5 | delta pages avg | 3／3（pages avg_us 0／1） | 記録のみ | — | 次候補設計の入力 |
| 6 | GS dirty 率（gsVram／iopRam） | n=1・differ 0・rate 0 | 両方 < 20% | ✓（サンプル 1 件のみ・弱い証拠） | |
| 7 | baseSkip n／loadState n | 0／15・0／21（0%） | < 5% | ✓ | baseskip 寄与ほぼ 0 を実測裏付け |
| 8 | step_window p50（forward／resim） | **202／203µs**（forward・n=3,001／seat・resim 210／195µs）・r2（窓 0-100000） | 3,765–4,601µs | ✗**superseded** | 初回は窓 4400-8500 が frameNumber（0 起点・n=3,050）に合わず未取得。修正後 p50 < 1,000µs で事前固定判定により depth 予算表 STEP 4,183µs は superseded。実測 step は ~200µs（menu/boot 支配の可能性は残るが、StateLoadAt 後のシミュレーション区間） |

## OFF 対照

| 項目 | ON load avg | OFF load avg | 差 | ±5% 以内 |
|---|---|---|---|---|
| `[ggpo:timing] load` avg_us（seat1／seat2） | 4,402／4,070（r2） | 4,055／4,403 | +8.6%／-7.6% | **未達（方向不一致）** |

- 判定: ±5% の事前固定基準は両 seat 未達だが、ON が seat1 では遅く seat2 では
  速い方向不一致で、load のサンプル数（n=16–36）に対する run 間変動
  （初回 ON は 4,253／4,046µs）と同じオーダー。**probe のオフ時性能影響は
  実証できず・未確定**と記録する（「影響なし」とは主張しない）。
- 必須ゲート: 両 seat loop end 到達・exit 0・probe 行（`[load-decomp]`／
  `[gs-dirty]`）が出力されないことを summary で確認。

## 総合判定

- [x] 分解推定を実測で訂正: gsVram／iopRam memcpy は GPU モードで ~0µs、
      `remainder` は ~76µs と小さい。`[ggpo:timing] load` avg（4,253／4,046µs）
      の大半は base rdram memcpy（~3,000µs）＋ delta チェーンで毎回走る
      `restoreStateExceptRdram`（~76µs × ~17 本 ≒ 1,269µs）である。
- [ ] depth 2 閾値（load ≤ 3,539µs）の達成／未達: 未達（load avg ~4,150µs・
      ただし load p50 は 4,244／4,054µs で depth 予算表の load 3,900µs とは別条件）。
- 次手: (a) step_window 未取得の原因確認（窓フィルタの実測）、(b) 中間 delta の
      remainder 省略（`PS2X_LOAD_CHAIN_FINAL_REMAINDER`）の再評価、(c) 再起動 →
      OFF 対照。

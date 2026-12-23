# load_decomp verify ON/OFF 対照 判定基準（2026-12-24・実測前に事前固定）

対象: judge `load_decomp_judge_114`（vendor `c8bfb94`・generated `11a334f2…`）→
`load-decomp-verify-114`（ON: `PS2X_LOAD_DECOMP=1`＋`PS2X_GS_DIRTY_PROBE=1`＋
`PS2X_LOAD_BASE_SKIP=1`＋`PS2X_STEP_TIMING_WINDOW=4400-8500`）→
`load-decomp-verify-off-114`（全 probe env 未設定）。

## 必須ゲート（両 arm 共通・いずれも失敗なら性能判定に入らない）

- 両 seat の `[online] loop end frames=8500` 到達。
- seat 間 checksum mismatch=0／3,002 frames（決定論）。崩壊時は probe を即時 OFF
  復帰し原因分類（性能主張なし）。
- ON arm は `[load-decomp]`・`[gs-dirty]`・`[ggpo:timing] step_window`／
  `step_window_resim` が両 seat に出力される。OFF arm はこれらの行が出ない
  こと自体がゲートの証拠。

## 判定項目と分岐（閾値は事前固定・実測後に動かさない）

| 項目 | 判定基準 | 分岐 |
|---|---|---|
| load 分解（`[load-decomp]`） | `rdramMemcpy avg_us` が 2,500–3,200µs の範囲内・**`gsVram avg_us` と `iopRam avg_us` は ~0µs**（GPU モードでは save 側で両ベクターを clear し、復元側のサイズチェックで memcpy がスキップされる。`ps2_runtime.cpp:6939/6947` 実査・2026-12-24 訂正） | 範囲内: `load-next-candidate-design.md` §2 の推定を実測で訂正（gsVram／iopRam memcpy 支配説は GPU モードでは不成立）。外れた場合は推定を実測で訂正し次候補の優先度を再評価 |
| `remainder avg_us` | 500µs 未満 | 残差の主因は IOP サブシステム復元（`IopMemory::m_ram` 等）と確定。500µs 以上ならレジスタ系・IOP restore 側の内訳調査を追加 |
| delta ページ（`delta pages avg`） | 記録のみ（閾値なし） | `loadStateDelta` の実効ページ数を次候補設計の入力にする |
| GS dirty 率（`[gs-dirty]`） | gsVram differ 率 <20% かつ iopRam differ 率 <20% | 満たしてもフック条件（`gsvram-iopram-dirty-concretization.md` 条件 1）が未達のため実装しない。20% 以上なら部分復元自体を不採用と確定し、現行全量 memcpy を維持 |
| base skip 発火率（`baseSkip n / loadState n`） | 5% 未満 | baseskip 寄与ほぼ 0 の見込み（`baseskip-decision-table.md`）が実測で裏付け。5% 以上なら harness での寄与再評価 |
| step window（`step_window` p50） | 3,765–4,601µs（4,183µs ±10%） | 範囲内: depth 予算表 STEP を検証済みとして確定。1,000µs 未満: 予算表 STEP は別指標として superseded し実測値で訂正。中間値: §6.132 の抽出方法を recall_search で確認してから再判定 |
| `step_window_resim` p50 | 記録のみ（閾値なし） | resim 側の step コストを depth 予算の入力として記録 |
| OFF 対照の性能影響 | OFF の `[ggpo:timing] load` avg が ON と ±5% 以内 | 以内: probe のオフ時性能影響なしを確認。外れる場合は probe 計装のオフパスを精査（cached bool 分岐のみであることの再確認） |

## 記録様式

task ファイル §6.185 に slug・manifest 実値・両 arm の summary 全行・上表の判定結果を
併記する。閾値外の実測値でも「寄与あり／なし」を推測で補わない。

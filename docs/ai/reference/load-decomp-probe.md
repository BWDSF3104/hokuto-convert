# load 分解 probe（PS2X_LOAD_DECOMP・診断のみ・2026-12-23）

実装: nested `80bc3f0`（`ps2_runtime.h`／`ps2_runtime.cpp`／`ggpo_session.cpp`）。
投入用: `docs/ai/tmp/load_decomp_verify_114.ps1`・profile `load-decomp-verify-114`
（runOnly・manifest vendor `80bc3f0`・generated `11a334f2…` を強制）。

## 計装対象

| セグメント | 計測箇所 | 出力 |
|---|---|---|
| rdram 全量 memcpy | `PS2Runtime::loadState`（`!baseSkip` のみ） | `rdramMemcpy avg_us`（分母 = loadState n − baseSkip n） |
| gsVram memcpy（4 MB） | `restoreStateExceptRdram` | `gsVram avg_us` |
| iopRam memcpy（2 MB） | `restoreStateExceptRdram` | `iopRam avg_us` |
| その他 restore | `restoreStateExceptRdram` 全体 − gsVram − iopRam | `remainder avg_us` |
| delta ページコピー | `loadStateDelta` ループ | `pages avg`／`pages avg_us` |
| base skip 発火 | `loadState` の `baseSkip` 判定 | `baseSkip n`／`loadState n` |

出力は `printTimingSummary` の `[load-decomp]` 1 行（両 seat の err log → summary.txt）。

## オフ時の性能影響なしの根拠と確認方法

- env は `load_decomp::enabled()` の関数内 `static const bool`（プロセス初回のみ getenv）。
  オフ時は各 load 呼び出しで cached bool の分岐 1 回のみで、`steady_clock::now()` は
  評価されず、memcpy は ON/OFF とも単一実行（計測は memcpy の前後に分岐で挟むだけ）。
- 確認方法（judge `80bc3f0` 後）:
  1. `load-decomp-verify-114`（ON・`PS2X_LOAD_DECOMP=1`＋`PS2X_LOAD_BASE_SKIP=1`）で
     `[load-decomp]` 行と `[ggpo:timing]` を取得する。
  2. 同一 exe で env 未設定（OFF）の 2-seat verify を 1 回走らせ、`[ggpo:timing] load`
     の avg が ON と統計的に同等（±5%）であることと、checksum mismatch=0／3,002 frames
     で決定論が崩壊していないことを確認する。ON/OFF の `[load-decomp]` 行は
     OFF では出力されないこと自体がゲートの証拠になる。
  3. harness burst（delta/full）は ON/OFF とも既定で env 未設定＝probe 無効のまま
     判定する（probe の性能測定は verify の timing 行で行う）。

## 投入順序（.114・ホストゲート PASS のみ）

1. judge `load_decomp_judge_114`（`unified-release-ltcg-judge-114`・vendor `80bc3f0`・
   generated `11a334f2…`・manifest 照合）。
2. `rb-harness-baseskip-delta-114` → `rb-harness-baseskip-full-114`（baseskip 判定）。
3. `load-decomp-verify-114`（ON）→ OFF 対照 verify（決定論＋load avg 同等性）。

## 判定基準

- `gsVram avg_us` が ~300–400µs・`iopRam avg_us` が ~150–200µs・
  `rdramMemcpy avg_us` が ~2,800µs のレンジに入れば、`load-next-candidate-design.md` §2
  の推定が実測で確定する。外れた場合は見積もりを実測で訂正し、次候補の優先度を
  再評価する（寄与主張は実測後のみ）。
- `baseSkip n / loadState n` が 0 または数% 以下なら baseskip の「ほぼ 0 寄与」見込み
  （`baseskip-decision-table.md`）が実測で裏付けられる。
- 決定論が崩れたら probe を即時 OFF に戻し、原因を分類してから再開する。

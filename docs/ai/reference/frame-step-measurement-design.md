# フレーム単位 step p50 の測定レシピ設計（2026-12-23・並行作業・未実施）

## 未解決の定義問題

- `depth-budget-table.md`／`depth_recalc.py` の STEP=4,183µs は `unify-fixed-verify-114` 由来とされる（task §6.132）。
- 現行 `PS2GgpoSession::printTimingSummary` の `[ggpo:timing] step` は `_runtime.step(FrameInput)` の単回計測で、Stage 4 pilot verify（judge `11a334f2…`）では p50 204µs／n=3,180（target 8,500 frames）だった。`_runtime.step` はフレーム単位の呼び出しだが、GGPO 側では予測済みフレームをスキップするため呼び出し回数がフレーム数と一致しない。
- したがって 4,183µs と現行 `[ggpo:timing] step` の関係は未確定。定義を確定するまで 4,183µs との比較を主張しない。

## 確定レシピ（採用）

1. **harness burst（主指標）**: `rb-harness-114`／`rb-harness-full-114` の各 depth p50。burst = load + D×(step+save)（`main.cpp:599-613`・hash は窓外）。Stage 4 実測: delta d1 7,418.3µs／d8 17,008.9µs、full d1 5,381.9µs／d8 32,802.8µs（fixed2 比 delta 改善・full 微悪化）。
2. **verify timing（補助）**: `unify_verify_114.ps1` の `[ggpo:timing]` save/load/step 行をそのまま記録する。step 行は「`_runtime.step` 単回」として定義を併記し、フレーム step と混同しない。
3. **フレーム step の直接計測（次段）**: harness の step+save 窓から load を差し引く方法は load の分布が分離できないため不採用。必要なら `runtime.step` 呼び出しをフレーム単位で計測する専用プローブ（既定 OFF・cached bool）を追加して測る。実装は判断点に触れない診断であり、judge 後の .114 投入で実証する。

## 記録様式

- 実測値は task ファイル §6.185 に judge slug・generated aggregate・harness JSON の各 depth p50/p95/count・verify timing 行と定義注記を併記する。
- 4,183µs の出所（§6.132 の抽出方法）は未確認のまま残す。定義確定までは depth 予算表の STEP を「未検証の基準値」として扱う。

# 朝報告用材料（2026-12-23・深夜監視モード）

## 本日の決定

- **page-diff 既定 OFF 維持**（§6.155）: On は load p50 悪化（4,629/4,524µs vs Off 3,923/3,894µs）＋決定論崩壊（18,236/18,502 mismatch）。既定化しない。
- **stage 2 `sub_001F6290` 棄却**（§6.161）: step p50 4,183→10,340µs の回帰。復旧 judge で 4,202µs に復帰を確認。
- **.104 新規投入停止→解除**（§6.158・2026-12-22 15:22 UTC ユーザー指示で解除）。
- **glimmer-turbo 対応**: `background_build_heavy.ps1` に models-turbo.ini（port 8087・Muse-Glimmer-Start/Stop）対応を実装・DryRun 検証済み（Common_Operations `786aa36`）。

## 実測（固定2・`f2bc5729`）

- harness delta: d1 7,524.4µs／d8 17,084.2µs・harness full: d1 5,256µs／d8 32,592.4µs（mismatch −1）。
- 2-seat verify: battle 成立・決定論 mismatch=0・step p50 4,183µs。
- save 内訳: delta 210.5µs・full 3,881.5µs・remainder `iopSubsystem` 53µs（50.0%）／`vuInterpreter` 29µs（27.4%）。
- page-diff Off: load p50 3,923/3,894µs・base avg 3,475/3,453µs・load n≈11,600。

## 残件

- `sub_0021D6F0` 変換: **完了**（harness 両モード・battle・決定論 PASS・generated `8f37a60d…`）。step 比較はメニューフレーム支配のため harness burst が権威（同等水準）。
- `iopSubsystem` delta 化: 設計・precheck・harness profile 整備済み。実装は専用セッション（決定論リスクのため）。
- `vuInterpreter` dirty ゲート: 設計起票済み（`iopSubsystem` delta 後に着手）。
- unify 既定化: **暫定判断で既定化済み**（`decisions/2026-12-23-unify-default-on-provisional.md`・朝の最終確認待ち）。
- depth 4 残差: model (a) −1,176µs・model (b) −2,136µs（step 4,183・save 327 基準）。

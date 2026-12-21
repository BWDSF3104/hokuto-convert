# generator 一本化の評価（判断材料）

正典: task 2026-12-19 §6.101〜§6.102。既定生成物はパイプライン生成物 `d3641cfe`（§6.102 で再現性証明済み）。本書は調査記録であり、既定生成物の変更は実施していない。

## 差分の内訳（HEAD `2f7e79b` 直接出力 `scratch/genproof_out` vs live `d3641cfe`・2026-12-22 実測）

| 指標 | HEAD 直接出力 | live `d3641cfe` | 差の原因 |
|---|---|---|---|
| `__declspec(noinline)` 関数 | 1,482 | 1,767 | 判定基準の差: generator は `opcode == OPCODE_COP1`（`74fa650`）、パイプラインは生成コードの FP マーカー `ctx->f[`／`f_acc`／`fcr31`（285 関数分広い） |
| 直接呼び出しブロック（`isStopRequested`） | 35,355 | 34,807 | generator はネイティブ emit・transform は 34,807 変換＋非関数ターゲット 3 件残置 |
| 残存 dispatch DirectCall JAL | 2 | 3 | 同上（非関数ターゲットのみ残置・いずれも正しい） |
| `eeCheckpointDue` | 37,828 | 37,096 | 直接呼び出しの checkpoint 課金の emit 位置差 |
| `FunctionGuard`（ETW phase 2） | 5,574 | 0 | live は phase 2 前に生成・既定 OFF で無害 |
| `labelHit` | 0 | 0 | 両者とも除去済み |

## 一本化した場合の影響

- **noinline 判定の統一方向が要決定**: COP1 判定（1,482）へ寄せるか、FP マーカー判定（1,767）へ寄せるか。285 関数分の差は性能影響が未測定（FP 含有だが COP1 命令を含まない関数は mul+add 融合の危険がないはずで、COP1 判定のほうが理論上正しい）。
- **直接呼び出し 35,355 化**: transform の `entry_*` alias 問題（§6.45 の 10 件の重複アドレス）を generator 側が回避しているか要検証。checkpoint 課金 732 件の増加は dispatch 機構の削減分と整合するか要実測。
- **FunctionGuard 付与**: 既定 OFF で emit は no-op だが、ガード宣言自体のオーバーヘッドは無視できる。judge ビルドで再検証が要る。
- **part 形式**: generator は `part_*.cpp` を出さない（単一ファイル／個別 `sub_*.cpp` のみ）。一本化には splitter の新設または CMake の glob 変更が要る。

## 検証手順（実施する場合）

1. generator の noinline 判定を最終決定した基準へ統一し、再生成（`genproof_run.ps1` 相当）→ splitter で 17 parts 化。
2. 静的検証: `verify_default_artifact.py` 相当を新基準で再実行（noinline 件数・直接呼び出し数・残存 JAL の妥当性）。
3. dev precheck（増分ビルド・compile-only）→ .114 judge ビルド。
4. 決定論ゲート: 同レシピ（無入力・StateLoadAt 4400・target 8500）で seat 間 mismatch=0（基準: §6.103）。
5. step p50/p95 を既定 `d3641cfe`（p50 7,078/7,086µs・p95 9,729/9,661µs・§6.103）と同条件で比較。悪化なら transform パイプライン側へ戻す（戻し手順: §6.102）。

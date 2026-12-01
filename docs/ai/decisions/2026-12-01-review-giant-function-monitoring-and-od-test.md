# Decision: Review巨大関数ビルドは無条件に待たず進行監視と `/Od` 単体検証で切り分ける

作成日: 2026-12-01

## 判断

Review Stage3 の `review_ghidra_map_runner_build_1` について、巨大生成関数 `FUN_001cc430` 由来の長時間ビルドを「異常だが仕方ない」として無条件に待ち続けない。まずは `cl.exe` の進行を短間隔で監視し、実質停滞なら停止する。進行している場合でも、巨大関数単体の `/Od` 検証または巨大境界分割・除外・hybrid評価を優先する。

## 背景

- Review build開始: `2026-12-01 09:48:34`
- `cl.exe` PID `11204` 開始: `09:52:27`
- 15:10 JSTで約 `5時間18分` 経過。
- Review build logは `10:49:40` から更新なし。
- Review runner exe未生成。
- 巨大生成 source:
  - `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`
  - `62,574,371` bytes @ `09:43:59`
- Ghidra overlap audit:
  - `FUN_001cc430` は `801,944` bytes / `200,486` instructions / `starts_inside=3977`
- Review split register map:
  - `= FUN_001cc430` の map行数は `196,509`

## 現行ビルド構造の問題

- `FUN_001cc430` は単一の巨大C++翻訳単位としてコンパイルされている。
- groupingで compile unitを23へ減らす設計は、巨大ファイル自体を内部分割しない。
- MSVC `/MP` は複数ソースファイルを並列化するものであり、単一巨大ファイルを内部分割して並列化しない。
- 巨大関数最適化はビルド時間を著しく延ばし得る。

## sample1 実測

取得時刻: `2026-12-01 15:17:54` JST

```text
cl PID=11204
CPU=20784.578
WorkingSet64=1,842,790,400
PrivateMemorySize64=9,099,366,400
Threads=7
Handles=4763
obj FUN_001cc430_0x1cc430.obj length=0 @10:50:02
review build log length=83,092 @10:49:40
```

直前比較:

```text
15:10 JST CPU=20330.297
15:17 JST CPU=20784.578
```

これは `cl.exe` がCPUを消費し続けている可能性を示す。一方で log/obj更新なしは巨大翻訳単位の最適化中に外から成果物が見えない状態と矛盾しないため、これだけで完走候補とは判断しない。

## 監視方針

- sample1から5分後に sample2を取り、次を比較する。
  - CPU増分
  - WorkingSet / PrivateMemory変化
  - thread数 / handle数変化
  - log更新
  - obj更新
  - 巨大 source以外のobj更新
- 実質進行なしなら `review_ghidra_map_runner_build_1` を停止候補とする。
- 進行ありでも巨大ファイル1個に依存している場合は、Review buildを待つのと並行して巨大境界処方案を検討する。

## 次に行う検証

1. 巨大関数単体の `/Od` 検証
   - 対象: `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`
   - 目的: 最適化を無効化して短時間で終わるかを見る。
   - 出力: scratch内の分離検証先。
   - 既存 `review_ghidra_map_runner_build_1` build treeや Review vendorは変更しない。

2. `/Od` で短時間なら
   - 主因候補は MSVC optimizer。
   - Reviewでは巨大関数の境界分割・exclude・main crash generatedとReview HIGH candidateのhybridを優先。

3. `/Od` でも異常に長いなら
   - parser / code generation / control flow graph異常側を調査。

## 禁止

- 巨大関数をそのまま単一翻訳単位として何度も完走待ちすること。
- 実行中Review build treeや `scratch/vendor_review/PS2Recomp` を監視なしに変更すること。
- FPS remote buildへReview grouping/giant-split実験を混入すること。

## 関連

- `docs/ai/decisions/2026-12-01-review-build-time-suppression.md`
- `docs/ai/decisions/2026-12-01-review-base-from-crash-vendor.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`

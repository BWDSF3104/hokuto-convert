# ビルド時間候補の評価（2026-12-29）

**Date**: 2026-12-29

## 実査結果

- dev 増分ビルド（`dev-stunmqtt-wiring2`）は 19 ステップ・8分52秒。生成 part 17 ファイルが主体で、unity build は runner TU で有効。
- 生成 part の分割は既に 17 ファイルに分かれている。`ps2_runtime_macros.h` は全 part が include するため、ヘッダ変更で全 part が再ビルドされる（unity 化の対象外）。
- part 分割の細分化・定型文削減は generator 変更を要る（scratch 分離・generator 非混入の条件では実装できない）。

## 判定

- コード作業だけで進められるビルド時間改善は現時点でない。候補を閉じ、次候補（レジスタ保持の簡単な拡張）へ進む。
- 既定化・性能主張更新・mainline 統合は行わない。

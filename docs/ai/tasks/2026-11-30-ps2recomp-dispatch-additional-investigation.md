# PS2Recomp dispatch 改善の追加調査

**Status**: 進行中
**Date**: 2026-11-30
**Origin**: remote received
**Source**: 2026-11-30-ps2recomp-dispatch-additional-investigation.md
**Received**: 2026-11-30

Source: https://chatgpt.com/s/t_6b0d1a3597b48191978224c8bbe24149

## Summary

すでに実施中・準備済みの調査を除くと、残るのは主に実行時に未登録PCを自動的に処理する仕組みの新規開発。

## 除外するもの

- Ghidraの関数マップとPS2Recompの比較: 実施済み
- 静的pointer scanによる880候補の抽出: 実施済み
- 候補の証拠分類・順位付け: 実装済み
- runtime観測に基づく個別登録: R004で継続中
- Ghidra mapを使ったscratch再コンパイル: 既存タスクに予定済み
- PS2Recomp・PCSX2の方式比較: 基礎調査済み

## 新規に取り組むべき項目

1. 実行可能コード全体のentryを網羅的に生成する
   - 実行時に発見した候補だけを登録するのではなく、ELFの実行可能領域を解析し、有効な基本ブロック開始位置を事前に網羅して生成する方式。
   - Ghidra関数入口だけでなく、関数内部の基本ブロックも対象。
   - 既存のPS2Recomp静的生成方式を維持でき、JIT導入前に試す価値がある。
   - ただし生成量とビルド時間が大幅に増える可能性があるため、小規模実証が必要。

2. 実行時の共通PC解決機構を新設する
   - `hasFunction()` と `lookupFunction()` を分離して使う構造を改め、全実行経路共通の `resolveExecutionTarget(PC)` を検討する。
   - 静的生成済みコード、動的生成済みキャッシュ、未生成の有効コード、無効PCを分離する。
   - EE Scheduler、JALR/JR、割り込み、DMA、VSync callback、非同期 callback で共通化する。

3. 未登録PCのインタープリターfallback
   - 静的entry生成で拾えなかった有効PCをその場で解釈実行する方式。
   - R5900レジスタ、分岐遅延スロット、例外、HI/LO、128bitレジスタなどの意味論を再現する必要がある。
   - 未対応命令を黙って通さず正確に検出できる設計が必要。

4. 実行時JITとコードキャッシュ
   - 未登録PC到達時にゲスト命令からホストコードを生成し、キャッシュする方式。
   - インタープリターは低頻度・未対応部分のfallbackに限定し、頻出ブロックはJIT化する。
   - 現行PS2RecompのC++ソース出力方式をそのまま実行時JITへ転用するのは難しい。LLVM ORC等、または独自ホストコード生成器が必要。

5. 動的コードのキャッシュ無効化
   - 実行中コードのロード・変更を追跡し、該当JITキャッシュを無効化する仕組み。
   - JIT実装と同時に設計すべきで、後付けでは危険。

## 推奨優先順位

1. 実行可能コード全体のentry網羅生成
2. 共通PC解決機構の設計・実装
3. インタープリターfallback
4. 動的JIT・コードキャッシュ
5. JITキャッシュ無効化・整合性管理

## Local investigation direction

- 現行 candidate loop の補助として「entry網羅生成」がどれだけ有効かを scratch で小規模評価する。
- mainline vendor / runtime / JIT 実装は行わず、まず生成候補数、重複数、ビルド時間、実行時未登録PC解消率を測る。

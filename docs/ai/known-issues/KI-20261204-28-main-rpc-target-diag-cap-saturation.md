# main RPC target diagnostic の共有 report cap が飽和した

**Date**: 2026-12-04
**Status**: Open（次診断設計で扱う）

## 症状

- `main_rpc_target_diag_run_1` の `[r010:rpc-target]` は 24 件のみで、すべて `target=0x2988d0 source=0x2988a4 kind=DirectCall` だった。
- 診断対象の `0x123790` と `0x2984b4` は target log として 0 件だった。
- target 別ではなく共有 cap 24 件であるため、早期から反復する `0x2988d0` が cap を満たし、他の target の到達可否を判定できない。

## 影響

- `0x123790` / `0x2984b4` が未到達だと断定できない。
- `0x2988d0` が RPC target 系統の一部として到達していることは確認できる。
- 次 run の診断設計を変えないと、`0x28a1b4` wall に対する target 別因果を分離できない。

## 候補処置

- `[r010:rpc-target]` を target 別 cap へ変更する。
- 反復 target の出力を抑え、初回観測と PC-level counter を優先する。
- scheduler checkpoint ではなく、RPC target 付近の dispatch target 側で low-volume target counter を出す。

# main RPC target diagnostic の共有 report cap が飽和した

**Date**: 2026-12-04
**Status**: Resolved（軽量後の main scratch で target 別 cap と semaphore per-op cap を導入済み）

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

## 解決

- `docs/ai/decisions/2026-12-04-main-rpc-target-semaphore-diag-result.md` の run で、`PS2X_MAIN_RPC_TARGET_DIAG` による target 別 cap と summary を導入した。
- `0x123790`: `target_total=1`、`source=0x28a1b4` direct call として到達確認。
- `0x2984b4`: target log 0 件。target 別 cap 導入後も到達せず。
- `0x2988d0`: `target_total>=2048` の summary 確認。共有 cap 飽和問題は解消。
- semaphore 側も `PS2X_MAIN_SEMA_DIAG_SIGNAL_MAX` / `PS2X_MAIN_SEMA_DIAG_OTHER_MAX` で id/op ごとに low-volume 化し、id10 signal 履歴を確認した。

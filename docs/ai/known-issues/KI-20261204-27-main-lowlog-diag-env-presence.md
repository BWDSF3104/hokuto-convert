# main low-log run で診断 env を無効化できなかった

**Date**: 2026-12-04
**Status**: 低ログ run 不正を確定・no-diag run へ切り替え済み

## 症状

- `main_lowlog_wall_run_1` は `PS2X_MAIN_PRIORITY_DIAG=0` / `PS2X_MAIN_SEMA_DIAG=0` を設定していた。
- しかし診断コードは `std::getenv(name) != nullptr` で enabled を判定するため、値 `'0'` でも diagnostic が有効になる。
- `PS2X_MAIN_PRIORITY_DIAG_FROM_VBLANK` / `PS2X_MAIN_SEMA_DIAG_FROM_VBLANK` を設定しなかったため、既定 from vblank 側のログが早期から出る可能性がある。

## 影響

- `main_lowlog_wall_run_1` の terminal `vblank=12430 pc=0x28a1b4 dma/gif=6324` は、真の低ログ条件ではなく診断 env 混入下での結果として扱う必要がある。
- state compare 自体は valid: `main_sema_diag_run` と `vblank100..12400` `DETERMINISTIC`。
- 早期 wall 原因の isolation には diagnostic env を unset した run が必要。

## 処置

- `docs/ai/tmp/main_run_lowlog_wall.ps1` を修正し、`PS2X_MAIN_PRIORITY_DIAG*` / `PS2X_MAIN_SEMA_DIAG*` を `Remove-Item Env:...` で削除した。
- `main_no_diag_wall_run_1` を `scratch/r024_main_no_diag_wall_1` へ起動した。

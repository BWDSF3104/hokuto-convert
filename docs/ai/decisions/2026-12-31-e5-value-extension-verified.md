# E5 dump read-only 拡張の確認（2026-12-31）

**Date**: 2026-12-31

## 変更（nested commit `ad41053`）

- `main.cpp` の `[ev5]` 行に、HP（`0x00AAED58`）・TIMER（`0x0030B2BC`）・SLOT_PTR（`0x002FC508`）の先頭 u32 生値を `HP_val`/`TIMER_val`/`SLOT_PTR_val` として追加。
- 既存の FNV-1a ハッシュは維持。read-only（guest 読取のみ）・env ゲート `PS2X_SEMANTIC_EVIDENCE`（既定 OFF）・表示経路・既定値に触れない。

## 確認

- dev 増分ビルド `e5-value-ext-dev-build`（exit 0、71 steps、exe 56,201,216 bytes、2026-12-31 02:12:36 JST）。
- smoke run（`PS2X_LOCAL_PLAY=1`、`PS2X_LOCAL_TARGET_FRAMES=3000`、`PS2X_SCHED_DETERMINISTIC=1`、`PS2X_SEMANTIC_EVIDENCE=1`）: exit 0、`[local] loop end frames=3000`、`[ev5]` 行 3,000 件、`HP_val`/`TIMER_val`/`SLOT_PTR_val` 出力確認（frame 0-1 は pre-spawn のため 0）。
- semantic 状態形式への変更は行わない（判断事項）。

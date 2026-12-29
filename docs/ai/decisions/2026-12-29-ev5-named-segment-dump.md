# semantic named-segment dump (E5) 実装（2026-12-29）

**Date**: 2026-12-29

## 実装

- `main.cpp` の semantic evidence probe（`PS2X_SEMANTIC_EVIDENCE`・既定 OFF・読み取り専用）に E5 ブロックを追加。P1band/P2band/HP/TIMER/SLOT_PTR の名前付き FNV-1a ハッシュを毎フレーム出力する。
- 挙動不変（読み取り専用・既定 OFF）。

## 検証

- dev exe で smoke test: `[ev5] f=0 P1band=0xe6a1d1c5 P2band=0xe6a1d1c5 HP=0x69691905 TIMER=0x69691905 SLOT_PTR=0x9be17165` が出力されることを確認。
- 恩恵: 状態を名前付き単位で読める（デバッグ性）。速度・ビルド時間への影響なし。

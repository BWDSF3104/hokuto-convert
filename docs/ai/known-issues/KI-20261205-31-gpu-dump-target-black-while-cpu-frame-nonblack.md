# GPU dump target12430 では adapter readback 黒、同 vblank 範囲の CPU 線では frame nonblack

**Date**: 2026-12-05
**Status**: 現役（visual evidence gap、main dispatch blocker ではない）
**Related**: `docs/ai/tasks/2026-12-05-gpu-backend-frame-png-capture.md`, `docs/ai/decisions/2026-12-05-gpu-backend-frame-png-dump-capture.md`

## 症状

- GPU authoritative run で target vblank `12430` の R013 dump 时、GPU frame capture の readback 候補がすべて黒になる。
  - `[r013:gpu-read-local] display1/display2/context0/context1 nonblack=0`
  - `saveVram` fallback も `nonblack=0`
  - adapter `pcsx2gs::snapshot` fallback は ok=1 だが PNG は黒
- 同じ main build で CPU backend target12430 run では `frame_source=upload` となり、640x512 の非黒 VERSUS 画像が保存される。
- target `12400` の GPU run では `gs-read-local:display1` で非黒 VERSUS 画像が保存される。target `13700` でも battle 画像が保存される。

## 影響

- GPU backend の frame capture 自体は `12400` や `13700` といった battle 前後 vblank で実画像を取れる。
- ただし main wall 候補の `12430` だけ GPU adapter 側の target/local memory が黒になるため、progress 判定に使う visual evidence が target ちょうどでは取れない可能性がある。

## 未確定

- `12430` で adapter display target が本当に黒になったのか、adapter 側の current target が dump 時点で黒 clear 済みなのか、hardware target が local VRAM/download 経路に乗っていないだけかは未確定。
- CPU backend 側の `upload` 画像が target 時点の accurate display か、host presentation latch の遅延か未確認。

## 次候補

- target `12430` 直前の vblank で GPU snapshot/readLocal 非黒を確認し、どの vblank で黒転移するかを調べる。
- adapter の present timing と current target の扱いを診断する。必要なら単点診断計装案として提示し、ユーザー判断後に実施する。

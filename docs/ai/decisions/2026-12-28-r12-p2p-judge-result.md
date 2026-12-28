# live P2P 判定 run 結果（2026-12-28）

**Date**: 2026-12-28
**構成**: seat1 .104（checkpoint exe）／seat2 .114（Release exe）、FrameDelay 8・RemoteInputHoldFrames 8、VS2P・StateLoadAt 4200。

## depth 分布（post-session）

- seat1: rollback なし（ローカル seat は確認済み入力のみ）。
- seat2: post-session depth 7 が定着（loaded=8183-8483 の連続）。depth>=4 は充足、depth>=8 は未達（最大 7）。
- ref run（hold 0）でも post-session depth 4-7 が出ていた。live P2P の実ネットワーク遅延が depth を生む。

## 判定

- depth>=4 の厳密 bracket は seat2 で充足（loaded-1 の capture と (loaded, lastSaved] の capture が dense capture で揃う）。
- depth>=8 は未達。hold 8 では depth 7 が上限。
- 次の単点変更（推奨）: RemoteInputHoldFrames を 9 に上げる（depth 8 への到達を狙う）。既定化・性能主張更新は厳密 gate 通過まで行わない。

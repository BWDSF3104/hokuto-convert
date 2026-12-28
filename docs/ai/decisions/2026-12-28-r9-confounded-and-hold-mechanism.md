# r9 の混同と受信経路保持注入の採用（2026-12-28）

**Date**: 2026-12-28

## r9 の混同（実物確認）

- r9 は runOnly で checkpoint exe `703AD9AB…`（遅延コード未搭載のビルド）を使った。seat2 のログに `[input:script] status=delay` 行がなく、初回 press は frame 4500（shift されれば 4508）だった。
- つまり r9 では `PS2X_ONLINE_INPUT_DELAY_FRAMES` は効いていない。depth 6／4 は自然な loopback rollback で、遅延注入の効果を証しない。
- 機構判定: script shift は press 時刻を遅らせるだけで、GGPO へは入力が生成された frame に対して提出されるため、相手 seat への到着遅延にはならない（frame stamp は正しい）。rollback depth を決めるのは予測した frame に対して実入力が何 frame 遅れて届くかであり、post-session depth 1 はこの説明と整合する。

## 採用: 受信経路の保持注入

- `PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES`（既定 0 = 無効・N=4／8 切替）。`advanceOneFrame` の `synchronize_input` 直後で remote slot のみを N 回分保持し、step() へ渡す入力を N フレーム遅らせる。re-simulation path（`onAdvanceFrame`）は raw confirmed 入力のまま（予測セマンティクス）。
- 配線: `online_seat_launch.ps1 -RemoteInputHoldFrames` → evidence run は seat 2 だけに適用。既定化・mainline 統合なし。scratch 変更は vendor/new-ggpo へ同一変更をミラーし、nested repo にコミット。
- r10 profile は build+run（hold コードを含む release exe の再ビルド必須）。投入は frame32 診断完了後。

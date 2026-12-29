# 候補 B（1KB 粒度）判定（2026-12-29・shift10-measure4）

**Date**: 2026-12-29

## 実行

- ジョブ `shift10-measure4`: exit 0、両 seat `loop end frames=9000 inBattle=1`。
- exe: `scratch/build/prof_release_shift10/ps2EntryRunner.exe`（58,022,912 バイト、2026-12-30 03:59:46 JST）。
- 条件: `PS2X_DIRTY_PAGE_SHIFT=10`、`PS2X_SAVE_PROFILE=1`、`PS2X_IOP_RESTORE_PROF=1`、`PS2X_DIRTY_REDUNDANT_PROF=1`、`TargetFrames=9000`、`StateLoadAt=4200`、FrameDelay 8、両 seat 同時実行。

## 実測

- seat1: saveState n=3500、p50/p95/p99 = 391,741 / 852,477 / 1,627,859 µs。saveDelta n=3390、dirty_avg_us=444,293、remainder_avg_us=102、dirtyPages_avg=712、dirtyPages_max=17,065。
- seat2: saveState n=3500、p50/p95/p99 = 393,014 / 821,612 / 1,484,549 µs。saveDelta n=3390、dirty_avg_us=442,470、remainder_avg_us=103、dirtyPages_avg=712、dirtyPages_max=17,065。
- load n=0（両 seat）。rollback による決定論証跡なし。
- checksum 比較: 両 seat 3500 フレーム共通、mismatch 2,385 件（first 1115）。決定論 PASS とみなさない。

## 判定: 採用不可（候補 B 閉止）

- 100µs 改善基準を満たす証跡がない。prof Release 基準（saveDelta avg 約 225µs、dirty 約 136µs、dirtyPages_avg 216）に対して桁違いに遅い。
- 本 run は `PS2X_DIRTY_REDUNDANT_PROF` の per-save cerr 計装を含み、dirty 計測区間が報告コストを含むため、shift10 単独の効果を clean に分離できない。
- load n=0 のため決定論ゲートも未充足。checksum 不一致も残る。

## 次手

- 候補 B は閉止。次候補はコピー量削減（部分チャンク）・並列化の設計のみとし、既定化・性能主張更新・mainline 統合はしない。
- 次に NAT loopback を単独再実行し、STUN/MQTT/パンチ/GGPO の到達点を分けて記録する。

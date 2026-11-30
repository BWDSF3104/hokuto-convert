# Wakeup notification-first

**Date**: 2026-11-30
**Status**: 現行運用

## 決定

自律並行調査中の scheduled wakeup は、基本完了通知や background process 完了通知を先に使うことを前提とし、polling 用の wakeup は最小限にする。短時間に複数本立てず、完了確認用の保険として長めの 1 本に寄せる。通知または状態確認で完了が確定した時点で、残っている wakeup は解除する。

## 適用方針

- remote build / remote run / local runner の完了監視は、可能なら background process 完了通知を待つ。
- 完了通知が直接得られない場合のみ、統合 insurance wakeup を 1 本だけ置く。
- 直近の定期 wakeup を重ねて polling にしない。
- 完了確認済みイベント用の wakeup は即時 cancel する。
- 進行中イベント用の wakeup は、次行動に間に合う範囲で長く保つ。

## 直近反映

- `wku_22ad83566001VTOYzQSfxrw407` を取消
- `wku_22ad8e7b20015d69ClziGMOB5Q` を取消
- `wku_22adc89bf0016gbC1Yd1qeZf9i` を remote + diag93 の統合 insurance として 2026-11-30T05:35:00Z に設定

## 関連

- `S:\Documents\Kilo_Commons\Common_Operations\docs\ai\decisions\2026-11-26-build-monitor-parallel-work.md`

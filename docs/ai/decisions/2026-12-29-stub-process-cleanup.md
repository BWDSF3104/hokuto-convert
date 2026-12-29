# 残存 stub プロセス整理（2026-12-29・PID 単位）

**Date**: 2026-12-29

## 確認

- `mqtt_broker_stub.py 18883`: PID 10868（親 wrapper PID 3676、ジョブ `mqtt-broker-stub7`）。
- `stun_stub.py 19302`: PID 18212（親 wrapper PID 20468、ジョブ `stun-stub2`）。
- 依存する loopback ジョブは実行中なし（`stun-mqtt-loopback6` は not-started、`shift10-measure4` は shift10 測定中）。名前指定の一括 kill は行っていない。

## 整理

- `background_build.ps1 -Action stop -Name mqtt-broker-stub7` → PID 10868 消滅。
- `background_build.ps1 -Action stop -Name stun-stub2` → PID 18212 消滅。
- 再確認: `NO_STUB_PROCESSES`。

## 注意

- 次の NAT loopback 単独再実行では stub を新規に起動する。既存 stub の継続利用はしない。

# Release LTCG exe（NAT 用）の .114 ビルド完了（2026-12-31）

**Date**: 2026-12-31

## 成果物

- exe: `\\192.168.2.114\Build\HokutoConvert\scratch\build\PS2Recomp_unified_release_ltcg_nat_114\ps2xRuntime\Release\ps2EntryRunner.exe`
- サイズ: 58,056,192 bytes、更新日時: 2026-12-31 02:53:12 JST。
- SHA256: `00B2E11364A5F45076EBB60C0C63041EA64E798FAA9EB4CD2E248AED7A78696C`
- nested HEAD: `8502267`（chunk64＋secret 認証配線）、manifest_id `0519a7204cb95e64`、flagcheck PASS。
- `check_run_exe`: `RELEASE_OK`、post-build manifest + run-exe gate PASS。
- プロファイル: `release-ltcg-nat-114`（configure＋build の新鮮 build dir）。初回投入（`unified-release-ltcg-judge-114`）は prelaunch 失敗（generated part_000 の live-origin 差異＋stale build dir）で、part_000 を live import で復元して再投入した。

## 到達点

- 外部 NAT テストの Release LTCG exe 用意が完了。dev exe は判定に使わない条件を満たす。
- secret 認証・stun-mqtt 配線は nested HEAD に含まれる。

## 未確認（分離）

- 実 NAT・公開 STUN/MQTT への実接続、UPnP フォールバック、secret 認証の公開 broker での実証。
- 両側 firewall preflight（外部相手の公開 IP に対する RemoteAddress スコープはユーザー判断）。

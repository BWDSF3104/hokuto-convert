# External NAT preparation (2027-01-01)

## Firewall exception
- Not created. The session runs elevated (administrator: True), but
  the peer public IP is unknown while mpc0530 Wi-Fi is down, and the
  rule must be scoped to the peer public IP (UDP 25500-25501,
  inbound, current exe path) — broadening to Any address is forbidden.
  Needed operation once Wi-Fi is restored: read the peer public IP
  from the STUN exchange, then create the scoped rule for
  `scratch\build\release_ltcg_replay\ps2EntryRunner.exe` (and the
  .114 counterpart), then read it back and record rule name, exe
  path, RemoteAddress, and ports.
- Existing rules are Windows Firewall "Query User" auto-rules for
  older build paths (Allow, Any port/address); none cover the
  current exe paths.

## mpc0530 exe placement
- Not verifiable: `mpc0530` ping fails; reachable neighbors are only
  192.168.2.114, the gateway, and 100.83.101.21. LAN-direct transfer
  is impossible while Wi-Fi is down. Hash comparison deferred to
  restoration.

## STUN/MQTT dry-run checklist
- MQTT: `broker.hivemq.com:1883` TCP connect succeeded (re-checked).
- STUN: TCP connect to `stun.l.google.com:19302` fails, but STUN is
  UDP — inconclusive. Prior LAN dev5 run recorded STUN ok=1 on both
  sides. UDP reachability is confirmed only during a real run.
- External run start conditions (checklist): Wi-Fi restored on
  mpc0530; exe set placed with SHA256 match; scoped firewall rules
  created on both hosts; STUN/MQTT env set per the external-test
  procedure (stun-mqtt, no `-NatMode`).
- No external run was performed.

## Parallel tools verification
- `tools/analysis/tests`: 24 passed.
- `test_launch_job`, `test_launch_runner_json_file`,
  `test_build_bisect_dev`: ALL PASS.
- `test_remote_input_hold` and `test_ggpo_battle_visual_run` fail
  only on missing built exes (dev_noltcg_ninja / unified release
  paths) — environmental, not code regressions. Committed with the
  tools commit `a0c674bc` (includes .bak profile backups swept in
  with tools/).
- Discard candidates (synclogs, watch.json, obj/exe, harvest) left
  untouched, recorded only.

## Remaining gap
- Only mpc0530 Wi-Fi restoration (plus the firewall rule creation
  that depends on it). No external NAT run until then.

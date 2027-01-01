# External NAT test feasibility check (2027-01-01)

## Conclusion
Not ready for a real external NAT run. The live P2P gate PASS is
met, but two blockers remain: the peer (mpc0530) Wi-Fi adapter is
down (user-confirmed; basic fixes not re-proposed), and no Windows
Firewall exception exists for the current exe paths.

## Checks performed
- Procedure: `docs/ai/reference/nat-stun-mqtt-external-test.md`
  (finalized, incl. §7 firewall preflight).
- NAT wiring in current nested source: `ggpo_nat.cpp` and
  stun-mqtt handling in `ggpo_session.cpp` (`PS2X_GGPO_NAT_MODE`,
  `PS2X_GGPO_STUN_SERVERS`, `PS2X_GGPO_MQTT_BROKER`,
  `PS2X_GGPO_ROOM`, `PS2X_GGPO_ROOM_SECRET`).
- Exe placement: nat_114 exe present on .114; latest-source replay
  exe `99E24A63...` present on both .104 and .114 (hash verified).
  A latest-source NAT run has not yet been executed.
- MQTT: `broker.hivemq.com:1883` TCP connect succeeded.
- STUN: TCP connect to `stun.l.google.com:19302` failed, but STUN
  is UDP — this check is inconclusive. Prior LAN dev5 run recorded
  STUN ok=1 on both sides.
- Firewall (.104): 660 inbound enabled rules exist, but none match
  `release_ltcg_replay` or `PS2Recomp_unified_release_ltcg_nat_114`
  exe paths (rules exist only for older unified build paths).
- Public IP: not verified in this check.

## Gaps before a real run
1. Peer mpc0530 Wi-Fi down (user-confirmed) — peer-side repair
   outside this project's scope; no basic-fix re-proposal.
2. Firewall exception for the current exe path(s) on both hosts
   (§7 preflight).
3. Latest-source NAT run unproven (only LAN dev5 with older build).
4. Public IP / UDP STUN reachability to be confirmed during the run.

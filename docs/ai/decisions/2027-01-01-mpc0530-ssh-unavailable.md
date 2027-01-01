# mpc0530 SSH unavailable (2027-01-01)

## Facts
- mpc0530 reachable on LAN (192.168.2.253) and Tailscale
  (100.118.8.76). exe set transferred by LAN and SHA256-verified
  (99E24A63...); seat2 launch script placed on mpc0530.
- SSH/WinRM ports closed: 22, 2222, 2200, 5985, 5986 all fail on
  both addresses. OpenSSH Server appears not installed/enabled on
  mpc0530, so seat2 cannot be launched remotely from .104.
- .104 firewall rule created and read back: UDP 25500-25515
  inbound, Allow, RemoteAddress 192.168.2.253, current exe path.
  mpc0530 firewall cannot be verified remotely (C$ denied).

## Seat1 attempt
- seat1 launched visible with real controller (HID) and 60 FPS cap.
- Charselect-sync barrier timed out after 120001 ms (proceeding
  unconnected); loop end frames=14000 inBattle=0. Not a session:
  seat2 was not running. Relaunch seat1 only after seat2 is up.

## Next step
- Enable OpenSSH Server on mpc0530 (user-side), or start
  `mpc0530_seat2.ps1` on mpc0530 manually, then relaunch seat1.
- Then aggregate both seats' logs (session established, battle
  entry, depth distribution, anomalies) and record separately
  from controller input-reflection confirmation.

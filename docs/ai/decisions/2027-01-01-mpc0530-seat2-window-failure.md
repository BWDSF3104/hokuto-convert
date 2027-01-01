# mpc0530 seat2 window failure (2027-01-01)

## Facts
- seat2 launched via SSH / scheduled task ran headless: process
  alive (CPU 130s, WS 308MB) but MainWindowHandle=0 and no
  top-level windows enumerated. GS child window was created under
  a parent handle, but no visible window appeared.
- seat2 finished unconnected: `loop end frames=14000 inBattle=0`.
  seat1 also ran without a session.
- Connection itself works when both launch: seat1 accepted seat2
  on TCP 25502 ("peer connected after 15581ms"), StateLoad ok=1
  on both, identical rdram hash 0x57e882c2989f671d.

## Cause
- GUI launch from SSH (session 0) / scheduled-task trigger from
  SSH does not reliably produce a desktop window on mpc0530.
  TCP firewall rule (25500-25515, peer IP 192.168.2.253) was
  added and read back; UDP rule likewise.

## Next step
- seat2 must be started by the user on the mpc0530 console
  desktop (`mpc0530_seat2.ps1`), then seat1 relaunched on .104.
  Do not rely on SSH/scheduled-task GUI launch for seat2.

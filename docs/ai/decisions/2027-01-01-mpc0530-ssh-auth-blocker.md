# mpc0530 SSH auth blocker (2027-01-01)

## Facts
- OpenSSH Server is enabled on mpc0530 (port 22 open).
- Public-key auth fails. The local key `kilo_build_relay` was
  installed at `C:\Users\fujim\.ssh\authorized_keys` via SMB, but
  Windows OpenSSH reads `C:\ProgramData\ssh\administrators_authorized_keys`
  for administrator-group users, and the `C$` share is denied.
- ACL fix over SMB failed (account-name to SID mapping).

## Needed operation (on mpc0530, one command)
Add the public key to the administrators file, e.g. in an elevated
PowerShell on mpc0530:
  Add-Content -LiteralPath "C:\ProgramData\ssh\administrators_authorized_keys" -Value (Get-Content -LiteralPath "C:\Users\fujim\.ssh\kilo_build_relay.pub" -Raw)
  (or append the key line directly), then retry
  `ssh -i C:\Users\fujim\.ssh\kilo_build_relay fujim@192.168.2.253`.

## State
- exe set on mpc0530: hash-verified. seat2 launch script placed.
- .104 firewall rule created and read back.
- seat1 must be relaunched only after seat2 is running.

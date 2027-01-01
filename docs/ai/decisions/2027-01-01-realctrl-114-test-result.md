# .114 + real-controller test result (2027-01-01)

## Checked (measured)
- Connection: seat1 accepted seat2 on TCP 25502 (peer connected
  after 1248ms).
- StateLoad: both seats frame=4200 ok=1, identical rdram hash
  0x57e882c2989f671d.
- Windows: seat1 MainWindowHandle 7017824; .114 seat2
  MainWindowHandle 1573314 (interactive-session measurement).
  GS drawing started on both (gif_calls>0).
- Exe (both hosts): 99E24A63EC960FAD39808A24F6362CEF9D2D717635D8A5CA4FBAD496E7444A4A.
- Battle entry: both seats frame=7137, session established.
  Loop end: frames=14000 inBattle=1 on both seats.
- Input reflection: seat1 real controller (HID) operated the
  charselect; seat2 AUTO script (ranges ending <= 6000, no battle
  input). Battle entered after user operation.
- Captures (seat1, direct review): f6000 PLAYER SELECT
  (Kenshiro 1P vs Raoh 2P), f13990 battle in progress (timer 67)
  — normal, matching the same-scenario reference.

## Rollback evidence (separate)
- seat1: rollback total=0. seat2: rollback total=84,
  post-session=0 (all loaded <= 7137). No post-session depth
  evidence was observed in this run; depth figures are recorded
  only, not as proof of rollback correctness or smoothness.

## Unchecked
- No gate run for this pair (capture set is 6000/13990 only,
  not the dense window). Screen content beyond the two reviewed
  captures is unreviewed.

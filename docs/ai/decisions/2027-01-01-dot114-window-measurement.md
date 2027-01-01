# .114 seat2 window measurement (2027-01-01)

## Method
- Launched .114 seat2 with the same launch route and profile as
  the live P2P test (vs2p-window-check-seat2-114, cloned from
  vs2p-live-p2p-seat2-114; only CaptureDir/LogPrefix differ).
- Measured MainWindowHandle from the interactive session via a
  trigger-less manual task (created, run, deleted immediately).

## Result
- pid=5988, sessionId=1, mainWindowHandle=721946,
  title='PS2-Recomp | SLPM_666.60'.
- The .114 seat2 window did appear. The .114 live tests' display
  stood; no correction to the tag
  `gate-pass-20270101-live-p2p-wide-window` evidence scope is
  needed on display grounds.

## Comparison with mpc0530
- Common: same exe, same profile family, same scheduled-task
  Interactive launch, same StateLoadAt 4200.
- Difference: default seat2 window position (660,0). mpc0530's
  primary screen is 1024x768, so the 640-wide window extends past
  the display edge; .114's display accommodates it. Fix applied:
  -WindowX 0 -WindowY 0 for the mpc0530 seat2 script.
- Session-0 measurement of MainWindowHandle returns 0 for
  session-1 processes; interactive-session measurement is required.

# mpc0530 seat2 window measured (2027-01-01)

## Measurement (not log inference)
- Interactive-session diagnostic (scheduled task, LogonType
  Interactive): ps2EntryRunner pid=17432, session=1,
  **NO WINDOWS FOUND** by EnumWindows from the interactive session.
- GS child window was created (child_window_done) under a parent
  handle, but no top-level window exists. The process renders
  (gif_calls=460) with no visible window.

## Conclusion
- Scheduled-task/SSH launch does not produce a visible window on
  mpc0530, even in the interactive session. Connection and
  StateLoad succeed; only presentation fails.
- seat2 must be started directly on the mpc0530 console desktop
  (`mpc0530_seat2.ps1`), then seat1 is relaunched on .104.

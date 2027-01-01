# Completion-notification recurrence prevention (2027-01-01)

## Observed recurrence
- The widened-window replay job `bgp_2d08e65b1001BJororRN94rPTN`
  completed (exit 0, 1307 captures, loop end 14000 inBattle=1)
  without a completion notification arriving before the next user
  prompt. The same pattern was seen earlier with
  `vs2p-replay-judge-seat2-114_run` (terminal log present, notification
  held). Notification delivery is not a reliable completion signal.

## Permanent procedure
- At the start of every turn with pending jobs, verify artifacts
  directly first: background_process status, err-log tail (battle
  entry / loop end), capture counts, and file timestamps/sizes.
  Never assume a job is still running or failed from notification
  absence alone.
- Do not poll or sleep; the artifact check is a one-time state read
  at a natural work boundary, then continue with the next step.
- Record the verified state (exit, captures, loop end) in the
  decision record for the run, as done for the widened replay.

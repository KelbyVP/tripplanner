## Sub-features

Day identity chrome, occasion diary, ashore window, Today screen.

## How to get to it (user POV)

From a built tree, `app/tools/launch.ps1`. Today is the first tab (default `--page today`). Leave-by is a stack push from the red cue, not a tab. Look-lock: `app/tools/launch.ps1 --look-lock` (Programme).

Good: Halifax fixture (`client/fixtures/escape_day6.json`) paints the journal line, occasion diary, one ashore sentence, and the red leave-by cue with a pin. Sync chip is empty when the day is live.

## Gotchas

TodayScreen must not bind the LeaveBy singleton. AppFrame passes `hasLeaveBy`, `leaveByLabel`, and `leaveBy`. A QML `import TripPlanner.LeaveBy` under `features/today` fails the Import DAG (Feature → Feature). QML module is `TripPlanner.Today`. AshoreWindow is the one ashore sentence; TimeDomain is the one clock.

## Sub-features

Leave-by pin, walk minutes, engine, Leave-by screen. YOUR GROUP is a sub-feature of this screen, not its own Feature folder.

## How to get to it (user POV)

From Today, tap the red leave-by cue. Back returns to Today. No bottom-nav tab. Direct: `app/tools/launch.ps1 --page leaveby`. Look-lock plates: `--page leaveby --look-lock`.

Good: navy ground, pin time, walk minutes, YOUR GROUP. Halifax walk is the pipeline figure, not a hand estimate.

## Gotchas

QML module is `TripPlanner.LeaveBy`. GroupLine.cpp must include kit `SlackLadder.h`, not `LeaveByEngine.h`. Group feed types live in kit `GroupFeed.h`. Walk minutes come from `client/assets/leaveby/walk_manifest.json`. `client/tools/walk_pack_check.ps1` fails closed unless `source` is exactly `pipeline` and every fixture port day has a non-empty `basis`.

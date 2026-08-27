## Sub-features

Leave-by pin, walk minutes, engine, Leave-by screen. YOUR GROUP is a sub-feature of this screen, not its own Feature folder.

## How to get to it (user POV)

From Today, tap the red leave-by cue. Back returns to Today. No bottom-nav tab.

## Gotchas

QML module is `TripPlanner.LeaveBy`. GroupLine.cpp must include kit `SlackLadder.h`, not `LeaveByEngine.h`. Group feed types live in kit `GroupFeed.h`. Walk minutes come from `walk_manifest.json` (`source: pipeline`).

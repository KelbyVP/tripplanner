# TripPlanner verification map

This directory is the maintained source for verifying the traveler-facing screens of TripPlanner (`Are We There Yet`). Read the index before driving the app, then use the matching feature file as the recipe.

The five files are the bottom nav in `kit/DestinationCatalogue.cpp`: Today, Ports, Pack, Money, Memories. Overlays (leave-by, capture, screening, readiness, in-town, settings) are named where a file touches them. They are not separate feature files yet.

## Baseline preconditions

- Windows, with `TripPlannerApp.exe` built at `_work/build/TripPlannerApp.exe` (see the skill Launch section).
- Run `tp-verify.ps1 launch` so the process is one this run started, with `--look-lock` and an empty artwork channel.
- Run `tp-verify.ps1 doctor` and require pid, title `Are We There Yet`, and the launched page.
- Never drive a `TripPlannerApp` this run did not start. Never `adb` a serial that does not start with `emulator-`. Never run `app/tools/fetch-phone-apk.ps1` against a handset.
- A non-Windows host exits 2 from the helper. That is a blocked run. Do not report a feature as verified.

## Driving conventions

- Start every recipe from the baseline state unless its preconditions say otherwise.
- The harness command, from the repo root, is `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1`.
- Feature files write that command in full. Keep the flags unchanged.
- Page changes use `--page` at launch or the Ctrl+1 through Ctrl+5 chords inside `drive`. Do not send Ctrl+T.
- Do not run `client/tools/capture-look-lock.ps1` as a substitute. It writes product plates under `client/docs/look-lock/`.
- Restore `last_destination` by running cleanup. Do not delete proof files during cleanup.

## Proof and skip reporting

- Capture the user action and the resulting window, not only a final screenshot with no command log.
- UI proof is `shot-<page>.png` plus `drive.log`. The PNG shows the title `Are We There Yet`. For every page except Money, `drive.log` records programme navy `#1f3a5f` at the look-lock sample point.
- Record the feature file and `-Page` with every artifact. The evidence directory path is the record.
- Report an unreachable path with the command and the unmet precondition. A cloud VM with no exe is unreachable, not a pass.
- Do not report a skipped entry point as verified through a different path. Opening Pack does not verify Readiness. Opening Today does not verify the leave-by cue.

## Feature entry contract

Each feature file starts with an H1 title and one paragraph describing the user-visible behavior. It then uses exactly four H2 sections in this order.

1. `Sub-features` lists short IDs with one line for each behavior.
2. `How to get to it (user POV)` lists every user entry point.
3. `Driving it with tp-verify` starts with `Preconditions:` and uses labeled bullets that pair each user action with an exact command and observable result.
4. `Gotchas` lists traps that can waste or invalidate a verification run.

## Features

- [Today](./today.md) covers the default day screen, the journal line, and the Programme-skin proof.
- [Ports](./ports.md) covers the land-day list and the idle empty plate `No ports yet`.
- [Pack](./pack.md) covers the packing list and the idle empty plate `No plan on the server.`
- [Money](./money.md) covers the cash page. The harness saves a screenshot and does not sample a pixel.
- [Memories](./memories.md) covers the library. The empty line `Nothing captured.` is only true when this profile's capture index is empty.

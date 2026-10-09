# Memories

Memories is the capture library. With an empty device index it reads `Nothing captured.` A Windows profile that has already captured shows those rows instead. Share and trash act on that library.

## Sub-features

- `memories-open` shows the Memories tab.
- `memories-empty` shows `Nothing captured.` when the capture index has no rows.
- `memories-library` shows this profile's captured rows when the index is not empty.
- `memories-share` is the `Share this day with the trip` control. This file does not tap it.

## How to get to it (user POV)

- Tap the `Memories` label in the bottom nav.
- On a keyboard, press Ctrl+5.
- The tab can show a pending-review numeral. No other tab does.

## Driving it with tp-verify

Preconditions:

- `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor` prints `PASS doctor` and title `Are We There Yet`.
- Do not delete or move the capture index under AppData. The helper does not, and the recipe must not either.

- **Open Memories from a cold start.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page memories`. Exit code is 0. `launch.log` records `--look-lock --page memories`.
- **Open Memories from another tab.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page memories`. The script sends Ctrl+5.
- **Proof.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page memories`. Exit code is 0. `drive.log` records `pixel=#1f3a5f at (64,878)`. `shot-memories.png` shows title `Are We There Yet` and the Memories tab. On an empty index the line is `Nothing captured.` On a used profile the PNG shows that profile's rows. Either result proves the page opened. Record which one the shot shows.

## Gotchas

- `Nothing captured.` is not the baseline on a machine that already has captures. Do not delete rows to force the empty line.
- Do not tap `Share this day with the trip`, trash, or restore. Share opens the screening gallery and writes verdicts. Trash changes the library.
- `memories-share` is not driven. `--page screening` is a developer route onto that gallery. A Memories screenshot does not prove it.
- The helper clears `TP_MEMORIES_EMAIL` and `TP_MEMORIES_PASSWORD` so this run does not log the memories channel into the house server.
- Leaving the Memories tab stops a live voice take. Do not start a recording and then `drive` another page.

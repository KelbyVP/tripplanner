# Today

Today is the day screen. It shows the journal line, the day pager, the occasion list, and, on a day that has one, a red leave-by cue. It is the first bottom-nav tab and the default page.

## Sub-features

- `today-open` shows the Today tab.
- `today-journal` paints `journalLine` for the visible fixture day.
- `today-pager` moves the visible day from the previous and next cues.
- `today-leave-cue` shows the red leave-by cue when that day has a leave-by. This file does not open it.

## How to get to it (user POV)

- The app opens on Today unless a previous run stored another `last_destination`.
- Tap the `Today` label in the bottom nav.
- On a keyboard, press Ctrl+1.

## Driving it with tp-verify

Preconditions:

- `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor` prints `PASS doctor` with `page=today` and title `Are We There Yet`. Launch with `-Page today` when the instance is not up yet.
- `--look-lock` is in effect, so the skin is Programme.

- **Open Today.** Launch on the Today page. Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page today`. The process stays up. Exit code is 0. `launch.log` records `--look-lock --page today`.
- **Confirm the window.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor`. The line contains `title=Are We There Yet` and `page=today`.
- **Proof.** Capture the painted page. Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page today`. Exit code is 0. `drive.log` records `pixel=#1f3a5f at (186,886)`. `shot-today.png` shows the window title `Are We There Yet` and the journal line. The harness does not OCR that line. The visible day follows the bundled journey plus `Today.restoreLastDate()`, so the words are not a fixed string across machines.
- **Already on another tab.** Move with the chord instead of a second process. Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page today`. The script sends Ctrl+1, then writes the same pixel line.

## Gotchas

- `today-pager` and `today-leave-cue` are not driven. The harness has no click on `prevDayCue`, `nextDayCue`, or `leaveByCue`. A Today screenshot does not prove them.
- Tapping the red cue leaves Today for leave-by. Do not send that click during this recipe.
- Ctrl+T changes the skin. The script does not send it. Programme navy at (186, 886) is the Today sample from `client/tools/capture-look-lock.ps1`. (64, 878) is the selected Today icon and is not navy on this page.
- An unknown `--page` exits 2 and never shows a window.
- Launch writes `last_destination`. Cleanup writes the previous value back. Do not skip cleanup on a box someone uses.

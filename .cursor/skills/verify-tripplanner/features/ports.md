# Ports

Ports is the land-day list under the Plan destination. With the artwork channel idle, the list is empty and the screen reads `No ports yet`.

## Sub-features

- `ports-open` shows the Ports tab.
- `ports-empty` shows `No ports yet` when the trip repository is the fixture or still idle.
- `ports-list` shows one row per land day when a live channel has days. The baseline launch does not do this.

## How to get to it (user POV)

- Tap the `Ports` label in the bottom nav.
- On a keyboard, press Ctrl+2 (destination Plan, which opens the Ports tab).

## Driving it with tp-verify

Preconditions:

- The baseline launch has cleared `TP_URL` and the artwork password, so the channel stays idle.
- `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor` prints `PASS doctor` and title `Are We There Yet`.

- **Open Ports from a cold start.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page ports`. Exit code is 0. `launch.log` records `--look-lock --page ports`.
- **Open Ports from another tab.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page ports`. The script sends Ctrl+2.
- **Empty plate.** On this baseline the screen text is `No ports yet` (`portsEmpty`). The harness does not OCR it. Read `shot-ports.png`.
- **Proof.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page ports`. Exit code is 0. `drive.log` records `pixel=#1f3a5f at (64,878)`. That point is the inactive Today icon from `client/tools/capture-look-lock.ps1`. `shot-ports.png` shows title `Are We There Yet`, the Ports tab, and `No ports yet`.

## Gotchas

- A live `TP_URL` paints land-day rows instead of `No ports yet`. The helper removes `TP_URL` so a verification run does not log into the house server. Do not put it back to force a list.
- `ports-list` is a skipped entry on the baseline. Do not report the empty plate as the populated list.
- Ctrl+2 selects Plan's tab, which is Ports, not a second page named Plan.
- (64, 878) is navy only while Today is not the selected tab. On the Today page that pixel is the selected icon and the sample moves. See `today.md`.

# Pack

Pack is the packing list under the Prepare destination. The page also carries a Pack / Readiness switch. With the packing channel idle and no rows, the list reads `No plan on the server.`

## Sub-features

- `pack-open` shows the Pack tab on the Pack segment.
- `pack-empty` shows `No plan on the server.` when there is no plan.
- `pack-readiness` shows the Readiness segment. This file's drive does not open it.

## How to get to it (user POV)

- Tap the `Pack` label in the bottom nav.
- On a keyboard, press Ctrl+3 (destination Prepare, which opens the Pack tab).
- On that page, tap the `Readiness` segment, or start with `--page readiness`.

## Driving it with tp-verify

Preconditions:

- The baseline launch has cleared `TP_PACKING_EMAIL` and `TP_PACKING_PASSWORD`.
- `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor` prints `PASS doctor` and title `Are We There Yet`.

- **Open Pack from a cold start.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page pack`. Exit code is 0. `launch.log` records `--look-lock --page pack`.
- **Open Pack from another tab.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page pack`. The script sends Ctrl+3.
- **Empty plate.** On this baseline the screen text is `No plan on the server.` (`packEmpty`). Read it in `shot-pack.png`. The harness does not OCR it.
- **Proof.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page pack`. Exit code is 0. `drive.log` records `pixel=#1f3a5f at (64,878)`. `shot-pack.png` shows title `Are We There Yet`, the Pack tab, the `Pack` segment, and `No plan on the server.`

## Gotchas

- `pack-readiness` is not driven. `-Page` does not accept `readiness`, and Ctrl+3 does not tap `readinessTabBtn`. A Pack screenshot does not prove Readiness.
- `--page readiness` is a real user entry. Report it as not run, not as covered by Pack.
- The empty line changes to `No items in this plan.` when a plan exists and has no rows. The baseline idle channel uses `No plan on the server.`
- Do not set `TP_PACKING_EMAIL` or `TP_PACKING_PASSWORD` for this recipe. Those log the packing channel into the house server.

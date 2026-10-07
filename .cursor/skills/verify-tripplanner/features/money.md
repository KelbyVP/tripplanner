# Money

Money is the cash page. The shell does not attach a trip repository: `app/main.cpp` does not call `MoneyViewModel::setCreateAttach`, and `ArtworkSession::attachTo` does not point Money at the session. With no repository the page paints `No foreign cash needed`.

## Sub-features

- `money-open` shows the Money tab.
- `money-empty` shows `No foreign cash needed` on the shell the app actually launches.
- `money-envelope` shows the cash envelope only after a repository with foreign port days is set. This drive does not do that.

## How to get to it (user POV)

- Tap the `Money` label in the bottom nav.
- On a keyboard, press Ctrl+4.

## Driving it with tp-verify

Preconditions:

- `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor` prints `PASS doctor` and title `Are We There Yet`.
- `--look-lock` is in effect.

- **Open Money from a cold start.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page money`. Exit code is 0. `launch.log` records `--look-lock --page money`.
- **Open Money from another tab.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page money`. The script sends Ctrl+4.
- **Proof.** Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page money`. Exit code is 0. `drive.log` records `pixel=skipped`. `shot-money.png` shows title `Are We There Yet`, the Money tab, and the line `No foreign cash needed`.

## Gotchas

- `client/tools/capture-look-lock.ps1` has no Money sample point. Do not reuse (64, 878) as a Money-specific proof. That pixel only says Today is not selected.
- The Money screen root has no `objectName`. The tab handle is `tabHit-money`. The empty line is the text `No foreign cash needed`.
- An envelope on this page means something attached a repository. The baseline shell does not. Do not treat an envelope as the expected plate of `drive -Page money`.
- Ctrl+4 is a keyboard chord. Android does not create it. This drive is the desktop window.

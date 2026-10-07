---
name: verify-tripplanner
description: "Drive TripPlanner (Are We There Yet), the Qt Quick phone UI on Windows desktop and Android package com.kelbyvp.tripplanner, and capture proof of Today, Ports, Pack, Money, or Memories. Use for /verify-tripplanner or a user-path check of those screens."
---

# Verify TripPlanner

TripPlanner is one Qt Quick UI. The phone package is `com.kelbyvp.tripplanner`, activity `org.qtproject.qt.android.bindings.QtActivity`, label `Are We There Yet`. The same QML runs in the Windows desktop exe. There is no iOS target, no web UI, and no Maestro, Espresso, Playwright, or Appium project in the repo.

The drive harness is `scripts/tp-verify.ps1`. It starts `TripPlannerApp.exe` the way `client/tools/capture-look-lock.ps1` does (`Start-Process` with `--look-lock --page`), samples that script's navy pixels, and writes proof under `_work/verify-tripplanner/`. It does not call `client/tools/capture-look-lock.ps1` (that script overwrites `client/docs/look-lock/` and cycles every skin). It does not call `app/tools/launch.ps1` (that script blocks the terminal and `Import-ArtworkChannelEnv` loads the operator's User-scope `TP_URL`).

Read `features/README.md` before driving. One feature file is the recipe. A proof of one entry point does not cover the others.

## Launch

From the repo root, on Windows, after the client is built:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page today
```

`-Page` is `today`, `ports`, `pack`, `money`, or `memories`. The process arguments are `--look-lock --page <page>`. Working directory is the exe directory. `qt.conf` Prefix `bin` is prepended to `PATH`, matching `app/tools/launch.ps1`.

Ready: the script prints `PASS launch pid=<pid> page=<page>` and the process has a window titled `Are We There Yet`. An unknown page exits 2 from `app/main.cpp` before a window; the script then prints `FAIL launch: the app exited with code 2`.

The exe is resolved by `client/tools/app-exe-path.ps1`: `_work/build/TripPlannerApp.exe`, then `_work/build/Release/TripPlannerApp.exe`, then the same two names under `client/_work/build`. If none exist the script exits 2 and names the build:

```
cmake -S . -B _work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build _work/build --config Release
```

Build from the repo root, not `-S client`.

Before start, the script removes `TP_URL`, `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD`, `TP_TRIP_ID`, `TP_TRIP_RESERVATION`, `TP_LIVE_DATE`, `TP_PACKING_EMAIL`, `TP_PACKING_PASSWORD`, `TP_MEMORIES_EMAIL`, and `TP_MEMORIES_PASSWORD` from its own process so the child does not log into the house server. It still GETs the update manifest. See Evidence.

If any `TripPlannerApp` process is already running that this run did not start, launch exits 2 and does not kill it. Two instances share `HKCU\Software\KelbyVP\TripPlanner` (`last_destination`) and `QStandardPaths::AppDataLocation`. Refusing a second instance is the isolation. The script records `last_destination` before start and cleanup writes that value back.

A host whose `$env:OS` is not `Windows_NT` exits 2 immediately and writes the reason into the evidence directory. This cloud VM is that case: no Windows exe, no Android SDK, no `adb`, and the script will not pick a USB phone. QA runs the same command on a Windows box with the exe built. An `emulator-*` serial is the only Android target that would be eligible, and this repo has no instrumentation that taps `tabHit-*`, so an emulator screenshot is not a substitute for `drive`.

`--smoke` loads QML and exits. It is not a launch.

## Doctor

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor
```

Read-only. Pass requires all of:

- `_work/verify-tripplanner/active.json` names a pid this launch started
- that pid is a live process named `TripPlannerApp`
- its image path is the exe recorded at launch
- it has a main window whose title is `Are We There Yet`

The line is `PASS doctor pid=<pid> title=Are We There Yet page=<page> exe=<path>`. Anything else exits 2. Run doctor before the first drive and again after a drive that did something unexpected. A healthy process with a wedged page is not a doctor failure: cleanup and launch again.

## Drive

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page today
```

Doctor runs first. If the launched page is not `-Page`, the script focuses the window it started and sends the destination chord from `kit/ActionCatalogue.cpp`:

| Page | Chord | Bottom-nav label | `objectName` |
|---|---|---|---|
| today | Ctrl+1 | Today | `tabHit-today` |
| ports | Ctrl+2 | Ports | `tabHit-ports` |
| pack | Ctrl+3 | Pack | `tabHit-pack` |
| money | Ctrl+4 | Money | `tabHit-money` |
| memories | Ctrl+5 | Memories | `tabHit-memories` |

Ctrl+2 is destination Plan and opens the Ports tab. Ctrl+3 is destination Prepare and opens the Pack tab. Those chords exist only when the window has a keyboard. Android creates none.

The script does not send Ctrl+T. Look-lock already paints Programme (`#1f3a5f` navy in `client/tools/capture-look-lock.ps1`). Ctrl+T would move the skin and fail the sample.

It then `PrintWindow`s that hwnd (flag 2, same as the look-lock script, because a Qt Quick window otherwise prints black) to `shot-<page>.png`. For `today`, `ports`, `pack`, and `memories` it requires the look-lock sample pixel to be `#1f3a5f`:

| Page | Sample |
|---|---|
| today | (186, 886) |
| ports, pack, memories | (64, 878) |

`money` has no row in that table. A money drive saves the screenshot and records `pixel=skipped`. Read the Money label in the PNG. Do not invent a coordinate.

`SetProcessDPIAware` is called first. A DPI-unaware sample misses the navy pixel.

Pass line: `PASS drive page=<page> pixel=#1f3a5f at (x,y) shot <path> WxH`. A wrong pixel exits 1 and leaves the process up. Run cleanup before a retry.

The harness cannot read QML `objectName` from outside the process. The names in the feature map are the in-app handles. The commands above are the drive.

## Evidence

Each launch creates `_work/verify-tripplanner/<yyyyMMdd-HHmmss>-<pid>/` and writes that path to `_work/verify-tripplanner/last-evidence.txt`. `_work/` is gitignored. Do not commit proof.

| File | Contents |
|---|---|
| `launch.log` | exe, pid, page, args |
| `doctor.log` | doctor line |
| `drive.log` | chord (if sent), pixel, shot size, update-GET note |
| `shot-<page>.png` | the window after the action, title `Are We There Yet` |
| `app-stdout.log` / `app-stderr.log` | the process logs |
| `cleanup.log` | confirmation the directory was kept |

Proof is the action and the resulting window, not a unit test. `tools/verify-ui.ps1` and `tools/verify.ps1` do not satisfy a feature file.

Side effect to read, not trust by name: `--look-lock` still runs `Update.checkForUpdate()`, which GETs `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`. `app-stdout.log` should contain `[UpdateService] Checking for updates at:`. The cleared `TP_*` variables keep the artwork, packing, and memories channels idle. The script does not wipe AppData. Memories on a used Windows profile shows that profile's capture index.

Launch writes `last_destination` because `app/qml/AppFrame.qml` calls `Destinations.setLastDestination` on the destination binding. Cleanup puts the previous registry value back. Confirm `cleanup.log` says restored or removed. Look-lock does not persist the skin (`SkinController::persist` returns early).

## Cleanup

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 cleanup
```

Reads `active.json`. If that pid is still `TripPlannerApp`, it closes that window and, if needed, `Stop-Process -Id` that pid only. It never stops by process name. It restores `last_destination`, deletes `active.json`, and leaves the evidence directory and `last-evidence.txt` in place. Run it after every failed drive so a pid and a stolen focus do not linger. A cleanup that deletes `shot-*.png` is a broken cleanup.

## Helpers

The only helper is `scripts/tp-verify.ps1`. Commands are `launch`, `doctor`, `drive`, and `cleanup`. `-Page` applies to `launch` and `drive` and defaults to `today`.

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page today
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page today
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 cleanup
```

On a machine where the binary is named `pwsh`, pass the same `-File` and arguments. Exit 2 on a non-Windows host is the script working, not a partial drive.

## Maintenance

When screens change, run `/maintain-verification-skill` against `.cursor/skills/verify-tripplanner/`.

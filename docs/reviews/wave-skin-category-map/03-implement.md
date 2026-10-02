# Wave: skin category map — implementation notes

Spec (`01-spec.md`) and review (`02-review.md`) read first. `02-review.md` Finding 1 is accepted and applied: the new durable key `skin/category-map.json` got its Writer-origin row in `docs/keel-layer3-review.md` (Client executor `SkinCategoryMap` → `JsonFileStore`, origin Client `Settings` screen, device-local, does not sync).

Environment note: this checkout is a Linux box, and the working tree carries an earlier job's uncommitted TP-2 state whose `client/CMakeLists.txt` references a not-yet-written `client/qml/emergency/PortEmergencySheet.qml` (configure fails on it). All builds therefore ran in an isolated git worktree at HEAD (`/tmp/opencode/tp-skin-map`, Qt 6.11.1 gcc_arm64, Ninja) against the files this wave changed; TP-2's files were never touched.

## TDD

`client/tests/tst_skin_category_map.cpp` was written first, with its first case the resolution table, and `tp_add_cpp_test(tst_skin_category_map ... LIBRARIES TripPlannerClient)` registered before any implementation existed. Red state observed: `fatal error: SkinCategoryMap.h: No such file or directory`. One red-to-green fix cycle happened inside the wave: the first `resolve()` let row 1 answer before the leave-by row was reached, the test `leaveByRowAppliesAtOnceWhateverTimeAndPlace` caught it (override on `sun_day_atplace` beat the leave-by row), and `resolve()` was corrected to apply §2.7 rule 5 first.

## What changed

- `client/SkinCategoryMap.{h,cpp}` — the eight §2.7 categories in table order (stable ids, three signals, defaults, labels), `resolve(light, time, place, leaveByOpen)` (leave-by row first, ahead of any other row's override), and load/save through JsonFileStore at `<root>/skin/category-map.json`: tmp-then-rename, scratch recovered on read, empty root does no I/O, unknown category/skin ids dropped, corrupt file a miss. Pure function, no sensor, no network object.
- `client/SettingsModel.{h,cpp}` — QML singleton `Settings`: `mapTitle`, `backLabel`, `resetLabel`, `noneLabel`, the eight label binds, `categories` (id, label, effective skin id, catalogue display name), `skinChoices` (the five catalogue skins), writes through SkinCategoryMap. Production root injected once in `instance()` (`AppDataLocation`); direct construction is the empty root that does no I/O.
- `client/qml/SettingsScreen.qml` (module `TripPlanner.Skin`) — one control: which skin goes with which category. One `CategoryRow` component instanced eight times, the leave-by row included (skin choice only — no toggle, no ask-first, no off switch), rows 3–4 shown with None as their current choice. Binds only `Settings.*`; no QML literal text; chip states use the named `Skin.tabChoiceOn/Off` states, no raw-role ternary.
- `kit/DestinationCatalogue.cpp` — one OverlayRow, id `settings`, over `today` (the Leave-by/Capture pattern), so `--page settings` resolves.
- `app/qml/AppFrame.qml` — `settingsOpen` flag, Loader, `settingsPage` component; Back closes it; tab taps and the action table close it.
- `client/tools/word_budget_check.py` — the `Settings.*` names joined CHROME (12 names).
- `docs/keel-layer3-review.md` — the Writer-origin row (review Finding 1).
- `client/CMakeLists.txt` — the new sources into TripPlannerClient and the screen into the `TripPlanner.Skin` module; `client/tests/CMakeLists.txt` — the new test target.

## Tests

New: `tst_skin_category_map` — `resolutionTableResolvesTheEightRows`, `leaveByRowAppliesAtOnceWhateverTimeAndPlace`, `storedOverrideRoundTrips`, `unknownStoredSkinIdFallsBackToRowDefault`, `unknownStoredCategoryIsDropped`, `corruptFileIsAMissNeverACrash`, `emptyRootDoesNoFileIo`, `resetRestoresTheTableDefaults`, `setCategorySkinRefusesAnUnknownCategoryOrSkin`, `resolveTakesNoSensorAndNoNetworkObject` (signature pin), `rowsProjectTheProposalTable`.

Kept green: `tst_skin_controller` (untouched — Ctrl+T, QSettings `skin/id`, look-lock not this wave's seams), `tst_destination_model`, `tst_qml_client`. Updated where the table is pinned: `tst_destination_catalogue` `overlaysAreTheDeclaredNonTabPages` now names `settings`. Shell: `tst_qml_app` gained `test_settings_overlay_opens_and_back_closes`; the two intown gaps in `tst_shell.qml` (expected overlay list and flag map) were corrected as pre-existing test wiring — both were red at HEAD since brief-20's commit `9015c4a9` added the intown row without updating them (proven with `git show HEAD:`); test wiring only, no product change.

Full ctest on the worktree build: **129/131**. The two failures, `tst_artwork_pipeline_log` and `tst_qml_today`, were reproduced at clean HEAD `c2c51289` in a separate baseline build — Linux-environment failures, not this wave's regressions. `word_budget_check.py` → `PASS word-budget` at 24 words (CHROME_BUDGET did not move, as the review predicted); `contrast_check.py` → `PASS contrast`; `all_qmllint` → green; `tp_forbid_network(TripPlannerClient)` held.

## Gate

**Status: FAIL — verify-ui not run (the gate cannot start on this host).**

Failing step: step 0, gate invocation. The task's command was run verbatim, with the Visual Studio Installer directory prepended to PATH:

```
$ PATH="/c/Program Files (x86)/Microsoft Visual Studio/Installer:$PATH" \
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "tools\verify-ui.ps1"
/bin/bash: line 1: powershell.exe: command not found   (exit 127)
```

This host is Linux aarch64 with no `powershell.exe` and no `pwsh` — the same blocked state `docs/reviews/tp-13-verify-ui.md` and `tp-19-verify-ui.md` recorded. The gate is Windows-only end to end (VsDevCmd/MSVC, `C:\Qt\6.11.1`, `ctest.exe`, OpenCppCoverage), so no Linux path runs it and no PASS line is invented here. The Linux equivalent of the gate's runnable steps is listed above; a real `PASS verify-ui` line requires a rerun on the house Windows box per `docs/HANDOFF.md`.

## Commit

Branch `tp-2-emergency-sheet`, commit `bb404a47d98a183c9e7740bc0a619892b96450f6` — the 14 files this wave owns, message "skin category map: device-local settings control for the §2.7 proposal table", no Door id. TP-2's uncommitted in-flight state (`PortEmergencyViewModel.*`, `client/qml/emergency/`, host files) was left exactly as found; `client/CMakeLists.txt` was staged as HEAD plus this wave's three lines, and its working-tree copy keeps TP-2's two emergency lines unstaged. Nothing pushed, no pull request opened.

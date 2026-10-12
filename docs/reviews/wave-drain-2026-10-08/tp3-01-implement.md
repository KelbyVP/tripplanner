# TP-3.01 Implement — fix/drain-client-1008

Brief 23 PR 3. The Ports and Today emergency entry points: in
`client/qml/PortsScreen.qml` the row reserves the trailing 56 dp for an
emergency button at z 2 that opens the sheet for that port and never routes
to `Ports.activateRow()`; in `features/today/qml/TodayScreen.qml` an ashore
chip visible only when `Today.isLandDay` opens the sheet for
`Today.portName`; any new binds registered in
`client/tools/word_budget_check.py` with `CHROME_BUDGET` staying 24.

> Provenance note. This report was reconstructed on 2026-10-12 by the TP-3
> fix job because the implement job's report was never committed and no copy
> of it exists anywhere on disk or in any ref (searched the house checkout,
> all worktrees, `/tmp/opencode`, and `git log --all -- '*tp3-01*'`). The
> contract above is quoted from the implement dispatch; the state below was
> re-verified against the branch, and the red/green evidence was produced
> fresh by the fix job. TP-7's fix (commit 1369ab72) cleared this same
> blocker for TP-7 by committing the report that had been left untracked;
> for TP-3 there was no untracked copy to copy in, so this file is the
> record.

## State found

The PR 3 deliverables were already on the branch, committed and pushed in
`c9884de0` ("TP-3 port emergency entry points"), on top of TP-2's
`fb03eff7` which added `client/qml/emergency/PortEmergencySheet.qml` (the
dispatch's precondition). No production file needed editing. The commit:

- `client/qml/PortsScreen.qml` — the row cue keeps
  `onClicked: Ports.activateRow(row.index)` but is narrowed with
  `anchors.rightMargin: 56`, so the trailing 56 dp never walks the traveler
  to Today (Brief 16 K15 holds for the rest of the row); the trailing edge
  holds `objectName: "portsEmergencyButton"` at `z: 2`,
  `anchors.right: parent.right`, width 56, with a drawn penRed cross and a
  MouseArea that calls `EmergencyPort.selectPort(row.name)` then
  `portEmergencySheet.open()` and never `activateRow`. Exactly one
  `activateRow` call remains in the file (counted: 1). The screen mounts
  `PortEmergencySheet` and aliases it as `emergencySheet`.
- `features/today/qml/TodayScreen.qml` — the ashore chip
  (`objectName: "ashoreChip"`) has `visible: Today.isLandDay` exactly, and
  its cue calls `EmergencyPort.selectPort(Today.portName)` then
  `todayEmergencySheet.open()`; the label is `Today.portInfoLabel`, never a
  literal. The screen imports `TripPlanner.Ports` and mounts
  `PortEmergencySheet`.
- `features/today/TodayViewModel.h` and `features/today/CMakeLists.txt` —
  the `portInfoLabel` bind the chip label rides.
- `client/tools/word_budget_check.py` — `Today.portInfoLabel` registered;
  `CHROME_BUDGET` stays 24; no new chrome literals (the host test asserts
  neither screen paints a bare `text: "` literal).
- `client/tests/qml/tst_ports_screen.qml` — new
  `test_screen_hosts_the_port_emergency_sheet` pinning the mounted sheet
  (objectName, BottomEdge, modal); the row-level rule is pinned as source by
  the host test because the client harness singleton has no rows.
- `features/today/tests/qml/tst_today_emergency.qml` — the live chip
  behavior: visible exactly on land days, opening the sheet for the day's
  port.
- `host/tests/ashore/emergency_entry.test.js` — source-text pins for the
  geometry (trailing 56 dp), z order, the bind-only words, the budget entry,
  and the Today module's `TripPlanner.Ports` dependency.
- `tools/verify.ps1` — `host/tests/ashore/emergency_entry.test.js` added to
  the explicit list (line 447). No floor touched.
- `MemoriesScreen.qml` and `VoyageStatsCard.qml` are untouched by the
  commit, per the dispatch.

## Preconditions

- Fetched origin. `git merge-base --is-ancestor c77abf5 origin/master` →
  yes (origin/master at 87ed0898). Worktree
  `/tmp/opencode/wt-drain-client-1008` already had `fix/drain-client-1008`
  checked out (no second worktree added); local HEAD equals
  `origin/fix/drain-client-1008`.
- Qt 6.11.1 present on this machine (`/opt/Qt/6.11.1/gcc_arm64`); the
  worktree's existing `build/` was reused.

## Test first (red)

The row-level rule's guard is the host pin. The red side was demonstrated by
mutation on this machine: with the button's `z: 2` temporarily changed to
`z: 1` in `client/qml/PortsScreen.qml`:

```
✖ the ports emergency button sits at z 2 and opens the sheet for its port (0.582486ms)
  ✔ the ashore chip binds land days and opens the sheet for Today's port (0.114113ms)
  ✔ the chip label is a view-model bind, never a QML literal (0.061009ms)
  ✔ the new bind is registered and the chrome budget is untouched (0.061009ms)
  ✔ the Today module declares the Ports dependency the sheet import needs (0.059377ms)
✖ brief 23 pr 3 emergency entry points (1.833889ms)
ℹ tests 6
ℹ pass 5
ℹ fail 1
  AssertionError [ERR_ASSERTION]: The input did not match the regular expression /\n\s*z: 2\b/.
```

## Green

The mutation was restored byte-identical (`git diff
client/qml/PortsScreen.qml` empty) and the guards were re-run:

```
node --test host/tests/ashore/emergency_entry.test.js
ℹ tests 6
ℹ pass 6
ℹ fail 0
```

```
ctest -R "tst_port_emergency_vm"   → 100% tests passed, 0 tests failed out of 1
tst_qml_client  → PortsScreen::test_screen_hosts_the_port_emergency_sheet PASS
                  (Totals: 125 passed, 1 failed — the 1 is an untracked
                  superseded draft test left in the worktree, not on the
                  branch; see the wave's fix report)
tst_qml_today   → TodayEmergencyEntry::test_ashore_chip_is_visible_exactly_on_land_days PASS
                  TodayEmergencyEntry::test_chip_opens_the_sheet_for_the_days_port PASS
```

## Gates

- `python3 client/tools/word_budget_check.py` →
  `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / `PASS word-budget`.
  Exactly at `CHROME_BUDGET` 24; no floor lowered.
- `tools/verify.ps1` / `tools/verify-ui.ps1` not run (Windows house box;
  never run simultaneously in any case).

## Scope kept

- No `MemoriesScreen` or `VoyageStatsCard` edit, no Claude.md gate edits,
  no adb, no APK, no contact with `:8091` or `Z:\Dad\Coding\TripPlanner\pb`.
- Nothing re-committed on the code: the branch already carried PR 3 at
  `c9884de0`. This job adds only this report.

## Pushed

`fix/drain-client-1008` pushed to origin (this report's commit on top of
`7e7cbb84`). No PR opened.

FLEET_DONE

# TP-2 Port emergency sheet QML — PR Plan

Draft under review: PR #70 (TP-1 ViewModel). This document produces an
execute-ready plan for **TP-2 Port emergency sheet QML** from
`docs/design-brief-23-port-emergency-phrasebook.md` (PR 2 / QML
PortEmergencySheet). Goal: measure what is already on master vs. inside #70,
then specify exact files, tests, word-budget impact, five-skin notes, and the
serial dependency on TP-1 landing. No implementation. No share-some policy
invented.

## Measure: what is on master vs. inside #70

PR #70 is **not reachable from this box** — `gh` is absent, and
`git ls-remote origin` / `git ls-remote origin 'refs/pull/70/*'` all fail with
"Repository not found", exactly as recorded in
`docs/reviews/tp-1-viewmodel-phrases-land.md`. The live work behind #70 is the
local branch **`tp-1-viewmodel-phrases`** (commits `77dc4aea` +
`c2c51289`, base local master `b41449e9`). I measured that branch against
local master `b41449e9` (the same base the landing report used). It is 13
files, +726/−14:

| File | Kind | Added by #70 |
|---|---|---|
| `client/PortPhrasebookService.cpp/.h` | modified | 10-port language mapping fix |
| `client/PortEmergencyViewModel.{h,cpp}` | new | ViewModel |
| `client/CMakeLists.txt` | +1 line | `PortEmergencyViewModel.cpp` in client lib — **no QML type, no module** |
| `client/tests/tst_port_emergency_vm.cpp` | new | 7 tests |
| `client/tests/tst_port_phrasebook.cpp` | modified | 10-port mapping tests |
| `client/tests/CMakeLists.txt` | +2 lines | register the new test |
| `features/today/TodayViewModel.{h,cpp}` | modified | adds `isLandDay`, `portName` |
| `features/today/tests/tst_today_view_model.cpp` | modified | 8 `isLandDay`/`portName` tests |
| `docs/reviews/tp-1-viewmodel-phrases*.md` | new | reports |

**Critical measurement — the ViewModel is not yet QML-visible.** `PortEmergencyViewModel.h` has no `QML_NAMED_ELEMENT`/`QML_SINGLETON`, no `create(QQmlEngine*, QJSEngine*)` factory, and its CMakeLists edit only adds the `.cpp` to the static `TripPlannerClient` library — it is NOT in any `qt_add_qml_module`. It is compiled but unreachable from QML. The brief's PR 1 said "register QML types", and #70 did not. So TP-2 must bridge that gap itself (see Scope) — that is part of the serial dependency on TP-1.

**master has zero emergency QML.** `git ls-tree` on master shows no
`client/qml/emergency/`, no `PortEmergencySheet.qml`, no `PhraseCardDelegate`.
The only brief-23 artifact on master is the design doc itself. So TP-2 is a
wholly new QML component — no pre-existing code to reuse beyond the brief.

**travel-remaining-wave.md exists** and is only a stub (5 lines: a heading and
"Recap written here; updating as I reconcile..."), so I align with it at the
level it allows and note it below; the brief is the operative spec.

**Word budget:** real gate is `CHROME_BUDGET = 24` (the brief says 23 — a
doc inaccuracy worth flagging). The gate scans `_client_qml.glob("*.qml")` —
top-level only, so **`client/qml/emergency/*.qml` are NOT scanned** (same
exclusion rule as `client/qml/capture/`). TP-2 therefore adds **zero** chrome
words and does **not** touch `word_budget_check.py`. The budget change belongs
to TP-3, which binds `Today.isLandDay` / `Today.portName` /
`Today.portInfoLabel` on scanned screens and must register them in `ALLOWED`.

---

## Execute-ready PR Plan

**GitHub title: TP-2 Port emergency sheet QML.** Base: master (after TP-1 lands).

### Serial dependency on TP-1 landing (blocking)

TP-2 **cannot build or run until PR #70 lands on master**, for two independent
reasons:

1. **The data is not on master.** The 10-port phrasebook fix and the
   `PortEmergencyViewModel` exist only inside #70. The sheet binds
   `PortEmergencyViewModel` and all 10 ports' phrase tables; neither exists on
   master. TP-2 first failing test would be writing a test that fails against
   master because the ViewModel symbol does not exist there.

2. **#70 leaves the ViewModel unreachable from QML.** Even after #70 lands,
   `PortEmergencyViewModel` is only compiled into the client static library —
   it has no `QML_NAMED_ELEMENT`/`QML_SINGLETON` and no module registration,
   so the sheet cannot reference it. TP-2 must add that exposure (a small
   shared-file change, treated as solo per the rules) before it can write the
   sheet's first failing test. This is a genuine gap between #70's delivered
   content and the brief's PR 1 ("register QML types") — it was not done in
   #70, so TP-2 owns it. I do not invent a share-some policy; I name the file
   change explicitly.

### Files to create / touch

**New (disjoint — no other open branch touches them):**
- `client/qml/emergency/PortEmergencySheet.qml`
- `client/qml/emergency/PhraseCardDelegate.qml`

**Shared (solo, must be free of an in-flight edit before touching):**
- `client/CMakeLists.txt` — (1) add the two QML files to the existing
  `qt_add_qml_module(TripPlannerPorts ...)` block (URI `TripPlanner.Ports`,
  `QML_FILES`), and (2) expose the ViewModel. Recommended, minimal change:
  add `PortEmergencyViewModel.cpp` to the existing
  `qt_add_library(TripPlannerPorts STATIC ...)` list (it already links
  `Qt6::Qml`/`Qt6::Quick`), and add `QML_NAMED_ELEMENT(EmergencyPort)` +
  `QML_SINGLETON` + a `create(QQmlEngine*, QJSEngine*)` factory to
  `client/PortEmergencyViewModel.h`, matching the `Today`/`Ports` singleton
  pattern. The existing `qt_add_qml_module(TripPlannerPorts)` registration then
  picks it up — no new module needed. `PortEmergencyViewModel.cpp` stays in the
  client lib (no double-compile).

### Scope (exactly the brief's PR 2)

- Modal bottom sheet, `app-spec` §2.5 (16 dp scrim, 60% opacity, 4 dp corner,
  drag/tap dismiss) — phone slides up to 85% height, desktop centers at 400 dp.
- Emergency call button: 56 dp, `Skin.penRed`, `dialNumber(localEmergencyNumber)`.
- Category pill filter bar: `All`, `Emergency`, `Directions`, `Dining`,
  `Numbers` → `setSelectedCategory`.
- `PhraseCardDelegate` micro-cards: line 1 English `Skin.muted`; line 2
  translated 18 dp bold `Skin.ink`; line 3 italic phonetic `Skin.muted`.
- Copy feedback (800 ms toast) via `copyAddress`/`copyNumber`.
- Five skins (below).
- **Expose the ViewModel to QML** (the #70 gap).

### Tests (TDD failing test first)

- **`client/tests/qml/tst_port_emergency_sheet.qml`** (new, added to
  `client/tests/CMakeLists.txt` via the existing QML test registration —
  verify `tp_add_cpp_test`/qt test hook; if none exists for QML sheets, add a
  test target). Failing tests written before the sheet:
  1. `test_selectPort_setsTitle` — `selectPort("Barcelona")` then `agencyName`
     reads "Barcelona" agency, `localEmergencyNumber` reads "112".
  2. `test_callButton_visibleAndSized` — the call button objectName
     `emergencyCallButton` exists, width ≥ 48 dp, and is 56 dp tall.
  3. `test_categoryPills_filterPhrases` — tap the `Dining` pill →
     `phrases` only dining; a `Portugal` port's dining table resolves.
  4. `test_addressAndNumberCopy_toast` — the sheet exposes copy actions that
     emit the ViewModel's `addressCopied`/`numberCopied` and show a toast.
  5. `test_sheet_dismiss` — scrim tap / drag dismiss removes the sheet.
  6. `test_sheet_opens_on_port_portscreen` integration with `PortsScreen` row —
     moved to TP-3 (entry point), but a self-hosting smoke test that the sheet
     type is creatable.
- Confirm the pattern: `app/tests/qml/tst_shell.qml` exists, so QML tests are
  valid; the emergency sheet lives in `client/`, so its QML test belongs in
  `client/tests/qml/` (currently absent — `client/tests/qml/` does not exist).
  If no QML-test harness exists under `client/tests/`, TP-2 files the plan to
  add a minimal one.

### Word-budget impact

- **Zero.** `word_budget_check.py` scans only `app/qml`,
  `features/{today,leave-by}/qml`, and top-level `client/qml/*.qml`; the new
  `client/qml/emergency/` files are not scanned (same rule as `capture/`). No
  change to `client/tools/word_budget_check.py` in TP-2. (The brief's 23 is a
  doc error; the gate is 24 and unchanged.)

### Five-skin notes

Apply per `Skin.*` roles — no hard-coded hex except the dial accent:

| Skin | Panel/bg | Call button | Translation (ink) | Phonetic (muted) |
|---|---|---|---|---|
| Programme | `paper/50`, gold/500 hairline | `penRed` `#A31400` | `ink/900` | `muted` |
| Port | solid white, crisp 2 dp black rules | `penRed` high contrast | black 18 dp bold | black italic |
| Deck | `navy/900`, gold `#D4AF37` border | `penRed` | `cream/50` | cream |
| Night ashore | `#05070B`, low luminance | warm muted `#B34A2F` | `#C9BFAE` | `#C9BFAE` |
| Plain | monochrome white | black border & fill | black | black |

Use `Skin.kraft`, `Skin.panel`, `Skin.ink`, `Skin.muted`, `Skin.rule`,
`Skin.penRed`, `Skin.fontSans`, `Theme.sp(...)` throughout so all five skins
resolve from one source of truth. Test-sweep each skin via the QML test's
`TpPropertySweep` (the today test already does this) to confirm the sheet paints
without contrast errors.

### Stop conditions / discipline

- Do not touch `tools/verify.ps1`, `TP-19 Dad2023` tickets, or any publish
  path. No diary placeholders invented.
- `client/CMakeLists.txt` is the only shared file. Live edits in flight on that
  exact path: `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, and the
  currently-checked-out `tp-9-intown-interview` (all committed
  `client/CMakeLists.txt` changes vs master). Per the solo rule, TP-2 must not
  start if any of those is an unmerged live edit on `client/CMakeLists.txt`.
  TP-1 must land first anyway (serial); check again at execution time.
- No-refile-without-root-cause: if TP-2 is blocked, write why here and stop
  cleanly.

## If blocked

The only blocker at author time is credential-less GitHub, so #70's actual
delta was measured from the local `tp-1-viewmodel-phrases` branch. If that
branch no longer matches the pushed #70, stop and rewrite this section.
Otherwise the plan above is executable the moment TP-1 lands and no other
branch is editing `client/CMakeLists.txt`.

No TP-19 verify-ui/verify.ps1/publish ticket was touched, unpaused, cancelled,
or refiled. `travel-remaining-wave.md` exists but is a stub — noted, aligned
as far as it goes, then proceeded from the brief alone.

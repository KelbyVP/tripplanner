# TP-8 Prepare readiness cards — adversarial review

Review of the TP-8 "Prepare" readiness cards (cited as PR #71 / `docs/reviews/tp-8-finish.md`).
Scope: whether the cards a traveler opens before a trip are actually ready — complete,
correctly scoped, non-overlapping with live publish, and consistent with the TDD record.
Findings are classified **Major** (blocks readiness / correctness / violates a stated rule)
vs **Nit** (style, wording, minor inconsistency).

> **Provenance caveat.** `docs/reviews/tp-8-finish.md` is **not present in the tree** (only
> `flash-keep-busy.md` and this file exist under `docs/reviews/`). The work is reviewable
> because the code itself is present, so this review is done **directly against the tree**
> and the two governing documents (`docs/design-brief-22-prepare-entry.md`,
> `docs/app-spec.md` §4.1/§8.3), not against a finish doc. If PR #71 claims more than what
> is in the tree, that delta is not verifiable here.

## Verdict

**Not ready to ship as "readiness cards."** The C++ engines are real and well-tested, but
the actual readiness *cards* the brief's PR 3–5 call for do not exist in QML, the
`Prepare` model is not wired into the running app, and the data model cannot express the
per-traveler / scope separation the spec requires.

## What is genuinely in the tree and solid

- **`client/pack/LuggageBalanceCalculator`** — tare + items, `isOverweight`, remaining
  allowance clamped to 0, kg↔lb round-trip. Correct and covered by
  `client/tests/tst_luggage_balance.cpp`. `QML_NAMED_ELEMENT(LuggageCalc)` + `QML_SINGLETON`.
- **`client/pack/PortClimateAdvisoryService`** — per-port october baselines, °F conversion
  via `std::round`, sensible `recommendedLayers` thresholds, unknown-port fallback. Covered
  by `client/tests/tst_port_climate_advisory.cpp`. `QML_NAMED_ELEMENT(ClimateAdvisory)`.
- **`PrepareViewModel` passport rule** — `tripEnd.addMonths(6)` boundary is correct:
  test `passportExpiryFailsSixMonthRule`/`…PassesSixMonthRule` pin 2026-10-12 end →
  need ≥ 2027-04-12. `country` dedup + "USA" origin exclusion verified.
- **Routing** — `kit/DestinationCatalogue.cpp:131` registers `readiness` as an overlay
  `overTab: "pack"`, so `hasPage("readiness")` and `tabUnder("readiness")→"pack"` are
  correct and `--page readiness` is not silently dropped to Today. `PrepareScreen.qml` is
  in the `TripPlanner.Pack` QML module and imported by `AppFrame.qml`.
- **Layering** — `PrepareViewModel.h` keeps its dependency on `ITripRepository` only; no
  channel/transport type in the header, consistent with TDD 01 §6.4.12.

## Major

1. **The readiness cards are not actually built.** `client/qml/prepare/PrepareScreen.qml:87-110`
   renders the "Readiness" sub-tab as a bare `Rectangle` containing the literal text
   "Readiness". None of the brief's named deliverables exist: no `EntryRequirementsCard.qml`,
   no `LuggageWeighInCard.qml`, no `PortClimateRail.qml` (grep for all three across the tree
   returns nothing). So a traveler who taps **Readiness** sees a labeled empty box — the
   C++ engines (`Prepare`, `LuggageCalc`, `ClimateAdvisory`) are present and tested but are
   surfaced to nothing. The task under review ("readiness cards") is therefore not delivered
   in UI form.

2. **`PrepareViewModel` is never wired into the app.** `app/main.cpp:200-206` attaches
   `TodayViewModel`, `LeaveByViewModel`, `PortsViewModel`, `PackViewModel`,
   `MemoriesViewModel`, `FrameViewModel`, `ScreeningViewModel` to `ArtworkSession::attachTo`,
   but there is **no** `PrepareViewModel::setCreateAttach(...)` call, and
   `app/SessionAttach.cpp` / `client/ArtworkSession` expose no `attachTo(PrepareViewModel*)`
   overload. The `Prepare` singleton (`QML_NAMED_ELEMENT(Prepare)`) is also never referenced
   from any QML file, so in the running app its `create()` is never even reached and its
   `requirementModel` can never leave empty. `setPassportExpiry` / `setNationality`
   (`PrepareViewModel.cpp:122,128`) have no caller anywhere.

3. **Model cannot express the spec's per-traveler / scope requirement.** app-spec §8.3:
   "one card per country … for **each traveler** … a face per traveler with one glyph."
   Brief K2 additionally requires Scope-B passport evaluation for the couple and party-wide
   clearance only via shared `tasks` reminders — "never via direct cross-scope passport
   document snooping." But `PrepareViewModel` holds a single `m_passportExpiry` +
   `m_nationality` (PrepareViewModel.h:84-85) and emits **one row per country** with a single
   `status`. There is no traveler dimension, no scope awareness, and `ITripRepository`
   (`client/ITripRepository.h`) exposes no document/passport/nationality accessor to feed it.
   The "four faces answer in one look" UX the brief is built around is not representable with
   the current model. This is a design gap, not just a UI gap.

## Nits / minor

- **Wrong empty-state source.** `PrepareScreen.qml:11,26` bind `showingEmpty`/`emptyLine` to
  `Pack.isEmpty` / `Pack.emptyLine` (the *packing* list), not the readiness model. The
  whitelist entry `Prepare.emptyLine` ("No entry requirements pending") at
  `client/tools/word_budget_check.py:161` is therefore never bound anywhere — a dangling
  whitelist entry signalling the intended `Prepare.emptyLine` binding was never wired.
- **Dead property.** `AppFrame.qml:32` declares `readinessOpen` but nothing reads it; the
  sub-tab is actually driven by `PrepareScreen.activeSubTab`. Either use it or remove it.
- **No refresh on tab activation.** `AppFrame.qml:175-176` calls `Pack.refresh()` on tab
  activation but never `Prepare.refresh()`; even once the model is wired it would not refresh
  when the user navigates to Prepare.
- **Word-budget gate doesn't see the new screen.** `word_budget_check.py:53` scans
  `client/qml/*.qml` with a non-recursive `glob("*.qml")`, so `client/qml/prepare/PrepareScreen.qml`
  and any future card QML escape the gate — the exact "screen not appended" drift the file's
  own comment (lines 41-48) documents as the `CaptureScreen.qml` lesson.
- **No QML test for the readiness screen.** `app/tests/qml/` has no `tst_prepare_screen.qml`;
  only the C++ VM is tested. The brief's PR-5 gate (`verify-ui.ps1` PASS) presupposes a
  screen to screenshot/verify.
- **Minor semantics:** passport row uses `deadlineDate = tripStart`
  (`PrepareViewModel.cpp:185`) even though the constraint is really about `tripEnd+6mo`; and
  the Gibraltar card would render its country label as `"UK territory"` (the fixture's
  `country` field) rather than the wireframe's "GIBRALTAR."

## Non-overlap with live publish

No write/publish path is introduced on the readiness surface: it reads
`ITripRepository::days()` (read-only) and the two read-only singletons; there is no
`enqueue`/publish on this path. That constraint is currently trivially satisfied *because
the cards don't exist yet* — any PR 3/4 card that lets the traveler edit a passport expiry,
a nationality, or a weight limit must stay read-only or route through `enqueue`, and should
be explicitly re-checked when the cards land.

## Disposition

Blocked from "ready" until, at minimum: the three readiness cards exist and bind to
`Prepare`/`LuggageCalc`/`ClimateAdvisory`; `PrepareViewModel` is attached to the active
repository (or the model is scoped to what the fixture repo can actually serve); the
per-traveler + scope model from §8.3/K2 is addressed (or explicitly descoped with a note);
and `PrepareScreen.qml` is pulled into the word-budget gate + gets a QML test.

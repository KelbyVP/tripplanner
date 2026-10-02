# Spec Review R1 — Wave: Flight Enter & Share

This review adversarially examines the wave spec at `docs/reviews/wave-flight-enter-share/01-spec.md` against the stated wave goal (Jill enters a flight; the party shares flight info; flight-only surface continuing from TravelItemSheet / TravelItemViewModel / TravelItemStore). Each finding is classified **Major** (blocks the done-when, hides scope, unsafe default, or leaves a real risk untested) or **Nit** (wording/polish). This is a review-only job: no code was implemented and the spec was not edited.

## Verdict

The spec's evidence is unusually good — every line anchor I spot-checked matches the code — and D1/D2/D3 do resolve the survey's gap 2 and gap 3. But it has **8 major issues**: it misstates the current test-coverage baseline, its test plan leaks into the production backend, its seam and hotel-boundary done-whens contradict each other, its multi-leg share format is still lossy by design, and the N-traveler assign flow leaves seat/confirmation/edge-case semantics undefined. Detailed findings below.

## Major findings

### M1 — Baseline test coverage is misstated (Problem §Evidence, done-when 4) — MAJOR

The spec claims: "`tst_travel_item_store.cpp` covers persistence only … so `shareText`/`shareItem`/clone behavior has zero coverage." That is false. The existing store test already covers:

- clone-for-one and clone-for-N: `host/tests/tst_travel_item_store.cpp:87–150` (`testCloneForTraveler`, `testCloneToAllTravelers` — including seat replacement and per-target assertions);
- single-leg `shareText`: `:224–248` (`testShareTextFormatting` — seat, confirmation, traveler name);
- multi-leg persistence: `:250–312` (`testSaveAndLoadFlightWithLegs`);
- flight lookup: `:314–336`.

The *real* gaps are narrower: multi-leg `shareText` output, the one-interaction N-assign UI path, hotel-branch output pinning, and `shareItem` itself. The survey (00-survey.md gap 4) worded this correctly ("no `tst_travel_item_viewmodel` share cases found"); the spec hardened it into a false absolute. Consequence: done-when 4's new target duplicates existing cases. The spec must say whether those cases migrate to the new target (and are deleted from the store test) or stay — otherwise coverage drifts across two binaries.

### M2 — The test plan will hit the production backend — MAJOR (unsafe default in test design)

`TravelItemStore`'s constructor runs `loadLocal()` **and** `refreshRemote()` (`host/TravelItemStore.cpp:96–101`), and every `saveItem()` pushes to the remote collection, defaulting to `https://pb.rock-my-retirement.com/api/collections/trip_items/records` (`TravelItemStore.cpp:28–34`, `:221`). The test plan's mitigation — "seed a `TravelItemStore` with `setStoragePath` to a temp dir" — suppresses neither:

1. `refreshRemote()` fires a real GET at construction; the async response can mutate `m_items` mid-test and break the plan's count assertions (`QCOMPARE(kelbyItems.size(), 1)`-style).
2. Every save in the new `tst_travel_item_viewmodel` — including the 3-target assign test — POSTs junk records to the live trip collection.

No existing test stubs `TP_TRAVEL_SYNC_URL`. The test plan must pin `TP_TRAVEL_SYNC_URL` to an unreachable local endpoint (the hotel wave's own spec, `docs/reviews/wave-hotel-enter-save/01-spec.md:84`, already prescribes exactly this env var) or inject a sync-disabled store. The "no changes to the sync protocol" non-goal does not cover test isolation.

### M3 — The seam and the hotel boundary contradict each other (done-when 4 vs non-goals/D2/Risks) — MAJOR (hidden scope)

The non-goals move "**all strings** behind one formatting seam", and the traveler display name (`displayNameForTraveler`, `host/TravelItemViewModel.cpp:23–30`) and the trailing `Notes:` line are shared by both the flight and hotel branches of `shareText` (`:564–598`). So exactly one of these is true:

- **(a)** The seam includes hotel strings → done-when 4's "asserts the hotel branch of `shareText` is **untouched**" is false as written. The branch gets moved/refactored; only its *output* can be pinned. Done-when 4 must say "hotel output pinned byte-identical by golden string", not "untouched".
- **(b)** The seam is flight-only → done-when 5's "skin/label changes are one-file edits" is false for the entire hotel half of the surface, and wave-hotel-enter-save will have to re-open the seam.

Relatedly, Risks hedges "merge hotel wave first **if sequencing allows**" without deciding. Done-when 6's "byte-identical output" is only checkable against a fixed baseline, so the spec must state the actual sequencing decision and what the baseline is.

### M4 — Multi-leg share text is still lossy by design: no per-leg flight numbers, no per-leg dates — MAJOR

D2 renders `Leg N: DEP time → ARR time` and nothing else per leg. But legs persist their own `airline`/`flightNumber` (the fallback lookup synthesizes Delta 884 for leg 2, `TravelItemViewModel.cpp:247–257`; `saveFlightWithLegs` stores it, `:381–401`) — a connecting itinerary shares with one header flight number while the second flight number is invisible to whoever receives it. Likewise `Date:` remains `item.date` only: an overnight connection whose second leg departs the next calendar day shares with no date on that leg. For a wave whose headline fix is "multi-leg share", done-when 1 ("every leg's dep/arr airport and time") blesses the lossy format instead of defining it. The spec must either extend the per-leg line (flight number at minimum) or record an explicit decision to omit it — today the omission looks like an oversight, not a choice.

### M5 — N-traveler assign: per-leg seats, confirmation, and the seat default are all undefined — MAJOR

`cloneForTraveler` (`:524–552`) patches top-level `data.seat` and re-splices the `details` string, but **never touches `data.legs[*].seat`** — a multi-leg clone keeps the author's per-leg seats while its details claim the new seat. The Risks section discusses only the `details` string splice; the legs staleness is unmentioned and untested. Two more gaps in the same flow:

- **Confirmation** is copied verbatim: `CONF999` lands on all N travelers' cards. Real PNRs are per-passenger; the spec never decides whether the chooser clears, edits, or keeps it.
- **Seat default is unsafe**: "optional per-traveler seat field" with an empty value silently inherits the author's seat (`cloneForTraveler` only replaces when `newSeat` is non-empty, `:538`) — Jill's seat 14A gets stamped onto every co-traveler's card by default. Require a seat, or define blank as "no seat line"; the spec must pick and pin it with a test.

### M6 — Chooser edge cases have no defined behavior (missing done-whens) — MAJOR

For the new multi-select chooser, none of the following has a defined behavior, a done-when, or a test:

- **Zero selection** on confirm — no-op, error, or disabled button?
- **Self as target** — assigning to the active traveler creates a duplicate card for the author; allowed or filtered out?
- **"Everyone" as target** — the traveler model offers `all` (`client/qml/travel/TravelItemSheet.qml:212–218`), and `cloneForTraveler` would happily target it, producing a second all-travelers duplicate of the same flight. The spec says "multi-select of the other three travelers" but never says `all` and self are excluded.
- **Double assign** — two identical cards for the same traveler, both pushed; no dedup, no guard.
- **Undo** — a mistaken N-assign requires N manual deletes (each also firing `deleteRemote`); no bulk-remove or confirm step is considered.

### M7 — Done-when 5 (the seam) has no acceptance mechanism and an undefined contract — MAJOR

Nothing verifies "no inline format strings at call sites": no grep step, no test, no review gate — a done-when that cannot be checked is a missing done-when. The seam's contract is also unspecified: its inputs (traveler display names? leg label text? the joined seat list?) are undefined, and D2's fallback — "falling back to the synthesized single leg already built in `mapFromTravelItem`" — is not directly reusable as written: that helper (`:62–75`) builds a `QVariantMap` from an already-mapped item and only synthesizes when `departureAirport` is non-empty, while `shareText` works from a raw `TravelItem`. Leg normalization has to be re-homed into the seam, which is not listed in Touch points.

### M8 — `TravelItemCard.qml` is missing from the shared-surface risk list — MAJOR (borderline)

Risks names `TravelItemSheet.qml`, `TravelItemViewModel.cpp`, `TravelItemStore.cpp`, and `TravelItemSection.qml` as co-edited by wave-hotel-enter-save — but not the card. `TravelItemCard.qml` renders hotel cards too (the type chip at `features/today/qml/TravelItemCard.qml:60`) and is a plausible hotel-wave touch point, and this wave adds a signal plus the chooser entry point there. The survey's overlap note (00-survey.md:38–40) omits it too. Cheap fix, real merge-conflict exposure.

## Nit findings

### N1 — Caption anchor is off by a few lines — NIT
"Add the party-visibility caption (line ~124 area)" lands in the add-buttons header row of `app/qml/components/TravelItemSection.qml`; the card list is the `Repeater` at `:126–136`, so "under the card list" means inserting after `:136`. (All other line anchors spot-checked accurate: `shareText` 554–601, `cloneForTraveler` 524–552, seat splice 543–548, Card 176–187, Section 133, Sheet 106–119, synthesized leg 62–75, legs persisted 442.)

### N2 — Either/or API contract — NIT
Touch points offers "expose `assignToTravelers(id, list)` **or** document `cloneForTraveler` as the QML-reachable API", while done-when 3 speaks `assignToTravelers` semantics and the test plan says "`assignToTravelers`/`cloneForTraveler` × 3 targets". Pick one signature so the new test target pins something real.

### N3 — Desktop degradation unmentioned — NIT
Off Android, `shareItem` is a silent clipboard copy only (the chooser is `#ifdef`-gated, `TravelItemViewModel.cpp:614–642`). Done-when 2's "external share" UI copy overpromises on desktop builds. One scoped-out sentence suffices.

### N4 — Empty/legacy flight edge unspecified and untested — NIT
A flight with `legs: []` and blank top-level fields renders bare "Departure: " / "Arrival: " lines today; the new leg iterator's behavior for an empty array (and for the synthesized-leg fallback when `departureAirport` is empty — `mapFromTravelItem` only synthesizes when it's non-empty) is unspecified. The test plan covers 1-, 2-, and 3-leg cases but not this one.

### N5 — Per-leg seat attribution — NIT
The joined seat string ("12A, 14C") shares as one undifferentiated line. Fine to keep — but say so explicitly so the seam's golden tests don't invent per-leg seat lines.

### N6 — New UI strings sit outside the seam — NIT
The party-visibility caption and the chooser strings are user-facing but not covered by the "all strings behind one seam" rule. State whether they are QML-owned this wave or moved behind the seam.

### N7 — Done-when 2's UI copy is untestable in unit tests — NIT
The caption lives in QML; the manual smoke checklist covers the chooser but should also cover the caption's presence/wording, or done-when 2 has no verification path at all.

### N8 — Loose existing share assertions invite drift — NIT
`testShareTextFormatting` (`host/tests/tst_travel_item_store.cpp:224–248`) uses loose `contains()` checks. Once the seam lands, the exact golden string should live in exactly one target, or the two test binaries will drift apart.

## Attack-vector coverage

| Requested attack vector | Findings |
|---|---|
| Missing done-when | M7 (unverifiable seam done-when), M6 (no chooser-edge done-whens), M3 (contradictory done-whens 4/5/6), N7 |
| Hidden scope (hotel bleed) | M3, M8; partially N6 |
| Unsafe defaults | M5 (seat default), M6 (target defaults), M2 (network on by default in tests) |
| `shareText` multi-leg gaps untested | M4, N4, M1 |
| Party-share vs clipboard semantics | D1 adequately resolves the core split; remaining residue: N3 (desktop), N7 (copy verification) |
| Same-flight-for-N-travelers incomplete | M5, M6, M2 (N rapid pushes) |
| Missing tests | M1, M2, N4, N7, N8 |
| Skin-awareness skipped | Accepted as a non-goal, but M7 makes the deferred promise unverifiable; N6 |

## Recommended spec amendments (top 5)

1. Correct the Problem section's test-coverage claim (M1) and state whether existing clone/share cases migrate to `tst_travel_item_viewmodel`.
2. Add test-network isolation to the test plan: pin `TP_TRAVEL_SYNC_URL` (or inject a sync-disabled store) — M2.
3. Pick one side of the seam/hotel contradiction and rewrite done-whens 4/5/6 to match; state the merge sequencing decision — M3.
4. Define the per-leg share line (flight number? dates?) and the clone seat/confirmation/legs semantics, including the empty-seat default — M4, M5.
5. Add chooser edge-case behaviors (zero selection, self, `all`, double-assign, undo) as done-when items with tests — M6.

**Review status:** complete. 8 major, 8 nit. No code was implemented and the spec was not edited.

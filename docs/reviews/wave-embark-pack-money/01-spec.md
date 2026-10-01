# 01-spec: wave-embark-pack-money (finish-and-verify)

This spec covers the remaining finish-and-verify work for the wave-embark-pack-money wave: running the deferred Escape packing production seed on :8091 (Brief 17 rollout step 4), verifying that Pack fills for both travelers with check-off wired through `packing_plans.item_states` (the D-1 path), and verifying that Money reflects real itinerary day rows with an empty plate only when no itinerary exists. Per the completed survey at `docs/reviews/wave-embark-pack-money/00-survey.md`, the recommendation is continue-from-existing: Briefs 17 and 21 are locked/built, Money needs no new product design, so this stage is operational and verification only — no new product design, no code implementation, no PRs, and no Spark model/want-*/compose changes.

(Working draft — Status: IN_PROGRESS)

## Problem

Both embark screens exist in the UI but are empty on a real device until the right data reaches them, and nothing records that the fill steps were ever run:

- **Pack (Brief 17, locked/built on origin `6dac79b`, 2026-09-02):** `client/qml/PackScreen.qml` + `PackViewModel` work end-to-end, but the client never invents item names (Brief 17 K13 / Brief 06 K12 no-fake). The fixture (`host/tests/fixtures/reference-trip.js:486-501`) deliberately plants two Scope B plans (Kelby, Jill) with `lines: []` — the isolation shape that shows "No items in this plan." The production fill is the Escape packing seed on `:8091`, which Brief 17 explicitly deferred ("Production seed out of this brief", rollout step 4: "When Kelby runs `ops-brief07-packing.ps1` on `:8091`, the next `ensurePack` fills the list"). No doc records it done.
- **Check-off correctness (defect D-1, commit `cd20342e`, 2026-09-04):** check-off must NOT PATCH `items.state` — migration `020_phase1_schema.js` deletes that column and moves per-trip state to `packing_plans.item_states`. The landed path is a merged `FieldWrite` on `packing_plans`/`item_states` (whole new map + value-changed-from + `rev`) on the shared offline `WriteQueue` (`client/sync/WriteQueue`), with painted states = server answer + this device's pending envelope (`WriteQueue::pendingValue`), so a refetch or restart cannot un-tick a queued row. Any verification in this wave must exercise that path, not the old column.
- **Money (Brief 21, all five PRs on master: `ee26b360`, `97394edf`, `fcdf57ab`, `fed9a61f`, `68698fa0`):** `MoneyScreen` is wired into the AppFrame (tab index 3, `NavIcon.qml:93,103`, `AppFrame.qml:339-340`), but `MoneyViewModel` is a pure client-side computation over `ITripRepository` day rows — currency grouping (EUR/GBP/CAD), port-day counts, pinned envelope targets (CAD 120 / EUR 75 / GBP 100 per port day, Brief 21). It reads no server `cash_plans` and forbids network FX (K6), so it is empty only when the repository has no itinerary day rows; the honest empty plate is `Money.emptyLine` = "No foreign cash needed". Verification must confirm the plate appears only in that case, and that real (or synced) 17-day itinerary data produces correct groupings and per-port-day envelopes.

In short: the gap is not missing design, it is unexecuted ops (seed) and unverified behavior against real data — with the risk that stale docs (`docs/tasks-board.md` still shows TASK-21-01..04 BACKLOG) mislead future readers about what is landed.

## Done-when

1. **Pack fill on `:8091` (Brief 17 rollout step 4):** the deferred production seed has been run against the real `:8091` server — `host/tools/ops-brief07-packing.ps1` (wrapping `host/tools/seed-escape-packing.mjs` with helpers in `host/tools/escape-packing.mjs`, env `TP_URL`/`TP_ADMIN_*`, read-before-write, `--force-pack` as needed). After the run, `ensurePack` fills the list for both travelers (Kelby, Jill) with the ~28-item `ITEM_DEFS` checklists from `host/tests/fixtures/reference-trip-data.js`, and no `PACKING_PLAN_DUP` duplicates exist (trip+traveler grain check).
2. **Check-off verified on the D-1 path:** ticking items on a device/build pointed at `:8091` writes `packing_plans.item_states` via the offline `WriteQueue` (no PATCH to `items.state` leaves the client); painted state survives refetch and restart while the write is queued; the write reaches the server as a merged field write (per section 6.9 semantics) and a fresh pull shows the ticked state from the server, not just the local overlay.
3. **Money verified against real day rows:** with the trip's itinerary day rows in the repository (fixture day list or synced trip days), the Money screen shows correct currency grouping, port-day counts, and envelope targets; with no itinerary it shows exactly the `Money.emptyLine` plate — never fake numbers, never a wrong empty state when day rows exist.
4. **Result recorded:** verification outcomes (commands run, PASS/FAIL, server/commit pinned) are written back into this review folder (e.g. `02-verify.md` or an appended Results section), so the wave's "done" is documented, not tribal.
5. **(Optional) board reconciled:** `docs/tasks-board.md` TASK-21-01..04 rows updated from BACKLOG to reflect the landed PRs, and the unmerged `tp-8-prepare-readiness-cards` branch (`90a7dfd4`) noted as non-blocking for this wave (readiness cards live over the Pack tab but do not gate Pack/Money verification).

## Non-goals

- **No Money ↔ `cash_plans` join.** Brief 04's server-side cash plans (`host/tools/seed-escape-cash.mjs`, `ops-brief04-cash.ps1`) are a different surface from the Money tab UI; joining them is a product decision only if Ren/Kelby ask (survey line: "a later wave could join them, but Brief 21 does not require it").
- **No Spark model / want-* / compose changes.** No new wants, no composition edits, no model mutations.
- **No new product design and no code implementation in this stage.** This is a finish-and-verify spec: ops execution + verification + doc reconciliation only. No PRs. Behavior additions (e.g. embark-day orchestration across Pack/Prepare/Money) are out of scope.
- **No client-empty redesign.** The honest-empty plates ("No items in this plan.", "No foreign cash needed") are already specified; we verify them, we don't restyle them.
- **No migration/transport work.** Getting migration `020` and any sync transport onto reachable servers is ops/K-4-class work owned elsewhere; this wave only verifies against whatever `:8091` actually runs, and reports honestly if the D-1 write cannot flush for lack of transport.

## Touch points

- **Seed scripts (run, not modified):** `host/tools/ops-brief07-packing.ps1` (ops entrypoint Brief 17 names), `host/tools/seed-escape-packing.mjs` (items + `packing_plans` on Scope B + `pack_suitcase` task; env `TP_URL`, `TP_ADMIN_*`; read-before-write; `--force-pack`), `host/tools/escape-packing.mjs` (shared helpers, imports `ITEM_DEFS` from `reference-trip-data.js`, runs `packing_lib.js`). Attribute vocabulary via `host/tools/sync-packing-attributes.mjs` if the run requires it.
- **Server-side engine (read-only reference):** `host/pb_hooks/packing_lib.js`, migration `009_packing_plans.js`, `020_phase1_schema.js` (the `item_states` migration D-1 depends on).
- **Screens under verification:** `client/qml/PackScreen.qml` (+ `PackViewModel` in `client/`, `page: "pack"` at `kit/DestinationCatalogue.cpp:76-78`, loaders at `app/qml/AppFrame.qml:217-229`); `client/qml/money/MoneyScreen.qml` (registered `client/CMakeLists.txt:208`; `client/money/money_view_model.{h,cpp}`; tab index asserted in `tst_shell.qml`; `AppFrame.qml:339-340`).
- **Write path under verification:** `client/sync/WriteQueue.{h,cpp}` + `WriteProject` (merged `FieldWrite`, base value + rev, `pendingValue` overlay), `host/SyncPushChannel` / `host/ArtworkSession` (flush), `host/DayTripRepository` (queue installation, `canEditChecklist()` requires a queue).
- **Verify commands (run + record output):** repo gates (`tools/verify.ps1` and its client/host equivalents) to confirm the tree is green before/after seeding; targeted tests already in tree that pin the paths being verified — `client/tests/tst_write_queue.cpp`, `client/tests/tst_day_trip_repository.cpp` (or their `host/tests` counterparts), `host/tests/fixtures/reference-trip.js` plan shape, `tst_shell.qml` money-tab assertion; manual device run against `:8091` for the end-to-end fill + check-off + restart-persistence check.
- **Docs:** `docs/reviews/wave-embark-pack-money/01-spec.md` (this file) and the results write-up; optionally `docs/tasks-board.md` TASK-21 rows; Brief 17 rollout step 4 and Brief 21 as the acceptance sources.

## Risks

- **`020` not yet on `:8091` or not applied:** if the server predates migration `020`, `item_states` doesn't exist and the D-1 write path 400s exactly as the defect described ("every Pack tap 400s and every row paints unpacked"). Verify server schema before declaring check-off verified; if `020` isn't applied, that is an ops blocker to report, not something this wave fixes.
- **Queue has no transport to `:8091`:** the offline `WriteQueue` holds envelopes durably, but flushing depends on the push channel being wired and authenticated on the device build under test. If the build under verification cannot flush, check-off will look correct on screen (pendingValue overlay) yet never reach the server — the done-when explicitly requires the server-side confirm to catch this.
- **Seed idempotency / duplicate plans:** `--force-pack` and the `PACKING_PLAN_DUP` trip+traveler refusal in `escape-packing.mjs` protect against duplicates, but a partially-run earlier seed could leave half-filled plans; read-before-write mitigates. Run the seed once, inspect, then re-run only deliberately.
- **Money data ambiguity:** if the device repository holds only the fixture Day-6 slice rather than the full 17-day itinerary, port-day counts and envelope targets will look wrong without any code defect. The verification must pin which day rows the repository actually held when judging Money's output.
- **Stale docs mislead:** `docs/tasks-board.md` BACKLOG rows for TASK-21-01..04 contradict landed master commits; until reconciled (optional item), readers may re-plan already-done work. Low severity, cheap to fix.
- **Uncommitted TP-2 work / branch state:** the survey notes `tp-2-emergency-sheet` is checked out with uncommitted work; verification runs should pin the exact commit/build they tested to keep results reproducible.

## Open questions (from the survey)

1. Has the Brief 07/17 packing seed actually been run on `:8091` since the D-1 `item_states` change? (Repo docs defer it; no doc records it done.) → This wave's step 1 answers it definitively and records the answer.
2. Does the device repository hold the full 17-day itinerary (needed for Money's port-day counts) or only the fixture Day 6 slice? → Step 2 must pin this before judging Money's numbers.
3. Should `tp-8-prepare-readiness-cards` merge before this wave starts, since Readiness lives over the Pack tab? → Tentatively no: readiness cards overlay Pack but don't alter the pack plan data path; treat as non-blocking, flag to Ren/Kelby if the overlay interferes with verification.

## Status: COMPLETE

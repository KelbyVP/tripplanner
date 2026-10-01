# Survey: wave-embark-pack-money

This survey covers the Embark Pack list and Money notes features (design briefs 17 and 21, with supporting context from the packing recommender and cash planner briefs). The working hypothesis going in: both screens exist in the UI but render empty without seed data, so the goal of this wave is to make them usable. Details below are gathered directly from the repo docs and code; open PRs/branches are listed only where actually found.

Early code findings: `PackScreen.qml` is built and registered in `client/CMakeLists.txt:222`; `MoneyScreen.qml` exists at `client/qml/money/MoneyScreen.qml` (registered at `client/CMakeLists.txt:208`) with `client/money/money_view_model.{h,cpp}` in tree. Local branches are TP-numbered (`tp-1-viewmodel-phrases` … `tp-9-intown-interview`); nothing named for this wave yet.

## What exists

### Pack list (Brief 17) — built, seeded only in tests

- **Brief 17 is locked and built on origin (2026-09-02, commit `6dac79b`).** The Pack tab is a real screen, not a stub: `client/qml/PackScreen.qml`, `PackViewModel` in `client/`, `page: "pack"` in `kit/DestinationCatalogue.cpp:76-78`, loaded by `app/qml/AppFrame.qml` (pack/money loaders at lines 217-229). `PackViewModel` holds `ITripRepository` only — the descriptor/seam decision of Brief 17 K1 and the TDD 01 Phase 3 interface.
- **One supersession matters for this wave (defect D-1, 2026-09-04):** check-off no longer PATCHes `items.state`; migration `020_phase1_schema.js` deletes that column and moves per-trip state to `packing_plans.item_states`, written as a merged `FieldWrite` on the shared offline `WriteQueue` (`client/sync/WriteQueue`), flushed by `ArtworkSession` / `SyncPushChannel`. Commit `cd20342e` ("D-1: Pack's one write targeted a column migration 020 deletes"). Any pack work in this wave must build on the item_states path, not the old `items.state` PATCH.
- **Why it is empty without seed:** the client never invents item names or reasons (Brief 17 K13, Brief 06 K12 no-fake). A visible plan requires a `packing_plans` row on the server. The *fixture* (`host/tests/fixtures/reference-trip.js:486-501`) deliberately plants two Scope B plans (Kelby, Jill) with `lines: []` — the isolation shape that shows `No items in this plan.` The real fill is the **production seed on `:8091`, which Brief 17 explicitly deferred** ("Production seed out of this brief", rollout step 4: "When Kelby runs `ops-brief07-packing.ps1` on `:8091`, the next `ensurePack` fills the list").
- **Seeds/fixtures that should fill Pack:**
  - `host/tools/seed-escape-packing.mjs` — production Escape packing upsert (items + `packing_plans` on Scope B + `pack_suitcase` task; env `TP_URL`/`TP_ADMIN_*`, read-before-write, `--force-pack`).
  - `host/tools/escape-packing.mjs` — shared seed helpers (imports `ITEM_DEFS` from `reference-trip-data.js` and runs `packing_lib.js`).
  - `host/tools/ops-brief07-packing.ps1` — the ops entrypoint Brief 17 names.
  - `ITEM_DEFS` item library (~28 items per traveler incl. 10 underwear each) in `host/tests/fixtures/reference-trip-data.js`; canonical attributes via `sync-packing-attributes.mjs` (TDD 2b.6 made the vocabulary data).
  - Server engine already in tree: `host/pb_hooks/packing_lib.js`, migration `009_packing_plans.js` (Brief 07, "Shipped in-tree, work order retired").

### Money (Brief 21) — all five PRs on master, no server seed involved

- **Brief 21 is implemented on master** (despite `docs/tasks-board.md` still marking TASK-21-01..04 BACKLOG — that board is stale): `ee26b360` PR 1 catalogue/shell wiring, `97394edf` PR 2 `TripPlannerMoney` QML module + `MoneyViewModel`/`CurrencyConverterService` extension, `fcdf57ab` PR 3 cash envelope card, `fed9a61f` PR 4 exchange + tip cards, `68698fa0` PR 5 assembled `MoneyScreen` wired into the AppFrame loader. `tst_shell.qml` asserts the money tab at index 3; `NavIcon.qml:93,103` has the money icon; `AppFrame.qml:339-340` instantiates `MoneyScreen {}`.
- **Why it is "empty" and what seed means here:** `MoneyViewModel` is a pure client-side computation over `ITripRepository` day rows — currency grouping (EUR/GBP/CAD), port-day counts, and pinned envelope targets (CAD 120 / EUR 75 / GBP 100 per port day, per Brief 21). It does **not** read server `cash_plans` (verified: no `cash_plans` reference under `client/money/` or `CurrencyConverterService.h`), and Brief 21 K6 forbids network FX. So Money is never filled by a PocketBase seed; it is filled by the **itinerary/day rows reaching the repository** (fixture day list or synced trip days). Empty state is the honest plate `Money.emptyLine` = "No foreign cash needed".
- **Adjacent server-side money (Brief 04, shipped):** `cash_plans`/`expenses` with `host/tools/seed-escape-cash.mjs` + `ops-brief04-cash.ps1` seed Scope B CAD/EUR/GBP plans and the amount-bearing `cash_order` task. This is a different surface from the Money tab UI; a later wave could join them, but Brief 21 does not require it.

### Prepare/embark tie-in (Brief 22)

- Brief 22 (Prepare & Pre-Trip Readiness) is the embark-adjacent brief: entry/passport checklist, luggage balance, port climate layering, registered as a `readiness` overlay over the pack tab (`kit/DestinationCatalogue.cpp:137`, `readiness.overTab = "pack"`).
- On master: Brief 22 PR 1 (`e978721`) and PR 2 (`e38062c`) — routing, overlay, and QML singletons (`PrepareViewModel`, `LuggageBalanceCalculator`, `PortClimateAdvisoryService`). TASK-CORE-03 shows the Prepare engine DONE; `tst_prepare_view_model.cpp` exists.
- Branch `tp-8-prepare-readiness-cards` carries `90a7dfd4` "TP-8 readiness cards in Prepare" — **not merged to master** (also holds TP-5's `5ef19a98` voyage-stats commit, so it looks stacked).

## Gap: empty without seed

- **Pack:** the screen works end-to-end but paints honest-empty until `packing_plans` rows with real `lines[]` exist for the Escape trip. In the fixture they are intentionally empty; on `:8091` the production seed was deferred by Brief 17 and has (per repo docs) not been declared run. The wave must decide whether "usable" means running the deferred production seed (`seed-escape-packing.mjs` / `ops-brief07-packing.ps1`) or improving client-empty handling; the code path for both is already specified.
- **Money:** not seed-gated at all — it is empty only when the repository has no day rows (no trip/itinerary). "Usable" here means the day rows arrive (fixture or sync), not a server seed. Confirming what the repository holds on a real device is the open question for the Money half.

## Related waves / PRs / branches (as found — none invented)

- Local branches: `tp-1-viewmodel-phrases`, `tp-2-emergency-sheet` (currently checked out, with uncommitted TP-2 work), `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards` (unmerged; readiness cards land in Prepare over Pack), `tp-9-intown-interview`.
- Review folders under `docs/reviews/` for sibling waves: `wave-escape-today-cards`, `wave-remaining-drain`, `wave-skin-category-map`, `wave-in-town-escape-ports`, `wave-leave-by-ashore`, `wave-awt-memories-*`, `wave-memories-capture-spec`, `wave-flight-enter-share`, `wave-hotel-enter-save`. This folder (`wave-embark-pack-money`) contains only this survey.
- Brief 17 status header says "Built, on origin, 2026-09-02"; Brief 21/22 PR commits are all on `master`. No open PR metadata is stored in this repo — nothing to cite beyond the branches above.

## Recommendation: continue-from-existing vs new 01-spec

**Continue-from-existing.** Both screens are built and their briefs (17 and 21) are locked and largely executed; the money half needs no spec. The remaining work is operational + verification, not design:

1. Run the deferred Escape packing production seed on `:8091` (Brief 17 rollout step 4) and verify Pack fills with both travelers' checklists and check-off writes reach `packing_plans.item_states` through the queue (D-1 path).
2. Verify Money against real itinerary data (day rows in the repository) and confirm the empty plate only appears when there is genuinely no itinerary.
3. Optionally reconcile `docs/tasks-board.md` BACKLOG rows for TASK-21-01..04 with the landed commits, and fold the unmerged `tp-8` readiness work into whatever embark sequence the wave defines.

A new 01-spec is warranted only if the wave wants to add behavior beyond the two briefs (e.g., a Money↔cash_plans join, or embark-day orchestration across Pack/Prepare/Money); that is a product decision, not a gap in what exists.

## Open questions

- Has the Brief 07/17 packing seed actually been run on `:8091` since the D-1 `item_states` change? (Repo docs defer it; no doc records it done.)
- Does the device repository hold the full 17-day itinerary (needed for Money's port-day counts) or only the fixture Day 6 slice?
- Should `tp-8-prepare-readiness-cards` merge before this wave starts, since Readiness lives over the Pack tab?

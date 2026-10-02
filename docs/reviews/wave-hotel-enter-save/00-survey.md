# Survey: wave-hotel-enter-save

Goal under review: Jill (or any traveler) enters hotel/lodging details and saves them reliably, with **explicit save/persist acceptance**. This survey records what exists in the tree today, the gap around save/persist acceptance, prior wave work, and whether to continue from an existing spec or open a new `01-spec.md`. Status: COMPLETE (survey only; no implement/merge/publish performed).

## What exists

**Entry UI — `client/qml/travel/TravelItemSheet.qml`** (Popup, 664 lines):
- Flight/Hotel type toggle (lines 155–197) and traveler pills "Everyone / Kelby / Jill / Clint / Dawnell" (lines 199–243). `openForNew` (line 49) preselects `Travel.activeTravelerId`, so any traveler — including Jill — is already selectable as the item's traveler.
- Hotel fields exist (lines 500–536): hotel name, address/neighborhood, free-text check-out date "YYYY-MM-DD", confirmation #. Shared notes field (line 538).
- Save button (lines 599–660) branches by type: hotel → `Travel.saveHotel(editingId, itemDate, checkOutDateInput.text, selectedTraveler, hotelNameInput.text, hotelAddressInput.text, hotelConfInput.text, "" /*roomType*/, notesInput.text)` (line 645), then `sheet.close()` **unconditionally**.
- Edit and clone paths reuse the same sheet (`openForEdit` line 76, `openForClone` line 106 — clone swaps the traveler per a hardcoded party list and clears seat, which is flight-oriented but harmless for hotels).

**Entry point — `app/qml/components/TravelItemSection.qml`**:
- "+ Hotel" button (lines 102–122) calls `openForNew(Today.currentDateIso, "hotel")` (line 120); "+ Flight" is the sibling button. Cards expose edit/clone/share (lines 129–135). This is the only hotel entry surface; the fixture copy (`client/fixtures/escape_full_journey.json`) matches it.

**ViewModel — `host/TravelItemViewModel.h/.cpp`** (QML singleton `Travel`):
- `saveHotel(...)` declared at `TravelItemViewModel.h:72`, implemented at `TravelItemViewModel.cpp:478–516`: builds a `TravelItem` with `itemType "hotel"`, `date` = check-in (the sheet's `itemDate`), `endDate` = check-out, `title` = hotel name, `details` = address plus ` | Conf: <n>`, and persists hotelName/address/confirmation/roomType/notes in the per-item `data` JSON. Returns `void`.
- Read-back mapping for hotels exists in `itemById` (lines 78–81), and the hotel branch of `shareText` is already implemented (line 554 onward; covered by test at `tst_travel_item_store.cpp:174`).

**Persistence — `host/TravelItemStore.h/.cpp`**:
- `TravelItem` struct: id, tripId ("escape-2026"), itemType, date, endDate, travelerId, authorId, title, details, dataJson, updated.
- `saveItem` (lines 194–222): generates a random 15-char id when empty, upserts in memory, `saveLocal()`, emits `itemsChanged`, then `pushRemote()`.
- `saveLocal()` (146–157) rewrites the whole list to `AppDataLocation/travel_items.json` (path overridable via `setStoragePath` for tests). **Silently no-ops if the file can't be opened** — no error is recorded.
- `pushRemote()` (241–273) POSTs new items / PATCHes updates to PocketBase `trip_items` (base URL honors `TP_TRAVEL_SYNC_URL`, default `pb.rock-my-retirement.com/api/collections/trip_items/records`). Failures set `m_lastError` and emit `syncFailed`/`lastErrorChanged` only — the sheet has already closed and never shows them.
- `refreshRemote()` (293–362) pulls trip_items with last-writer-wins on `updated`; `itemsForDate` matches a hotel across its check-in..check-out span (lines 166–168), so a saved hotel reads back on the right days.

**Tests — `host/tests/tst_travel_item_store.cpp`**: `testSaveAndFindHotelWithConfirmation` (lines 152–174) covers save-with-explicit-id, find, and shareText for a hotel. Not covered: hotel save with empty id (id generation), local JSON round-trip for hotels, remote push failure surfacing, check-out range behavior.

**Docs**: No hotel-specific design brief exists (briefs 05–27 are other topics; HANDOFF K-12 and product-spec mention hotel nights/checkout only in passing). No prior hotel wave folder exists besides this one.

## Gap — save/persist acceptance is implicit

The Save button closes the sheet with no success confirmation and no failure feedback: `saveLocal()` open failure is silent, `saveHotel()` is fire-and-forget `void`, and remote-sync failure lands only in `Travel.lastSyncError`, which no UI reads on this path. There is also no validation (empty hotel name, malformed check-out date are accepted). "Saved reliably" therefore cannot be observed by the user today — acceptance must be made explicit (e.g., only close on accepted save, surface `syncFailed`/`lastSyncError` in the sheet, and/or a persisted-state confirmation).

## Recommendation

**Continue from existing code; open a new `01-spec.md`.** There is no hotel brief or prior wave spec to continue from, so a fresh 01-spec scoped to the hotel save path is warranted: TravelItemSheet hotel fields, `saveHotel`, `TravelItemStore` acceptance/error plumbing, plus test extensions. Do not rework flights in this wave.

## Open PRs / branches

- Local branches: `tp-1-viewmodel-phrases`, `tp-2-emergency-sheet` (checked out), `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`, `master`. None is hotel-specific.
- `gh` CLI is not installed in this environment, so **open PRs could not be enumerated and none are claimed here**; verify manually on origin (`github.com:KelbyVP/tripplanner.git`) before the 01-spec step.

## Shared notes with wave-flight-enter-share (scope kept separate)

The sibling wave's survey (`docs/reviews/wave-flight-enter-share/00-survey.md`, populated concurrently) covers the **same editing surfaces**: TravelItemSheet.qml, TravelItemSection.qml, TravelItemViewModel.cpp, TravelItemStore.cpp. Overlap is real but separable: the hotel wave touches only the hotel branch (`saveHotel`, hotel fields, hotel-side acceptance), while the flight wave owns lookup/legs/share logic for flights. Each wave's spec must flag these four files as shared and coordinate edits rather than merging scopes.

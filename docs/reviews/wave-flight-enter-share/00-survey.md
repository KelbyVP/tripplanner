# Survey — wave-flight-enter-share

Goal (later): Jill enters flight; party shares flight info. **No design brief or spec exists for this feature** — `docs/` holds briefs 01–27 and none covers flight entry/sharing (Brief 23 is the port emergency phrasebook, Brief 27 is voyage stats/memories). Verdict up front: **recommend a new `01-spec.md`**, continuing from the existing travel-item surfaces rather than a green-field build.

## What exists

**Entry UI — `client/qml/travel/TravelItemSheet.qml`** (Popup, 664 lines):
- Flight/Hotel type toggle; traveler pills "Everyone / Kelby / Jill / Clint / Dawnell" (lines 199–243). **Jill can already be selected as the item's traveler**, and `openForNew` preselects `Travel.activeTravelerId`.
- Flight fields: airline, flight #, confirmation, seat; **"Look Up Flight (Fleet AI)"** button calls `Travel.lookupFlight(airline, flightNo, date)` (lines 285–313) and fills fields from `onFlightLookupCompleted`, including multi-leg results.
- Multi-leg support: `FlightRouteMap` cartoon route preview, "Flight Legs (n)" list, "+ Add Connection", removable legs, collapsible manual airport/time details. Save calls `Travel.saveFlightWithLegs(...)` with `sheet.selectedTraveler` (lines 616–658).
- Clone (`openForClone`) swaps kelby↔jill and clint↔dawnell and clears the seat — the existing mechanism for "same flight, other traveler".
- Opened from `app/qml/components/TravelItemSection.qml:98` (`openForNew(Today.currentDateIso, "flight")`); edit/clone paths wired through the same sheet.

**ViewModel — `host/TravelItemViewModel.{h,cpp}`**:
- `lookupFlight` (line 266): LLM-backed schedule lookup with JSON prompt, plus `doFallbackLookup` (line 203) heuristic fallback when the network/AI path fails.
- `saveFlightWithLegs` (line 352) builds the title/details and persists via `TravelItemStore`; `saveFlight` (line 448) delegates to it.
- **Share already exists**: `shareText(id)` (lines 554–601) formats "Are We There Yet Flight Info (Jill):" with airline/flight#/date/dep/arr, optional seat/confirmation/notes; hotel branch parallels it. `shareItem(id)` (line 603) **always copies to clipboard** first, then invokes the platform share.

**Share wiring**: `features/today/qml/TravelItemCard.qml:12,88` emits `shareRequested(itemId)` → `app/qml/components/TravelItemSection.qml:134` → `Travel.shareItem(id)`. One button per card.

**Model/persistence — `host/TravelItemStore.{h,cpp}`**: `TravelItem` (tripId "escape-2026", itemType flight|hotel, date/endDate, travelerId, authorId, title, details, dataJson, updated). Local file store (`loadLocal`/`saveLocal`, `setStoragePath`) **plus remote sync**: `pushRemote`, `deleteRemote`, `refreshRemote` over `QNetworkAccessManager` with `syncStatusChanged`/`syncFailed` signals. Tests: `host/tests/tst_travel_item_store.cpp`. So a flight Jill saves is already pushed to the party's remote store and visible to other travelers' views via `itemsForDate`.

**`client/qml/travel/FlightRouteMap.qml`**: purely visual route rendering (pins, layover tags, dashed arcs, clouds). No data or share role.

## Gap analysis vs the goal

- **"Jill enters flight"** — largely built: sheet + traveler assignment + AI lookup + multi-leg save + remote push all exist. Remaining gaps are polish-level, not structural.
- **"Party shares flight info"** — partially built and underspecified: sharing today is per-item clipboard + platform share of a hand-rolled text block. Gaps a spec must resolve:
  1. `shareText` reads only top-level first-dep/last-arr fields — **intermediate legs are omitted** from shared text even when legs exist.
  2. No notion of sharing *to the party in-app* beyond what `pushRemote` sync already provides (does the goal mean clipboard-share, share-sheet, or automatic party visibility?).
  3. Clone-swap exists but there is no "same flight for N travelers" action (e.g., share → "add for Jill/Clint/Dawnell").
  4. Share text is not localized/skin-aware and has no test coverage (no `tst_travel_item_viewmodel` share cases found).

## Recommendation

**New `01-spec.md` required** — there is no brief, no prior `00/01` docs for this wave, and the party-share semantics are genuinely undecided (gap 2). The spec should **continue from existing** code: TravelItemSheet + TravelItemViewModel (lookup/save/shareText/shareItem) + TravelItemStore sync; scope it to fixing gaps 1–4 for flights only.

## Overlap with wave-hotel-enter-save (notes only — do not merge)

Hotel entry rides the *same* files: TravelItemSheet.qml hotel fields (lines 500–536), `saveHotel`, and the hotel branch of `shareText`; wave-hotel-enter-save has its own `00-survey.md` in progress. Any 01-spec for this wave must cover **flight-only** changes and flag that TravelItemSheet.qml, TravelItemViewModel.cpp, TravelItemStore.cpp, and TravelItemSection.qml are shared editing surfaces with the hotel wave.

## Open PRs / branches

- `gh` CLI is not installed on this box and `git branch -r` returns nothing — **no GitHub PR list could be queried; none are claimed**.
- Local branches (all unrelated to flight/travel): `master`, `tp-1-viewmodel-phrases`, `tp-2-emergency-sheet` (checked out), `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`.
- No branch or doc reference names a flight enter/share PR. `docs/HANDOFF.md:296` notes a "Barcelona one-way flight" only as an out-of-app TODO.

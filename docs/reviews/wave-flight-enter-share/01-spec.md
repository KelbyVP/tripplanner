# Spec — wave-flight-enter-share

Wave goal: Jill enters a flight; the party shares flight info. This spec continues from the existing travel-item surfaces (TravelItemSheet, TravelItemViewModel, TravelItemStore) rather than green-field work. Scope: **flight-only**.

## Problem

Flight sharing from the TravelItem surfaces is incomplete in three ways: the generated `shareText` omits intermediate legs when a flight reservation contains multiple segments, the semantics of "share" (local clipboard/share-sheet export vs. automatic party visibility via `pushRemote`) are undefined and conflated in the UI, and there is no action for the common case of booking the same flight for N travelers in the party — today the only workaround is the generic clone-swap flow. Share text also has thin test coverage (single-leg formatting only — see the corrected baseline in Evidence) and does not account for skin-specific presentation rules.

Evidence (current behavior):

- `host/TravelItemViewModel.cpp:554–601` — `shareText(id)` formats only the top-level `data` fields (`airline`, `flightNumber`, first-dep/last-arr). The `legs` array persisted by `saveFlightWithLegs` (line 442) is never read; multi-leg flights share as "SNA → JFK" with all intermediate stops dropped.
- `host/TravelItemViewModel.cpp:603–642` — `shareItem(id)` always copies to clipboard, then fires the Android `ACTION_SEND` chooser. There is no distinct in-app "share to party" concept; party visibility happens implicitly because `TravelItemStore::saveItem` → `pushRemote` syncs every saved flight. Nothing in the UI says this.
- Clone path: `TravelItemCard.qml:176–187` ("+ Assign to Co-Traveler") → `TravelItemSection.qml:133` → `TravelItemSheet.qml:106–119` `openForClone`, which swaps kelby↔jill / clint↔dawnell, clears the seat, and reopens the full edit sheet. `TravelItemViewModel::cloneForTraveler` (`TravelItemViewModel.cpp:524–552`) exists but is not reachable from QML as a direct action. Result: putting the same flight on N travelers requires N manual sheet round-trips.
- Tests (baseline corrected in r1 — the original "covers persistence only / zero coverage" claim was false): `host/tests/tst_travel_item_store.cpp` already covers clone-for-one and clone-for-N including seat replacement (`testCloneForTraveler`, `testCloneToAllTravelers`, :87–150), single-leg `shareText` (`testShareTextFormatting`, :224–248), multi-leg persistence (`testSaveAndLoadFlightWithLegs`, :250–312), and flight lookup (:314–336). The real coverage gaps are: multi-leg `shareText` **output** (intermediate legs are dropped from shared text), `shareItem` itself, the one-interaction N-assign entry point, and hotel-branch share output pinning. No `tst_travel_item_viewmodel` exists. Share text is a hard-coded English format string with no single point of presentation control (label naming, traveler display names) — i.e., no skin-awareness layer.

## Non-goals

- No hotel-feature changes. Hotel save (`saveHotel`), the hotel fields in TravelItemSheet.qml, and the hotel branch of the Save button are owned by wave-hotel-enter-save. The hotel branch of `shareText`, however, is **this wave's** to refactor (the hotel wave's spec, `wave-hotel-enter-save/01-spec.md` §3, lists share redesign as a non-goal and leaves `shareText` untouched) — but its **output** must stay byte-identical, pinned by golden strings, even as its code moves behind the shared formatting seam (see D4).
- No changes to the sync protocol: `pushRemote`/`deleteRemote`/`refreshRemote` in `host/TravelItemStore.cpp` stay as-is. Automatic party visibility already works via save+sync. (Pinning `TP_TRAVEL_SYNC_URL` in tests is test isolation, not a protocol change.)
- No new share targets (no PDF, no calendar invite, no deep links).
- No full localization framework. Share text stays English this wave, but all share-text strings move behind one formatting seam so tests can pin them and a later wave can localize/skin them. The new QML strings (party-visibility caption, chooser labels) are QML-owned this wave — the seam covers `shareText` output only.
- No per-leg dates in share text. The data model does not persist a date per leg (legs carry only legIndex/airline/flightNumber/airports/cities/times/seat — `saveFlightWithLegs`, `TravelItemViewModel.cpp:381–401`, and the lookup prompt at :293–296), so an overnight connection shares with the single top-level `Date:` line. Recorded as a known limitation; adding per-leg dates is a schema change (`saveFlightWithLegs` + lookup prompt + FlightRouteMap) deferred to a later wave.
- No dedup and no bulk undo in the assign flow. Assigning the same flight twice to one traveler creates two cards (same as today's clone-swap); undoing a mistaken N-assign means N deletes (each firing `deleteRemote`, consistent with per-item deletion today). The chooser's confirm step is the only guard this wave.
- No rework of FlightRouteMap.qml (purely visual, no share role).

## Design decisions (resolving the survey's gap 2 and gap 3)

**D1 — Two distinct share channels, named as such:**
- *External share* = the existing ↗ button: clipboard copy + platform share-sheet of `shareText`. Unchanged channel, fixed content. On non-Android builds the platform chooser is `#ifdef`-gated away (`TravelItemViewModel.cpp:614–642`) and the button is a clipboard copy only; UI copy must stay true on both (e.g. "Copies flight info for sharing" rather than promising a share sheet).
- *Party visibility* = automatic on save, via `pushRemote`; not a user action. Add one line of UX copy below the add-buttons row of `TravelItemSection.qml` ("Saved items sync to the party automatically") so the two channels stop being conflated. No new signal, no push button.

**D2 — `shareText` renders every leg, with its flight number.** For flights, iterate `data.legs` (fallback rules in D4) and emit one line per segment after the header:

- `Leg N: <airline> <flightNumber> DEP time → ARR time` — the leg's own persisted `airline`/`flightNumber` is used when non-empty and omitted from the line when blank (never synthesized from the header); the header keeps the top-level airline/flightNumber. A connecting itinerary therefore no longer hides its second flight number.
- Single-leg output keeps its current shape (one Departure/Arrival pair, no "Leg 1" line) so existing shared text does not change shape unnecessarily.
- Seats remain one joined `Seat:` line ("12A, 14C") — explicitly no per-leg seat lines, so seam goldens don't invent them.
- No per-leg dates (data model has none — see Non-goals).

Empty/legacy edge (previously unspecified): `legs: []` with a non-empty top-level `departureAirport` renders exactly today's single-leg shape; `legs: []` with blank top-level airports renders header + `Date:` only — no bare `Departure: ` / `Arrival: ` label lines.

**D3 — "Same flight for N travelers" via the card, through one API.** "+ Assign to Co-Traveler" opens a small chooser (multi-select of the other travelers, optional per-traveler seat field) and calls `assignToTravelers(id, targets)` — the single QML-reachable assign API — where `targets` is a list of `{travelerId, seat}` pairs; the VM loops, one save + one `pushRemote` per target. `openForClone` stays for the edit-sheet clone-swap flow; `cloneForTraveler` remains the C++-level primitive `assignToTravelers` builds on (and what the existing store tests exercise), not a QML entry point.

Clone field semantics (pinned by tests):

- `travelerId` = target, `authorId = m_activeTravelerId`, fresh id from save, one `pushRemote` per clone.
- **Seat**: a non-empty seat replaces the seat everywhere — top-level `data.seat`, every `data.legs[*].seat`, and the joined `Seat` segment of `details` (rebuild the whole seat list; the current single-entry string splice of `details`, :543–548, is replaced). An **empty seat clears** all three places (blank means "no seat line") — it never inherits the author's seat, so Jill's 14A is not stamped onto every co-traveler by default.
- **Confirmation is cleared** in every clone: PNRs are per-passenger, and the author's `CONF999` must not silently land on all N cards; recipients add their own via edit.
- Chooser rules (QML, verified in the manual smoke): the active traveler and the `all` pseudo-traveler are excluded from the list; confirm is disabled at zero selection; no dedup, no undo (see Non-goals).

**D4 — One formatting seam, with a checkable contract.** All share-text strings — the flight **and** hotel branches, including the shared traveler display name (`displayNameForTraveler`, :23–30) and the trailing `Notes:` line (:597–598) — move behind a single seam in `TravelItemViewModel.cpp` (anonymous-namespace helpers, e.g. `flightShareText(...)` / `hotelShareText(...)` / a shared finalize for notes + trim), taking plain values (display name, data map, normalized leg list) so tests can call them directly. Leg normalization is re-homed into this seam: legs come from `data.legs` when present; otherwise the single-leg synthesis currently inside `mapFromTravelItem` (:62–75) is re-homed as a share-side helper operating on a raw `TravelItem` (that helper is not directly reusable as-is — it works from an already-mapped map and only synthesizes when `departureAirport` is non-empty). This seam is what D2's fallback and done-when 5 mean.

Acceptance mechanism (so done-when 5 is checkable): every share output is pinned by exact golden strings in `tst_travel_item_viewmodel` — the only home of exact goldens; the store test's `testShareTextFormatting` stays a loose `contains()` smoke and does not duplicate them — plus a grep gate (see Test plan): format-string literals (`Are We There Yet`, `Departure: `, `Leg `, `Seat: `, `Confirmation: `, `Check-in: `, `Check-out: `) must match only inside the seam block of `TravelItemViewModel.cpp`, never at call sites.

## Done-when

1. Sharing a multi-leg flight produces text containing every leg's dep/arr airport and time, in order, each leg line carrying the leg's persisted airline/flightNumber when non-empty; a single-leg flight's text is unchanged in shape; the empty/legacy edge renders no bare label lines.
2. The ↗ share action is documented (in UI copy) as external share, and save-time party visibility via `pushRemote` is separately documented; no duplicate push mechanism is added. The copy stays true on desktop builds, where the share-sheet call is compiled out and the action is clipboard-only. Verified in the manual QML smoke (caption presence + wording), since no QML test target exists in this repo.
3. From a flight card, the user can assign the same flight to multiple co-travelers in one interaction via `assignToTravelers(id, targets)`; each clone gets its own id, `travelerId`, `authorId = m_activeTravelerId`, an **empty confirmation**, and D3 seat semantics (non-empty replaces top-level + per-leg + details; empty clears), and each clone syncs.
4. A new `host/tests/tst_travel_item_viewmodel.cpp` (registered in `host/tests/CMakeLists.txt`) covers the real gaps — multi-leg `shareText` (2- and 3-leg with per-leg flight numbers, the empty/legacy edge), `shareItem`, the N-traveler assign path (including empty-`targets` no-op and repeat-assign) — and pins hotel `shareText` **output** byte-identical by golden string. The hotel branch's code moves behind the seam; only its output is frozen (it is not "untouched"). Existing clone/share cases stay in `tst_travel_item_store` (no migration).
5. Share-text formatting — both flight and hotel branches — lives behind the D4 seam; verified by exact golden strings (owned only by the new target) plus the D4 grep gate, so skin/label changes are one-file edits.
6. No behavior change for hotel items: hotel share output is byte-identical against the pre-change baseline (captured as goldens; hotel wave merges first and does not touch `shareText`, so the baseline is unambiguous), and this wave changes no save/store code.
7. The chooser enforces its D3 rules: the active traveler and `all` are not offered, confirm is disabled at zero selection, and a repeated assign to the same traveler creates a second card (no dedup, by design) — pinned by unit tests on `assignToTravelers` (empty `targets` → no-op; repeat → two items) and by the manual smoke for the list rules.

## Touch points

| File | Change |
|---|---|
| `host/TravelItemViewModel.cpp` / `.h` | Rework `shareText` (lines 554–601) per D2; extract the D4 seam including re-homing leg normalization (the `mapFromTravelItem` synthesis, :62–75, is not reusable as-is); add `assignToTravelers(id, targets)` as the QML-reachable assign API; extend `cloneForTraveler` for the D3 seat/confirmation/leg-seat semantics. |
| `features/today/qml/TravelItemCard.qml` | "+ Assign to Co-Traveler" opens chooser (or emits new `assignRequested` signal); keep ↗ → `shareRequested`. Shared-surface flag: hotel cards render here too (type chip, :60). |
| `app/qml/components/TravelItemSection.qml` | Wire assign chooser; add the party-visibility caption immediately **after the `addButtons` row (:76–124), before the card-list `Repeater`** — symbol-anchored per the hotel wave's ownership rule, and matching `wave-hotel-enter-save/01-spec.md` §5, which places the flight caption below the button row and its own sync-failure banner above it (no shared insertion point). |
| `client/qml/travel/TravelItemSheet.qml` | **No functional change expected** (`openForClone` stays). Shared-surface flag only — per the hotel wave's §5 symbol-ownership table, this wave touches nothing inside the hotel arm or hotel fields. |
| `host/TravelItemStore.{h,cpp}` | **No changes in this wave** (the hotel wave owns the `saveItem` acceptance-result change; this wave consumes it). Shared-surface flag only. |
| `host/tests/tst_travel_item_viewmodel.cpp` + `host/tests/CMakeLists.txt` | New test target; VM already has the `TravelItemViewModel(TravelItemStore*, QObject*)` injection ctor for tests. Existing clone-for-one/N and single-leg share cases **stay** in `tst_travel_item_store`; the new target owns the exact goldens (see Test plan). |

## Risks

- **Shared editing surfaces with wave-hotel-enter-save:** `TravelItemSheet.qml`, `TravelItemViewModel.cpp`, `TravelItemStore.cpp`, `TravelItemSection.qml`, **and `TravelItemCard.qml`** — the card renders hotel cards too (type chip at `TravelItemCard.qml:60`) and is a plausible hotel-wave touch point, so it belongs on this list even though only the flight-only clone row changes here. Merge order is **committed: wave-hotel-enter-save merges first** (its §5), and the flight wave rebases on the merged hotel state before touching any shared file; sequencing is decided, not conditional. Flight changes stay confined to flight branches/new functions; the share seam is extracted by this wave because the hotel wave's spec leaves `shareText` untouched.
- **Android share-sheet behavior is untestable in CI** (JNI path, `TravelItemViewModel.cpp:614–641`); rely on unit tests of `shareText` + manual device verification.
- **Tests reach the network by default:** `TravelItemStore`'s constructor runs `loadLocal()` **and** `refreshRemote()` (`TravelItemStore.cpp:96–101`) and every `saveItem` pushes to the live trip collection (`TravelItemStore.cpp:28–34`); the new target pins `TP_TRAVEL_SYNC_URL` before constructing any store (Test plan). No production change needed — the env var is read per call.
- **Clipboard side effect:** `shareItem` always overwrites the clipboard; the assign flow must not trigger `shareItem` implicitly.
- **Clone data fidelity:** seat handling moves from a lossy `details` string splice (:543–548) to rebuilding the whole seat list across `details`, top-level `data.seat`, and `data.legs[*].seat` (D3) — multi-leg clones keeping stale per-leg seats is designed out this wave and pinned by tests.
- **ID generation:** clone clears `item.id` expecting save to regenerate; confirm `TravelItemStore::saveItem` does so for N rapid clones in one interaction (no batching surprises).

## Test plan

- **Unit (`tst_travel_item_viewmodel`)**: network isolation first — pin `TP_TRAVEL_SYNC_URL` to an unreachable local endpoint (e.g. `http://127.0.0.1:9/`) in the target's `main()` **before any store is constructed**; `TravelItemStore`'s constructor fires `refreshRemote()` at the default live URL otherwise (`TravelItemStore.cpp:96–101`, `:28–34`), and every `saveItem` in the tests below would POST junk records to the real trip collection. The env var is read per call, so this is a test-side pin only (same mechanism the hotel wave's spec prescribes). Storage goes to a `QTemporaryDir` via `setStoragePath`. Then verify:
  - `shareText` single-leg flight → exact golden string (header, dep/arr, optional seat/confirmation/notes presence/absence). Exact goldens live **only** in this target; the store test's `testShareTextFormatting` stays a loose `contains()` smoke and is not duplicated or migrated.
  - `shareText` 2- and 3-leg flight → exact golden containing every leg with its persisted airline/flightNumber, in order; single-leg has no "Leg 1" line.
  - `shareText` empty/legacy flight (`legs: []`, blank top-level fields) → header + `Date:` only, no bare `Departure: `/`Arrival: ` lines.
  - `shareText` hotel → byte-identical golden vs pre-change output (regression guard for the seam extraction; baseline is unambiguous because hotel merges first and does not touch `shareText`).
  - `assignToTravelers` × 3 targets → 3 new items with correct travelerId/authorId, distinct ids, **confirmation cleared**, seat replaced across top-level `data.seat`/`data.legs[*].seat`/`details`; empty seat → every seat trace cleared; empty `targets` → no-op (nothing saved); repeated assign → two items (no dedup, by design); each save observed (spy on `itemsChanged`).
- **Store regression**: existing `tst_travel_item_store` must stay green — its clone cases use non-empty seats, which remain compatible with the D3 seat contract.
- **Seam grep gate**: `grep -n "Are We There Yet\|Departure: \|Arrival: \|Leg \|Seat: \|Confirmation: \|Check-in: \|Check-out: " host/TravelItemViewModel.cpp` must match only inside the D4 seam block (done-when 5's acceptance mechanism).
- **QML smoke (manual)**: open the assign chooser from a flight card — verify the active traveler and `all` are absent and confirm is disabled at zero selection; assign to Jill + Clint in one pass, once with seats and once with seats blank; verify both cards appear for those travelers after filter switch. Verify the party-visibility caption sits below the add-buttons row with the agreed wording (this is done-when 2's verification path — no QML test target exists).
- **Manual device (Android)**: ↗ on multi-leg flight → clipboard contents match unit-test golden string; share-sheet receives same text.

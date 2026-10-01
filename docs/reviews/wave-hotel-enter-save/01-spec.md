# Wave: wave-hotel-enter-save — 01 Spec: Hotel Save/Persist Acceptance Path

This wave makes an explicit hotel save/persist step in `TravelItemSheet.qml` the acceptance gate: the sheet closes only when a hotel save is actually accepted, and sync/local persistence failures are surfaced to the user instead of silently closing. The spec below scopes the problem, done-when criteria, non-goals, touch points, coordination with wave-flight-enter-share, and risks. Status: COMPLETE — spec only; amended in r1 per 02-spec-review-r1 (majors M1–M5, blocking nits N1/N4). No code implemented, no merge/publish performed.

## 1. Problem

Jill (or any traveler) cannot observe that a hotel was saved. Today the hotel branch of the Save button (`TravelItemSheet.qml:644–657`) calls `Travel.saveHotel(...)` — a fire-and-forget `void` (`TravelItemViewModel.cpp:478–516`) — then `sheet.close()` unconditionally. Three failure modes are invisible on this path:

1. **Local write failure is silent.** `TravelItemStore::saveLocal()` (`TravelItemStore.cpp:146–157`) returns early if the file cannot be opened; `saveItem()` (`TravelItemStore.cpp:194–222`) does not check or report it, so a hotel can exist only in memory and vanish on restart.
2. **Remote sync failure is unseen.** `pushRemote()` (`TravelItemStore.cpp:262–272`) sets `m_lastError` and emits `syncFailed`/`lastErrorChanged`; the ViewModel re-emits `lastSyncErrorChanged` (`TravelItemViewModel.cpp:113–114`), but no UI reads `Travel.lastSyncError` in the sheet — and by then the sheet is already closed.
3. **No validation or acceptance feedback.** An empty hotel name and a malformed check-out date are accepted as-is; there is no confirmation that the save persisted.

## 2. Done-when

- **Close only on accepted save.** The hotel branch calls `Travel.saveHotel(...)`, a synchronous `Q_INVOKABLE` returning a save result (`accepted` + generated `id` + `error`; final shape — the local write is synchronous today, so this is honest; open question 1's default is promoted here and closed). The sheet calls `sheet.close()` only when `result.accepted` is true.
- **Local failure surfaced, no phantom card, stable retry identity.** If the local write fails, the sheet stays open, fields preserved, showing the error inline ("Couldn't save on this device" style) from `Travel.lastSaveError`. The item is rolled back out of the in-memory list, so no card appears for an unsaved hotel — "sheet says save failed" and "card visible in list" never disagree. The failed result carries the generated id; the sheet stores it in `sheet.editingId`, so a retry reuses the same id instead of minting a fresh one (two failed retries stay one item, not three cards).
- **Sync failure surfaced on the surface — one committed path.** A remote push failure (`syncFailed` / `Travel.lastSyncError`) is shown as an inline banner on `TravelItemSection`. This is the single done-when path: the in-sheet display is dead code (`pushRemote()` is network-async and the sheet closes synchronously in the same click handler) and sheet re-open is dropped as unspecified and intrusive. "Surfaced visibly" means: the banner appears when `syncFailed` fires, shows the `lastSyncError` text, is tap-to-dismiss (hidden locally until the next `syncFailed`), and its visibility is signal-driven rather than bound to the never-cleared `lastSyncError` string — it can neither flash transiently nor sit stale forever. It must not remain log-only.
- **Validation in the ViewModel (authoritative layer).** `saveHotel` rejects an empty hotel name, and rejects a non-empty malformed check-out date via a strict zero-padded check (regex `^\d{4}-\d{2}-\d{2}$` plus `QDate::fromString(..., "yyyy-MM-dd")` validity — not `Date.fromLocaleString`, which is locale-dependent and would admit `2026-9-26`, silently breaking `itemsForDate`'s string-span matching). Empty check-out is allowed (single-night item). The ViewModel is the enforcement point so no QML entry point can bypass it and C++ tests can pin it; the QML pre-check is optional UX, not the gate.
- **Tests.** `tst_travel_item_store.cpp` covers: hotel save with empty id (generated id), local JSON round-trip for a hotel, save-acceptance signaling (success + local-failure incl. rollback and no-pushRemote), and check-out date-span read-back via `itemsForDate`. ViewModel-level tests cover: `saveHotel` with empty name rejected, **`saveHotel` with a malformed check-out date rejected** (`2026-9-26`, `2026/09/26`), and the acceptance result shape per §4.

## 3. Non-goals

- **Flights.** The flight branch of the Save button (`TravelItemSheet.qml:617–643`), `saveFlight`/`saveFlightWithLegs`, flight legs UI, and flight lookup are untouched. (They incidentally benefit from the shared store plumbing, but are not acceptance-tested in this wave.)
- **Share redesign.** The card Share actions in `TravelItemSection.qml:129–135` and `shareText`/`shareItem` stay as-is; the hotel share branch (`TravelItemViewModel.cpp:554+`) is already implemented and tested.
- **Unrelated sheet chrome.** Traveler pills, clone-swap logic (`openForClone`, `TravelItemSheet.qml:106–119`), Delete button, Cancel button, title text, and `closePolicy` (Escape/outside-press dismiss without saving) are unchanged.
- **Remote sync protocol.** No changes to PocketBase endpoints, filter, pull/merge logic (`refreshRemote`), or last-writer-wins rules; we only consume existing failure signals.
- **Other sheets** (emergency, readiness, etc.) and any storage-format migrations.

## 4. Design & touch points

Proposed shape (concrete enough to implement in the next stage):

- **`host/TravelItemStore.h/.cpp`** — make acceptance explicit:
  - `saveItem()` returns a small result struct (`accepted`, `id`, `error`). `saveLocal()` is changed to return whether the file **open + write + flush** succeeded (check `file.write()`'s return / `QFile::error()` and flush before reporting accepted, so a disk-full mid-write cannot report acceptance); `saveItem` ANDs that into `accepted`.
  - **On local failure:** roll the just-inserted/just-replaced item back out of `m_items` (restoring any prior version), emit `itemsChanged()`, and **do not call `pushRemote()`** — pushing an item the app just reported as not saved would let `refreshRemote`'s last-writer-wins pull resurrect it remotely, contradicting the failure message and the restart-vanishes premise. The store's `m_lastError` stays **remote-only** (written only by `pushRemote`/`deleteRemote`); local failure is reported via the return result, never through `m_lastError`, so the two failure kinds cannot overwrite each other on one channel.
  - **Retry identity:** the result carries the generated id on both success and failure; on failure the QML sets `sheet.editingId = result.id`, so retries reuse the id. On success keep the current behavior: `itemsChanged()` + `pushRemote()`.
- **`host/TravelItemViewModel.h/.cpp`** —
  - `saveHotel(...)` becomes a **synchronous `Q_INVOKABLE` returning the save result** (accepted/id/error) — the final shape, not a deferred choice.
  - **Validation lives here, in the ViewModel** (authoritative; see §2): empty hotel name → not accepted with a "Hotel name is required" error; non-empty check-out failing the strict `YYYY-MM-DD` check → not accepted with an error naming the expected format; empty check-out passes. Validation runs before the store call.
  - New **save-error channel: `Q_PROPERTY(QString lastSaveError ...)` + `saveFailed` signal**, distinct from the sync channel; `lastSyncError`/`syncFailed` remain remote-only, so `clearSaveError()` on `openForNew`/`openForEdit` cannot wipe an in-flight sync failure belonging to a flight save. A null store (`m_store == nullptr`) returns a not-accepted result rather than silently returning, so the QML branch shows feedback instead of a dead click.
- **`client/qml/travel/TravelItemSheet.qml`** — hotel `else` arm of the Save `MouseArea` (`onClicked`):
  - Capture the `saveHotel` result; `sheet.close()` only when `result.accepted` is true; otherwise show the error inline and keep the fields, storing `result.id` into `sheet.editingId` for retry identity.
  - A QML-side pre-check (same strict rules) may be added as instant feedback, but is optional and not the enforcement point — the ViewModel validates regardless of what QML does.
  - **No `Connections { target: Travel }` sync wiring in the sheet**: the in-sheet sync-error display is unreachable (the reply cannot resolve before the synchronous close) and is dropped; sync failures are surfaced by the `TravelItemSection` banner only.
  - The inline error `Text` element is added **inside the hotel fields `ColumnLayout` only** so flight layout is untouched.
- **`app/qml/components/TravelItemSection.qml`** — inline sync-failure banner, inserted as the **first child of the section's root layout, above the "+ Flight"/"+ Hotel" button row** (the flight wave's party-visibility caption sits below that row; the two additions share no insertion point). Visibility is signal-driven — shown when `syncFailed` fires, hidden on tap-to-dismiss, never permanently bound to the `lastSyncError` string. The banner is **type-agnostic by design** (`lastSyncError` carries no item-type information): it surfaces the last sync failure from any save, hotel or flight, and neither wave forks per-type text into it.
- **`host/tests/tst_travel_item_store.cpp`** — extend with:
  - `testSaveHotelGeneratesIdAndRoundsTripThroughJson` (empty id → 15-char generated id; `setStoragePath` to a temp dir; reload a second store instance and read the hotel back, including `endDate` and `data` fields).
  - `testSaveHotelLocalFailureNotAccepted` — `setStoragePath()` pointed at an **existing directory** (deterministic and portable: `QFile::open(WriteOnly)` cannot open a directory on any platform, including root CI; `/dev/null` opens for write successfully and permission-denied dirs don't fail as root) → `saveItem`/`saveHotel` reports not-accepted with a non-empty error, the item is rolled back out of `m_items`, and **`pushRemote` is not invoked** (no remote POST, no `syncFailed`). Every new hotel test uses a `QTemporaryDir` via `setStoragePath` — and `init()` is retrofitted the same way before failure-path tests land — so nothing reads or writes the real `AppDataLocation/travel_items.json` today's suite touches.
  - `testSaveHotelAcceptanceSignal`/result semantics per the final API shape.
  - `testHotelSpanReadBack` — `itemsForDate` finds the hotel on each date from check-in through check-out (`TravelItemStore.cpp:159–183` already spans; assert it for hotels specifically).
  - ViewModel tests: `saveHotel` with empty name returns/behaves as rejected; **`saveHotelMalformedCheckOutRejected`** — `2026-9-26` and `2026/09/26` rejected, `2026-09-26` accepted, empty check-out accepted (this pins §2's malformed-check-out done-when, since no QML test target exists in this repo); null-store call returns not-accepted.

## 5. Shared surfaces — coordinate with wave-flight-enter-share

The sibling wave (`docs/reviews/wave-flight-enter-share/01-spec.md`) works in the **same four files**. Ownership is by **symbol, not line range** — any inserted element invalidates line ranges immediately, so ranges are unenforceable across independent branches. **Merge order is committed: wave-hotel-enter-save merges first**, matching the sibling spec's stated assumption ("merge hotel wave first if sequencing allows", `wave-flight-enter-share/01-spec.md`, Risks); the flight wave rebases on the hotel wave's merged state before touching any shared file, and neither wave merges a shared file without the other's branch state in it.

| File | This wave (hotel) owns | wave-flight-enter-share (flight) owns |
|---|---|---|
| `client/qml/travel/TravelItemSheet.qml` | The hotel `else` arm of the Save button's `MouseArea::onClicked` (the `Travel.saveHotel(...)` call and its result handling) and the acceptance-gated `sheet.close()` tail of that handler (restructured so the flight arm's close behavior stays byte-identical); the hotel fields `ColumnLayout` (ids `hotelNameInput`, `hotelAddressInput`, `checkOutDateInput`, `hotelConfInput`); the inline error `Text` added inside that column | The `if (sheet.itemType === "flight")` arm of the same handler and the legs UI; no edits inside the hotel arm or the hotel column |
| `app/qml/components/TravelItemSection.qml` | Sync-failure banner: first child of the section's root layout, **above** the "+ Flight"/"+ Hotel" button row; type-agnostic by design | Assign chooser wiring and the party-visibility caption **below** the button row (no shared insertion point with the banner) |
| `host/TravelItemViewModel.cpp/.h` | `saveHotel` (result signature + validation), `lastSaveError`/`saveFailed`/`clearSaveError` | `shareText`/`shareItem`, `saveFlight`/`saveFlightWithLegs`, `cloneForTraveler`/assign path, and the `lastSyncError` side |
| `host/TravelItemStore.cpp/.h` | `saveItem` acceptance result, `saveLocal` open+write+flush result, local-failure rollback + no-pushRemote (store is shared; flight save rides the same plumbing) | Consumer of the same plumbing; no divergent duplicate |

Rules: hotel-only edits stay inside the hotel arm and hotel fields; any change to `saveItem`/`saveLocal` signatures must be coordinated so the flight branch compiles and is re-tested (`tst_travel_item_store.cpp` flight tests: `testLocalSaveAndLoad`, `testSaveAndLoadFlightWithLegs`, `testCloneForTraveler`, `testCloneToAllTravelers`); no reordering of each other's hunks. The banner component, once landed by this wave, is shared UI: the flight wave may consume it but must not fork per-type text logic into it (it is type-agnostic because `lastSyncError` carries no item-type information).

## 6. Risks

- **Async close race.** `pushRemote()` is network-async; acceptance must be based on the **local** write only, or the sheet would hang on offline networks. Design states close-on-local-accepted, sync-failure surfaced separately — implementers must not accidentally gate close on the network reply.
- **QML singletons and stale state.** `Travel` is a QML singleton bound to `TravelItemStore::instance()`; error state can leak across sheet opens unless explicitly cleared in `openForNew`/`openForEdit`.
- **Changing `saveItem()` signature** ripples into flights and `removeItem` paths; keep the change additive where possible (return value + error string) and update all call sites in one commit.
- **Unwritable-path test setup** must not touch real `AppDataLocation` — always `setStoragePath()` to a `QTemporaryDir`.
- **Banner/error-text drift** with the flight wave: the banner is type-agnostic by design (§5) and neither wave customizes per-type text into it; inline sheet errors are hotel-branch-only.
- **Android storage specifics** (`AppDataLocation` on Android) untested in CI; local-failure surfacing is the mitigation.

## 7. Open questions

Resolved in r1 (no longer open): sync `Q_INVOKABLE` result shape (was Q1) — committed in §2/§4; banner vs. sheet re-open (was Q2) — banner on `TravelItemSection` is the single committed path. Remaining:

1. Should a "Saved" toast/acknowledgment be added, or is close-itself the acceptance signal? Default: no toast; close = accepted.
2. Does `deleteItem`/`deleteRemote` failure surfacing belong in this wave? Default: no (out of scope unless trivial with the same plumbing).

## 8. Verification

- Build host tests and run: `cmake --build <build-dir> --target tst_travel_item_store && ctest --test-dir <build-dir> -R tst_travel_item_store` (test registered via `tp_add_cpp_test`, `host/tests/CMakeLists.txt:70`).
- Manual — close-gating lives in QML and **no QML test target exists in this repo**, so it is verified here rather than in §4's test list: add hotel with empty name → blocked with inline error (also pinned by the ViewModel test); valid hotel while offline (e.g., `TP_TRAVEL_SYNC_URL` pointing at an unreachable host) → sheet closes on accepted local save, the sync-failure banner appears on `TravelItemSection`, is dismissible, and does not reappear until the next `syncFailed`; local storage failure → sheet stays open, fields intact, error inline, **no new card in the list** (this path is covered deterministically by `testSaveHotelLocalFailureNotAccepted` via the existing-directory mechanism — no storage-path debug override exists in the app: `setStoragePath` is test-only, so no manual read-only-path step is claimed).

---
*Wave: wave-hotel-enter-save · Stage: 01-spec (r1) · Scopes hotel save/persist acceptance only; flights are wave-flight-enter-share's concern. Amended per 02-spec-review-r1: banner-on-surface committed (dead in-sheet branch dropped), retry identity + no-pushRemote-on-local-failure defined, validation moved to the ViewModel with a malformed-check-out test, `lastSaveError` channel picked, symbol ownership + hotel-first merge order + banner placement agreed. No code implemented in this stage.*

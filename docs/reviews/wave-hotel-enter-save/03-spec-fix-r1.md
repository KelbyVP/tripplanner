# Spec Fix r1 — wave-hotel-enter-save

This change note documents revision 1 of `01-spec.md` for wave-hotel-enter-save, amending the spec in place to resolve the five major findings raised by the adversarial review in `02-spec-review-r1.md`. Each fix below maps to a review major (M1–M5), with blocking nits folded in where they touch the same sections.

## M1 — Done-when committed to banner-on-surface (§2 bullet 3, §4, §8)

The done-when no longer offers alternatives. The in-sheet display branch is dropped as dead code (`pushRemote()` is network-async; the sheet closes synchronously in the same click handler, so the reply cannot resolve while the sheet is open), and "sheet re-open" is dropped as unspecified and intrusive. The single committed path is the inline banner on `TravelItemSection`. "Surfaced visibly" is now falsifiable: the banner appears when `syncFailed` fires, shows the `lastSyncError` text, is tap-to-dismiss (hidden locally until the next `syncFailed`), and its visibility is signal-driven rather than bound to the never-cleared `lastSyncError` string — so it can neither flash transiently nor sit stale forever. Consequently §4's sheet-side `Connections { target: Travel }` sync wiring is removed, and §8's manual step now asserts appear/dismiss/no-reappear behavior.

## M2 — Retry identity and pushRemote on local failure (§2 bullet 2, §4 store bullet)

All three holes closed with one coherent design: (1) **no phantom cards** — on local failure `saveItem` rolls the just-inserted/just-replaced item back out of `m_items` and emits `itemsChanged()`, so "sheet says save failed" and "card visible in list" never disagree; (2) **no remote resurrection** — `pushRemote()` is explicitly *not* called on local failure, so the unsaved item is never pushed and cannot be resurrected by `refreshRemote`'s last-writer-wins pull; (3) **stable retry identity** — the save result carries the generated id, and on failure the sheet stores it in `sheet.editingId`, so retries reuse the id instead of minting a fresh one per attempt (two failed retries stay one item, not three cards). §8/§4 tests assert rollback and no-pushRemote directly.

## M3 — Validation moved to the ViewModel; malformed check-out test added (§2 bullet 4, §4, §4 tests)

The ViewModel is named the authoritative validation layer (C++ tests enforce it; future QML entry points cannot bypass it); the QML pre-check is demoted to optional UX and is no longer the enforcement point, resolving the contradiction with the ViewModel test contract. The malformed check-out date now has a dedicated test — `saveHotelMalformedCheckOutRejected` (`2026-9-26` and `2026/09/26` rejected; `2026-09-26` and empty accepted) — since no QML test target exists in this repo. `Date.fromLocaleString` is replaced by a strict zero-padded check (regex `^\d{4}-\d{2}-\d{2}$` + `QDate::fromString(..., "yyyy-MM-dd")`), because `itemsForDate` spans by string comparison and a loosely validated `2026-9-26` would silently break span matching.

## M4 — Error channel picked (§2, §4 ViewModel bullet)

Committed: a **distinct `lastSaveError` property + `saveFailed` signal** on the ViewModel for local save failures; the store's `m_lastError` stays **remote-only** (written only by `pushRemote`/`deleteRemote`). This removes the two-writers-on-one-channel overwrite, ensures `clearSaveError()` on `openForNew`/`openForEdit` cannot wipe an in-flight *sync* failure belonging to a flight save, and fixes the downstream wiring: the sheet keys off the synchronous result (and `lastSaveError`), the banner keys off `syncFailed`. The API shape is no longer deferred — the synchronous `Q_INVOKABLE` result is final and open question 1 is closed. Null-store behavior is also pinned: it returns a not-accepted result instead of silently returning.

## M5 — Symbol ownership, merge order, TravelItemSection placement (§5, §4)

The §5 table now assigns ownership by **symbol** (hotel `else` arm of the Save `MouseArea::onClicked`; hotel fields `ColumnLayout` ids; the `if (itemType === "flight")` arm; banner vs. caption insertion points) instead of line ranges, which would have gone stale on the first insertion. **Merge order is committed: wave-hotel-enter-save merges first**, matching the sibling spec's existing assumption in `wave-flight-enter-share/01-spec.md` (Risks); the flight wave rebases on the hotel wave's merged state before touching shared files. The `TravelItemSection.qml` collision is resolved by placement: the sync-failure banner is the **first child of the section's root layout, above the "+ Flight"/"+ Hotel" button row**, while the flight wave's party-visibility caption sits **below** that row — no shared insertion point. Cross-wave bleed (M5.4) is resolved by declaring the banner **type-agnostic by design** (`lastSyncError` carries no item-type information) and forbidding either wave from forking per-type text into it.

## Blocking nits folded (N1, N4)

- **N1** — `testSaveHotelLocalFailureNotAccepted` now specifies the deterministic unwritable-path mechanism: `setStoragePath()` pointed at an **existing directory** (`QFile::open(WriteOnly)` cannot open a directory on any platform, including root CI; `/dev/null` opens for write successfully and permission-denied dirs don't fail as root). The spec also mandates `QTemporaryDir` via `setStoragePath` for all new hotel tests and retrofitting `init()` before failure-path tests land, so nothing touches the real `AppDataLocation/travel_items.json` today's suite reads and writes. (§4 tests, §6.)
- **N4** — §8's nonexistent "read-only storage path (debug override)" manual step is removed and replaced: the failure path is covered by `testSaveHotelLocalFailureNotAccepted` (mechanism above), and §8 now states explicitly that `setStoragePath` is test-only and no storage-path debug override exists in the app, so no manual read-only-path step is claimed. The close-gating manual steps that remain are all runnable (empty-name block, offline sync-banner behavior, no-phantom-card check).

Incidentally absorbed while rewriting the same sentences (noted for completeness, non-blocking): N3 (§8 now says close-gating is QML-only and manually verified — no QML test target exists), N5 (`saveLocal` must check write + flush, not just open, before reporting acceptance), N6 (null-store → not-accepted result; the synchronous result shape is promoted into §2 and open question 1 closed).

## Sections touched

§ header status, §2 Done-when, §4 Design & touch points (store, ViewModel, QML, section, tests), §5 Shared surfaces, §6 Risks, §7 Open questions (Q1/Q2 resolved in place), §8 Verification, footer. §1 Problem and §3 Non-goals are unchanged (verified accurate by the review).

## Outcome

`01-spec.md` is amended in place; no product code was touched, no PRs opened. All five majors are dispositioned with committed, falsifiable done-when criteria; blocking nits N1/N4 are folded into the same sections; the remaining nits (N2, N3, N5, N6) are either absorbed incidentally or left to the implementation stage as the review recommended.

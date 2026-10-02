# Spec Review R1 — Hotel Enter/Save

This review adversarially examines `01-spec.md` (with `00-survey.md` for context) for the hotel enter/save wave, focusing on missing done-when criteria, scope creep into flight paths, unsafe save-acceptance defaults, test coverage gaps, hand-wavy store/ViewModel API definitions, and coordination risks with the wave-flight-enter-share effort on shared TravelItemSheet/Store files. Findings are classified as major or nit below.

**Verdict: 5 major issues, 6 nits.** The spec's line references, failure-mode analysis, and non-goals are accurate against the tree (`TravelItemSheet.qml:617–657`, `TravelItemViewModel.cpp:478–516`, `TravelItemStore.cpp:146–222`, `tst_travel_item_store.cpp` all check out), but the done-when is not falsifiable as written, the local-failure/retry semantics contain a duplication-and-resurrection hole, validation ownership contradicts its own test contract, the error-channel API is left open while being load-bearing, and the coordination table is fragile.

## Major issues

### M1 — Done-when sync-failure criterion offers two alternatives and one is dead code (not falsifiable)

Done-when bullet 3 accepts either "displayed inside the sheet while it is still open" **or** "sheet re-open or inline banner". Three problems:

1. The in-sheet branch is effectively unreachable: `pushRemote()` is network-async and the sheet closes synchronously in the same click handler (`TravelItemSheet.qml:657`), so the reply cannot resolve while the sheet is open except in pathological cases. Listing it as a primary done-when path invites an implementer to "satisfy" it with unreachable code.
2. "Sheet re-open" is unspecified: re-open in edit mode for which item, with which fields, overwriting whatever the user is currently doing? It also contradicts open question 2's own default (banner, "less intrusive"). A done-when must commit to one observable behavior; the default (banner on `TravelItemSection`) should be promoted into the done-when bullet and the alternatives demoted to implementation notes.
3. Neither the done-when nor §8 verification defines what counts as "surfaced visibly" — visible for how long, dismissible, cleared when? Without that, the criterion can pass with a transient or stale-forever banner (note `Travel.lastSyncError` has **no clearing mechanism anywhere today**; `m_lastError` is only overwritten by the next failure).

### M2 — Local-failure retention + retry semantics: duplicate items and remote resurrection

§4 says: on local failure, "still keep the in-memory item but report failure (so the user sees exactly what happened and can retry)" and is ambiguous about whether `itemsChanged`/`pushRemote` still run. Three holes:

1. **Duplicate ids on retry.** For a new hotel the sheet's `editingId` is `""` (`TravelItemSheet.qml:646`), so each failed Save → `saveHotel("")` → `saveItem` generates a *fresh* 15-char id (`TravelItemStore.cpp:198–199`) and appends *another* in-memory item. Two failed retries = three cards visible in the list behind the error. The spec must define retry identity (e.g., on failure, hand the generated id back and reuse it on retry, or roll the item back out of memory).
2. **Remote resurrection.** If `pushRemote` still runs on local failure (current `saveItem` order at `TravelItemStore.cpp:219–221` suggests it would), the unsaved-locally item is pushed to PocketBase and `refreshRemote`'s last-writer-wins pull will resurrect it on the next refresh — directly contradicting the "Couldn't save on this device" message and the restart-vanishes premise in §1. If `pushRemote` does *not* run on failure, say so explicitly; right now both readings are defensible.
3. **Phantom cards.** Keeping the in-memory item means the list shows a hotel the app just told the user was *not* saved. That may be the intended UX, but the spec never reconciles "card visible in list" with "sheet says save failed" — implementers and reviewers will reasonably disagree.

### M3 — Validation ownership contradicts the ViewModel test contract; malformed check-out has no test at any layer

Done-when bullet 4 and §4 put validation in the **QML** branch ("do not call `saveHotel`"), but the test list ends with "ViewModel test: `saveHotel` with empty name returns/behaves as rejected" — only satisfiable if the **ViewModel** also validates. As written, an implementer following §4's QML-only validation makes that VM test impossible. The spec must name the authoritative layer (recommend the ViewModel, since C++ tests enforce it and future QML entry points can't bypass it), with the QML check as optional UX. Additionally, the malformed check-out date blocking behavior — a done-when bullet — has **no test anywhere in §4's list**: no VM test, no store test, and no QML test target exists in this repo. Also, `Date.fromLocaleString` is locale-dependent and wrong for strict `YYYY-MM-DD` matching; since `itemsForDate` spans by *string* comparison (`TravelItemStore.cpp:166`), a loosely validated date like `2026-9-26` would be stored and silently break span matching. Specify a strict zero-padded check and where it lives.

### M4 — Error-channel API left open while being load-bearing

§4 offers two undecided shapes: (a) `saveHotel` "returns `bool`/id synchronously … or takes a callback/property pair" (deferred to open question 1 — acceptable, a default is stated), and (b) "`Q_PROPERTY(QString lastSaveError …)` **or reuse `lastSyncError`** for both local and remote errors" — undecided, and the downstream wiring, tests, and sibling-wave consumption all differ between the two. Concrete conflicts if `lastSyncError` is reused:

- The store's single `m_lastError` is written by both local-save failure and `pushRemote` failure (`TravelItemStore.cpp:266`); two writers on one channel overwrite each other, and the QML text ("Remote save failed: …") would be shown for a local failure.
- `clearSaveError()`-on-open (§4) would also wipe in-flight *sync* errors — including failures belonging to a flight save from the sibling wave, since the channel is type-agnostic.
- The QML `Connections` block and the `TravelItemSection` banner both key off this one signal, so the undecided choice propagates into the shared files.

Pick one channel now (a distinct `lastSaveError`/`saveFailed` pair is the lower-risk option) and state whether `m_lastError` remains remote-only.

### M5 — Coordination rules with wave-flight-enter-share are fragile and incomplete

1. **Line-range ownership drifts immediately.** The §5 table assigns hunks by line ranges (`617–643`, `644–657`, `500–536`). The moment either wave inserts the inline error element or restructures the Save handler, every range is stale and the "rules" become unenforceable across independent branches. Ownership should be by symbol (hotel branch = `else` arm of the Save `MouseArea`; hotel fields `ColumnLayout`; etc.).
2. **No merge order is set.** The sibling spec (`wave-flight-enter-share/01-spec.md:56`) already assumes "merge hotel wave first if sequencing allows"; this spec only says "neither wave merges the shared files without rebasing." Commit to an order (hotel first, matching the sibling's assumption) or a rebase protocol in one place.
3. **`TravelItemSection.qml` collision.** The sibling wave wires the assign chooser and party-visibility caption "line ~124 area" (`wave-flight-enter-share/01-spec.md:49`); this wave adds a sync-failure banner to the same file with **placement unspecified** ("at most: inline … banner"). Two waves adding adjacent UI to the same card with no agreed placement is a guaranteed conflict. Specify the banner's location or defer the banner to the sibling wave's aftermath.
4. **Cross-wave behavior bleed.** The banner reads `Travel.lastSyncError`, which fires for *flight* saves too — so this wave's banner will display the flight wave's failures (and vice versa once both wire it). The spec should state the banner is type-agnostic by design, or scope the message to hotel saves; otherwise each wave will "fix" the other's error text.

## Nits

### N1 — `testSaveHotelLocalFailureNotAccepted` needs a concrete unwritable-path mechanism

"Storage path pointed at an unwritable path" is underspecified and platform-fragile: `/dev/null` *opens for write successfully*; permission-denied dirs don't fail if tests run as root/admin in CI. Deterministic and portable choice: point `setStoragePath()` at an **existing directory** — `QFile::open(WriteOnly)` fails because you can't open a directory for writing. Related: every *existing* test (`init()` plus each slot) constructs `TravelItemStore` with no `setStoragePath`, so today's suite reads and writes the real `AppDataLocation/travel_items.json` (including `clear()`'s `saveLocal()` at `TravelItemStore.cpp:162`). Pre-existing issue, but the spec is the right place to mandate temp-dir storage for the new tests *and* propose retrofitting `init()` before failure-path tests land.

### N2 — Empty-check-out read-back semantics aren't locked by a test

Done-when allows empty check-out ("single-night item"), but with empty `endDate`, `itemsForDate` matches only the check-in date (`TravelItemStore.cpp:164–166`) — the night of 9/23→9/24 does *not* appear on 9/24. `testHotelSpanReadBack` covers "check-in through check-out" but not the empty-`endDate` case; assert it explicitly so the intended single-night semantics is locked (and note the span is inclusive of the check-out date — confirm that's intended).

### N3 — Close-on-acceptance gating is QML-only and manually verified

"Sheet closes only on accepted save" lives in QML with no QML test target in the repo, so it's verified only by §8's manual steps. That's acceptable for this codebase, but the spec should say so explicitly instead of implying the §4 test list covers the done-when; add the manual step "Save with a hotel while storage is broken → sheet remains open, fields intact" in a runnable form (see N4).

### N4 — §8's "read-only storage path (debug override)" doesn't exist

No debug override for storage path exists in the app today (`setStoragePath` is test-only; nothing in the app calls it). Either specify the override (env var like the existing `TP_TRAVEL_SYNC_URL` precedent, `TravelItemStore.cpp:29–31`) or rewrite the manual step to use a test harness.

### N5 — `saveLocal()` acceptance should also check the *write*, not just the open

§4 says "`saveLocal()` is changed to return whether the file open+write succeeded" — good, but be explicit: check `file.write()`'s return / `QFile::error()` and commit/flush before reporting accepted, otherwise a disk-full mid-write still reports acceptance.

### N6 — Null-store and API-shape leftovers

`saveHotel` returns early when `m_store` is null (`TravelItemViewModel.cpp:488–489`); with a `bool` return, state that this is a `false`/rejected result so the QML branch shows feedback instead of hanging on a dead click. Also §4's "or an equivalent success signal" in done-when bullet 1 should name the shape finally chosen before implementation starts (open question 1's default is fine — just promote it into §2).

## What the spec gets right

- Accurate diagnosis with real line references; all cited code locations verified against the tree.
- Correct non-goals: flights, share, sheet chrome, sync protocol, and the store-level scope split (hotel wave owns `saveItem`/`saveLocal` acceptance plumbing; flight wave consumes it) is the right direction.
- The §6 risk "acceptance must be based on the local write only" is the single most important design constraint here and is stated correctly, with the offline-hang rationale.
- Honest open questions with stated defaults.

## Recommendation

Fix M1–M5 in `01-spec.md` before implementation: commit the done-when to banner-on-surface (drop dead branches), define retry identity and whether `pushRemote` runs on local failure, put validation in the ViewModel and add a malformed-check-out test, pick the error channel, and replace line-range ownership with symbol ownership plus an agreed merge order and `TravelItemSection` placement. N1–N6 can be folded into the implementation stage but N1/N4 block the failure-path tests as specified.

---
*Review: wave-hotel-enter-save · Stage: 02-spec-review-r1 · Review of `01-spec.md` against the tree. No code implemented; findings only.*

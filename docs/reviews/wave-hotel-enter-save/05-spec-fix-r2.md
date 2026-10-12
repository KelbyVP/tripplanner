# Spec Fix r2 — wave-hotel-enter-save

This change note documents revision 2 of `01-spec.md` for wave-hotel-enter-save, amending the spec in place to resolve the one new major (M6) and fold the two new nits (N-A, N-B) raised by the round-2 re-attack in `04-spec-review-r2.md`. M1–M5 were verified **CLEAR** by that review and required no further edits.

## M6 — §5 now owns the two load-bearing edits the committed design requires

The re-attack found that the committed design needs two edits that §5's own symbol-ownership regime neither listed nor permitted: **(a)** the ViewModel's `syncFailed` re-emit — §2's banner is signal-driven off `syncFailed` and §8 asserts "does not reappear until the next `syncFailed`", but the ViewModel folds both store signals into `lastSyncErrorChanged` only (`TravelItemViewModel.cpp:113–114`), so the signal source does not exist and its creation would land unowned in the flight-assigned `lastSyncError` territory; **(b)** the `clearSaveError()` call sites — §4 commits calling it on `openForNew`/`openForEdit` and §6 makes it load-bearing for leak prevention, but those are QML sheet functions (`TravelItemSheet.qml:49,76`) outside both the hotel arm and the hotel fields column, unowned on both sides (and live collision territory, since the sibling's `openForClone` delegates to `openForEdit`, `TravelItemSheet.qml:106–109`).

Per the review's recommendation, **one sentence was added to §5 assigning both to this wave** (the leak mitigation stays where it is, in §4/§6 — only its ownership was missing): the ViewModel's `syncFailed` re-emit (a new `TravelItemViewModel::syncFailed` forwarding the store's `syncFailed`) and the two `clearSaveError()` call sites inside `openForNew`/`openForEdit` are owned by wave-hotel-enter-save, added as minimal lines inside those otherwise flight-shared sheet functions, with the flight wave's `openForClone` required to keep working unchanged. §4/§6 text is otherwise untouched — the design was already correct; only its implementability under §5's rules was broken.

## Nits folded (one line each)

- **N-A (retry-success arc unpinned)** — §4's store-test list gains `testSaveHotelRetryWithCarriedIdSucceeds`: after a local failure, a retry reusing the carried id saves as new into exactly one item with exactly one remote POST, pinning §2's "two failed retries stay one item" promise against the store's upsert-on-absent-id semantics (`TravelItemStore.cpp:212–217`) it silently depends on.
- **N-B (ViewModel test home unstated)** — §4's ViewModel-tests bullet now states the tests run in the same `tst_travel_item_store` target, which must construct a `TravelItemViewModel` — feasible because the target already links `TripPlannerNetwork Qt6::Network Qt6::Qml` (`host/tests/CMakeLists.txt:70–72`); no new test target is created.

## Sections touched

§ header status (r2 noted), §4 Design & touch points (tests: one added store test, one appended sentence), §5 Shared surfaces (one ownership sentence), footer. §1, §2, §3, §6, §7, §8 are unchanged — the review confirmed M1–M5 CLEAR and no committed text needed revision beyond ownership and the two test clarifications.

## Outcome

`01-spec.md` is amended in place on branch `wave/hotel-enter-save-spec-fix` cut from `origin/master`; no product code was touched, no PRs opened, master untouched. With M6 dispositioned by committed ownership text and N-A/N-B folded, all findings from `04-spec-review-r2.md` are resolved and the spec is implementation-ready.

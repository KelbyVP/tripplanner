# TP-8 Prepare readiness cards — implement report (drain follow-up)

Status: **already-done-is-success.** Branch `tp-8-prepare-readiness-cards` already carries the complete Brief 22 implementation, documented in `docs/reviews/tp-8-prepare-readiness.md`. This drain entry verifies that work, re-confirms the gates, and records the SHA so the wave can close TP-8 without redoing it.

## Recorded commit

Branch tip: `90a7dfd4` (`TP-8 readiness cards in Prepare`), full SHA `90a7dfd45c08156ba8555c9a0238ec6aa57e0b72`. Merge-base with the current worktree is `77dc4aea` (TP-1). The TP-8 report and this document record the same implementation; no re-implementation is required.

## Re-verification (drain, branch `tp-8-prepare-readiness-cards` in a fresh worktree, Qt 6.11.1 gcc_arm64, Release)

Configured from the worktree root (`cmake -S . -B _work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/home/kelby/Qt/6.11.1/gcc_arm64`), then built and ran the TP-8-relevant targets. All green:

- `tst_prepare_view_model` — 12 passed (incl. `chipsAreComposedByTheViewModel`, `portCallsListedInItineraryOrderOnceEach`, `portModelEmptyWithoutRepositoryOrTrip`).
- `tst_luggage_balance` — 9 passed (incl. `testBagLabel`).
- `tst_semantic_palette` — 15 passed (incl. `everyFrameInkReadsOnTheGroundItSitsOn` covering the new luggage states).
- `tst_qml_client` — 67 passed, 0 failed (the 12 new `PrepareScreen` functions all PASS: empty plate, segmented switch, entry chips/glyphs, luggage warn/alert + `!` mark, climate cards, both popovers).

The branch tip `90a7dfd4` therefore re-verifies cleanly on this machine; no code change was needed to close TP-8. Scope respected: only prepare/pack client files under test, no Brief 23/27 files touched, no network sources added. Final state: TP-8 closed as already-done on commit `90a7dfd45c08156ba8555c9a0238ec6aa57e0b72`.

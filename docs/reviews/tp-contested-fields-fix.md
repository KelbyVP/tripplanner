I am fixing tp-contested-fields per its spec and review. The spec is **not blocked**: a written resolution rule exists (product-spec §13.2, tdd-01-architecture §6.9, D-3 closing records) and the review SHIPs it. The rule's remaining unbuilt half is the client surface (TDD §8 step 5.3): screens must read `contested_fields`, never present a contested value as settled fact, show a side-by-side sheet, and make a tap a **proposal** through the ordinary sync push — never writing `conflicts.resolution`, `participants`, or subtracting `contested_fields` directly.

I created a worktree at `/tmp/tp-contested-fields` on branch `tp-contested-fields` from `origin/master` (tip `18004f0f`), because the primary checkout is locked by the memories-camera work. The client builds and `tst_write_queue` passes (34/34), so the existing suite is a clean baseline. The server half (D-3) already exists; the unbuilt piece is entirely on the client. I surveyed the client: `WriteQueue::contested()` already reports a row's locally-contested fields (from the push result), but nothing in `client/`, `kit/`, `features/` or `app/` reads a synced row's `contested_fields`, presents the versions side by side, or offers a proposal — that is the surface I will build and test.

## What I built

A client surface for TDD §8 step 5.3, in a new `client/conflict/` directory:

- `ContestedSheetModel` (`ContestedSheetModel.{h,cpp}`) — a QObject added to the `TripPlannerClient` library. It is handed one synced row plus the open `conflicts` rows for that entity and:
  1. **reads `contested_fields`** off the row — never presents a contested value as settled fact;
  2. **exposes the side-by-side versions** (`by`, `at`, `value`) from the open conflict row(s) whose `entity_ref` is `<collection>/<record id>` and whose `resolution` is empty — resolved rows are not shown;
  3. **a tap is a proposal**: `propose(field, value)` builds a `FieldWrite` via `WriteProject::writeFor` and enqueues it through the ordinary `WriteQueue` (the sync push), returning whether it was taken;
  4. it **never writes `conflicts.resolution`, `participants`, or subtracts `contested_fields`** — those only move when the server subtracts on a settling push;
  5. money/bookings screens can show the same sheet; nothing auto-applies a value.
- `qml/conflict/ContestedFieldSheet.qml` — the thin side-by-side Popup sheet, registered in the `TripPlanner.Skin` module, that renders each contested field's versions and turns a tap into `propose`.

A failing test was written first (`client/tests/tst_contested_sheet.cpp`) and now passes: 9 cases covering reading the fields off the row, versions from the open conflict for this entity only, a resolved row not shown, another entity not shown, the proposal riding the ordinary push envelope, refusing an uncontested field, and refusing with no queue.

## Verified

- `tst_contested_sheet`: 9/9 pass.
- `tst_write_queue`: 34/34 pass (no regression in the queue).
- `tst_qml_client`: 72/72 pass with the new sheet in the module.
- `TripPlannerClientplugin` and `tst_qml_client` build clean; the new QML compiles.

The §4.2 stale-doc-rows correction (`HANDOFF.md:144`, `CLAUDE.md` wave-19) is a separate documents-only PR and is deliberately not part of this code change, per the spec's scope discipline.

## Outcome

The fix is implemented and committed on branch `tp-contested-fields` (commit `bc6281e6`), branched off `origin/master` (`18004f0f`) and worked in a separate worktree because the primary checkout was locked by memories-camera work. Guardrails held: no camera or memories file was edited, `captureStill` was not touched, no publish/push to master, no merge, no release job. The client surface implements exactly the written rule's remaining half and no policy was invented.

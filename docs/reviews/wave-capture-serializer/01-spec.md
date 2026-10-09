# Capture serializer allow-list - TDD section 8 step 4.7 - spec only

Status: SPEC ONLY. No code written, no product file edited, nothing committed,
no PR drafted. Step 4.7 stays Open. Step 3.6 stays not-Done. This file is the
whole deliverable; the one later pull request step 4.7 will someday be is
described below and is deliberately not drafted here.

Written against the house checkout. On this Linux box that is
`/home/kelby/projects/TripPlanner` (branch `master` at `ec62bc0`); the Windows
house checkout is the same tree at `D:\projects\TripPlanner`. The laptop work
tree (`c77abf5`, which is `origin/master`) was the first measurement; every
fact below was re-measured on the house tree with `git` and the files, and
`docs/tdd-01-architecture.md` section 8 and
`host/tests/docs/phase4_capture.test.js` are byte-identical in both trees
(`diff` clean). One skew is recorded under Risks.

## Measured facts (house tree, 2026-10-08)

- `host/tests/docs/phase4_capture.test.js` `OPEN["4.7"]` reads exactly as the
  brief says: nothing serializes a `CaptureRecord` outward yet, Brief 15 K13
  keeps every row `backup = local_only`, so the allow-list has nothing to
  guard, and the inbound half already holds because
  `FileCaptureIndex::ingestRemote` drops `screen` and `screen_state`.
  `blockedBy` is `"3.6"`. The file is identical in both trees and the guard
  passes 9/9 on the house tree (`node --test
  host/tests/docs/phase4_capture.test.js`, measured today).
- `docs/tdd-01-architecture.md` section 8, Phase 4, carries `4.1` through
  `4.7` in order (the test asserts that exact list) with `4.1`-`4.6` **Done**
  and `4.7` **Open**: "Ships with the sync push route, step 3.6." The section
  preamble still says nothing in Phase 4 waits on 3.5/3.6 except 4.7.
- Step `3.6` (same table) reads "**Partly done in the tree.**" - the push half
  landed (I-2), the pull route landed (TP-4, 2026-09-22), but the pulled rows
  are HELD, not applied, no store takes them back, device registration is
  asked by no client, and the row names that application half as what 4.7's
  serializer lands on. It is not marked **Done**, and the test fails the
  moment anybody marks it Done while 4.7 is open.
- Brief 15 K13 (`docs/design-brief-15-capture.md`, K13 row): "No T4 upload in
  this brief. `backup = local_only` on every row."
- `FileCaptureIndex::ingestRemote` is at `client/capture/CaptureIndex.cpp:943`
  on house master (an older review cited :792; the number drifted, the
  function is the anchor). It sets `screened = false`, clears `screenState`,
  resets `screen`, and forces `backup = kLocalOnly` and `scopeKind = kPersonal`
  on every row it takes. The inbound drop is pinned by an existing client
  test, `TstCaptureIndex::ingestDropsScreeningKeysAndServerId` in
  `client/tests/tst_capture_index.cpp` (~line 856).
- Nothing serializes a `CaptureRecord` outward today, structurally:
  - The twinned sync pack `kit/data/sync_collections/packs/2026.09.1.json`
    holds `memories` in `not_yet` ("T4 and default-deny"), and
    `client/sync/WriteQueue` refuses an undeclared collection. The twin gate
    (`host/tests/tools/synced_collections_twin.test.js`) derives the set from
    the migrations, so `memories` cannot silently join the wire set.
  - The one media path that does leave is the Drive backup:
    `client/capture/DriveBackupController.cpp` `startPass`/`drain` hand the
    media FILE to `host/DriveUploadTransport::putFileLater`, which posts a
    multipart of the bytes with the file name and `row.mime`. No row JSON
    crosses; `screen`, `screen_state` and `screened` are row fields and are
    in nothing that is sent. `append`, `commitFile` and `ingestRemote` all
    force `backup = kLocalOnly` (CaptureIndex.cpp:533, :575, :980).
- TP-4 has landed. `host/SyncPullChannel.cpp`/`.h` and the
  `sync/pull` route in `host/pb_hooks/routes.pb.js` are on the house tree, and
  the landing commit is `b26dc2c` ("TP-4 Sync pull GET for the synced set").
  Ancestor claims, confirmed with `git merge-base --is-ancestor` before being
  repeated here: `b26dc2c` IS an ancestor of house master `ec62bc0`, and of
  `c77abf5` (the `origin/master` tip the laptop tree sits on). The commit the
  older TP-10 paperwork names, `672b22de`, is not an object in either tree
  (`git cat-file -t 672b22de` -> "Not a valid object name" in both), so it is
  an ancestor of nothing here and nothing below requires it.
- `tools/verify.ps1` is ASCII only (byte-checked: every byte < 128) and runs
  host JS tests from an explicit `$testFiles` list;
  `host/tests/docs/phase4_capture.test.js` is on that list (line 411). A NEW
  host test file is silently never run in CI unless it is appended to that
  list.
- `client/tools/word_budget_check.py` line 25: `CHROME_BUDGET = 24`. Not
  raised here; must not be raised later.

## Problem

Section 8 step 4.7 - "Serializer allow-list; no `screens[]` on the wire" - is
open and must stay open, and the two ways it goes wrong are both live in the
tree's paperwork:

1. The wrong close: reading the inbound half (`ingestRemote` drops
   `screen`/`screen_state`) as if it were the step, and marking 4.7 Done. The
   step is an allow-list over what leaves; an inbound drop is not an outbound
   serializer, and no test can cite one because none exists.
2. The wrong build: writing the outbound allow-list now. Brief 15 K13 keeps
   every row `backup = local_only`, the twinned pack keeps `memories` in
   `not_yet`, and `WriteQueue` refuses undeclared collections - so an
   allow-list written today would guard a path the tree forbids from
   existing. It would be dead code wearing a Done badge, and 3.6 still blocks
   the real one.

On top of both, the standing TP-10 blocker is stale: the wave plan says
"TP-10 - capture serializer allow-list (blocked on TP-4 landing)" and
`docs/reviews/tp-10-capture-serializer.md` blocks on TP-4 reaching
`origin/master`, but TP-4 landed (`b26dc2c`, ancestor verified). The
`05-implement.md` of the drained wave still reads `IN_PROGRESS` against a
base commit (`672b22de`) that is not an object in either tree. An agent
picking up TP-10 today would either build the dead allow-list or block on a
commit that does not exist.

## Non-goals

- No implementation of the allow-list in this job. Spec only.
- No change to `docs/tdd-01-architecture.md` section 8: Phase 4 keeps
  `4.1`-`4.7` in order; `4.7` is not marked Done; `3.6` is not marked Done.
- No 3.6 work of any kind: no pulled-row application half, no device
  registration, and above all no sync-pull rebuild - the host sync pull
  already exists (`host/SyncPullChannel.*`, TP-4 `b26dc2c`) and is not to be
  touched, re-derived, or re-proven.
- No edits to `host/SyncPullChannel.*` or `host/pb_hooks/routes.pb.js`.
- No migrations anywhere; nothing against the production server at
  `http://100.102.12.105:8091` and nothing against
  `Z:\Dad\Coding\TripPlanner\pb`.
- No adb, no phone theorizing, no Qt app launch, no UI automation.
- `tools/verify.ps1` and `tools/verify-ui.ps1` are never run in the same
  step.
- `CHROME_BUDGET` stays 24; no QML is in scope, so the budget is not even
  approached.
- No PR is drafted in this file: no branch name to cut, no diff, no commit
  message, no review checklist for it.

## Done-when

The smallest honest step, because 3.6 still blocks an outward serializer:

1. This spec exists at
   `docs/reviews/wave-capture-serializer/01-spec.md` on the house checkout,
   and `git status` there shows it as the only new untracked path. Nothing
   else changed; nothing was committed, merged or pushed.
2. `docs/tdd-01-architecture.md` section 8 still lists `4.1`-`4.7` in order;
   `4.7` is still **Open** and its row still names `3.6`; `3.6` is still not
   marked Done; `node --test host/tests/docs/phase4_capture.test.js` passes.
   The open state is proven by the guard's own `blockedBy` mechanism, which is
   exactly the proof the test demands for an open row, so no new probe is
   added on top of it.
3. Every path this spec cites exists on the house tree:
   `host/tests/docs/phase4_capture.test.js`,
   `docs/tdd-01-architecture.md`, `docs/design-brief-15-capture.md`,
   `client/capture/CaptureIndex.cpp`, `client/capture/CaptureIndex.h`,
   `client/capture/DriveBackupController.cpp`,
   `host/DriveUploadTransport.cpp`, `client/tests/tst_capture_index.cpp`,
   `kit/data/sync_collections/packs/2026.09.1.json`,
   `host/tests/tools/synced_collections_twin.test.js`,
   `host/SyncPullChannel.cpp`, `client/tools/word_budget_check.py`,
   `tools/verify.ps1`.
4. The stale blocker is recorded as stale in writing (this section):
   TP-4 is landed and ancestor-verified (`b26dc2c`); `672b22de` is absent from
   both trees and is required by nothing; no sync-pull rebuild is invented or
   needed.
5. No coding ticket is filed (decision below), and no product code moved.

## The one later pull request (described, not drafted)

When 3.6's application half lands (pulled rows applied by a store, device
registration asked by a client) and a K13-level decision exists that a
`CaptureRecord` row may leave the device, 4.7 becomes one pull request:

- A serializer for the wire row inside `client/capture/` (`CaptureIndex.cpp`
  / `CaptureIndex.h` is where the older slice looked for it) that emits only
  fields an explicit allow-list names; `screen`, `screen_state` and
  `screened` are never emitted; an unknown field fails closed, in the same
  spirit as the store's refuse-a-field-nothing-declares check.
- Client tests in the existing `client/tests/` target (`tst_capture_index`)
  per the TP-10 notes - a new host test file is not expected; if one is ever
  added it must be appended to the explicit `$testFiles` list in
  `tools/verify.ps1` and stay ASCII, or CI never runs it.
- The same change flips `4.7` to **Done** with cited paths, removes
  `OPEN["4.7"]` from `host/tests/docs/phase4_capture.test.js`, keeps the
  Phase 4 list at `4.1`-`4.7`, and updates the wave table row that runs
  Phase 4 - the test enforces that last one.
- Out of scope for it: `host/SyncPullChannel.*`, `host/pb_hooks/routes.pb.js`,
  migrations against production, phones, UI automation.

## Touch points (this job)

- Created: `docs/reviews/wave-capture-serializer/01-spec.md` (this file), on
  the house checkout only.
- Touched: nothing else. No product code, no tests, no migrations, no docs.

## Risks

- Stale prose redirects an agent: the wave plan's "blocked on TP-4 landing"
  and the `IN_PROGRESS` `05-implement.md` are both false now. Mitigation is
  this spec; the docs-only correction named at the end is the cheap fix.
- A base commit that does not exist: `672b22de` is named as the TP-4 tip in
  three older docs. Any job that requires it blocks forever on nothing. The
  verified ancestor is `b26dc2c`.
- The wrong close survives if doc and test are edited dishonestly together.
  The guard is fail-closed (`OPEN` must equal the not-Done rows in both
  directions; a `blockedBy` step marked Done fails the test), but it gates
  the document, not the intent.
- The wrong build reads as diligence: an allow-list over a path K13 and the
  pack both forbid would pass every test and guard nothing. The test file's
  own history names this shape: "a guard that lies."
- Tree skew: house `master` (`ec62bc0`) is behind `origin/master` (`c77abf5`);
  the wave docs exist only on the newer tip. Every fact above was re-measured
  on the house tree anyway and held; whoever picks this up from the house
  checkout should read the wave docs on `origin/master`.
- Conflating the Drive backup bytes path with a row serializer: bytes plus
  name plus mime leave the device when a target is connected and a pass runs;
  that is not a `CaptureRecord` serialization, and it is not the close
  condition. The close condition is a row serializer a test can cite.
- A new host test file that is not appended to `tools/verify.ps1`'s explicit
  list is silently never run - green CI over an unexecuted file.

## Should a coding ticket be filed at all?

No.

1. The allow-list has nothing to guard - the TDD row says so in its own
   words - and K13 plus the `not_yet` pack plus `WriteQueue`'s refusal of
   undeclared collections keep it that way until 3.6's remainder and a K13
   decision land. Code written now cannot execute its purpose.
2. The inbound half is already pinned by
   `TstCaptureIndex::ingestDropsScreeningKeysAndServerId`.
3. The open state is already enforced in both directions by
   `host/tests/docs/phase4_capture.test.js` (measured green, 9/9). A ticket
   would add a second guard over an already-guarded absence - the textual
   kind of probe this repo's guard history warns produces liars.
4. The one later PR is fully described above and costs nothing to wait for.

If any ticket is wanted now, the only honest one is docs-only and it is not a
coding ticket: correct the stale blocker in
`docs/reviews/travel-remaining-wave.md` (item 3) and
`docs/reviews/tp-10-capture-serializer.md` (TP-4 landed as `b26dc2c`,
ancestor-verified; the remaining blocker is 3.6's application half plus the
K13/T4 decision), and close out the `IN_PROGRESS`
`docs/reviews/wave-remaining-drain/tp-10/05-implement.md`. Those files live
on `origin/master`, not on house `master`. This spec does not file it.

FLEET_DONE

# In Town schema: the honest close of the drain item

Spec only. This file closes the In Town drain item with a measurement and one
named later pull request. The PR is not written here.

## Measured state

Measured on the laptop tree (fleet worktree, HEAD `c77abf5`), then re-measured
on the house checkout (this Linux checkout of the house tree, HEAD `ec62bc0`,
status clean; `D:\projects\TripPlanner` is the same house checkout on the
Windows box). All four prompt facts re-measured TRUE; nothing had to be
corrected. Files identical between the two trees unless noted.

1. `host/pb_migrations/022_intown.js:40-51` creates `intown_windows` (T1, trip
   scope) with `trip` an OPTIONAL text field (`required: false, max: 64`),
   `place_name`, `country`, `first_date`, `last_date` (required text), and
   `day_ids` json. There is NO `status` column on `intown_windows`. Line 49
   declares the full (non-partial) unique index
   `idx_intown_windows_natural ON intown_windows (scope, place_name, country,
   first_date, last_date)`. The migration header says "Tree-only per K40 until
   Kelby schedules the apply window." `023_trip_items.js` sits beside it; both
   stay tree-only.
2. `host/pb_hooks/pipeline/descriptors.js:306` is
   `var ENQUEUE = [ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR, WALK_DESCRIPTOR]`.
   A case-sensitive search of `host/pb_hooks/` for `INTOWN` finds no
   `INTOWN_DESCRIPTOR` anywhere.
3. A search of `host/tests/` for `idx_intown_windows_natural` finds no test —
   only the migration itself and a prose `basis` sentence in
   `host/pb_hooks/synced_collections_pack.js:48` ("idx_intown_windows_natural
   ... is a full unique index on scope, place_name, country, first_date and
   last_date. host/pb_hooks/intown_lib.js rebuildInTownWindows writes one
   window per that grain."). That citation is checked only for FILE existence
   by `host/tests/schema/synced_collections_twin.test.js` ("a basis that cites
   a file cites one that exists"), not for the index itself.
4. One half of the done-when already exists on the house tree:
   `host/tests/pipeline/contract.test.js:141-146` asserts
   `descriptors.ENQUEUE` deep-equals exactly ARTWORK, CAPTION, WALK. The file
   is identical on both trees and is already listed in `tools/verify.ps1`
   (line 421). The unique-index half does NOT exist: no test anywhere fails if
   `idx_intown_windows_natural` is dropped from 022.

The decisive nuance, from reading
`host/tests/schema/synced_collections_twin.test.js` in full: its "a full
unique index IS the natural key" test derives `uniqueIndexes(name)` from the
migration replay (`host/tests/schema/derive_fields.js:324` already carries
`indexes: (col.indexes || []).slice()`), and asserts the pack's `natural_key`
deep-equals the index columns — but only `if (!full.length) continue`. If
someone deletes `idx_intown_windows_natural` from 022, every existing test
stays green while the pack's natural-key claim loses its backing. That is the
hole the later PR closes.

## Problem

The synced-collections pack tells the client that `intown_windows` is keyed on
`(scope, place_name, country, first_date, last_date)`, and its basis sentence
names `idx_intown_windows_natural` as the reason. Nothing gates that sentence:
the schema carries the index, but no test asserts it, so a future edit to 022
that drops or narrows the index (or drops it under the mistaken belief the
twin test would catch it) lands green. The drain item asked whether the In
Town schema work is honestly done: the schema is right on both trees, one of
the two owed tests already exists, and exactly one test is missing. Writing a
fake asset type to "complete" the set would not close it — it would break the
gate instead:

- `host/pb_hooks/pipeline/contract.js:151-153` fails any descriptor with
  `coalescePolicy: "restamp-and-supersede"` and no `lastGoodStatuses`
  ("restamp-and-supersede needs lastGoodStatuses"), and `POLICIES` (line 58)
  admits only `skip-if-live` and `restamp-and-supersede`. An
  `INTOWN_DESCRIPTOR` shaped like the other three would fail `assertDescriptor`
  at hook boot. The contract is not changed to make one fit.

## Non-goals

- No `INTOWN_DESCRIPTOR`. `descriptors.js` ENQUEUE stays exactly
  `[ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR, WALK_DESCRIPTOR]`.
- No `status` column on `intown_windows`, and no other change to 022. The
  index as it stands is correct; the PR pins it, never edits it.
- No restamp-and-supersede enqueue row, and no edit to
  `host/pb_hooks/pipeline/contract.js` (no new policy, no relaxed
  `lastGoodStatuses` rule).
- No production apply. Migrations 022 and 023 stay tree-only per K40. Nothing
  touches the production server at `http://100.102.12.105:8091` or
  `Z:\Dad\Coding\TripPlanner\pb`. No migration is applied there.
- No client or budget changes: `client/tools/word_budget_check.py` stays as is
  (`CHROME_BUDGET = 24`, line 25 — not raised), no QML, no CMakeLists.
- No new descriptor, no new pack row, no pack edit — the pack row for
  `intown_windows` is already correct.

## The single later pull request

One PR, named here and written later:

- Branch: `intown-natural-index-test`
- Title: "In Town: pin idx_intown_windows_natural with a schema test"
- Boundary: host test(s) plus nothing else (see PR boundary below). Tree-only.
  Merged through the normal Windows gate like any other slice; it does not
  publish, does not open itself (no `gh pr create` from a research job), and
  does not apply anything anywhere.

### The test

Preferred home (decided): one new `it` block in
`host/tests/schema/synced_collections_twin.test.js` — the file already imports
`deriveCollectionFields()` and reads `specs`, already has the
`uniqueIndexes()` helper, and is already on `tools/verify.ps1`'s explicit list
(line 418), so no verify.ps1 edit and no new file are needed. The new test is
the missing reverse direction of "a full unique index IS the natural key",
NARROWED to `intown_windows` — the one collection this drain item owns a
natural-key claim for:

> `intown_windows` is backed by the FULL (non-partial) unique index
> `idx_intown_windows_natural` over exactly the five columns
> `scope, place_name, country, first_date, last_date` — the pack's
> `natural_key`. The test is red when that index is absent, when it is
> partial, or when any of the five columns is missing or reordered.

It asserts the index by name and column list through the replayed SQL, in the
same spirit as `host/tests/walk/contract.test.js:187-194`, which regexes 015
for `CREATE UNIQUE INDEX idx_walks_pending` and asserts the exact column list.
Concretely, the assertion is against `specs.get("intown_windows").indexes`
carrying a non-partial `CREATE UNIQUE INDEX idx_intown_windows_natural` whose
column list is exactly `(scope, place_name, country, first_date, last_date)` —
the test names the index and its five columns, and is red when the index is
absent or its column list changes.

**Why narrowed to `intown_windows`, not "every declared row".** The universal
form ("every row in `pack.syncs` is backed by a full unique index") is RED on
today's tree: `packing_plans` is a declared syncs row whose `natural_key` is
`[trip, traveler]` yet carries no unique index at all — `009_packing_plans.js`
declares no `indexes`, and its grain is enforced by the tool
`host/tools/escape-packing.mjs` (`PACKING_PLAN_DUP`, line 194), not by a
schema index. A universal reverse-direction assertion would fail on
`packing_plans`, and "fixing" it here would mean either adding an index to
`packing_plans` (a migration edit, OUT) or rewriting its pack row (the pack is
OUT). So the check is scoped to `intown_windows` only; the `packing_plans`
fact is recorded in Risks below (reported, not bundled).

Fail-first demonstration (the coding ticket's TDD step, no git restore needed):
copy the checkout to a scratch directory (`/tmp`), delete the
`idx_intown_windows_natural` line from 022 in the scratch copy, run the single
test file with `node --test`, observe it fail, then run it on the real tree
and observe it pass. The scratch copy is discarded; the real tree is never
edited destructively.

Fallback home (allowed but not preferred): a new host test file. If so, the
file MUST be added to the explicit `$testFiles` list in `tools/verify.ps1` —
the list is not globbed, and `host/tests/tools/test_list.test.js` enforces
list == disk in BOTH directions, so an unlisted new file fails the gate.
`tools/verify.ps1` is ASCII only; any edit to it stays ASCII (a scan found no
non-ASCII bytes today). `verify.ps1` and `verify-ui.ps1` are never run in the
same step.

## Done-when (for the later coding ticket)

1. A test that fails first, then passes, asserting the
   `idx_intown_windows_natural` unique key `(scope, place_name, country,
   first_date, last_date)` exists and is green — per the fail-first
   demonstration above.
2. A test that ENQUEUE stays the three descriptors: ALREADY MET —
   `host/tests/pipeline/contract.test.js:141-146` on the house tree, listed in
   verify.ps1, identical on the laptop tree. The PR does not duplicate it; the
   PR's test run includes it staying green.
3. No production write: 022/023 remain tree-only, nothing is applied to
   production, and the PR touches no file under `client/`.

Because condition 2 is already met, the PR is exactly condition 1. This is
NOT a "no code change" close — the house tree has one of the two tests, not
both. The drain item is met when the PR above lands with its green test; until
then the honest status is "one test owed".

## Touch points

- `host/tests/schema/synced_collections_twin.test.js` — one new `it` block
  (preferred), file already gated.
- `tools/verify.ps1` — ONLY in the fallback case (new test file), one ASCII
  line in `$testFiles`.
- `docs/reviews/wave-intown-schema/01-spec.md` — this spec (house tree).
- Untouched: `host/pb_migrations/022_intown.js`, `023_trip_items.js`,
  `host/pb_hooks/pipeline/descriptors.js`, `host/pb_hooks/pipeline/contract.js`,
  `host/pb_hooks/synced_collections_pack.js`, everything under `client/`,
  production.

## Risks

- The reverse-direction check is intentionally NARROWED to `intown_windows`.
  A universal "every declared row has a full unique index" assertion would be
  red on today's tree: `packing_plans` is a `syncs` row whose grain
  (`trip, traveler`) is enforced by `host/tools/escape-packing.mjs`
  (`PACKING_PLAN_DUP`, line 194) rather than a schema index, so it has no
  unique index and would fail such a universal check. That is a legitimate,
  deliberate design (documented in the pack's `basis`), not a defect, so it is
  NOT bundled into this PR — no index is added to `packing_plans` and its pack
  row is not changed. The narrowed `intown_windows`-only assertion is green on
  today's tree.
- The replay stand-in (`derive_fields.js`) is a pure in-memory model; it
  already models indexes, so no new harness is needed and no PocketBase
  process is spawned. Tests run under `node --test --test-concurrency=1`
  (verify.ps1:477).
- The twin test's `partials` deepEqual (artworks, captions, tasks, walks) is
  unaffected: `intown_windows` carries a FULL index, so it never enters that
  list. A future collection with a partial index would fail there loudly —
  existing behavior, not a new risk.
- Editing verify.ps1 in the fallback case risks the coverage/parse machinery;
  the edit is one list line and the file is asserted ASCII. The preferred path
  avoids this entirely.
- Scope creep into "while we're here": forbidden. The PR is one test (plus at
  most one verify.ps1 line). Anything else found on the way is reported, not
  bundled.

## PR boundary

IN: the test described above; the verify.ps1 list line if and only if a new
test file is created; nothing else.

OUT: descriptors.js, contract.js, migrations (any edit or apply), the pack,
client code, word budgets, production, verify-ui, GitHub automation.

## Sources

Files opened and cited above (laptop tree unless marked): docs/reviews/
travel-remaining-wave.md, docs/reviews/wave-remaining-drain/00-inventory.md
(these two exist on the laptop tree only — the house tree's docs/reviews does
not have them, checked by ls), host/pb_migrations/022_intown.js (both trees,
diff-identical), host/pb_hooks/pipeline/descriptors.js (both, diff-identical),
host/pb_hooks/pipeline/contract.js (both, diff-identical),
host/pb_hooks/synced_collections_pack.js, host/tests/pipeline/contract.test.js,
host/tests/pipeline/intown_provider.test.js (provider tests, not index tests),
host/tests/schema/synced_collections_twin.test.js (both, diff-identical),
host/tests/schema/derive_fields.js, host/tests/schema/schema_vocabulary.test.js,
host/tests/walk/contract.test.js, host/tests/tools/test_list.test.js,
tools/verify.ps1 (both, diff-identical), client/tools/word_budget_check.py
(CHROME_BUDGET = 24 on both trees). Git: laptop HEAD `c77abf5`, house HEAD
`ec62bc0` (clean).
FLEET_DONE

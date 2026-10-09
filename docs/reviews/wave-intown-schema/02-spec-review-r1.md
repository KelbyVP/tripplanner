# Spec review r1: 01-spec.md (In Town schema, the honest close of the drain item)

Reviewer: adversarial review round 1. Every factual claim in the spec was
re-measured on the house checkout (`/home/kelby/projects/TripPlanner`, HEAD
`ec62bc0cff0a7476d57615a750fc1420e2f8da11`, tracked files clean) and, where the
spec compares trees, against the fleet worktree (HEAD `c77abf5`). The two
empirical claims were tested by experiment, not by reading alone:

- The reverse-direction invariant was computed with the spec's own replay
  harness: a scratch script in `/tmp/opencode` importing
  `deriveCollectionFields()` from `host/tests/schema/derive_fields.js` and the
  pack from `host/pb_hooks/synced_collections_pack.js`, checking every
  `pack.syncs` row against full (non-partial) unique indexes.
- The "dropping the index lands green" claim was tested by copying the checkout
  to `/tmp/opencode/scratch-base` and `/tmp/opencode/scratch-noidx` (`.git`
  excluded), deleting the `idx_intown_windows_natural` line from 022 in the
  second copy only, and running all 181 test files from `tools/verify.ps1`'s
  explicit `$testFiles` list with `node --test --test-concurrency=1` in both
  copies, then diffing the failure sets. The real tree was never edited. No
  git restore/checkout/clean/reset/stash was used. verify.ps1 and
  verify-ui.ps1 were not run (node was invoked directly).

Result: **one Major finding** (the spec's preferred test is red on today's
tree, and its green-expectation rests on a non-sequitur), plus three nits.
Everything else in the spec measured TRUE, including the hole itself, which
was reproduced experimentally.

## Confirmed by measurement (no finding)

1. `host/pb_migrations/022_intown.js:40-51` creates `intown_windows` (T1) with
   `trip` optional text max 64, `place_name`/`country`/`first_date`/
   `last_date` required text, `day_ids` json. No `status` column
   (`intown_itineraries` has one at line 88; `intown_windows` does not).
   Line 49 is the full unique index over exactly `(scope, place_name,
   country, first_date, last_date)`. Header line 12 reads verbatim "Tree-only
   per K40 until Kelby schedules the apply window." `023_trip_items.js` sits
   beside it and declares no unique index.
2. `host/pb_hooks/pipeline/descriptors.js:306` is verbatim
   `var ENQUEUE = [ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR, WALK_DESCRIPTOR]`.
   A case-sensitive grep for `INTOWN` over `host/pb_hooks/` returns nothing.
3. A grep for `idx_intown_windows_natural` over the repo finds it only in
   `022_intown.js:49` and the pack basis sentence
   (`synced_collections_pack.js:48`). No test references it. The twin test's
   citation check (`synced_collections_twin.test.js:141-148`) is
   `existsSync` on cited paths only — file existence, not the index.
4. `host/tests/pipeline/contract.test.js:141-146` deep-equals
   `descriptors.ENQUEUE` to exactly ARTWORK, CAPTION, WALK; the file is
   diff-identical across both trees and listed in verify.ps1 line 421.
5. The hole is real and was reproduced: with the index line deleted from 022
   in the scratch copy, the failure set over all 181 gate test files is
   IDENTICAL to the unmodified baseline (118 environmental failures on this
   Linux box — no PocketBase exe, no PowerShell gate — in both runs, same
   names). No existing test distinguishes the drop;
   `synced_collections_twin.test.js` passes in both runs because line 111
   (`if (!full.length) continue`) skips `intown_windows` once its index is
   gone. The spec's "decisive nuance" paragraph is accurate.
6. Supporting line numbers all check out: `contract.js:58` (`POLICIES`,
   only `skip-if-live` and `restamp-and-supersede`) and `contract.js:151-153`
   (the `restamp-and-supersede needs lastGoodStatuses` fail); twin test on
   verify.ps1 line 418; `node --test --test-concurrency=1` at verify.ps1:477;
   verify.ps1 is pure ASCII (byte scan found no non-ASCII bytes); the
   `$testFiles` list is explicit, not globbed (verify.ps1:234), and
   `host/tests/tools/test_list.test.js` enforces list == disk in both
   directions; `host/tests/walk/contract.test.js:187-194` regexes 015 for
   `idx_walks_pending` and asserts the exact column list;
   `client/tools/word_budget_check.py` line 25 is `CHROME_BUDGET = 24` on
   both trees; `host/tests/pipeline/intown_provider.test.js` exists and has
   zero index assertions; `intown_lib.js:72` defines
   `rebuildInTownWindows`; `escape-packing.mjs:194` sets `PACKING_PLAN_DUP`;
   `derive_fields.js:324` carries `indexes: (col.indexes || []).slice()`;
   the two source docs (`travel-remaining-wave.md`,
   `wave-remaining-drain/00-inventory.md`) exist on the laptop tree only, as
   stated.

## Findings

### MAJOR 1 — The preferred reverse-direction test is red on today's tree: `packing_plans` has no unique index at all

The spec's preferred test (lines 102-123) asserts that "every row declared in
`pack.syncs` is backed by a FULL (non-partial) unique index in the replayed
schema over exactly the declared `natural_key` columns," and claims (lines
113-115): "Against today's tree this passes for `intown_windows` ... **and for
every other declared row**." That claim is false.

Measured on the house tree with the spec's own replay harness — pack
`pack_version 2026.09.1`, five `syncs` rows:

| row              | natural_key                                  | full unique indexes in replay |
|------------------|----------------------------------------------|-------------------------------|
| packing_plans    | `[trip, traveler]`                           | **none** — MISMATCH           |
| push_tokens      | `[token]`                                    | `(token)` — OK                |
| backup_targets   | `[scope]`                                    | `(scope)` — OK                |
| intown_windows   | `[scope, place_name, country, first_date, last_date]` | `(scope, place_name, country, first_date, last_date)` — OK |
| intown_votes     | `[window, created_by]`                       | `(window, created_by)` — OK   |

`packing_plans` carries no unique index of any kind:
`009_packing_plans.js` calls `define()` with no `indexes` option, and a grep
for `CREATE UNIQUE INDEX` over all of `host/pb_migrations/` returns eight
statements, none on `packing_plans`. This is deliberate, and the pack's own
basis sentence says so: the `trip+traveler` grain is asserted by the tool
`host/tools/escape-packing.mjs` (`PACKING_PLAN_DUP` at line 194), not by a
schema index. The universal invariant the spec prescribes ("every syncs row
is backed by a full unique index") contradicts the pack's own design, under
which a row may sync on the strength of a non-index assertion.

Why the spec got this wrong: the Risks section justifies the green expectation
with "Measured today: the forward test already passes for all rows with full
indexes, so the expected outcome is green" (lines 176-178). That is a
non-sequitur. The forward test skips every collection with no full index
(`synced_collections_twin.test.js:111`, `if (!full.length) continue`) — and
`packing_plans` is exactly such a row, so the forward test is silent about it
by construction. The spec quotes that skip behavior in its own "decisive
nuance" paragraph (lines 42-50) and then reasons past it three sections later.

Consequences:

- The PR as specified cannot land green. The preferred test fails on the
  unmodified tree, so the fail-first demonstration (lines 125-130) is also
  broken: the scratch copy with the index deleted and the untouched scratch
  copy both run red, and the demonstration cannot attribute the failure to
  `idx_intown_windows_natural` at all — the first failure names
  `packing_plans`.
- The containment offered in Risks ("to be fixed in the PR or the PR
  narrowed...") contains a forbidden branch. "Fixed in the PR" for a
  `packing_plans` disagreement means either editing the pack row or adding a
  unique index by migration — the first is explicitly OUT ("OUT: ... the
  pack") and the second is an edit to migrations plus a schema change the
  pack deliberately never claimed ("migrations (any edit or apply)"). It also
  collides with the spec's own scope rule: "The PR is one test (plus at most
  one verify.ps1 line). Anything else found on the way is reported, not
  bundled" (lines 190-192).
- The universal form is also unnecessary: done-when condition 1 (lines
  142-145) requires only the `intown_windows` assertion. The narrowing option
  the spec already names satisfies it completely.

Required fix (one of, in preference order):

1. Make the narrowing the plan, not the fallback: the new `it` block asserts
   `intown_windows` only — index name plus the five columns, red when the
   index is absent — which is exactly done-when condition 1. The
   packing_plans fact then stays out of the PR and is reported, per the
   spec's own "reported, not bundled" rule.
2. Keep a general form but gate it to rows whose basis actually claims an
   index (e.g. rows whose `basis` matches an `idx_` name), so
   tool-asserted grains like `packing_plans` are not dragged under an
   invariant the pack never accepted; and state that any other row's
   disagreement is reported, never fixed, in this PR.

Classification: Major — a wrong invariant, a false measurement claim, a test
that lands red, and a containment branch that violates the spec's own PR
boundary.

### Nit 1 — "status clean" is imprecise on the house checkout

Spec line 10 says the house checkout measured "status clean." Measured now:
`git status --porcelain` is not empty — three untracked directories under
`docs/reviews/` (`wave-capture-serializer/`, `wave-emergency-voyage/`,
`wave-intown-schema/` — the spec's own directory). Tracked files are clean
(zero non-`??` lines) and HEAD matches `ec62bc0`. Say "tracked files clean;
untracked review docs present" so the next re-measure does not flag drift
that is only the review flow's own output.

### Nit 2 — `client/tools/word_budget_check.py` is not diff-identical across the trees; say so

The spec lists per-file "diff-identical" claims and separately notes
"Files identical between the two trees unless noted" (line 12). Measured:
`word_budget_check.py` DIFFERS — the laptop tree (c77abf5) carries 16 extra
chrome keys (`Settings.mapTitle` ... `Settings.leavebySunLabel`, lines
204-219) that the house tree lacks. The spec's stated fact still holds —
`CHROME_BUDGET = 24` at line 25 on both trees, not raised — but Sources
should note the file divergence so a later reader does not assume file
identity that the diff does not show.

### Nit 3 — "/tmp" is a Linux-only instruction on a spec that also names the Windows box

The fail-first demonstration (line 127) says "copy the checkout to a scratch
directory (`/tmp`)," while the same spec names `D:\projects\TripPlanner` as
the same house checkout on Windows. Phrase it as "a scratch directory outside
the repo (`/tmp` on Linux, `$env:TEMP` on Windows)"; also note the copy may
omit `.git`. Phrasing only; the no-destructive-edit discipline itself is
correct and was verified workable (this review performed the same copy-edit-
run-discard cycle).

## Attack-list compliance (measured, not assumed)

- No `INTOWN_DESCRIPTOR`: grep over `host/pb_hooks/` finds no `INTOWN`
  (case-sensitive); the spec forbids adding one and leaves `descriptors.js`
  untouched (OUT list).
- No `status` column: 022 is untouched by the PR ("no other change to 022");
  `intown_windows` has no status column today.
- No production write: 022/023 stay tree-only per K40; production host and
  `Z:\...\pb` named as untouched; nothing in the spec applies a migration.
- No scope widening beyond the test: PR boundary is one test plus at most one
  verify.ps1 line — except that the preferred test's universal form is itself
  the scope problem, handled as Major 1 above.
- No skipped failing test: done-when condition 1 demands a fail-first test;
  condition 2 is already met by an existing, gated test (verified at
  contract.test.js:141-146 and verify.ps1:421) and is not duplicated.
- No Spark-driven PR opening or GUI: the spec explicitly says the PR "does
  not open itself (no `gh pr create` from a research job)"; nothing launches
  a GUI or drives UI Automation; no adb anywhere.

## Verdict

The spec's diagnosis (the hole), its non-goals, and its two-condition
done-when are measured-true and well-bounded. But its preferred test as
written fails on today's tree because of `packing_plans`, its green
expectation is derived from a test that cannot see indexless rows, and its
risk handling offers a remedy that violates its own boundary. With the test
narrowed to `intown_windows` (or index-claiming rows), the spec is sound and
the drain item closes honestly with one red-then-green test.

MAJORS_REMAIN

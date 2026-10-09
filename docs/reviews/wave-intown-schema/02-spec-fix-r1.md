# Spec Fix R1 — wave-intown-schema

Response to `02-spec-review-r1.md` MAJOR 1, applied in place to `01-spec.md`.
Spec-only change: no product code, no migration, no hook, no pack row, and no
test file was touched in this pass.

## What was amended (01-spec.md, in place)

**MAJOR 1 — the "reverse-direction" test is narrowed to `intown_windows`.**
The spec's original preferred test read as a universal reverse-direction
check: "every row declared in `pack.syncs` is backed by a FULL (non-partial)
unique index over exactly its declared `natural_key`." That invariant is RED on
today's tree, because `packing_plans` is a declared `syncs` row (`natural_key`
`[trip, traveler]`) that carries **no** unique index —
`host/pb_migrations/009_packing_plans.js` declares no `indexes`, and its grain
is enforced by the tool `host/tools/escape-packing.mjs` (`PACKING_PLAN_DUP`,
line 194), not by a schema index. A universal assertion would therefore fail on
`packing_plans`, and the fail-first demonstration could not even attribute its
red to `idx_intown_windows_natural` (the first row it would name is
`packing_plans`). The spec's "fix it in the PR" containment branch was also
incoherent: the only ways out were (a) add a unique index to `packing_plans`
(a migration edit, OUT) or (b) rewrite its pack row (the pack is OUT). And the
green-expectation justification was a non-sequitur: the *forward* twin test
skips index-less rows (`if (!full.length) continue`,
`host/tests/schema/synced_collections_twin.test.js:111`), so it is silent on
`packing_plans` by construction and cannot support a green claim for a
*universal* reverse test.

The fix takes the review's preferred remedy. The new `it` block now asserts
`intown_windows` **only** — that the replayed `022` schema carries the
non-partial `idx_intown_windows_natural` over exactly
`(scope, place_name, country, first_date, last_date)` — and is red when that
index is absent, partial, or when any of the five columns is missing or
reordered. This matches done-when 1 exactly and is green on today's tree. The
universal form is deliberately **not** adopted; the `packing_plans` fact is
recorded in the Risks section (reported, not bundled) rather than turned into
a gate. No index is added to `packing_plans` and its pack row is unchanged.

Concretely, `01-spec.md` now reads:

- **"### The test"**: the preferred home is unchanged, but the blockquote is
  now the `intown_windows`-only assertion (index name plus the five columns,
  red when absent/partial/short/reordered), with the concrete assertion spelled
  out against `specs.get("intown_windows").indexes`, followed by a "Why
  narrowed to `intown_windows`, not 'every declared row'" paragraph that records
  the `packing_plans` fact and why the universal form was rejected.
- **"## Risks"**: the first bullet now states the check is intentionally
  narrowed, re-records the `packing_plans` no-index fact as a deliberate,
  tool-enforced design that is NOT bundled into the PR, and warns against a
  universal "every syncs row has a full unique index" assertion creeping back
  in.

## What was NOT changed this pass

- No index added to `packing_plans`; `009_packing_plans.js` and its pack row
  are untouched (both OUT per the PR boundary).
- No product code, migration, hook, or test-file edits. The amendment is to
  `01-spec.md` only.
- The three NIT findings in the review (house-tree "status clean" wording, the
  `word_budget_check.py` cross-tree divergence, and the `/tmp`-vs-Windows
  scratch-directory phrasing) are out of scope for this major-fix pass and are
  left as-is in `01-spec.md`; they do not block the narrowed test.

## Verification

- `idx_intown_windows_natural ON intown_windows (scope, place_name, country,
  first_date, last_date)` confirmed at `host/pb_migrations/022_intown.js:49`
  (full, non-partial).
- `packing_plans` confirmed index-less: `009_packing_plans.js` has no
  `indexes` option, and `host/tests/schema/synced_collections_twin.test.js`
  skips such rows via `if (!full.length) continue` (line 111).
- `host/pb_hooks/synced_collections_pack.js` `intown_windows` `natural_key` is
  exactly `[scope, place_name, country, first_date, last_date]`.
- The narrowed assertion targets `specs.get("intown_windows").indexes`
  (`derive_fields.js:324` preserves `indexes`), mirroring
  `host/tests/walk/contract.test.js:187-194`.

Status: MAJOR 1 cleared; `01-spec.md` amended in place. No `gh pr create`
performed; nothing applied to `:8091` or `Z:\Dad\Coding\TripPlanner\pb`.

FLEET_DONE

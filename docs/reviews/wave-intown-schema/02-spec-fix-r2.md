# 02 — spec fix r2: the preferred test asserts intown_windows only

Result note for the narrowing of `docs/reviews/wave-intown-schema/01-spec.md`.
Spec-only change; no product code, migrations, hooks, or packs were touched.

## Branch and sha

- Branch: `wave/intown-schema-spec-fix`, cut from `origin/master` at
  `87ed0898` (re-fetched before starting; `git fetch origin` first, since a
  Spark local master can lag).
- Spec commit: `01be80805b996be43639bcf1d73081ae4479658d` — "Narrow 01-spec
  preferred test to intown_windows only" (the only content change; this note
  is committed separately on top so the sha could be recorded here).
- Pushed with `git push -u origin HEAD` to
  `git@github.com:KelbyVP/tripplanner.git`.

## What changed in 01-spec.md

1. **The universal claim is deleted.** The old preferred-test blockquote said
   "every row declared in `pack.syncs` is backed by a FULL (non-partial)
   unique index in the replayed schema over exactly the declared
   `natural_key` columns", with follow-on prose that the test "passes for
   `intown_windows` ... and for every other declared row". That test would be
   red today: `packing_plans` has no unique index to back it.
2. **The preferred test now asserts `intown_windows` only**, as a blockquote:

   > the schema replayed from `022_intown.js` carries a FULL (non-partial)
   > unique index named `idx_intown_windows_natural` on `intown_windows` over
   > exactly `(scope, place_name, country, first_date, last_date)`. The test
   > is red when that index is absent, partial, or the five columns are
   > missing or reordered.

   The framing sentence now calls it "the missing pin behind the pack's
   `intown_windows` basis sentence" and states explicitly that no other
   `pack.syncs` row is asserted and index-less rows are out of scope. The
   rest of the section (assert by name and column list through the replayed
   SQL, `host/tests/walk/contract.test.js:187-194` as the model, the
   `specs.get("intown_windows").indexes` alternative, the fail-first
   scratch-copy demonstration, the fallback-home rules) is unchanged.
3. **The Risks bullet about the reverse-direction check is replaced** with the
   honest state: `packing_plans` is index-less on purpose —
   `host/pb_migrations/009_packing_plans.js` defines the collection with no
   indexes at all, and the one-plan-per-traveler grain is enforced by
   `host/tools/escape-packing.mjs` instead (`PACKING_PLAN_DUP`) — and
   `packing_plans` is not part of this PR: the test asserts nothing about it
   and no index is added there.

## Facts re-measured on origin/master `87ed0898` before editing

- `git show origin/master:host/pb_migrations/022_intown.js` line 49:
  `"CREATE UNIQUE INDEX idx_intown_windows_natural ON intown_windows (scope,
  place_name, country, first_date, last_date)"` — a full (non-partial) index
  over exactly the five columns.
- `git show origin/master:host/pb_migrations/009_packing_plans.js`: the
  `define(...)` call passes no index columns; there is no `CREATE INDEX` and
  no unique constraint anywhere in the migration.
- `git show origin/master:host/tools/escape-packing.mjs` line 192-196: the
  grain collision guard sets `err.code = "PACKING_PLAN_DUP"` — that error is
  the packing_plans grain, not any database index.

## Proof the phrase is gone

On the committed spec (branch `wave/intown-schema-spec-fix`):

```
$ grep -n "every row declared in" docs/reviews/wave-intown-schema/01-spec.md
(no matches; exit 1)
```

Also checked and absent: "every other declared row", "every declared pack
row", "reverse-direction".

## Constraints honored

No merge, no push to master, no `gh pr create`, no migration applied, no
write to `:8091` or `Z:\Dad\Coding\TripPlanner\pb`, no `git restore` /
`git clean` / `git reset --hard` / `git stash` / path checkout, no GUI
launched. Only the spec (commit `01be8080`) and this note were committed.

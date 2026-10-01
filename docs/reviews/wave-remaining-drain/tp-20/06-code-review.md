# Code Review — TP-20

This report reviews the TP-20 implementation against `05-implement.md` and the feature branch diff. It covers correctness, adherence to the documented plan, test coverage, and risks; findings are filled in below as the diff is examined.

## Verdict

**APPROVED — the stop was correct and the doc is accurate.** TP-20 was correctly halted at the review gate: `02-spec-review-r1.md` returned **NOT execute-ready** with two blockers, per the rule that majors in review stop implementation. The implement doc's factual claims were re-verified against the working tree line-by-line and every one holds. No TP-20 code exists on the branch, exactly as documented.

## What was reviewed

- `05-implement.md` (the artifact under review) and its inputs: `01-spec.md`, `02-spec-review-r1.md`.
- The branch `tp-2-emergency-sheet` (`git log`, `git status`, targeted file reads).
- `host/pb_migrations/022_intown.js`, `host/pb_hooks/pipeline/contract.js`, `host/pb_hooks/pipeline/load.js`, `host/pb_hooks/pipeline/enqueue.js`, `host/pb_hooks/pipeline/coalesce.js`, `host/pb_hooks/collection_rules.js` (`define`), `host/pb_hooks/pipeline/descriptors.js`, `host/tests/pipeline/contract.test.js`, `host/tests/schema/` listing.

## Verification of the implement doc's claims

**1. "Blocker 2 confirmed" — verified.** `022_intown.js:49` defines
`CREATE UNIQUE INDEX idx_intown_windows_natural ... (scope, place_name, country, first_date, last_date)`. The spec's Done-when 2 requires the schema test to assert a `(trip, place_name, country, first_date, last_date)` natural key. That index does not exist on the collection; the test would assert a phantom. The implement doc is right and the spec review's blocker stands.

**2. "Blocker 1 is partially inaccurate but still blocking" — verified, including the correction.** The spec review's Blocker 1 opens with "`intown_windows` (022:40-51) has **no `trip` field** and no `status` field." The implement doc corrects the first half: `022_intown.js:41` does define `trip` (`{ type: "text", name: "trip", required: false, max: 64 }`). The correction is right. The second half is what actually blocks, and it is confirmed at three layers of the engine:

- `022_intown.js:40-51` defines `intown_windows` with only `scope` + `created_by` (added by `define`, `collection_rules.js:325-330`), `trip`, `place_name`, `country`, `first_date`, `last_date`, `day_ids`, and autodate fields. **There is no `status` column.**
- `contract.js:151-152`: `restamp-and-supersede` with an empty `lastGoodStatuses` fails `assertDescriptor` ("restamp-and-supersede needs lastGoodStatuses") — so the descriptor must name statuses.
- Those statuses are consumed as a `status` field filter: `load.js:88-91` builds `status = '...'` filter clauses and `load.js:109` reads `resolve.fieldValue(record, "status")`; `coalesce.js:84` matches rows via `findByStatus(list, c, lastGoodStatuses)`. On a collection with no `status` field, `liveStatuses`/`lastGoodStatuses` have nothing to point at. The spec review's claim "those statuses must be fields on the derived collection" is confirmed by how `load.js` and `coalesce.js` consume them.

The implement doc's remaining sentence — "`assertDescriptor` rejects `requiredValues` naming a field absent from `requires.subject`" — is confirmed as a real check (`contract.js:157`, `assertSubset(d, d.requiredValues, d.requires.subject, ...)`), with one precision note below.

**3. "Not implemented" list — verified.**

- `grep INTOWN host/pb_hooks/pipeline/descriptors.js` → no matches. The file still exports only ARTWORK/CAPTION/WALK.
- `host/tests/schema/` contains 14 files, none named `intown_schema.test.js` (and no intown-named schema test anywhere else in `host/tests/`).
- No TP-20 commits: `git log` shows only prior brief-20 work (PRs 1-9, `022_intown.js` creation) and unrelated TP-1/TP-2 work. No PR Plan row, no migration apply, no `:8091` contact.

## Findings

**Minor 1 — Blocker 1 phrasing could be tighter (doc-only, does not change the verdict).** `05-implement.md` presents two reasons the descriptor can't pass: no `status` field for `lastGoodStatuses`, and `assertDescriptor` rejecting `requiredValues` not in `requires.subject`. The second reason is conditional, not absolute: if the implementer put `trip` in `requires.subject`, `contract.js:157` passes (requiredValues ⊆ subject) *and* the schema check passes (because `trip` *does* exist on the collection, at `022:41`). The unconditional blocker is the missing `status` column alone — every path through the spec dies there. The doc's conclusion ("the spec as written cannot pass the gate") is correct either way; only the enumeration of reasons is slightly over-broad.

**Minor 2 — uncommitted out-of-band edit to `022_intown.js` in the working tree.** `git diff HEAD -- host/pb_migrations/022_intown.js` shows a one-line change: `country` field type `"country"` → `"text"` (line 43). TP-20 neither caused nor documented this. It is a plausible fix (`country` is not a standard PocketBase field type) and it does not alter either blocker (the index and the missing `status` column are unchanged), but it is unattributed drift in a migration TP-20's spec depends on. It should be committed under its own message or reverted, not left riding along with the emergency-sheet work.

## Conclusion

The gate did its job and the implement doc reports it faithfully: two blockers, verified against `022:41/49/40-51`, `contract.js:151-157`, and the `status`-field plumbing in `load.js`/`coalesce.js`. Stopping without writing `INTOWN_DESCRIPTOR` or `intown_schema.test.js` was the instructed and correct behavior — implementing against the current spec would have produced a descriptor that fails `assertDescriptor` at boot and a test asserting a non-existent index. TP-20 should return to spec revision per `02-spec-review-r1.md`'s three recommended changes (resolve trip/status, fix the natural key to `(scope, place_name, country, first_date, last_date)`, add explicit ENQUEUE/ALL + `assertAgainstSchema` deliverables), and the uncommitted `country`→`text` edit to `022_intown.js` should be resolved separately before any spec round 2.

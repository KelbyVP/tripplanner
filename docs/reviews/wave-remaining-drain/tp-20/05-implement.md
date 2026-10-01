# TP-20 Implementation — BLOCKED (not executed)

**Status:** NOT IMPLEMENTED — stopped at review gate.

**Gate:** `02-spec-review-r1.md` verdict is **NOT execute-ready** with **two
blockers**. Per job instructions, majors in review stop implementation; no TDD
PR Plan row is produced and nothing is implemented.

## Verified findings

- **Blocker 2 confirmed.** `022_intown.js:49` defines the unique index as
  `(scope, place_name, country, first_date, last_date)` — a leading `scope`, no
  `trip`. Done-when 2's `(trip, place_name, country, first_date, last_date)`
  cannot exist on the collection; the schema test would assert a non-existent
  index.
- **Blocker 1 is partially inaccurate in the review but still blocking.** The
  review says `intown_windows` has "no `trip` field"; the migration *does* define
  `trip` (022:41). However it has no `status` column (022:40-51 carries only
  `scope`, `trip`, `place_name`, `country`, `first_date`, `last_date`,
  `day_ids`), so `restamp-and-supersede` with a non-empty `lastGoodStatuses`
  (per contract.js) has no status field to point at, and `assertDescriptor`
  rejects `requiredValues` naming a field absent from `requires.subject`. The
  spec as written cannot pass the gate.

## Not implemented (per instructions)

- No `INTOWN_DESCRIPTOR` added to `descriptors.js`.
- No `host/tests/schema/intown_schema.test.js`.
- No PR Plan row, no code changes, no migration apply, no `:8091` contact.

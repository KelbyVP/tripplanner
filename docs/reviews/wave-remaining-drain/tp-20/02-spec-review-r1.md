# TP-20 Spec Review R1

## Verdict

TP-20 is **NOT execute-ready** in its current form. The scope is correctly
identified (PR4 is the only genuinely-incomplete, non-Kelby-blocked row), the
two deliverables are concrete, and the non-goals are right. But the descriptor
spec contradicts the target schema: `INTOWN_DESCRIPTOR` as specified cannot pass
the contract it will be validated against, and the "natural key" the schema test
is told to assert is not the natural key that the migration actually defines.
Two blockers, two gaps.

## Blocker 1 — the descriptor contradicts the intown_windows schema

The spec (Done-when 1) requires `INTOWN_DESCRIPTOR` with `requiredValues`
`["trip","place_name","country","first_date","last_date"]`, catalog table
`INTOWN_OF`, coalesce `restamp-and-supersede`, and `live`/`lastGoodStatuses`
"per the window subject".

None of this matches what `022_intown.js` defines, and contract.js enforces the
contradiction at boot:

- `intown_windows` (022:40-51) has **no `trip` field and no `status` field**. It
  carries `scope`, `place_name`, `country`, `first_date`, `last_date`,
  `day_ids`. `assertAgainstSchema` will refuse a descriptor whose
  `requires.subject` names `trip`, and `assertDescriptor` (contract.test.js:258)
  already refuses `requiredValues` that name a field not in `requires.subject`
  (contract.js:246) — so the implementer literally cannot satisfy this spec and
  pass the gate.
- `restamp-and-supersede` requires a non-empty `lastGoodStatuses`
  (contract.test.js:206-221, contract.js) and those statuses must be fields on
  the derived collection. There is no status column on `intown_windows`, so the
  descriptor's `liveStatuses`/`lastGoodStatuses` have nothing to point at.

The descriptor slot values the spec fixes (`requiredValues`, `catalogTable`,
`coalescePolicy`, `statuses`, `logTag`) assume an asset/subject pair the PR4
code never builds. If PR4 really needs `INTOWN_DESCRIPTOR`, the schema the
descriptor reads from must be stated, and every slot the engine actually checks
must be enumerated — not a partial list. As written, a later implementer either
touches `022` (out of scope) or ships a descriptor that fails `assertDescriptor`.

## Blocker 2 — the "natural key" the schema test must assert is wrong

Done-when 2 requires the test cover "(trip, place_name, country, first_date,
last_date) natural key on intown_windows". `022:49` defines the unique index as
`(scope, place_name, country, first_date, last_date)` — **no `trip`, and a
leading `scope`**. The spec's key cannot exist on the collection. Same root
cause as Blocker 1, but it means the schema test would be written against an
index that is not in the migration.

## Gap 1 — no assertion that ENQUEUE carries the descriptor

Done-when 1 says "`ALL`/`ENQUEUE` include it", but neither deliverable is a
test asserting membership. The existing contract test hard-codes
`descriptors.ENQUEUE` to three entries (contract.test.js:141-145), so the
spec offers no check that a PR4 implementer does not forget to add it to
`ENQUEUE` — which would silently leave the row incomplete exactly the way the
spec describes the current state. The schema test should assert
`ENQUEUE` membership directly, not rely on it.

## Gap 2 — no assertAgainstSchema test for INTOWN

Done-when 2 only requires field/`requiredValues` checks. The contract that
`contract.assertAgainstSchema` enforces (and the whole point of the file per its
header comment) is that a descriptor passes against the live collections. The
spec should require the schema test (or an extended contract test) to assert
`contract.assertAgainstSchema(INTOWN_DESCRIPTOR, ...)` passes — that is the
missing guard that would have caught Blocker 1 at spec time.

## What is sound

- PR4 selection is correct and the "eight of nine complete" framing matches the
  `descriptors.js`/schema listing.
- K40 tree-only, no `:8091` contact, and no `pb_migrations` apply are correctly
  scoped out.
- Non-goals are appropriately tight (client/QML/kit untouched).

## Recommended revisions to `01-spec.md` before implementation

1. Resolve the trip/status contradiction: state what `intown_windows` actually
   carries and either (a) drop `trip` from `requiredValues` and `lastGood`
   from the coalesce — matching the window subject as it really is — or (b)
   reconcile the descriptor's `requires.subject`/`requires.asset` with a schema
   that has them. Do not ask for `restamp-and-supersede` with `lastGoodStatuses`
   when the collection has no status column.
2. Fix the natural-key line to `(scope, place_name, country, first_date,
   last_date)`.
3. Add an explicit deliverable test that `ENQUEUE` and `ALL` include the intown
   descriptor and that `assertAgainstSchema(INTOWN_DESCRIPTOR, ...)` passes.

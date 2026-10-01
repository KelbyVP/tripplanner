# TP-20 — In Town remaining PR Plan gap (PR4 descriptor + schema test)

**Status:** SPEC — execute-ready, no implementation in this job.

**Branch:** `brief-20/pr4-windows-schema-pack` (clean off `master`).

**GitHub title:** `brief-20/in-town TP-20 - INTOWN_DESCRIPTOR and schema test`

**Wave stage 1 gate:** `npm test -- prefix=intown` in `host/`.

---

## What is already on master vs unbuilt

The nine In Town PR Plan rows in `docs/in-town-prs.md` were landed on master by
`5db6dc10` ("implement PRs 1-9") plus three adversarial-review fix commits
(`cd58575a`, `2ea619e3`, `b41449e9`). Measuring the tree against the PR Plan
finds eight rows effectively complete and **one row — PR4 — incomplete**.

PR4 ("windows schema and pack") is the only row with genuinely missing code that
is **not Kelby-blocked**. Its migration (`host/pb_migrations/022_intown.js`,
tree-only per K40), pack (`host/pb_hooks/intown_pack.js`), window rebuild
(`intown_lib.js`, `catalog.js`, `dispatch/after_write.js`, `after_write_lib.js`),
and `client/ITripRepository.h::inTownWindows()` are all present. What is missing
from PR4 is exactly two artifacts:

1. **`INTOWN_DESCRIPTOR`** in `host/pb_hooks/pipeline/descriptors.js` (K12) — the
   file today exports only ARTWORK/CAPTION/WALK (verified: no intown reference
   anywhere in `host/`). PR4's plan row and K12 both require an entry with
   `requiredValues: ["trip", "place_name", "country", "first_date", "last_date"]`
   and catalog table `INTOWN_OF`, coalesce `restamp-and-supersede`, subject
   `intown_windows`. Its absence is a host boot/validation gap: `assertDescriptor`
   over `ALL` never checks the intown shape because no descriptor exists.
2. **`host/tests/schema/intown_schema.test.js`** — no schema test for the new
   collections exists (`host/tests/schema/` has 14 files, none intown). PR4's
   plan names this exact file.

These are pure JS code/tests, no store, no vendor, no Windows gate — not blocked
by Kelby. The only Kelby-gated piece is applying `022` to the `:8091` store,
which K40 keeps tree-only and is explicitly **out** of scope here.

The runners-up (PR9 Today-chip, PR5 InTownCard.qml component) are either
feature-blocked or structural deviations, not missing rows.

---

## Scope (this job = spec only)

Write an execute-ready spec for completing **PR4** so a later job can implement
it test-first. Deliverable is this file plus nothing else.

## Done-when

- [ ] `host/pb_hooks/pipeline/descriptors.js` exports `INTOWN_DESCRIPTOR`, and
      `ALL`/`ENQUEUE` include it, with `requiredValues`
      `["trip","place_name","country","first_date","last_date"]`, catalog table
      `INTOWN_OF`, coalesce `restamp-and-supersede`, live/`lastGoodStatuses` per
      the window subject, and `logTag: "intown"`.
- [ ] `host/tests/schema/intown_schema.test.js` exists and covers: the six new
      collections' fields and scope; the `(window, created_by)` unique index on
      `intown_votes`; the `(trip, place_name, country, first_date, last_date)`
      natural key on `intown_windows`; and that the descriptor's `requiredValues`
      match K12.
- [ ] `npm test -- prefix=intown` passes in `host/` (and the existing descriptor
      contract test still passes).
- [ ] No `host/pb_migrations/` apply, no `:8091` contact, `022` remains
      tree-only.

## Files (concrete)

- `[MODIFY] host/pb_hooks/pipeline/descriptors.js`
- `[NEW] host/tests/schema/intown_schema.test.js`

## Non-goals

- Applying `022_intown.js` to `:8091` (K40 — Kelby schedules the window).
- PR5 vote/transport or the `InTownCard.qml` component.
- PR9 Today "In town" chip, look-lock behavior, or skin verification.
- Any client change, any `kit/` change, any QML change.
- Provider work (`spacexai.mjs` already exists).

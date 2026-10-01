# TP-4 Review: Sync pull GET for the synced set

Adversarial review of branch `tp-4-sync-pull` (tip `672b22de`, parent `b41449e9`
= local master tip), against `docs/reviews/tp-4-finish.md`. Scope per the brief:
access rules on the new `GET /api/tp/sync/pull`, scope isolation, and whether a
second access model slipped in. I re-ran the gates on a clean worktree of the
branch; findings below are what I could measure on this box, plus what I could
only read.

**Verdict: PASS.** The access model is sound and there is no second access
model. The read gate is the *same* machine as the write gate pointed at a
different rule column, scope isolation is per-row and fail-closed, and the
twinned-set shape is held to the pack. No new JS failures against a pristine
master baseline, and the C++ route-pull test builds and passes 17/17. Three
minor findings and two forward-looking notes below; none block.

## What I verified (measured, not assumed)

- Clean worktree at the branch tip. `node` 22.14.0 (`/tmp/opencode/node/...`);
  full `host/tests` via `node --test` and the four named suites on the branch:
  - `sync_lib.test.js` 46 pass / 0 fail
  - `routes_lib.test.js` 48 pass / 0 fail
  - `schema/hook_entry_shape.test.js` 7/0 (route registered **and** named in the
    contract, both directions — so §7.5 and `routes.pb.js` cannot drift)
  - `schema/stored_json.test.js` 9/0
- Full JS suite, branch: **2656 pass / 130 fail / 0 cancelled**. Same run on
  pristine master `b41449e9`: **2643 pass / 130 fail / 0 cancelled**. The failing
  *names* are byte-identical between the two runs (only the test line-numbers
  shift because the branch adds 13 tests). **No new JS regression.** The 130
  fails are the pre-existing set: the `020`/`taste_profiles` migration-replay
  defect (reproduced identically on pristine master), the live-PB suites that
  need a running `:8091`, and Windows-only `verify.ps1`/PowerShell gates.
- C++: `tst_sync_pull_channel` builds and passes **17/17** (10 pre-existing pack
  cases + 7 new route-pull cases). `tst_sync_push_channel`, `tst_sync_chip`,
  `tst_sync_queue_wiring` also pass. The 17/17 the finish report claims is real.
- `synced_collections_twin.test.js` is red on the branch **and** on pristine
  master with the identical `020: TEMPLATE_OF names taste_profiles, which does
  not exist` — pre-existing, not introduced here.
- Scope guards held: no QML touched, no migrations touched, no
  `PortEmergency*` / `PortsScreen` / `TodayScreen`, no live `:8091` writes
  (the route only reads; the tests run against an in-memory fake app). No
  TP-19 `verify-ui` / `verify.ps1` / publish-ticket file is touched.

## Access rules on the pull route — this is the part that matters

The prompt flags this as the thing to look at hardest, so I checked it hardest.

The pull gate is **not** a second access model. `routes_lib.mayPull` calls
`sync_lib.pullConjuncts(TEMPLATE_OF[collection])`, and `pullConjuncts` reads
`RULES[template].listRule` and hands it to the **same** `ruleConjuncts` parser
and **same** `ruleAtoms` atom table that `pushConjuncts` (update/delete) uses,
evaluated by the **same** `satisfiedBy` against the **same** `callerFacts`. The
read gate and the write gate are two views of one table (`collection_rules.RULES`),
parsing the rule string rather than restating it. That is exactly what
"no second access model" means, and it holds:

- A read answers to the **list** rule; a write answers to the **update/delete**
  rule. That is the correct split, and it is why the finish doc's rename from
  `pushableCollections` → `syncedCollections` and `pushAtoms` → `ruleAtoms` is
  right: the shared helpers are no longer write-shaped.
- No allow-list is hardcoded in the route; `getSyncPull` iterates
  `syncedCollections()` (the pack), so adding/removing a synced collection
  moves the gate with the pack — the twin test holds that in both directions.
- **Fail-closed everywhere it should be**: `pullConjuncts` returns `null` for a
  template with no `listRule` (T5) or a name `TEMPLATE_OF` does not name;
  `mayPull` maps `null` → refuse; an anonymous or superuser caller is refused
  before any row is read (`callerId` returns `""` for both); a row whose scope
  cannot be read yields an empty standing from `callerFacts`, which no list rule
  satisfies, so the row is **omitted**, not errored.

Scope isolation is per-row and correct: `pullCollection` re-derives the scope
from *that row's* `scope` field and re-checks against the caller for every row,
rather than trusting the collection-level template alone. The
`gates every row on its own template, not on membership` test is the one that
matters — a plain scope **member** reads the T1 plan and the T3 backup target
(`listRule = AUTH && SM`) but is denied the T4 `push_tokens` row whose
`listRule` is `AUTH && created_by = caller`. Membership alone would have leaked
a teammate's push token; the template decides instead. Confirmed by the test
and by reading the RULES table: T1/T2/T3 list on membership, T4 on authorship,
T6 on `members && (participants || owners)`, T5 refuses.

## Findings

**Minor (latent, hand off to 4.7): the pull is capped at 500 rows per
collection with no truncation signal.** `pullCollection` calls
`app.findRecordsByFilter(collection, "", "", 500, 0, {})` and the wire answer
carries no `total`/`has_more`. A pull is the *complete* synced set by contract,
and step 4.7's apply will presumably treat "row the client knows but the pull
did not send" as a delete. If any synced collection ever passes 500 readable
rows for one caller, the client silently deletes local rows it never received.
All three synced collections are low-cardinality today (packing_plans ≈ one per
trip×traveler, push_tokens ≈ one per device, backup_targets one per scope), so
this is not reachable in practice now — but it is a silent data-loss path the
moment 4.7 lands an apply that diffs. Recommend 4.7 either assert
`rows.length < 500` and refuse, or carry a `has_more` flag the applier refuses
to apply on. Not a blocker for this PR: the apply half does not exist yet and
the finish doc already names the 500 bound as deliberate.

**Nit: `pullRow` re-resolves the collection per row.** Inside the per-row loop,
`pullRow` calls `packLib.collectionFieldNames(app.findCollectionByNameOrId(collection))`
for every row; the collection object is constant across the loop. Hoist the
field-name list to `pullCollection` and pass it in. Negligible at these row
counts, but it is a per-row registry lookup that the loop's own structure says
should be free.

**Nit (doc): the finish doc names commit `db60769f`; the branch tip is
`672b22de`.** `db60769f` is the amended-earlier sibling of the tip (same message,
same parent `b41449e9`; the two differ only in the review doc itself). The code
I reviewed and that the tests exercise is `672b22de`. Fix the hash in
`tp-4-finish.md` so the pointer is stable.

**Nit: `SyncPullChannel::m_inFlight` is a near-no-op on the pack side.**
`pull()` sets `m_inFlight = true`, calls `ensurePack()` (a non-blocking dispatch),
and immediately sets it `false`; a re-entrant `pull()` never observes it true.
The real de-dup is `m_routeInFlight` plus `m_channel->packInFlight()` (the
`inFlightSkip` test exercises the route half). It is harmless, but the flag
misleads — either drop it or note that it exists only for a future synchronous
pack fetch.

**Observation (not a defect): the wire row is a full-field projection.**
`pullRow` projects every declared field via `collectionFieldNames`, so on a
live collection `values` includes system fields (`id`, `created`, `updated`) and
the `scope` / `created_by` / `traveler` relations. That is correct and intended
— the client needs `scope`, `created_by` and `rev` to diff and to satisfy its
own gate — and the row already cleared its own template gate, so no cross-scope
leak. Just flagging that `values` is a deliberate full projection, not a minimal
subset, so a future reader is not surprised that `push_tokens` rows carry the
token string (which is safe only because T4's `created_by` gate is what let the
row through in the first place).

**Forward note for 4.7:** `pullRow` emits `rev: record.get("rev")`. Every synced
collection gets `rev` from migration 020, so new rows are fine, but a row that
predates 020 (or any null `rev`) serialises as a missing/null rev. The applier
4.7 must treat a null/absent `rev` as "first observation, adopt", not as a merge
base — the C++ `pulledRows` happily stores it as-is today.

## What I did NOT verify (environment limits, same as the finish doc)

- No live `:8091` round-trip: `pocketbase.exe` / the Windows gates are absent and
  `git push`/`gh` are unreachable here. The route shape is proven by the fake-app
  JS suites and the scripted-transport C++ test, not by a real PocketBase. The
  JSVM `findRecordsByFilter(collection, "", "", 500, 0, {})` call uses the same
  positional convention as the pre-existing, working `getReference` and
  `intown_lib` calls, so it inherits their argument ordering; I could not
  execute it against a live server to confirm the limit/offset semantics.
- `verify.ps1` (99% line / 94% branch) and `verify-ui.ps1` are Windows-only and
  did not run. Coverage outlook is fine on inspection: every new JS branch has a
  case (both `pullConjuncts` refusals, every-template `mayPull`, unreadable
  scope, empty collection, anonymous + superuser, wire shape) and every new C++
  branch is exercised (no token, no url, in-flight skip, non-200, junk 200,
  malformed line, hook, wire order). The Windows gate remains for Kelby.

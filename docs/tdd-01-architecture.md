# TDD 01 - Architecture consolidation

**Status:** draft for Kelby's decision. D6, D11, and D12 are ruled as of 2026-08-15.
**Author:** BLUE session, 2026-08-14. Last amended 2026-08-16, Docs DI (close the four Phase P document defects).
**Adversarial review:** three appendices, all dated 2026-08-15. Cursor / Grok 4.6 High, Grok 4.6
High, and Claude Opus 5. This session adjudicated all three.
**Supersedes:** three rulings. Build brief 06 A01, the no-network clause
(`docs/build-brief-06-ui-appearance.md:17-19`), because Plane 4 gives the client a store and a
sync engine. product-spec §17.3 (`docs/product-spec.md:1340-1341`), which defers the shared
library extraction, because §6.6 extracts six libraries now. Design brief 06b K2
(`docs/design-brief-06b-artwork-channel.md:118`), the client as primary requester, because §6.3
keeps generation on the server.
**Governs:** `pb/pb_hooks/`, `pb/pb_migrations/`, `tools/`, `tests/`, `client/`
**Touches:** `D:\Projects\Diet` (KVP Health Tracker), for the shared libraries in §6.6 only

---

## 1. Why this document exists

Kelby asked for the ideal architecture, derived from first principles, and for the plan that
takes the code there. This document gives both. It does not defend the current design.

The ship sails **2026-09-26**. Every phase in §8 lands before that date, per decision D15. Write
absolute dates in this document, never an interval from today. An interval ages every day the
document sits unread; a date does not.

---

## 2. Method

Six surveyors read the whole repository in parallel: hooks, tools, schema and access control,
the Qt client, the briefs and PR history, and the test suite. A seventh surveyed
`D:\Projects\Diet` for shared-library overlap. Each returned file and line evidence.

BLUE read the product specification and the app specification directly. BLUE ran the server
gate. BLUE verified every load-bearing claim personally: the available PocketBase hook
families against the installed binary, the `tasks.status` defect, the `loadLiveRows`
fail-open path, and the `crc32` derivation of the generated migration id. One surveyor claim
was wrong. Gap C10 corrects it.

The gate passed on 2026-08-14:

```
PASS  migrations 12/12  collections 33/33 ruled  assertions 988/988  coverage line 99.64 branch 95.45
```

**That line no longer holds.** BLUE re-ran both gates on 2026-08-15 and both are red. §10 carries
the failures as a risk row, and change row W records that the 99.64 figure was measured over an
allowlist rather than over the tree.

The repository is **four days old**. The first commit is 2026-08-11. There are 54 commits and
about 25,000 lines of production code. Consolidation is cheap now. It gets dearer every week.

**A second wave followed.** Six more investigators read the gaps this document left open: the
client data layer, conflict handling, the media path, the unbuilt product areas, the four
shipped subsystems, production rollback safety, and the two form factors. They returned file
and line evidence in the same form. Their findings are folded into every section below. §12
records what changed.

---

## 3. Verdict

**The declarative layers are good. The imperative layers grew by copying.**

The system expresses these parts as data, and they are well designed. Keep them: migrations
as the only schema, the `RULES` templates T1-T5, the `catalog.js` dispatch tables, and the
versioned pack twins. These are genuine strengths and the plan below extends them.

Every serious problem sits in code that came from a copy of the last feature:

1. **Enforcement sits on the wrong hook.** Scope stamping, scope immutability, and the
   after-write checks run in `*Request` hooks. `app.save()` inside the JSVM skips those hooks.
   The system writes through `app.save()` on four known paths. On those paths the access spine
   does not run at all.
2. **Each new subject type is a new pair of files, not a new table row.** Build brief 08 §4.5
   says a new subject type "is a table entry plus a style key. Never a new branch and never a
   new collection." Practice broke that rule three times.
3. **The client has no data layer.** The product specification §13.1 says the local database is
   the source of truth. The app specification §1.3 says "the local database answers, always."
   There is no local database, no sync, and no repository seam.

A fourth finding is about what the architecture must carry rather than how it is built. It
appears in §9.

---

## 4. The six invariants

These are the rules the architecture must satisfy. Everything in §6 follows from them.

| # | Invariant | Source |
|---|---|---|
| **I1** | Every **scoped** row belongs to exactly one scope. The row's rule template decides visibility, and no template widens past scope membership. Enforcement does not depend on the write path. | product-spec §2.3, §14.7 |
| **I2** | The local database on the device is the source of truth. The interface never waits on a network. | product-spec §13.1, app-spec §1.3 |
| **I3** | A new subject type is a table row. A new media type is a table row. A new asset type is one descriptor module against a fixed contract. A new collection is a `define()` row plus a rule template, and that much is code. | build-brief-08 §4.5, catalog.js:13-16 |
| **I4** | Business rules live in pure functions. I/O lives at the edge. | CLAUDE.md, build-brief-02 §4.1 |
| **I5** | Anything that can fail fails loudly. No path fails open. | CLAUDE.md, product-spec §2.3 |
| **I6** | No derived artifact crosses a scope boundary. Every export, bundle, album, and backup names exactly one scope. An unclassified collection is never exported. | product-spec §7.7, §14.6 |

I1, I5, and I6 are security invariants. product-spec §14.7 calls a wrong rule "the single
highest-risk implementation detail in the project."

**I6 reads by flow direction (D20).** A person attribute, such as a face signature, may cross a
scope boundary. A scope-derived artifact may not. The face signature is computed only from a
person's enrollment photos, so nothing from any scope ever enters it, and a person who holds the
signature learns nothing about which photos exist in a scope they cannot open.

**I1 states a ceiling, not an equality.** Scope membership is the widest any template may reach.
Three templates sit below it. T2 narrows write to the author, T3 narrows write to an owner, and
T4 keys list and view on `created_by` alone (`pb/pb_hooks/collection_rules.js:37-43`). §6.4.14
adds T7, which narrows the same way on `user`.

**T5 reference data is the one exception to the first sentence.** A T5 row carries no scope, and every
T5 rule is null (`pb/pb_hooks/collection_rules.js:44-50`). Plane 3b depends on that exception,
per §6.3b. A collection that carries a scope obeys the first sentence without exception.

**I5 names a failure channel per context.** "Loudly" is not a mood word, and a path that catches,
logs, and continues never satisfies it. A hook throws. A tool exits nonzero. A client path
surfaces a message the traveler can read. `pb/pb_hooks/reminders_deliver.pb.js:32-34` is the
counter-example already in this document: it catches the error, writes one `console.log` line, and
calls `e.next()`.

**I6 covers what I1 does not.** I1 governs rows. Nothing governed artifacts. A tool that
authenticates as `_superusers` reads every row, so an export obeys no API rule. product-spec
§7.7 promises the private pack is never exportable, and §14.6 requires a per-scope backup
destination, credential, and key. Neither promise is expressible in the rule templates,
because the templates govern the REST API only. I6 states the missing rule and §6.8 names the
chokepoint that enforces it.

**I3 binds the client too.** The invariant is not a server rule. One hand-written channel class
per subject is the same defect as one hook library per subject. Four more such classes are
queued: `DayIdentityChannel`, `OccasionChannel`, `GroupChannel`, and `MemoriesChannel`. The
target is one `AssetChannel(descriptor)`, per §6.4. A new client subject type is a descriptor,
never a new class.

### 4.1 The design principle - design against accidents, not adversaries

**Kelby settled this on 2026-08-15.** TripPlanner is a private app for four named people. It has
no public sign-up, no anonymous reader, and no untrusted operator.

A control that stops one traveler from seeing another traveler's private data by mistake earns
its place. product-spec §7.7 and §14.7 treat the cost of one such mistake as permanent, because
a person cannot unsee a private row. A control that defends against someone who has already
compromised a machine Kelby controls does not earn its place. That attacker owns the credential,
the key, and the binary already. Weigh every proposed control against that line, and state which
side it falls on.

Two live examples calibrate the line:

- The update-signing model was cut to four layers on 2026-08-15, per decision D10 in §12. A
  manifest signature defends only against a compromised GitHub account, and that same account
  replaces the shipped public key. The control bought nothing and cost a key to store, back up,
  and rotate.
- Invariant I6 was kept, and it is the same kind of cost-benefit call read the other way. It
  stops a private scope from reaching an album, an export, or another person's backup. Every one
  of those failures is an accident with a permanent result.

**This principle does not weaken I1, I5, or I6.** Scope isolation stays. Fail-closed stays. No
derived artifact crosses a scope boundary. All three prevent accidents, which is precisely what
this architecture must prevent. The principle removes work aimed at an attacker; it removes no
work aimed at a mistake.

---

## 5. How the current architecture measures against the invariants

### I1 - broken

PocketBase 0.39.5 offers three families of record hook. The repository registers only two:

| Hook family | Fires for a client request | Fires for `app.save()` | Registered here |
|---|---|---|---|
| `onRecord*Request` | yes | **no** | 9 |
| `onRecord*` (model) | yes | yes | **2** |
| `onRecordAfter*Success` | yes | yes | 12 |

BLUE counted every registration under `pb/pb_hooks/` on 2026-08-15. An earlier draft of this
table read 10, 0, and 12. The two model hooks are `reminders_deliver.pb.js:25` and `:38`. One
subsystem owns both, and no other file registers a model hook.

Scope stamping, the immutability check, and `runAfterWriteChecks` all live in
`denorm.pb.js` on the `*Request` hooks. The after-success hooks fire for an internal write as
well. So the side effects run for `app.save()` while the validation that should precede them
does not.

The code documents its own bypass and hand-stamps around it:

- `pb/pb_hooks/days_artwork_lib.js:159` - comment reads "app.save skips onRecordCreateRequest"
- `pb/pb_hooks/occasions_artwork_lib.js:174-187`
- `pb/pb_hooks/days_caption_lib.js:262-265`
- `pb/pb_hooks/reminders_eval_lib.js:198-204`

A hand-stamp is a copy of a rule. Four copies of a security rule is four chances to differ.

**The client copies access rules too, and it copied the wrong one.** Design brief 17 K25 gates
the pack checklist on scope **membership**. Template T1's `updateRule` is
`scope.editors.id ?= @request.auth.id` at `pb/pb_hooks/collection_rules.js:16-22`, which
requires **editors**. A wardrobe member who is not an editor passes the client gate, sees the
checklist, and taps. The server returns 403. The brief's `pendingPatches` then silently reverts
the row. The reference fixture hides this, because members and editors are the same people on
Scope B (`tests/fixtures/reference-trip.js:98-104`).

The rule this implies: a client-side permission check is a user-interface affordance and never a
security claim. The server decides. A 403 must surface a visible message, per I5. This rule
binds every screen and every gate in this document.

**This produced a live defect, and the repair moved the derivation.** `tasks.status` now
derives on the two model hooks at `reminders_deliver.pb.js:25-49`. One copy of the rule covers
the client request and the reminder engine. The engine writes tasks with `app.save()` at
`reminders_eval_lib.js:204`, and a model hook fires for that write. The docblock at `:8-13`
records the change. **Correct the old citation.** An earlier draft named
`reminders_deliver.pb.js:18,51` and called both request hooks. Line 18 is docblock text, not
code. Line 51 is a request hook that stamps a confirmed document and derives no status.

**The repair is narrower than it reads.** Each model hook wraps its body in a `try` and then
calls `e.next()` (`:32-35`, `:45-48`), so a raise leaves the stale status in place. Each one
skips the derivation when `state` is falsy (`:29`, `:42`). Gap C22 carries both, and C22 stays
live. Document and entry prompts are priority 1 before departure.

### I2 - not started

The client loads `client/fixtures/escape_day6.json` and nothing else. There is no store, no
sync, and no queue. The app specification already specifies the user interface for the layer
that does not exist: the sync-state chip (§5.2) and conflict presentation (§5.3).

Two structural facts make the gap worse than "not built yet":

- **ViewModels hold a concrete type.** `client/src/TodayViewModel.h:161` and
  `client/src/LeaveByViewModel.h:125` hold `FixtureTrip*`. There is no source interface.
- **`TripData` is not a domain model.** `client/src/fixture/TripData.h:59-85` holds 22 flat
  presentation strings. `leaveBy`, `travelMeta`, and `slackLine` are formatted display text.
  A store cannot produce those without duplicating the parser.

The second data source already exists, and the wiring is wrong. The code merges the artwork
channel inline into `client/src/TodayViewModel.cpp:454-478`. The channel does not sit behind
a repository.

**The transport blocks the user interface.** `client/src/artwork/QNetworkArtworkTransport.cpp:42-44`
spins a nested `QEventLoop`. `TodayViewModel::prefetchOtherDays()` at
`client/src/TodayViewModel.cpp:259-268` calls it in a loop over every day. This contradicts
I2 directly.

**Sync is impossible against the current schema.** `define()` never adds `created` or
`updated` autodate fields. Only `artworks` has them. Someone edited that collection in the
admin user interface, and PocketBase wrote
`pb/pb_migrations/1786677406_updated_artworks.js` back to disk. Delta pull needs timestamps on
all 33 collections. Nobody noticed this until now.

### I3 - broken three times

Build brief 08 promised one table entry per subject type. What exists:

| Subject | Enqueue library | Wiring |
|---|---|---|
| days, artwork | `days_artwork_lib.js` (203 lines) | `days_artwork.pb.js` |
| occasions, artwork | `occasions_artwork_lib.js` (219 lines, uncommitted) | `occasions_artwork.pb.js` |
| days, captions | `days_caption_lib.js` (301 lines) | `days_caption.pb.js` |

`git diff --no-index` between the two artwork libraries reports 56 insertions and 40 deletions
across 203 and 219 lines. About **165 lines are identical**. `asId`, `fieldValue`,
`specAllowsPostcard`, `liveDuplicateExists`, `liveStatusFilter`, `loadLiveRows`,
`LIVE_STATUSES`, `ROLE`, and `thinCreateBody` are verbatim clones.

`artwork_prompt_lib.js` and `caption_lib.js` share about **190 more duplicated lines**:
`stableStringify`, `sha256WithBackend`, `sha256Hex`, `slugPart`, `subjectFacts`, `subjectKey`,
`seedFor`, `nextStatusAllowed`, `fieldPresent`, `provenanceComplete`, and `seasonFromDate`.

The forbidden branch exists in production. `pb/pb_hooks/artwork.pb.js:68-70` reads:

```js
collection === "occasions" ? lib.contextFromOccasion(merged) : lib.contextFromSubject(merged)
```

`catalog.js:13-16` forbids exactly this.

The same pattern repeats in the tooling. `tools/artwork-worker-lib.mjs` and
`tools/caption-worker-lib.mjs` share **217 identical lines, 65% of the artwork file**. Seven
lease functions are byte-identical.

### I4 - good on the server, poor on the client

The server `*_lib.js` and `*.pb.js` split is a real strength and mostly holds. Three files
break it. `artwork.pb.js` is 176 lines and owns the whole lifecycle policy at `:112-170`.
`caption.pb.js:33-77` has the same shape. Three libraries labeled "Pure" call the database:
`days_artwork_lib.js:114,148,171`, `occasions_artwork_lib.js:114,165,187`,
`days_caption_lib.js:135,161,172,249,265`.

The client inverts the rule. `TodayViewModel` is 627 lines and owns a poll timer, credential
reads from environment variables (`:213,226-229,289-295`), `QFile` disk access (`:21-48`),
and hardcoded `qrc:` paths (`:477,547,549`). Meanwhile `client/qml/components/JournalGrain.qml:19-34`
runs a pseudo-random number generator and a 2600-iteration paint loop in QML.

### I5 - broken in eight places

BLUE re-measured this section against the working tree on 2026-08-15. Three defects the earlier
draft listed are repaired, and the count drops from ten to eight.

| Defect | Location | Consequence |
|---|---|---|
| `buildContext` sets `tripStart` to an empty string when the `trips` lookup raises | `days_caption_lib.js:162-167` | The catch swallows the real cause. An empty trip start reaches the caption facts, so `facts_hash` changes with no trace. |
| Rule audit accepts any non-empty rule | `tools/verify.ps1:420-430` | The audit tests each rule against `""` only. A wrong rule written through the admin user interface passes the gate. |

**What the repairs closed.** `loadLiveRows` now raises: `days_artwork_lib.js:131-134` logs the
real cause and rethrows, and `:118-120` raises when `findRecordsByFilter` is absent. All four
enqueue wrappers now read `out.ok === false` and log it (`days_artwork.pb.js:19-21`,
`days_caption.pb.js:14-16`, `occasions_caption.pb.js:18-20`, `occasions_artwork.pb.js:19-21`).
The sibling-day fallback is gone: `days_caption_lib.js:169-179` logs and throws. The narrower
`tripStart` path above survives the same repair, one block earlier in the same function.

`denorm.pb.js:81-96` documents the correct fail-closed policy. The newer families ignore it.

**The oldest subsystems fail open more often than the newest ones.** The audit of the four
shipped subsystems found six further paths:

| Defect | Location | Consequence |
|---|---|---|
| A failed `scopes` fetch returns `[]` **and caches it** | `tools/deliver-notices.mjs:49-58`, same shape at `:70`, `:107-109`, `:121` | One transient error suppresses every task in that scope for the whole run. The log reads "no enabled push_tokens". Priority-1 document alerts vanish. |
| The delivery script exits 0 whatever `failed` holds | `tools/deliver-notices.mjs:166` | The scheduled task reports success after a total failure. `:24` defaults `TP_URL` to `http://127.0.0.1:18091`, the gate's temporary port, so a missing variable points production ops at nothing. |
| The model-level derivation catches, logs, and calls `e.next()` | `pb/pb_hooks/reminders_deliver.pb.js:32-35,45-48` | The symptom C2 fixed returns silently on any raise. `:29` and `:42` skip when `state` is falsy, so a task written without `state` keeps a stale `status`. Gap C22. |
| Entry checks drop on a parse failure or an unknown key | `pb/pb_hooks/entry_rules_lib.js:581,629` (unparsable `deadline`), `:153` (country matches no regime), `:480` (unknown `deadline_mode` maps to `first_regime_entry`) | A pack typo removes a visa prompt with no trace. |
| `loadAll` returns `[]`; a failed `findFirstRecordByFilter` reads as "no existing task" | `pb/pb_hooks/reminders_eval_lib.js:24-29,143-145`, empty catches at `:77,:86,:96,:233` | The engine creates a duplicate task. This is the shape C4 fixed in the artwork subsystem, still open in the oldest one. Gap C32. |
| A total evaluation failure is swallowed; an ambiguous bank scope returns `null` | `pb/pb_hooks/reminders.pb.js:15-17`; `cash_planner_lib.js:462-463` with `prompt_bundle_lib.js:35` | No cash-order prompt reaches the traveler at all. |

**Three more write paths skip enforcement.** Gap C1 named four hand-stamps. The audit found
three further sites. `pb/pb_hooks/reminders_deliver.pb.js:66-68` writes a `documents` row with
`e.app.save(doc)` from inside a hook, with no scope stamp, no immutability check, and no
after-write check. `reminders_eval_lib.js:167` and `:232` delete tasks with `app.delete()`,
which bypasses the delete-request hooks. `:237` is a second `app.save()` in the race path.
Scope immutability holds on these paths only because `applyNoticeToRecord` (`:101-122`) happens
not to set `scope`. That is a rule kept by omission.

### I6 - broken

The invariant is new. The system violates it today on three live paths, and product-spec §7.7
already promises the opposite.

1. **Every tool authenticates as `_superusers`** (`tools/artwork-cli-bootstrap.mjs:47-49`).
   API rules do not apply to a superuser, so no template constrains any tool.
2. **The export tools have no scope dimension.** `tools/export-artwork-bundle-lib.mjs`,
   `artwork-review-lib.mjs`, and `artwork-worker-lib.mjs` contain **zero occurrences of
   `scope`**. `export-artwork-bundle-lib.mjs:34-53` chooses the publish set by
   `subject_key|role`. Any export tool written from this template is scope-blind by
   construction.
3. **The client bundle has no scope dimension.** One flat `artwork_manifest.json` ships per
   build.

Backup is worse. product-spec §14.6 rules 1 to 3 need a per-scope destination, credential, and
key. No collection carries any of them. `scopes` holds `label`, `enabled_modules`, `members`,
`editors`, and `owners`, and nothing else (`001_access_spine.js:46-64`).

§6.8 names the fix: one `EXPORT_OF` table, one mandatory `--scope` argument on the shared
publish module, and a contract test that runs every export tool against a populated Scope B.

---

## 6. The target architecture

Eight planes and one sub-plane. Each plane has one job and one public surface.

**A plane number is an identifier, not a layer.** Planes 1 to 6 keep the numbers this document
gave them, because the rest of the repository already cites them. Planes 7 and 8 are new and
carry the next free numbers. The diagram shows the layering; the numbers do not.

| Plane | Job | Section |
|---|---|---|
| 1 | Access kernel. Who may see, write, and delete each row. | §6.1 |
| 2 | Dispatch engine. Route a write to its checks, from a table. | §6.2 |
| 7 | Domain rules. Pure business logic over domain values. | §6.7 |
| 3 | Derivation pipeline. Subject row to derived asset, one engine, N descriptors. | §6.3 |
| 3b | Enrichment. Many sources to one folded fact. Shares the lease and the worker only. | §6.3b |
| 4 | Client data layer. Answer the ViewModel from local state, always. | §6.4 |
| 8 | Media. Capture, screening, consent, promotion, albums, per-scope backup. | §6.8 |
| 5 | Verification. Wraps every plane above. | §6.5 |
| 6 | Shared libraries across the four KVP codebases. | §6.6 |

§6.9 specifies the conflict mechanism. It is a mechanism, not a plane. It spans Plane 1's
schema, Plane 4's repository, and the adopted `sync` library.

```
                        +---------------------------+
   client               |  QML views (no logic)      |
                        +---------------------------+
                        |  ViewModels (projection)   |
                        +---------------------------+
                        |  Repository interfaces     |   <- Plane 4
                        +------+-----------+---------+
                               |           |
                    Fixture  Local store  Sync engine
                               |           |
   ============================|===========|=====================
                               |           |
   server                      +-----------+
                        +---------------------------+
                        |  Access kernel            |   <- Plane 1
                        +---------------------------+
                        |  Dispatch engine          |   <- Plane 2
                        +---------------------------+
                        |  Domain rules (pure)      |   <- Plane 7
                        +---------------------------+
                        |  Derivation | Enrichment  |   <- Planes 3 and 3b
                        +---------------------------+
                        |  Migrations (schema)      |
                        +---------------------------+

   Plane 8, media, spans the client and the server. It sits beside Planes 3 and 4.
   Plane 5, verification, wraps all of the above.
   Plane 6, shared libraries, supplies implementations to Planes 4 and 8.
```

### 6.1 Plane 1 - the access kernel

**Job:** decide who may see, write, and delete each row. Nothing else.

**Rule: enforcement moves to model-level hooks.** `onRecordCreate`, `onRecordUpdate`, and
`onRecordDelete` fire for every write, including `app.save()` and `app.delete()`. A write cannot
skip them. This closes I1 by construction rather than by convention. Convention is what produced
four hand-stamped copies.

**Delete is a write, and the plan omitted it.** Gap C24 cites a live `app.delete()` at
`pb/pb_hooks/reminders_eval_lib.js:167,232`. A kernel that registers create and update only
leaves that path unguarded, so the delete hook is not optional.

New module `pb/pb_hooks/access/`:

| File | Contents |
|---|---|
| `access_lib.js` | Pure. Membership math, visibility set, scope stamping decision, immutability decision, delete admission decision. `decideCreate` lives only here. |
| `access_membership_lib.js` | Membership I/O: `isSuperuser`, `requestBody`, `resolvedIdList`, `assertMembershipInvariant`, `previousMembers`, `recomputeVisiblePeers`, `userInMembers`. Re-exports `asId` / `asIdList` / `unique` / `isSubset` from `access_lib.js`. Real file at the hooks root; one-line re-export under `access/`. |
| `access.pb.js` | Thin. Registers `onRecordCreate`, `onRecordUpdate`, and `onRecordDelete` for every scoped collection. |

**Plane 1 owns `pb/pb_hooks/collection_rules.js` until Phase 5.** No plane claimed the file, and
the rule strings are where "who may see, write, and delete" is written. That is Plane 1's job, so Plane 1
owns the file. §6.6 moves it to the `pb-rules` library at Phase 5. Ownership transfers with it.

The kernel must be small enough to test exhaustively and then never change. Target 200 lines.

**This also fixes the churn hotspot.** `pb/pb_hooks/scope_lib.js` mixed two
unrelated jobs: membership I/O and the after-write dispatch engine. Twelve of 54
commits touched it, repeatedly for fail-open fixes. Step 1.21 splits the file:
membership I/O is `access_membership_lib.js`; dispatch is `dispatch_lib.js`.
`scope_lib.js` is deleted. No shim.

Request hooks keep one job: they reject a client-supplied field with a clear error message. A
client-supplied scope change is one case of that job. Any validator that reads the request body
is another. A coordinate guard is an example. `requestBody(e)` does not exist on a model hook,
so such a validator has no legal home there. That job is genuinely request-shaped.

**Schema changes this plane requires:**

- Add `created` and `updated` autodate fields to all 33 collections through `define()`.
- Add a delete outcome to `rel()`. No cascade exists anywhere today. A parent delete nulls the
  child relation, and `assertOccasionDayScope` then blocks every future update on the orphan.
- Replace `pb/pb_migrations/1786677406_updated_artworks.js` with a numbered migration.

**One blanket `cascadeDelete` is the wrong repair.** A wrong cascade deletes rows nobody asked
to delete, and no undo exists. That is a permanent accident, which design principle D11 (§4.1)
puts on the paying side of the line. Every parent relation therefore names one of three
outcomes, and `rel()` requires the argument.

- **cascade** - the child has no meaning without the parent. The kernel deletes it.
- **block** - the child is a consent record, an identity record, or an observation nobody can
  recompute. The kernel refuses the parent delete and names the blocking child.
- **null-and-tolerate** - the child outlives the parent. The kernel nulls the relation, and every
  reader accepts a null parent. A scope assertion on that relation must pass, not block.

Every parent relation in `pb/pb_migrations/002_collections.js`:

| Relation | Line | Outcome | Reason |
|---|---|---|---|
| `devices.user` | `:17` | block | A device row is the owner's identity record. §6.4.14 revokes it; nothing else removes it. |
| `segments.trip` | `:53` | cascade | A segment has no meaning without its trip. |
| `days.trip` | `:67` | cascade | Same spine. |
| `occasions.day` | `:96` | cascade | Same spine. |
| `activities.occasion` | `:124` | cascade | Same spine. |
| `activities.place` | `:125` | null-and-tolerate | `places` is T5 reference data. An activity keeps its own name and time. |
| `travelers.user` | `:139` | block | The traveler row carries sizes, preferences, dietary needs, and loyalty. |
| `documents.traveler` | `:147` | null-and-tolerate | A passport record outlives a traveler row. Entry rules still read it. |
| `med_plans.traveler` | `:170` | block | Required relation, and a medical plan with no owner is unsafe. |
| `expenses.trip` | `:193` | null-and-tolerate | Money survives the trip row. |
| `expenses.day` | `:194` | null-and-tolerate | Money survives the day row. |
| `expenses.payer` | `:197` | null-and-tolerate | The amount stays true when the payer leaves. |
| `cash_plans.trip` | `:203` | cascade | A cash plan is a projection of one trip. |
| `items.traveler` | `:212` | null-and-tolerate | A wardrobe item is a thing, not a relationship. |
| `outfits.occasion` | `:226` | cascade | An outfit exists for one occasion. |
| `outfits.traveler` | `:227` | null-and-tolerate | The outfit stays; the wearer detaches. |
| `outfits.items` | `:228` | null-and-tolerate | Multi-relation. The kernel drops the id from the list. |
| `quota_targets.pack` | `:238` | cascade | A target is a row of its pack. |
| `memories.day` | `:245` | null-and-tolerate | Brief 18 K12 purges days, never photographs. |
| `memories.device` | `:272` | null-and-tolerate | A revoked device must not delete its photographs. |
| `memories.source_memory` | `:277-283` | null-and-tolerate | The promoted copy survives, per §6.8.3. Revocation deletes it explicitly. |
| `album_media.album` | `:291` | cascade | The join row has no meaning without the album. |
| `album_media.memory` | `:292` | cascade | Required by §6.8.3. Revocation must reach the album. |
| `share_proposals.memory` | `:296` | block | The proposal is the consent record. Revoke first, then delete. |
| `share_proposals.target_scope` | `:297` | block | A consent record with no named audience is unreadable. |
| `conflicts.participants` | `:311` | null-and-tolerate | Multi-relation. `versions[]` keeps the author, per §6.9.4. |
| `device_clocks.device` | `:318` | block | The DeviceClock reading is the one record nobody can recompute (§6.8.5). |
| `device_clocks.segment` | `:319` | null-and-tolerate | The observation stands without the segment row. |
| `facts.source` | `:341` | null-and-tolerate | Plane 3b re-aggregates. §6.3b already widens this to `maxSelect` many. |
| `sync_log.device` | `:347` | null-and-tolerate | The log is history. |

### 6.2 Plane 2 - the dispatch engine

**Job:** route a write to the checks and denormalization it needs, from a table.

This is `catalog.js` plus `dispatch_lib.js` at the hooks root. A one-line re-export
lives at `pb/pb_hooks/dispatch/dispatch_lib.js`. The tables stay as they are. They are
correct. There is no `dispatch.pb.js`.

Two repairs:

- `after_write_lib.js:239-251` validates `ARTWORK_OF` at boot. There is no equivalent for
  `CAPTION_OF`. Validate every table through one generic function.
- `after_write_lib.js:78-113` and `:115-150` are the same 36-line function twice. They differ
  only by table name and error noun. One parameterized function replaces both.

### 6.3 Plane 3 - the derivation pipeline

**Job:** turn a subject row into a derived asset, asynchronously, reproducibly.

Artwork and captions are one machine. So are the assets that follow: generative try-on
(product-spec §7.5) and drafted journal entries (product-spec §10.5). Do not build the fourth
as a copy of the third.

**Correction: enrichment is not this plane.** An earlier reading listed enrichment facts
(product-spec §9) beside try-on. That was wrong, and §6.3b gives the proof.

**One engine. N descriptors.**

```js
const descriptor = {
  collection:        "artworks",
  catalogTable:      "ARTWORK_OF",
  subjectAxis:       "stop",          // or "day"
  roles:             ["hero", "postcard"],
  packName:          "artwork_style_pack",
  context:           { facts: "self", extraFacts: "parent" },   // self | parent | children
  provenanceFields:  [...],
  transitions:       { ... },
  coalescePolicy:    "skip-if-live",  // or "restamp-and-supersede"
  leaseMinutes:      20,
  render(row, provider) { ... },      // bytes + size check, or text + uniqueness loop
  publish: { materialize, writeManifest, reconcileFiles }
}
```

The descriptor carries the genuine differences the surveys found: the key axis, the coalesce
policy, the fact context, the provenance field list, the transition graph, the lease default, and
whether the asset has file bytes. Everything else is shared.

**`context` is declarative, and it replaces a branch the descriptor cannot express today.**
`pb/pb_hooks/artwork.pb.js:68-71` chooses the fact source with a ternary on
`collection === "occasions"`, and `catalog.js:42` carries a separate `occasionFacts` field beside
`facts` on `CAPTION_OF.days`. Both encode one question: where do this subject's facts come from?
The answer takes three values and no more.

| Value | Meaning | Today's equivalent |
|---|---|---|
| `self` | Read the fact fields from the subject row. | `lib.contextFromSubject(merged)` |
| `parent` | Read them from the row named by the `PARENT_OF` relation. | `lib.contextFromOccasion(merged)`, hardcoded to the day |
| `children` | Fold the fact fields of every child row named by `PARENT_OF`. | no equivalent; a group asset needs it |

The engine resolves `context` once, before `render`. `occasionFacts` therefore leaves
`catalog.js`, and a subject type that reads its parent's facts becomes one table row, per I3.

**A subject type becomes a row in `ARTWORK_OF` or `CAPTION_OF`, as brief 08 promised.** One
enqueue library reads the table. There is no `days_*` file and no `occasions_*` file.

Expected deletion: about **355 duplicated lines** in `pb/pb_hooks/` and about **450** in
`tools/`.

The tooling mirrors the same split:

| Module | Replaces |
|---|---|
| `tools/pipeline/lease.mjs` | 7 byte-identical functions across the two worker libraries |
| `tools/pipeline/worker.mjs` | the shared `processQueue` skeleton |
| `tools/pipeline/review.mjs` | `parseReviewFlags`, `summarize`, `rejectPayload` |
| `tools/pipeline/publish.mjs` | `nextBundleVersion`, `pickPublishSet` |

The provider seam becomes an explicit contract rather than a `fn.length >= 1` check
(`tools/artwork-providers/index.mjs:21-23`).

**Also in this plane:** `tools/artwork-cli-bootstrap.mjs` is already the correct shared
PocketBase client. Seven older scripts copy its five-line auth block, and five bake the
production host `100.102.12.105:8091` into a default. They adopt the bootstrap module. No
production hostname stays in a source default.

#### Try-on is the third descriptor, and it needs three additions

Visual try-on (product-spec §7.5) fits this plane. Every stage already exists: request
(`tools/artwork-request-lib.mjs:121`), lease (`artwork-worker-lib.mjs:88-104`), the worker loop
(`:200`), the provider registry (`tools/artwork-providers/index.mjs:8-19`), review
(`artwork-review-lib.mjs:43`), and export with sha256 (`export-artwork-bundle-lib.mjs:19,60`).
The statuses and the supersede path in `010_artworks.js` fit unchanged. Scope is already
correct, because `assertArtworkSubjectScope` (`catalog.js:70`) inherits the subject's scope and
§7.5 gives a try-on image its source photo's scope.

Three things the pipeline lacks:

1. **Input assets.** Artwork renders from text only. `derivePrompt(facts, style, context)` sits
   at `pb/pb_hooks/artwork_prompt_lib.js:175`. Try-on renders from a base photo plus a garment
   photo. `reproduceCheck` (`:565`) and `provenanceComplete` (`:487`) cover prompt, seed, model,
   and params only. Reproducibility means nothing until `source_media[]` and `input_sha256`
   join them.
2. **Likeness consent.** `travelers` carries `sizes`, `preferences`, `dietary`, and `loyalty`
   and nothing else (`002_collections.js:138-144`). The check belongs in `validateRequest`
   (`artwork_prompt_lib.js:445`), so the hook path and the tool path share one gate.
3. **Descriptor fields.** `catalogTable:"TRYON_OF"`, `subjectAxis:"traveler+garment"`,
   `roles:["tryon"]`, `inputs:["base_photo","garment_photo"]`, `consentGate:"likeness"`, plus the
   usual lease and publish fields.

**Machine binding leaves the must-have list.** An earlier draft made it item 3 and justified it
this way: nothing pins a provider to a host, so any holder of `TP_WORKER_PASSWORD` can lease a
job. A holder of that password already controls a machine Kelby owns. Design principle D11 (§4.1)
excludes that control, so it goes. `providerHost` leaves the descriptor and the provenance
requirement with it. A worker still records which host rendered a job, because that is a
diagnostic field and not a gate.

**Which side of the D11 line each remaining control falls on.** §4.1 requires this statement.

| Control | Side | Why |
|---|---|---|
| `source_media[]` and `input_sha256` | accident | Without them a re-render silently uses different input bytes, and nobody can tell two images apart. The wrong garment on the wrong person is a permanent, visible mistake. |
| Likeness consent in `validateRequest` | accident | A traveler's face reaches a render nobody asked for. product-spec §7.5 gives the image its source photo's scope, so the mistake is also a scope mistake. |
| Machine binding | adversary | It stops a stolen worker password only. Removed. |

#### The client never posts a generation request

**Verdict, recorded here so no later brief reopens it.** Generation stays a server-side pipeline.
The client reads approved bytes for a key it already computed. It reads them asynchronously, and
it accepts them only when the sha256 matches the manifest.

Two reasons hold, and neither is about an attacker.

- **I2.** A generation request is a write the interface waits on. A render takes minutes. Any
  client path that posts one and then watches for the result is a network dependency inside the
  read path, which I2 forbids.
- **The live violation proves the pull.** `client/src/artwork/QNetworkArtworkTransport.cpp:42-44`
  runs a nested `QEventLoop`, so the user interface blocks on the reply today. §6.4.11 deletes
  that loop. A client that also enqueued work would rebuild it in a new shape.

This reverses design brief 06b K2, which makes the client the primary requester. The enqueue
moves to the `AFTER_WRITE` path on the server, which brief 06b K2 already names as the later
design. `AssetChannel` keeps one verb: fetch what is approved for this key.

### 6.3b Plane 3b - enrichment

**Job:** fold many source claims into one current fact, per subject and key.

**This is a different machine, and one constraint proves it.** Plane 3 depends on
`idx_artworks_live`, a unique index on `(subject_key, role)` for live rows
(`pb/pb_migrations/010_artworks.js`). One subject has one live asset per role. Enrichment
requires the opposite: several claims on one `(subject_ref, key)` must coexist, because the
fold reads all of them. Generalizing Plane 3 to hold both would delete the guarantee artwork
depends on.

| Axis | Plane 3 | Plane 3b |
|---|---|---|
| Cardinality | one subject to one live asset per role, enforced by `idx_artworks_live` | many sources to one fact; several claims on one key must coexist |
| Trigger | a subject write, through `AFTER_WRITE` | a source arrival. One deck plan re-derives N subjects, and no subject is written. |
| Output | bytes or text bound to the requesting row | a recomputed aggregate over the claim set. A fold, not a render. |
| Gate | a person reviews, `status:"review"` | confidence, agreement, age decay, refit cut-off. No person. |
| Provenance | prompt hash, style version, seed, model | source document, parser version, rule version |
| Scope | `artworks` is T1 and scoped | `facts` and `sources` are T5 and unscoped; contract §7.2 forbids an open list |

**What it reuses, and nothing more.** Plane 3b requires `tools/pipeline/lease.mjs` and
`tools/pipeline/worker.mjs` from §6.3: the queue, the lease, and idempotency by content hash.
It reuses no descriptor, no review step, and no publish step. The worker binary is shared. The
engine is not.

Four stages, three of them pure:

```
ingest(source)   -> document rows, versioned, licensed                     [I/O]
parse(document)  -> spatial model, one per ship                            [pure given bytes]
extract(model)   -> claims (subject_ref, key, value, source, observed_on,
                    confidence, extractor_version)                         [pure]
aggregate(claims by subject_ref+key) -> facts                              [pure fold]
serve(subject, caller_scope) -> the scoped route of contract 7.2           [I/O]
```

`aggregate` is a deterministic fold over stored claims. A rule change therefore re-derives
every fact without re-fetching a source, which is also what makes licensing tractable.

**Registration is a table, per I3.** The prose above names a trigger and nothing registers a
source type. `catalog.js` gains `ENRICH_OF`, in the same shape as `ARTWORK_OF`. The generic
table validator of §6.2 validates it at boot.

```js
ENRICH_OF: {
  deck_plan: {
    parser:        "deck_plan",
    parserVersion: "1.0.0",
    subject:       "cabins",
    subjectKey:    ["ship_code", "cabin_number"],
    keys:          ["deck", "muster_station", "berths", "obstructed_view"],
    aggregate:     "highest-confidence-then-newest",
    ruleVersion:   "1.0.0",
  },
}
```

| Field | Answers |
|---|---|
| `parser`, `parserVersion` | which parse module reads the source bytes, and at which version |
| `subject` | which collection a folded fact attaches to |
| `subjectKey` | how a claim names its subject, exactly as `ARTWORK_OF.subjectKey` does |
| `keys` | which fact keys this source type may claim. The extractor drops a key outside the list and fails the source, per I5. |
| `aggregate` | which fold runs over the claim set |
| `ruleVersion` | the value stamped into each fact's `rule_version` column |

A new source type is one `ENRICH_OF` row plus one parser module. It is never a branch.

**Two triggers, and the second one is the re-aggregation.**

1. **A source arrives.** `ingest` writes the document rows. `parse`, `extract`, and `aggregate`
   then run for every subject the claims name. No subject row is written, so `AFTER_WRITE` cannot
   carry this trigger. The §6.3 worker carries it.
2. **`ruleVersion` changes on an `ENRICH_OF` row.** The fold re-runs over stored claims and
   fetches no source again. The engine compares each fact's stamped `rule_version` against the
   table value, and re-folds every fact that lags. A fact already at the current `rule_version`
   is skipped. The pass is therefore idempotent, restartable, and safe to run on every boot.

**Schema.** `claims` holds extract fields plus `status` (`current` | `superseded`).
`facts` carries `subject_ref`, `key`, `value`, `source` (`maxSelect: 20`),
`observed_on`, `confidence`, `rule_version`, and `derivation`. Several current
claims on one `(subject_ref, key)` coexist. A superseded claim stays readable.
`ships`, `decks`, and `cabins` exist at T5, with identity uniques only. Cabin
identity walks cabin → deck → ship. `sources` (`002_collections.js`) carries
`name`, `url`, and an optional `class` of `official|vendor|derived|manual`.
The `rel()` default `maxSelect` is 1 (`collection_rules.js:86`).

**Licensing is enforced here, at two points.** product-spec §9.5 requires it.
`sources.class` (`002_collections.js:329-334`) is `required: false` and describes
provenance, not permission. License is a property of the source, and the system
checks it twice:

- **Store time.** `mayStore` of raw bytes (unwired here) plus the facts
  attribution check, and the cited-source update check. A scrape-forbidden site
  permits the answer and never the corpus. A fact may not cite a source that
  requires a line and carries none.
- **Export or serve time.** `mayRedistribute` at the §6.8.6 chokepoint (step 2.6)
  plus `attributionFor` on the payload. Wikivoyage is CC BY-SA
  (`product-spec.md:645`: "CC licensed, attribution required").

Home: `pb/pb_hooks/license_lib.js`, pure, in Plane 7. It exposes `mayStore(source)`,
`mayRedistribute(source)`, and `attributionFor(source)`. Add `license`, `terms_url`,
`may_store_raw`, `may_redistribute`, `attribution`, and `fetched_on` to `sources`.

**Licensing and the private pack land on the same export chokepoint.** §6.8 builds it once.
Both use it.

### 6.4 Plane 4 - the client data layer

**Job:** answer the ViewModel from local state, always.

```
ITripRepository            <- ViewModels depend on this and nothing else
  FixtureRepository        <- today. Serves look-lock and the test suite.
  LocalStoreRepository     <- SQLite on device. The source of truth per I2.
  SyncEngine               <- background reconciliation into the store. Never on the read path.

IAssetRepository           <- artwork, captions, and later try-on
  AssetChannel(descriptor) <- one class, not ArtworkChannel + CaptionChannel
    IAssetTransport        <- asynchronous. Signals, not a nested event loop.
      AssetCache           <- general, not artwork-shaped

TimeDomain                 <- pure. Ship time, parsing, formatting, DeviceClock.
LayoutService              <- pure. Viewport in, size class out.
ActionRegistry             <- data. Keyboard and pointer actions as rows.
PreDownloadPlanner         <- pure. Trip plus manifests plus a byte budget, in; a fetch plan, out.
IPlatformServices          <- alarms, notification and microphone permission, device identity,
                              connection class.
```

Plane 4 owns the interfaces and the ViewModel seam: `ITripRepository`, `IAssetRepository`,
`FixtureRepository`, the asynchronous transport, `AssetChannel`, `TimeDomain`,
`LayoutService`, `ActionRegistry`, `IPlatformServices`, the persistent frame, and the link
boundary. It does not own the store and sync implementations. Per D2, the `store` and `sync`
libraries supply `LocalStoreRepository` and `SyncEngine`. See §6.6 and §8, Phase 5 steps 5.1
and 5.3.

**The platform target is settled: Windows and Android, from one codebase.** Kelby ruled on
2026-08-15, per decision D6 in §12. Four form-factor items below are therefore architecture, not
options waiting on a ruling. They are §6.4.4 (layout resolves from width), §6.4.5 (five
destinations in C++), §6.4.13 (the persistent frame), and §6.4.14 (device ownership). Nothing in
Plane 4 is conditional on a platform decision any longer.

> **Standing rule: design brief 06b K1 governs the client until Phase 3 step 3.6 lands.**
> `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md:117` forbids four things on
> the client: a store, an installer, device registration, and full sync. This section designs all
> four. It does not permit any of them yet. Every interface here stays unimplemented on the
> shipped client until step 3.6 supersedes K1 by name, and `client/tools/verify-ui.ps1` keeps
> failing the forbidden symbols until that step edits it.
>
> **Sync authenticates as the device-owner token. It never authenticates as `_superusers`.** The
> whole point of Plane 1 is that the API rules answer the visibility question. A client that
> authenticated as a superuser would read every scope and hold I1 by convention again. The server
> tools obey the same rule at §6.8.7.

#### 6.4.1 `ITripRepository`

`client/src/data/ITripRepository.h`. It is abstract and takes no `QObject` base. A sibling
`TripRepositorySignals : QObject` carries `changed()`, so a fake stays pure and I4 holds.

```cpp
enum class Source { Fixture, LastGood, Live };
enum class SyncState { Idle, Checking, Ready, Offline, Failed };
enum class WriteState { Queued, Sent, Settled, Conflicted, Rejected };
struct RepoError  { QString code, subject, detail; };
struct FieldWrite { QString collection, uuid, field; QJsonValue value; qint64 baseRev; };
struct WriteReceipt { QString writeId; WriteState state; RepoError error; };

// reads
virtual const TripSnapshot &snapshot() const = 0;
virtual const DayRow *visibleDay() const = 0;
virtual QVector<Occasion> occasions() const = 0;
virtual bool selectDate(QDate) = 0;              // local only; false on miss
virtual bool selectPrevDay() / selectNextDay() / selectLiveDay() = 0;
virtual void refresh() = 0;                      // returns at once
virtual Source source() const = 0;
virtual SyncState state() const = 0;
virtual QDateTime asOf() const = 0;              // UTC of data on screen
virtual RepoError lastError() const = 0;
virtual bool isChecklistMember() const = 0;      // brief 17 K25 read gate
virtual bool canEditChecklist() const = 0;       // brief 17 K25 write gate

// queued writes
virtual QString enqueue(const FieldWrite &) = 0;      // returns a writeId; never blocks
virtual QVector<WriteReceipt> pending() const = 0;    // queued and sent, in queue order

// on TripRepositorySignals
void changed();
void writeSettled(QString writeId);
void writeConflicted(QString writeId, QString collection, QString uuid, QString field);
```

**Asynchrony.** Every read answers from local state and never blocks, per I2. Every fetch
returns `void` and reports through `changed()`. No method returns a future. A pager call starts
no fetch (brief 10 K25). `refresh()` drops a duplicate call while one is in flight.

**Writes are queued, never awaited.** `ITripRepository` was read-only in the first draft, and two
later sections then assumed writes. Phase 3 routes design brief 17's check-offs through this
interface, and §6.9.7 orders an offline edit against a later merge. Both need the three members
above.

- `enqueue(FieldWrite)` records one field, one value, and the `baseRev` the traveler saw. It
  writes the local store, returns a `writeId`, and returns at once. The user interface repaints
  from local state on the same tick.
- `pending()` returns every write that has not settled, in order. A ViewModel paints an optimistic
  row from it and needs no queue of its own. Design brief 17 K18's `pendingPatches` is deleted, not
  extended.
- `writeSettled` and `writeConflicted` report the outcome. A `Conflicted` receipt names the field,
  so the row paints contested rather than settled, per §6.9.5. A `Rejected` receipt carries a
  `RepoError`, and the screen surfaces a message, per I5 and design brief 17 K25.

`baseRev` is the same value §6.9.1 pushes. The repository is the only writer of the outbox, so the
sync engine and the user interface never disagree about what is queued.

**Threading.** `snapshot()` returns a reference, and §6.4 reconciles in the background. One rule
resolves that: the repository is affine to the user-interface thread, and every mutation of the
snapshot happens on that thread. The sync engine works on its own thread and hands a finished
snapshot across by queued connection. A caller therefore holds the reference for the duration of
one slot call and never across an event loop turn.

**Fresh against last-good.** `source()`, `asOf()`, and `state()` are the whole answer. The
app-spec §5.2 chip maps `Live+Ready` to nothing, `Checking` to the spinner glyph,
`LastGood|Offline` to the offline glyph, and `Failed` to the warning glyph. A ViewModel exposes
one `syncChip` string. A ViewModel never branches on `Source`.

**`Source::Fixture` is in the chip map, and the map had no row for it.** A fixture launch paints
the fixture banner the look-lock pages already carry. It never paints the offline glyph, because
fixture data is not stale data.

**First run, which the first draft left undefined.** Three states exist before any data lands.

| State | What the traveler sees |
|---|---|
| Empty store, no sync yet | The empty-store page, `SyncState::Idle`, `asOf()` invalid. Never a spinner and never a zero date. |
| Empty store, sync in flight | `Checking`, the spinner glyph, and the same empty page beneath it. |
| Empty store, sync failed | `Failed`, the warning glyph, `lastError()` non-empty, and a retry action. |

An empty store is a legal state, not an error. `visibleDay()` returns `nullptr` and every
ViewModel paints its empty page. No screen invents a day.

**`refreshMs` obeys the network, and backs off.** The descriptor value is a floor, not a promise.

- On a metered connection the repository multiplies `refreshMs` by four and fetches text before
  bytes. `IPlatformServices` reports the metered flag; a platform that cannot report it returns
  unknown, and unknown is treated as metered, per I5.
- On failure the interval doubles from `refreshMs` to a ceiling of thirty minutes. A success
  resets it. `Offline` stops the timer, and a connectivity change restarts it once.
- The traveler's explicit pull-to-refresh always fetches. Backoff never blocks a person.

**Errors, per I5.** `lastError()` is non-empty exactly when `state()` is `Failed`. A repository
never returns fixture rows while it reports `Live`. An empty 200 never overwrites last-good.

**Two gates, not one bool.** Design brief 17 K25
(`D:\projects\tripplanner\docs\design-brief-17-pack-list.md:145`) gates read on wardrobe-scope
membership and write on wardrobe-scope editorship. One unqualified `canEditChecklist()` cannot
carry both answers, and a member who is not an editor then sees a tappable box that reverts.
`isChecklistMember()` gates the read and the whole descriptor. `canEditChecklist()` gates
interactivity alone. Neither is a security claim; the server decides, and every 403 surfaces a
message.

Three implementations follow: `FixtureRepository` today, `LocalStoreRepository` at Phase 5 step
5.1, and a `SyncEngine`-backed repository at step 5.3. Today's blocker is the concrete type:
`client/src/TodayViewModel.h:161` and `client/src/LeaveByViewModel.h:125` hold `FixtureTrip*`.

#### 6.4.2 `AssetDescriptor` and `AssetChannel`

```cpp
struct AssetDescriptor {
  QLatin1StringView name;        // "artwork" | "caption" | "day-identity" | ...
  QLatin1StringView collection;
  bool readOnly;
  FilterFn  filter;              // (SubjectRef) -> query items
  KeyFn     subjectKey;          // pure; ArtworkEnsure.h:53-55 hardcodes two today
  ProjectFn project;             // QJsonArray -> row vector, pure
  CacheRef  cache;
  int       refreshMs;
  bool      binaryPayload;       // artwork yes; caption, day, pack no
};
```

`AssetChannel` holds no per-subject member state. One request equals one `AssetJob` value. That
deletes the mutable-mode defect at `client/src/artwork/ArtworkChannel.h:78-80`
(`m_subjectCollection`, `m_subjectId`, `m_role`), which `ensureOccasion` mutates and never
restores. `ArtworkChannel.cpp` (523 lines) and `CaptionChannel.cpp` (467 lines) collapse into
two descriptors plus one engine. `ArtworkEnsure::Host`, 16 raw pointers at
`ArtworkEnsure.h:15-32`, disappears with them. Nine briefs propose nine channel classes;
`docs/channel-pr-tracker.md:207` already strikes four of them.

#### 6.4.3 `TimeDomain`

`client/src/time/TimeDomain.h`. Free functions, no `QObject`, no I/O.

```cpp
int     parseShipHhmm(QStringView);        // canonical ^\d{2}:\d{2}$; else -1
QString formatShip12(int minutes);         // 957 -> "3:57", no leading zero
std::optional<int> offsetFor(const DayRow&);   // absent = blocked, never 0
QDateTime shipTime(QDateTime utc, int offsetMin);
QDate    shipToday(QDateTime utc, int offsetMin);
struct DeviceClock { QString deviceId, segmentId; int offsetMin; bool solved; double confidence; };
DeviceClock solve(QVector<PhotoStamp>, const Itinerary&);   // GPS anchor
QVector<DeviceClock> splitOnJump(const DeviceClock&, QVector<PhotoStamp>);
int propagate(const DeviceClock&, const PhotoStamp&);
```

`offsetFor` returns `nullopt` rather than `0`. A missing `ship_time_offset_min` therefore
paints a blocked state instead of a wrong time. That closes gap C13 at the client, per brief 13
K7 and the product-spec §6.4 disaster case. Ship time is canonical per product-spec §10.2. The
device zone is never a clock.

Briefs 12, 13, 15, and 18 all need this module. Briefs 12 and 13 each re-declare
`parseShipHhmm` and `formatShip12` today. That is the copy defect I3 names, one layer down.

#### 6.4.4 `LayoutService`

`LayoutService` is pure C++ and sits beside `TimeDomain`. Responsiveness belongs here for two
reasons. It does not belong in QML, because `client/qml/theme/Theme.qml:37` already breaks I4.
It does not belong in a ViewModel, because two ViewModels recomputing one breakpoint is the
`parseShipHhmm` copy defect again.

- One input: `setViewport(widthDp, heightDp)`.
- Read-only outputs: `sizeClass`, `paneCount`, `navStyle`, `sheetStyle`, `screenMarginDp`.
- The breakpoint table is a `LayoutProfile[]`, so a fourth size class is a row, per I3.
- Pure, so it unit-tests with no window.

**Layout resolves from the window width, never from the operating system.**
`client/qml/theme/Theme.qml:37` reads `phoneChrome: Qt.platform.os === "android"`. That is wrong
even for Android alone: an Android tablet is wide, and it takes the phone layout today. It is
wrong in the other direction too, because a 500 px Windows window takes the non-phone layout.
The operating system is not the size of the window. `LayoutService` owns the breakpoint table as
data, per I3, so a new size class is one row and no code. **Delete `Theme.qml:36-37`.**

**Two axes, never one.** Width decides structure. `IPlatformServices` capability decides
features. app-spec §3.3 conflates the two, and `client/qml/screens/TodayScreen.qml:20-27`
inherits that: the capture bar is hidden because the operating system is not Android, not
because the device has no camera. The correct predicate asks whether a camera exists. A Windows
tablet with a camera then gets capture, and an Android device with no camera does not.

#### 6.4.5 `ActionRegistry`

Today the client holds one hardcoded `Shortcut` at `client/qml/main.qml:28-31`, and it fires on
Android. app-spec §2.7 makes Ctrl+T a Windows action. The shortcut is both hardcoded and
mis-scoped.

`ActionRegistry` holds rows of `{id, label, defaultSequence, enabledWhen, scopeClass}`. QML
instantiates one `Shortcut` per row through a `Repeater`, gated on `Layout.hasKeyboard`.
`Ctrl+1` to `Ctrl+5` derive from the destination table, so the two cannot drift. `J`, `K`,
`Space`, and `/` carry `scopeClass: list-pane`.

**Five destinations, and the table moves to C++.** `client/qml/Destinations.qml:5-13` holds four
rows: Today, Ports, Pack, and Memories. app-spec §4.1 specifies five. A QML singleton cannot be
read from a ViewModel, and both `LayoutService` and `ActionRegistry` need the table. The
destination table therefore becomes a C++ `RowModel<Destination>` on a `NavigationViewModel`,
and the fifth row lands in the same edit.

**Do this before the new screens land, not after.** Briefs 16 and 17 both add rows. Renumbering
the destinations later touches every screen and the navigation, because each screen knows its
own index and `Ctrl+1` to `Ctrl+5` derive from the same table. The cost is one file today and
every screen file after brief 18.

Pointer input follows the same rule. app-spec §5.1 rule 5 adds a 400 ms hover tooltip on the
same `?` affordance. One `WhyAffordance` reads `Layout.pointerKind`. There is no branch per
delegate.

#### 6.4.6 `IPlatformServices`

`client/src/platform/IPlatformServices.h`.

```cpp
virtual QString deviceId() const = 0;                     // both platforms
virtual bool    registerDevice(const QString &token) = 0; // both
virtual NotificationPermission permission() const = 0;    // Granted|Denied|NotAsked
virtual void    requestPermission() = 0;                  // Android only
virtual bool    scheduleAlarm(AlarmId, QDateTime shipUtc, QString body) = 0;
virtual bool    cancelAlarm(AlarmId) = 0;                 // Android only
virtual bool    alarmsConfirmed(AlarmId) const = 0;
virtual MicrophonePermission micPermission() const = 0;   // Granted|Denied|NotAsked
virtual void    requestMicPermission() = 0;               // both platforms
virtual Metered metered() const = 0;                      // Yes|No|Unknown
```

**The microphone is a permission, and the interface had no member for it.** Audio capture needs a
runtime grant on Android, and a Windows privacy setting denies it just as effectively, so both
platforms report. `micPermission()` answers before any capture control paints. A `Denied` result
paints a disabled control with a reason, never a control that fails on tap. This mirrors the
notification pair exactly, so no second permission shape enters the client.

`metered()` reports the connection class for the backoff policy of §6.4.1. `Unknown` counts as
metered, per I5.

Windows returns `NotSupported` and the page still paints, per brief 13 K19. `alarmState` reads
`on` only after `alarmsConfirmed`. A denial paints `off-no-permission`, never a log line.

`deviceId()` is the single identity. Brief 15 K21 already strikes `device_local.json`, so the
rival source is closed. `core-kernel`'s `deviceid.h` supplies the implementation (§8, step
5.0). `sync` breaks a conflict tie on device id. Brief 13 PR 6 needs the alarm, so the surface
has a dated consumer.

`IPlatformServices` is a shared-library candidate. The Health Tracker already ships Android
packaging and on-device capture, so a second implementation exists to compare against.

#### 6.4.7 ViewModel rules

A ViewModel may hold interface pointers, project domain values to display strings, own a
selection index, and emit change signals.

A ViewModel may not open a file, read an environment variable, hold a timer, or name a concrete
channel.

`client/src/TodayViewModel.cpp` breaks all four rules: `QFile::exists` at `:44`;
`qEnvironmentVariable` at `:214,:227,:230,:290,:296`; `m_pollTimer` at `:142-143,:303-317`;
`ArtworkSession` construction at `:151-152`. The poll loop moves into the repository. Credential
loading moves into `ArtworkSession::configureFromEnvironment`. `usableCacheFileUrl` moves into
`AssetCache`. `TodayViewModel` then matches `LeaveByViewModel`: pure projection, about 200
lines.

**No shared base class.** A `RowModel<T>` class template is warranted instead. `OccasionModel`
(`TodayViewModel.h:18-49`) and `GroupRowModel` (`LeaveByViewModel.h:20-41`) are one class over
two row types. Specialise through a `RoleTraits<T>` table, so the role enum stays declarative.
`FixtureBind.h:6-17` is already a free template. Keep it that way.

#### 6.4.8 The `TripData` split

`client/src/fixture/TripData.h:59-85` carries eleven pre-formatted strings a store cannot
produce: `ashoreRange`, `travelMeta`, `slackLine`, `allAboard`, `shipTimeLabel`, `clockLabel`,
`positionLabel`, `groupTitle`, `leaveBy`, `portTitle`, and `postcardNote`.

The domain `DayRow` keeps `date`, `kind`, `portName`, `country`, `shipTimeOffsetMin`,
`allAboardMin`, `arrivalMin`, `gangwayOpenMin`, `tender`, `slackMinutes`, the ids, and the
scope. The ViewModel formats, using `TimeDomain`.

`TodayViewModel` already does this correctly at `:371`, `:384-387`, and `:407`. The fixture
pre-formats the rest. That is the duplication.

#### 6.4.9 The QML seam - three moves

- `client/qml/components/JournalGrain.qml:19-34` holds a MINSTD generator and a
  2600-iteration fill loop. It re-runs on every resize and every skin change. It becomes
  `GrainProvider : QQuickImageProvider`, keyed `grain/<skinId>/<w>x<h>`, seeded 20260929, and
  cached. Determinism then has a C++ test instead of a look-lock screenshot.
- `client/qml/Destinations.qml:5-32` is a data table with `tabOf`, `has`, and `indexOf`. It
  becomes a `RowModel<Destination>` on a `NavigationViewModel`. Briefs 16 and 17 both add rows.
- `client/qml/components/JournalPhoto.qml:160-194` arbitrates gestures with magic thresholds of
  8 dp and 40 dp. The thresholds move to `Theme.qml` as named tokens. The decision moves to a
  `SwipeArbiter` that returns `None|Prev|Next`. QML keeps the `MouseArea` and the
  `preventStealing` bind.

#### 6.4.10 The skin and theme boundary

Colour resolution sits in three layers today. `client/src/theme/SkinCatalogue.cpp:7+` holds the
table. ViewModels resolve semantic colour: `LeaveByViewModel.cpp:227-238` maps slack to alert,
warn, and ok, and `TodayViewModel.cpp:110-115` maps critical to penRed. `Theme.qml:7,10`
derives alphas. `SkinController` mirrors the 16-token struct twice, at `SkinController.h:22-36`
and `:57-71`.

Target:

- `SkinCatalogue` owns raw tokens.
- A new pure `SemanticPalette` owns every conditional colour as `state -> token`.
- `SkinController` exposes `tokens` as one `Q_GADGET` plus `Q_INVOKABLE QColor role(QString)`.
- `Theme.qml` keeps geometry, motion, and alpha only.
- A ViewModel returns a state word and stops returning `QColor`. `LeaveByViewModel.h:106`
  already has `borderState()`.

This removes gap S6 and both mirrors.

#### 6.4.11 The link boundary

**Correction to an earlier reading.** `Qt6::Network` links PRIVATE to the whole core at
`client/CMakeLists.txt:98`, not at `:95`. The citation is corrected everywhere it appears in
this document.

Four targets replace two:

| Target | Contents | Links |
|---|---|---|
| `TripPlannerDomain` | `TimeDomain`, `TripData` and `DayRow`, projectors, `SemanticPalette`, `LayoutService` | `Qt6::Core` only |
| `TripPlannerCore` | ViewModels, the QML module, the interfaces | Domain, Gui, Qml, Quick. No direct Network link. |
| `TripPlannerNetwork` | `QNetworkAssetTransport` and `AssetSession` only | Network |
| `TripPlannerApp` | the composition root in `main.cpp` | all three |

**Correction: the transitive assertion cannot pass, and this document asserted it.** An earlier
draft required `TripPlannerCore`'s **transitive** link set to exclude `Qt6::Network`.
`C:\Qt\6.11.1\msvc2022_64\lib\cmake\Qt6Qml\Qt6QmlDependencies.cmake:56` sets
`_Qt6Qml_MODULE_DEPENDENCIES` to `"Core;QmlIntegration;Network"`, so `Qt6::Qml` pulls
`Qt6::Network` in. Any target that links `Qt6::Qml` links `Qt6::Network` transitively, and the
assertion would fail on the first configure. A gate assertion that can never pass is worse than
no assertion, because someone deletes it.

**Restate it against direct links only.** Add a positive assertion to the loop at
`client/CMakeLists.txt:115-122`: `Qt6::Network` appears in no `INTERFACE_LINK_LIBRARIES` and no
`LINK_LIBRARIES` entry that `TripPlannerCore` itself declares. That is the property the design
actually wants, and the compiler can check it. `TripPlannerNetwork` is the one target that
declares the link.

**The real control is a run-time kill switch, not a link check.** Linking `Qt6::Network` is not
the harm; QML reaching the network is. `QQmlEngine::setNetworkAccessManagerFactory` installs a
factory that returns a `QNetworkAccessManager` with every request blocked. The composition root
installs it before the first QML load. A QML `Image` with an `http` source, an
`XMLHttpRequest`, and a `WebSocket` then all fail at run time, whatever the link graph says. One
test asserts that a QML `Image` with a remote source reaches `Image.Error`.

**All transport becomes asynchronous.** Plane 4 deletes the nested `QEventLoop` at
`client/src/artwork/QNetworkArtworkTransport.cpp:42-44`. I2 requires this, and app-spec §5.2
forbids a blocking spinner.

#### 6.4.12 Testability

| Surface | How it is tested |
|---|---|
| `ITripRepository` | `FakeTripRepository` drives every `Source` x `SyncState` pair. |
| `IAssetTransport` | `FakeAssetTransport` extends `client/tests/fake/FakeArtworkTransport.h` to deliver by signal, so a call returns before the reply. |
| `AssetChannel` | One parameterised suite replaces `tst_artwork_channel.cpp` plus `tst_caption_channel.cpp`. Adding a descriptor adds a row. |
| `TimeDomain`, `LayoutService`, `SemanticPalette` | Pure table tests. No window, no clock. |
| The destination table | A ViewModel test reads five rows from C++. QML reads the same table. |
| The persistent frame | One test asserts the top bar, the scope chip, the bell, and the status strip paint on every screen. |
| The link boundary | A CMake assertion over direct links, not a grep, plus one run-time test that a remote QML `Image` reaches `Image.Error` behind the network-access-manager kill switch. |

The grep becomes a secondary check. `client/tools/verify-ui.ps1:45,52,58` matches literal
alternations only. It misses `QTcpSocket`, `QLocalSocket`, `QUdpSocket`, `QSslSocket`,
`Qt.openUrlExternally`, and any composed URL. `client/src/TodayViewModel.cpp:26` already
contains `http:` and passes.

#### 6.4.13 The persistent frame

app-spec §4.2 specifies one frame that stays on screen across every destination. It carries the
scope chip, a notification bell, and the sync-state strip. The scope chip is how invariant I1
becomes visible: app-spec §1 principle 4 requires the user to see the scope before typing.

The frame does not exist today. `client/qml/AppFrame.qml:38-99` holds a `StackLayout` and a
bottom navigation bar and nothing else. Each screen draws its own header instead, for example
`client/qml/screens/TodayScreen.qml:47-55`.

**This is required on the phone, whatever Windows does.** It is not a desktop feature and it is
not a consequence of the platform ruling. A phone user needs the scope chip, the bell, and the
sync state on every screen, and app-spec §4.2 already says so.

**Add it before briefs 10 to 18, not after.** The frame occupies vertical space at the top of
every screen. Adding it late re-lays out every screen that assumed a full-height page. Two of
three screens are stubs today, so the shell is cheap now and dearer per screen after each brief
lands. The per-screen heads are deleted in the same change, so no screen paints two headers.

`LayoutService` supplies the frame's structure. The frame is one component; its `navStyle` and
`paneCount` come from the width class, per §6.4.4.

#### 6.4.14 Device ownership

**A device belongs to its user, not to whoever registered it.**

`pb/pb_hooks/collection_rules.js:37-43` keys template T4 on `created_by`. Template T4 makes
list, view, update, and delete read `created_by = @request.auth.id`. The `user` relation on
`devices` at `pb/pb_migrations/002_collections.js:16` is referenced by no rule at all.

So a device Kelby registers for Jill is Kelby's row. Jill cannot see it in Settings, and Jill
cannot disconnect it. app-spec §3.5 requires the opposite: a device appears on every other
device of that user, and any device of that user can revoke another.

**This is a usability defect, not a security one.** Nobody's data leaks. The owner of the device
is locked out of the one screen that manages it, and Kelby ends up as the operator for three
other adults. Per §4.1, the fix earns its place because it removes a mistake and a dead end, not
because it stops an attacker.

**The fix is a new rule template, T7.** `devices` moves off T4 and onto it.

| Rule | Value |
|---|---|
| `listRule` | `@request.auth.id != "" && user = @request.auth.id` |
| `viewRule` | `@request.auth.id != "" && user = @request.auth.id` |
| `updateRule` | `@request.auth.id != "" && user = @request.auth.id` |
| `deleteRule` | `@request.auth.id != "" && user = @request.auth.id` |
| `createRule` | `null` |

The `user` relation now carries the rule, so every device of one person is visible to every other
device of that person, and any of them revokes another. That is app-spec §3.5.

**`createRule` is `null`, and no rule ever admits an anonymous write.** `POST /api/tp/register`
creates the device row with server privilege. The route is the only writer.

**The token-less premise is deleted.** An earlier draft said a joining device has no token, so it
must create its own registration row. That premise led to a rule that admits an unauthenticated
create, and no such rule is written. The device never creates the row. The route creates it.

##### The invite flow

Kelby ruled out the join-code design. The replacement is an invite that one owner mints for one
person.

**`invites` is a new collection.** It is template T5, server-only, and unscoped. A T5 row carries
no scope, and every T5 rule is null (`collection_rules.js:44-50`), so no client reads it and no
client writes it. Only a server route touches it.

| Field | Type | Holds |
|---|---|---|
| `code` | text, unique | the four words |
| `user` | relation users | the person the invite creates |
| `home_scope` | relation scopes | that person's own scope |
| `granted_scopes` | relation scopes, many | every scope the mint added them to |
| `redeemed` | date, nullable | set once, at register time |
| `created_by` | relation users | the owner who minted it |

**An invite code never expires.** Kelby ruled it on 2026-08-15, and §12 decision D25 records the
ruling. Design principle D11 removes the expiry, because an expiry defends against a person who
finds an old code, and that is an attacker rather than a mistake. Single use stays, because a
spent code cannot register a second device by mistake.

**`POST /api/tp/invite` mints, and it is transactional in the strict sense.** The route rejects
the whole call unless the caller owns **every** scope named in the request. A partial grant is
never written. On acceptance the route does four things in order:

1. It creates the `users` row.
2. It creates that person's home scope, with the new user as owner, editor, and member.
3. It adds the membership rows on every granted scope, writing `members`, `editors`, or `owners`
   as the request named them.
4. It mints the code and writes the `invites` row.

**The code proves the device. It grants no scope by itself.** Scope membership is granted at
mint, on `scopes`, by step 3 above. `POST /api/tp/register` reads the invite, checks `redeemed`,
creates the `devices` row for `invites.user`, issues that user's token, and
stamps `redeemed`. **A redeemed invite never writes a membership row**, so I1 is untouched by the
redemption. An unredeemed invite stays valid, and the owner mints a second code for the same user
rather than a second user.

**Code shape.** Four words from the EFF short word list, single use, no expiry. Four short words
carry enough entropy for a code that works once, and a person reads them
aloud over a telephone without spelling anything. This is an accident control, per §4.1: it stops
the wrong device joining by mistyping, and it does not claim to stop an attacker.

**`join_codes` leaves the plan.** It appears in earlier text and in the one-wave table, and it
was never built. A search for `join_code` under `D:\projects\tripplanner\pb\` returns zero hits.
No migration creates it, no hook reads it, and `invites` replaces it. Delete the name rather than
carry it.

**Both land with Phase 1.** Step 1.4 freezes the live rules against `RULES`, string for string.
A rule set frozen with `devices` keyed on `created_by` freezes the wrong rule behind a green
gate. Gap C12 carries the evidence.

#### 6.4.15 The pre-download planner

product-spec §17.3 lists offline pre-download as priority 5, and its reason is "must be tested
before the connectivity disappears, not during". No plane owned it. It is Plane 4's, because it
decides what the local store holds before the store answers alone.

`PreDownloadPlanner` is pure C++ and sits beside `TimeDomain` and `LayoutService`. It performs no
I/O. It reads a plan and returns a plan.

```cpp
struct FetchItem { QString key, kind; qint64 bytes; int tier; };
struct PlanSummary { qint64 totalBytes, budgetBytes; int droppedCount; QStringList droppedKinds; };
struct Plan { QVector<FetchItem> items; PlanSummary summary; };

Plan plan(const TripSnapshot &, const QVector<ManifestEntry> &, qint64 budgetBytes);
```

**The budget is a hard ceiling, and the tiers decide what fills it.** The planner sorts by tier,
then by date distance from the visible day, and stops at the budget.

| Tier | Contents | Why it is first |
|---|---|---|
| 1 | Trip spine: days, occasions, tasks, entry rules, cash plans, packing plans | Text, small, and the application is useless without it. |
| 2 | Facts and places for every port on the itinerary | §6.3b output. product-spec requires these offline, and §6.8.6 classifies them `shareable`. |
| 3 | Captions | Text. One manifest, already sha256-gated. |
| 4 | Artwork bytes for the visible window, then the rest | Largest by far, and the trip still works without it. |

**Four rules the planner obeys.**

- **The budget is a setting with a shipped default.** Phase 3 sets the default number against the
  real manifest total, and no one invents it here. The traveler raises or lowers it.
- **A dropped item is reported, never silent.** `droppedCount` and `droppedKinds` reach the
  screen. I5 forbids a quiet truncation, and a traveler who sails with no artwork must know.
- **A metered connection fetches tier 1 and tier 2 only**, unless the traveler taps the explicit
  full download. §6.4.1 supplies the metered flag.
- **The plan is idempotent.** An item already in the store with a matching sha256 costs zero
  bytes and does not enter the plan. A re-run after a dropped connection resumes rather than
  restarts.

The planner is pure, so its whole behavior is a table test: budget in, item list out, no window,
no network, no clock.

### 6.5 Plane 5 - verification

The gate passes at 99.64% line coverage. That number reports what it measures. It says nothing
about what it excludes, and it excludes far more than this document first claimed.

**The coverage include list is an allowlist, and eight production libraries are absent from
it.** `tools/verify.ps1:174-215` builds `$coverageIncludes`, and `:291` passes each entry as
`--test-coverage-include`. That flag admits files; it does not exclude them. A library that
nobody adds to the list is never measured and never counted against the floor. These are
missing: `reminders_lib.js`, `reminders_eval_lib.js`, `reminders_util.js`,
`task_cutover_lib.js`, `cash_planner_lib.js`, `cash_defaults_pack.js`, `entry_rules_lib.js`,
`entry_rules_pack.js`, `timeline_lib.js`, and `prompt_bundle_lib.js`. BLUE confirmed
independently that all eight libraries are absent from the list.

Measured over the seven pure test files, the real numbers are:

| File | Line % | Branch % |
|---|---|---|
| `reminders_eval_lib.js` | **33.58** | 44.74 |
| `reminders_util.js` | **39.37** | 100.00 (functions 7.14) |
| `timeline_lib.js` | 88.54 | **59.05** |
| `cash_planner_lib.js` | 88.67 | **49.75** |
| `task_cutover_lib.js` | 90.63 | **52.94** |
| `entry_rules_lib.js` | 96.60 | **69.82** |
| **all files** | **84.34** | **61.34** |

The floor is 99% line and 95% branch. The measured reality is **84.34% line and 61.34%
branch**. The gate's 99.64% describes a subset the gate itself chose.

Unmeasured in production terms: the whole `runEvaluation` load-and-write path
(`reminders_eval_lib.js:242-395`), `resolveCreatedBy` (`:72-98`), the race-recovery branch
(`:216-235`), all of `tools/deliver-notices.mjs`, the cron wrapper, and both model hooks.

**Two repairs, and the first is not architectural.**

1. **Make the include list generated, not hand-written.** The gate enumerates every
   `pb/pb_hooks/*.js` and `tools/*.mjs` file that a test can load, and it fails when a
   production file is absent from the measured set. A file joins the measurement by existing,
   never by an editor remembering it. This is gap C14, and §8 Phase 0 step 0.6 lands it.
2. **`*.pb.js` files stay at zero, and that number becomes correct.** They execute inside PocketBase's
   JSVM rather than node, so no include can reach them. The 176 lines of lifecycle policy in
   `artwork.pb.js:112-170` are unmeasured today. **Once every `*.pb.js` file is a thin
   registration, zero coverage on it misstates nothing,** because no logic remains to measure.
   The target is that no `.pb.js` file exceeds 40 lines.

Two files defeat measurement by shape rather than by omission. `tools/deliver-notices.mjs` is
top-level `await` with no exports (`:34-166`), so the real delivery path is structurally
untestable. `pb/pb_hooks/reminders_eval_lib.js` carries a `_lib.js` name over a `.pb.js` body:
`findAllRecords` (`:25`), `findRecordById` (`:74,:81,:90`), `findFirstRecordByFilter`
(`:138,:210`), `findCollectionByNameOrId` (`:191`), `app.save` (`:204,:237`), `app.delete`
(`:167,:232`), and `console.log` throughout. **That is why the gate never listed it.** Both
files split into a pure half and a thin wired half, per I4.

Four further repairs:

| Repair | Reason |
|---|---|
| Rule audit compares live rules to `RULES` exactly | `verify.ps1:420-430` checks only for an empty rule. A wrong non-empty rule passes. |
| Shared integration harness in `tests/fixtures/` | About 450 lines of connect, auth, and seed boilerplate are duplicated across 8 files. Only `isolation.test.js` uses the shared seeder. |
| Per-test isolation and cleanup | One `after()` hook exists in the whole suite. `tests/artwork/integration_hooks.test.js:175-181` does an unscoped delete that can remove another file's rows. The gate pins `--test-concurrency=1` to hide the collision. |
| Migration tests | Nothing asserts migration content, ordering, or idempotency. `verify.ps1:80-82` counts files. |

Drop the tautological counters. `verify.ps1:437-438` formats `migrations {0}/{0}` and
`assertions {2}/{2}`. Those ratios can never show a shortfall. Report real quantities only.

### 6.6 Plane 6 - shared libraries across the four codebases

**Job:** own a capability that more than one application needs, so one improvement reaches
every consumer.

The survey now covers four codebases. Three are C++ and one is not.

| Codebase | Path | Language and kit | Ships today |
|---|---|---|---|
| TripPlanner | `D:\projects\tripplanner` | C++20, Qt 6.11, QML | no |
| KVP Health Tracker | `D:\Projects\Diet` | C++20, Qt 6.11, QML | yes, to live users |
| Kelby's Christmas | `D:\projects\xmas` | C++20, Qt 6.11.1, QtWidgets | yes, version 0.1.24 |
| KVP Stock Tracker | `D:\Projects\Stocks\kvp-stock-tracker` | Flutter, Dart SDK 3.12 | yes, version 1.17.50 |

**Note the Stock Tracker path.** The repository sits at `D:\Projects\Stocks\kvp-stock-tracker`.
No directory `D:\projects\kvp-stock-tracker` exists.

The Health Tracker is the largest of the four: about 79,800 lines of C++ source, 33,800 of QML,
80,700 of test, and a `Tools/` tree with Python, JavaScript, and PowerShell. It has a PocketBase
backend on the same server as TripPlanner.

Kelby's Christmas is a family gift-list application. It uses SQLite and a PocketBase backend,
and it ships a signed MSIX plus a silent `Setup.exe` on Windows and a signed APK on Android.
`qt/CMakeLists.txt:4` sets C++20. `qt/CMakeLists.txt:19` declares a Qt 6.8 floor, and the
application builds against Qt 6.11.1, so a raise of the floor is a one-line change. It draws
its user interface with QtWidgets rather than QML. That difference binds a user-interface kit
alone. No candidate below is a user-interface kit.

The Stock Tracker is Flutter and Dart. It has no CMake, no C++, and no Qt. A scheduled task
publishes a signed APK and a signed MSIX every two hours. **Dart removes it as a consumer of
every C++ library.** It stays a consumer of the two language-neutral candidates,
`release-channel` and `packaging`.

**The decisive finding: the applications barely overlap in domain code, and they already
overlap heavily in delivery code.**

| Capability | Health Tracker | TripPlanner | Kelby's Christmas | Stock Tracker | Consumers |
|---|---|---|---|---|---|
| Release channel and updater | `src/services/update/`, 946 lines | none | `qt/src/sync/update_manifest.h`, `update_checker.*`, `silent_updater.*` | `lib/updater.dart` | **3** |
| Packaging and publish | `Tools/auto-publish.ps1`, 439 lines; `Tools/make-base-apk.ps1`, 568 lines | none | counted under `release-channel` | `scripts/auto-publish.ps1`, 404 lines | **2** |
| Result and error codes | `src/core/kvp_core/result.h`, 106 lines | none. First adopter. | `qt/src/sync/result.h:24`, `Result<T>` plus `ErrorCode` | not applicable. Dart. | **3 C++ consumers, 2 implementations** |
| Store, SQLite plus migrations | `src/data/database_migrate.cpp`, `migrateV2` to `migrateV29` | none. No SQL anywhere in `client/src`. | `qt/src/data/store_db.cpp:63` `EnsureSchema`, with no version ladder | none. `SharedPreferences` only. | **2** |
| Sync engine | `src/sync/`, 5,522 lines, `PullJob`, `remoteWins` | none | `qt/src/sync/sync_engine.h:139` `RemoteWinsWish` | not a consumer. One `portfolio.json` on Google Drive. | **3** |
| Auth and key storage | `src/services/common/secretstore.h:11-18`, Windows DPAPI | a bearer token inside `ArtworkSession`, 64 lines | `qt/src/data/secure_store.h:35` `ISecureStore` over `QSettings` | Google OAuth, not PocketBase | **2** |
| Rule application | 27 migrations repeat the rule string by hand | `collection_rules.js`, `define()`, T1-T5 | ten migrations under `tools/server/pb_migrations/`, no `define(` | none. No PocketBase. | **3** |
| Media cache | `cookbookimagecache.cpp`, `imageservice.cpp` | `client/src/artwork/ArtworkCache.*` | none. No camera, no image cache, no asset manifest. | none | **2, partly** |
| ComfyUI client | `Tools/server/pb_hooks/comfy_food_image_lib.js` | already adopted. `tools/vendor/comfy-client.cjs` is a synced copy of the shared library. | none | none | **2, library built** |
| Voice capture | `src/platform/speech/speechcontroller.cpp`, on device | two toast strings | none | none | **1** |
| Screening classifiers | none | none | none | none | **0** |

**Kelby's decision, 2026-08-14: transition all six libraries. Defer none.** TripPlanner adopts
`store`, `sync`, `auth`, and `media-capture` from the Health Tracker's working implementations.
Each extraction lands paired with its TripPlanner adoption, so the second consumer arrives with
the library and never after it.

BLUE's earlier reading proposed to wait, because product-spec §16.5 says "Extracting from one
consumer is guessing" and five capabilities held exactly one implementation at that date. The
override is stronger, because the paired adoption resolves the guess inside the same §8 step that
extracts the library, and the Health Tracker's code already ran against live users. Phase 5 rule 1
states it: nothing lands alone. The second survey weakens
the objection further. It found a second implementation in several more rows.

**Plane 4 is the adoption point.** TripPlanner needs a store, a sync engine, auth, and media
capture at Plane 4. Each library arrives there, and the second real consumer appears there.
Each one then migrates the Health Tracker behind its own green suite.

**The second survey added two candidates and changed the arithmetic on four.** Kelby's Christmas
and the Stock Tracker raise `release-channel` from a rejected row to the strongest candidate in
the plane, add `packaging` as a new candidate, give `core-kernel` a third C++ consumer, and give
`sync` a third consumer with a second implementation. They also confirm two rejections. The
rulings below carry the evidence.

#### The strongest candidate: `release-channel`

**This is not a proposal. It is an existing, undeclared, drifting shared library.** Three
applications ship an updater today, and the code moved between them by hand.

The evidence:

- `D:\projects\xmas\dist\app-releases-clone\` already serves six products from one channel:
  `kelbys-christmas-win`, `kelbys-christmas-android`, `kvpai-win`, `kvpai-android`,
  `stocktracker-win`, and `stocktracker-android`. Each carries its own `latest.json`. A seventh
  channel, `stocktracker-wear`, sits beside them.
- `D:\projects\xmas\scripts\publish-release.ps1:233` carries the comment "Pack + sign MSIX
  (Stock Tracker pattern: makeappx then signtool /sha1 - never sign by CN alone)". The tooling
  was hand-copied at least four times.
- Three independent implementations of version comparison exist:
  `D:\projects\xmas\qt\src\core\version_compare.h:53` `CompareVersions` and `:71`
  `IsNewerVersion`; `D:\Projects\Diet\src\services\update\versioncompare.cpp:34`
  `IsNewerVersion`; `D:\Projects\Stocks\kvp-stock-tracker\lib\updater.dart:68-90`
  `compareVersions`.
- Three independent manifest fetchers exist:
  `D:\projects\xmas\qt\src\sync\update_manifest.h:65` `ParseManifest`;
  `D:\Projects\Diet\src\services\update\`, 946 lines; and
  `D:\Projects\Stocks\kvp-stock-tracker\lib\updater.dart:24-33`.

The old row rejected this candidate with "One consumer. TripPlanner has no updater and no
packaging." **That premise is false.** The capability has three consumers today, and one of
them is Dart.

**The extraction must settle two design conflicts. It must not paper over either one.**

1. **The manifest schema differs.** Kelby's Christmas writes a flat document with `setupUrl`,
   `packageUrl`, and `msixUrl`. The Health Tracker nests a `platforms` map. Ship a parser that
   reads both shapes before the library publishes a manifest in either shape.
2. **The integrity model differs.** The Health Tracker signs with HMAC-SHA256
   (`updatesignature.h`). Kelby's Christmas relies on Authenticode and MSIX code signing and
   stores no payload hash. **BLUE ruled on 2026-08-15, then cut the ruling back on the same
   day.** The contract requires the four layers below. §12 D10 records the ruling.

##### The four required layers

A consumer that omits one layer does not conform to the contract. Each layer is cheap, and each
one catches a problem that happens in practice.

**Layer 1, transport.** The client fetches the manifest and every payload over HTTPS. HTTPS
encrypts the connection and proves the server's name. The client refuses a plain `http://` URL.
It refuses that URL even when the manifest supplies it.

**Layer 2, a payload fingerprint.** The payload is the installer file. A hash is a short
fingerprint of a file's exact bytes. The manifest carries a SHA-256 hash of every installer it
names. The client computes the hash of the file it downloaded. The client compares that hash
against the manifest value. It does both steps **after the download and before it runs
anything**. **This layer catches a truncated or a corrupted download.** That failure needs no
attacker. It happens in normal use, on a dropped connection or a full disk. **Kelby's Christmas
holds no payload hash at all today**, at `D:\projects\xmas\qt\src\sync\update_manifest.h:65`,
and layer 2 closes that gap. Gap C38.

**Layer 3, operating-system code signing.** Authenticode and MSIX stay on Windows. APK signing
stays on Android. Code signing proves who built a file. **These two controls are not optional,
and they are not extra work.** Windows refuses to install an unsigned MSIX. Android refuses an
unsigned APK. The MSIX certificate and the Android upload keystore exist today, and they work
today.

**Layer 4, monotonic version enforcement.** Monotonic means the version number never moves
backward. The client refuses to install a version lower than the installed one.
`D:\projects\xmas\scripts\publish-release.ps1:107-151` already refuses a downgrade at publish
time. Layer 4 extends the same rule to the client.

##### Why the contract stops at four layers

An earlier draft of this section required a fifth layer, a signed manifest, and all the key
handling that a signature brings with it. **That is more machinery than the threat model
justifies. BLUE over-specified it, and BLUE withdraws it.** Four reasons hold.

- **HTTPS already covers the main case.** Every manifest and every installer is served over
  HTTPS, from a GitHub repository Kelby controls. HTTPS prevents tampering in transit. Transit
  tampering is the main reason to sign a manifest.
- **The remaining case does not close.** A manifest signature protects against a compromised
  distribution host. That host is GitHub. An attacker who holds Kelby's GitHub account also
  replaces the shipped public key in the next release. The signature does not save him.
- **The audience is four family members.** `docs/HANDOFF.md:17` names them: Kelby, his wife
  Jill, and their two friends Clint and Dawnell.
- **The cost is real.** A key needs a store, a backup, and a rotation. A shipped application
  needs a migration. Every client needs two key slots. A new failure mode arrives with the key:
  a lost key permanently prevents every installed copy from updating.

**The Health Tracker keeps its HMAC-SHA256 manifest signature unchanged.** A migration is not
worth the effort for a control that matters only if GitHub is compromised.

##### The boundary that reopens this decision

Two triggers reopen it. **Trigger 1: the applications reach users outside the family.** **Trigger
2: distribution moves to a host Kelby does not control.** Either trigger restores the case for a
signed manifest, and BLUE then designs the key handling that a signature needs.

##### What does not move

The MSIX code-signing certificate and the Android upload keystore stay where they are today.
They already work. A move of a working release pipeline is how a release pipeline breaks. §6.6
`packaging` already holds the certificate and the MSIX identity as per-application parameters,
and that rule is unchanged.

**The Stock Tracker is Dart, so the shared artifact is a language-neutral manifest and signing
contract first, and a C++ library second.** The contract binds the schema, the version order,
and the integrity model. The C++ library is one implementation of it.

| App | Files that move | Lines |
|---|---|---|
| Kelby's Christmas | `qt/src/sync/update_manifest.h` (98), `qt/src/core/version_compare.h` (76), `update_checker.{h,cpp}` (~180), `silent_updater.{h,cpp}` (510), `distribution_channel.h` (32), `install_paths.h` (116), `qt_deploy_names.h` (32), `scripts/*.ps1` (746) | ~1,790 |
| Health Tracker | `src/services/update/*` | ~1,000 |
| Health Tracker | `Tools/*.ps1` | ~1,942 |

Net saving: about 2,000 to 2,500 lines. **TripPlanner gains the capability outright.** It writes
no updater of its own.

Confidence **high**. Three implementations exist, the drift is documented in a comment, and the
capability is language-neutral.

#### A new candidate: `packaging`

`D:\Projects\Diet\Tools\auto-publish.ps1` (439 lines) and
`D:\Projects\Stocks\kvp-stock-tracker\scripts\auto-publish.ps1` (404 lines) share one design: a
dedicated clone, a tag compare, `%LOCALAPPDATA%` state, and scheduled-task registration. They
share only 35 identical lines. **Two people wrote the same capability twice, independently.**
That is exactly the case product-spec §16.1 names.

PowerShell is language-neutral, so Dart is no barrier here either. About 400 lines are saved.

Three things stay per-application parameters and never become shared constants: the signing
certificate, the Android `versionCode` monotonicity rule, and the MSIX identity.
`D:\projects\xmas\scripts\publish-release.ps1:107-151` refuses a `versionCode` downgrade, and
that refusal is per-application state.

Confidence **medium-high**. The capability is proven twice. The shape is not yet proven, because
the two scripts agree on design and disagree on nearly every line.

#### Extract now - one JavaScript candidate. The other is already built.

**L1. `comfy-client` is built, shipped, and consumed. Correct the record.** An earlier draft
listed it as a pending extraction with a line count and a confidence rating. That is wrong. The
library exists at `D:\projects\kvp-shared\js\comfy-client\comfy-client.js`. Its
`module.exports` at `:423-452` publishes 26 functions plus `LIB_NAME` and `LIB_VERSION`. It owns
the ComfyUI protocol exactly as the draft proposed: `/prompt`, `/history`, `/view`, graph
templating, history parsing, image size reading, and byte caps.

TripPlanner consumes it through a synced copy at
`D:\projects\tripplanner\tools\vendor\comfy-client.cjs`. `tools/sync-comfy-client.mjs` keeps the
copy honest and `tools/verify.ps1` runs the check, in the same twin pattern the packs use.
`tools/artwork-providers/comfy-http.mjs` and `tools/artwork-providers/sdxl-comfyui.mjs` are the
consumers.

The design question the draft raised is already answered in the shipped code. TripPlanner uses
Node `fetch`, and the Health Tracker uses goja `$http.send` with a `$os.cmd` curl fallback
(`comfy_food_image_lib.js:282`). The library is pure functions over an injected transport:
`buildPromptRequest`, `buildHistoryRequest`, and `buildViewRequest` build a request value, and
`sendVia(transport, request)` is the one I/O seam.

**What remains is the Health Tracker's adoption, not the extraction.**
`D:\Projects\Diet\docs\PR-change-image-comfyui.md:21` records that the Health Tracker copied
TripPlanner's server hop, so the duplicate is deliberate and the second consumer is identified.
About 250 of 486 lines in `Tools/server/pb_hooks/comfy_food_image_lib.js` are replaced by the
library.

Note the asymmetry in the other direction: TripPlanner's pipeline is strictly better here. The
Health Tracker has **no queue, no lease, and no provenance**. Ownership lives in an in-memory
`$app.store()` key (`comfy_food_image_lib.js:11-12`). The client polls for 120 seconds. The
code discards the seed at `:125`. `meal_images` has no prompt, model, or seed column. Once
Plane 3 exists, the Health Tracker should adopt the pipeline, not only the protocol client.

**L2. `pb-rules`.** Owns rule application: a `define(app, name, template, extraFields)`
applier, the `@request.auth.id != ""` guest guard, and the `.id ?=` multi-relation idiom.

| App | Files that move | Lines |
|---|---|---|
| TripPlanner | `pb/pb_hooks/collection_rules.js` | 124 |
| Health Tracker | duplicated rule strings across ~27 migrations | ~250 saved |
| Kelby's Christmas | hand-written rule strings across ten migrations in `D:\projects\xmas\tools\server\pb_migrations\` | ~90 saved |

Kelby's Christmas is a third codebase of hand-written rule strings. A search for `define(` under
`D:\projects\xmas\tools\server\pb_migrations\` returns nothing. A third consumer raises the
payoff. It adds no evidence about the shape, so the confidence below does not move.

Confidence **medium.** The value is convention enforcement, not volume. The applications must
not share the two rule *strings*. Those strings encode different products. The Health Tracker
uses one relation hop on an owner column (`1751500011_share_write_rules.js:14-21`);
TripPlanner uses a scope graph with three membership roles. **A shared access model would be a
premature abstraction. A shared rule applier that takes a caller-supplied template table is
not.**

TripPlanner and the Health Tracker independently discovered the same PocketBase trap, that `?=`
matches guests, and both documented it. That shared experience is the argument for the library.

#### A new library: `local-ai`

**`comfy-client` is a protocol client. It is not a job kernel, and the job kernel is the part
both applications need.** §6.3 lists `tools/pipeline/lease.mjs` and `tools/pipeline/worker.mjs`
as TripPlanner modules. They are not TripPlanner-shaped. `local-ai` is where they live, and the
Health Tracker adopts them: `comfy_food_image_lib.js:11-12` keeps ownership in an in-memory
`$app.store()` key, holds no queue, no lease, and no provenance, and discards the seed at `:125`.

**`local-ai` owns seven things.**

| Responsibility | What it means |
|---|---|
| Claim | One worker takes one queued job. Two workers never take the same job. |
| Lease token | The claim carries an opaque token and an expiry. Every later write presents it. |
| Reclaim | An expired lease returns the job to the queue, once, and records the attempt. |
| Retry ladder | Attempt count, backoff, and a terminal give-up state with a recorded reason. |
| Terminal-status guard | A job in a terminal status never moves again. A late worker write is rejected, not applied. |
| Provenance stamping | Model, seed, parameters, input hashes, and the rendering host land on the row. The kernel writes them; no adapter may skip them. |
| Media table | Per media type: mime allow-list, byte cap, dimension or duration cap, and how a result is stored. A new media type is a row, per I3. |

**`comfy-client` stays a leaf protocol library beneath `local-ai`.** Do not fold it in. The Health
Tracker consumes it standalone today, so a fold would force that consumer to take a job kernel it
has not adopted yet. A leaf library with one job is also the easier thing to keep correct.

**Ollama is an adapter module inside `local-ai`, not a library of its own.** It speaks a different
protocol and answers the same three questions. A second library would duplicate the queue, the
lease, and the provenance rules to gain nothing.

**The adapter contract is three functions, and it is the only way a backend joins.**

```js
submit(job)     -> handle          // enqueue on the backend; no bytes yet
poll(handle)    -> status          // queued | running | done | failed, plus a reason
fetch(handle)   -> { bytes, provenance }
```

`local-ai` owns everything around those three calls. An adapter performs no retry, writes no row,
and stamps no provenance of its own. It reports; the kernel decides.

**This is why video and voice need no new library.** A video backend is one adapter plus one
`mediaTable` row. A speech backend is the same. `bytes` is the payload whatever the media type,
and `provenance` is a bag the kernel writes through. A new capability is a module and a table row,
per I3, and never a new plane.

**The on-device face runtime is ruled, and nothing in the tree ships it yet.**
`D:\projects\tripplanner\client\assets\models\` does not exist today. Any claim that this project
already ships an ONNX Runtime is false. Decision D21 names the runtime and the detector-recognizer
pair. The table below adds the eye-state model and closes the rest, and §8 Phase P carries the same
ruling with the steps that land it. **Three models ship, not two.**

| Item | Source | Licence | Where it lives |
|---|---|---|---|
| ONNX Runtime, Android | `com.microsoft.onnxruntime:onnxruntime-android`, Maven Central. Version is `TP_ONNXRUNTIME_VERSION`. Gradle reads it as `tpOnnxRuntimeVersion`. The gradle file must not contain a version literal. | MIT | A gradle dependency. Gradle puts `libonnxruntime.so` in the package. |
| ONNX Runtime, Windows | The `onnxruntime-win-x64-1.21.0` release asset of `https://github.com/microsoft/onnxruntime` | MIT | Fetched at build time, with a pinned version and a recorded `sha256`. The archive never enters the repository. |
| YuNet, the detector | `face_detection_yunet_2023mar.onnx`. Do not take `face_detection_yunet_2026may.onnx`. Raw: `https://github.com/opencv/opencv_zoo/raw/refs/heads/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx`. LFS: `https://media.githubusercontent.com/media/opencv/opencv_zoo/refs/heads/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx`. Model directory MIT, not the zoo repository. | MIT | `D:\projects\tripplanner\client\assets\models\` |
| SFace, the recognizer | `face_recognition_sface_2021dec.onnx`. Raw: `https://github.com/opencv/opencv_zoo/raw/refs/heads/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx`. LFS: `https://media.githubusercontent.com/media/opencv/opencv_zoo/refs/heads/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx`. | Apache 2.0 | The same directory. |
| OCEC, the eye state | `https://github.com/PINTO0309/OCEC/releases/download/onnx/ocec_p.onnx` (112 KB, F1 0.9924). Do not take N, S, C, M, or L. | MIT | The same directory. Store as `ocec.onnx`. |

**One version is pinned, and a later version is a decision.** Version 1.21.0 sits in one variable
in `D:\projects\tripplanner\client\CMakeLists.txt`, and every consumer reads that variable. The
Phase P pass line prints the version the run resolved, so drift shows itself in a line rather than
in a crash on a phone.

**The Windows runtime archive is a build input, never a repository file.** Do not commit it.
`D:\projects\tripplanner\client\CMakeLists.txt` pins the version and records the `sha256`, and the
build fetches the archive and verifies that hash before it uses one byte. **The fetch caches**, so
a second build needs no network. Android takes the same package through gradle by the same pattern:
gradle resolves the pinned coordinate, verifies it, and caches it. §8 step P.0 lands both halves.

**Every model file is named in `D:\projects\tripplanner\client\CMakeLists.txt`.**
`verify-ui.ps1:225-231` walks `client\assets` and fails on any file the CMake file does not name.
An unnamed model therefore breaks the client gate. `verify-ui.ps1:226` skips any name holding
`LICENSE`, so an upstream licence file needs no row.

**No licence here forces source disclosure.** MIT and Apache 2.0 ask for attribution alone. The
application reaches four named people, so a copyleft runtime would bind Kelby to publish; neither
of these does. This is why the runtime choice is recorded with its licence rather than with its
version alone.

**A licence travels with the artifact, not with the repository it was found in.** The OpenCV Zoo
repository is Apache 2.0, and the YuNet model directory inside it carries its own MIT licence file,
so YuNet is MIT and the repository licence says nothing about it. SFace, in the same repository,
carries an Apache 2.0 file of its own and is Apache 2.0 for that reason rather than by inheritance.
Read the artifact's own file every time. **Step P.0 stores each artifact's own upstream licence
text** beside the artifact, so a later reader checks a file rather than a memory.

#### Extract now - five more, from the Health Tracker and from TripPlanner

**Kelby's decision, 2026-08-14: transition all six libraries. Defer none.**

**TripPlanner does not write a store, a sync engine, an auth layer, or a speech recognizer. It
adopts four libraries extracted from the Health Tracker's working implementations.
`media-capture` is the one exception, and TripPlanner authors it.**

This closes the product-spec §16.5 objection. It does not ignore it. The rule says extracting
from one consumer is guessing. The guess resolves the moment the second consumer adopts, so
each extraction lands **paired with its TripPlanner adoption**, never alone. A misfit
abstraction then shows itself inside the §8 step that extracts it, and it never reaches a later
wave undetected.

It also deletes most of Plane 4's original scope. §6.4's repository tree names a
`LocalStoreRepository` and a `SyncEngine`. Those become adoptions. The Health Tracker ran this
code against live users. TripPlanner would write a first attempt.

| Library | Source of the implementation | TripPlanner's role | What Kelby's Christmas adds |
|---|---|---|---|
| `store` | `src/data/database_migrate.cpp`, `schema_migrations`, `migrateV2` to `migrateV29` | first adopter. Gains a local database. | a second consumer, and demand rather than design. |
| `sync` | `src/sync/`, 5,522 lines, `PullJob`, `remoteWins` | first adopter. Gains offline queue and replay. | a third consumer and a second implementation of the same policy. |
| `auth` | `src/services/common/secretstore.h:11-18`, DPAPI | first adopter. Replaces the ad-hoc token in `ArtworkSession`. | a second real consumer, with the interface already drawn. |
| `media-capture` | **TripPlanner writes it first.** The Health Tracker contributes `cookbookimagecache.cpp` and the QML front end at `D:\Projects\Diet\qml\addfood\CameraCapture.qml`. | **author, not adopter.** TripPlanner owns the one `MediaCapture` API and the C++ half. `ArtworkCache` merges into it. | nothing. It has no camera, no image cache, and no asset manifest. |
| `speech` | `D:\Projects\Diet\src\platform\speech\speechcontroller.h` and `ispeechcontroller.h` | first adopter. TripPlanner takes the Health Tracker implementation as it stands. | nothing. It has no recognizer. |

Per-library transition plans sit in §8, Phase 5.

**`media-capture` and `speech` were added on 2026-08-15, and the owner ruled the shape.**

**One API covers photo, voice, and video.** `MediaCapture` is that API. **A medium is a row in a
media-kind table, never a class and never a library.** I3 states the rule, and a
`voice-capture` library would break it: a new medium would become a new library. That design
was considered and rejected. Do not raise it again.

**The extraction direction reverses for `media-capture`.** The Health Tracker ships photo
capture as QML only. `D:\Projects\Diet\qml\addfood\CameraCapture.qml` drives `CaptureSession`
and `ImageCapture` from QML, and no C++ capture class backs it. `D:\Projects\Diet` holds no
video recorder at all. So the Health Tracker cannot be the source; it becomes the second
consumer. TripPlanner writes the library, and the Health Tracker adopts it.

**`speech` is a separate library, and the split is one clause: `media-capture` produces files,
and `speech` produces text.** `speech` covers three things:

- operating-system recognition, on the device, with no audio pipeline in application code;
- owner arbitration, so two callers cannot hold one recognizer at once;
- a null back end where a platform has no recognizer.

`SpeechController` already implements all three. It drives `android.speech.SpeechRecognizer`
on Android and reports `available() == false` everywhere else. `ISpeechController` carries the
`Free`, `Owned(ownerId)`, and `OwnedListening(ownerId)` ladder. TripPlanner adopts it as it
stands.

**`core-kernel` gains a third C++ consumer and goes first.**
`D:\projects\xmas\qt\src\sync\result.h:24` defines `Result<T>` plus an `ErrorCode` enumeration.
It near-duplicates the Health Tracker's `kvp_core/result.h` (106 lines). Each is about 100 lines,
and the risk is near zero. **Make `core-kernel` the pathfinder extraction.** Run one check before
the merge: `Result<T>` holds `T m_value{}`, so it requires a default-constructible `T`, and the
Health Tracker's variant may not satisfy that.

**`store` gains a second consumer, and that consumer is the bug the library prevents.**
`D:\projects\xmas\qt\src\data\store_db.cpp:63` `EnsureSchema` is a flat wall of about eighteen
`CREATE TABLE IF NOT EXISTS` statements. It has **no version ladder at all**: no `user_version`
and no `schema_migrations`. Kelby's Christmas therefore contributes demand, not design.
Adoption by Kelby's Christmas is a real migration project. Installed copies sit at an
unversioned schema, so the ladder must treat that schema as the baseline.

**`auth` gains a second real consumer.** `D:\projects\xmas\qt\src\data\secure_store.h:35` already
defines an `ISecureStore` interface with a `MemorySecureStore` test double. It backs that
interface with plain `QSettings` (`secure_store.cpp:50`). A shared library would upgrade Kelby's
Christmas rather than deduplicate it. A swap to DPAPI invalidates every stored credential, so a
read-old-write-new path must land first.

**`sync` gains a third consumer and a second implementation.**
`D:\projects\xmas\qt\src\sync\sync_engine.h:139` defines
`RemoteWinsWish(RemoteMs, LocalMs, RemoteDevice, LocalDevice)`. It carries the same signature and
the same device-id tiebreak as the Health Tracker's `RemoteEnvelopeWins`. Two codebases converged
on one policy independently. **State the consequence plainly: the last-write-wins behavior that
product-spec §13.2 forbids now ships in two applications, not one.**

The extraction takes the policy and the driver: conflict resolution, the push-outcome ladder, and
`Result` plus `ErrorCode`. The storage half stays per-application. Kelby's Christmas has no
outbox table and re-reads dirty rows on each run. The Health Tracker has `SqlSyncLocalStore` at
1,101 lines.

#### Form-factor neutrality of the five

| Library | Verdict |
|---|---|
| `store` | **Neutral.** No `Q_OS_` and no `QStandardPaths` in `D:\Projects\Diet\src\data\database.cpp` or `database_migrate.cpp`. The path is injected. |
| `sync` | **Neutral mechanically.** One gap: every conflict path in app-spec §5.3 is between people. Windows makes two devices of **one** person routine, and `remoteenvelopewins.h:8` resolves that silently. Gap C35. §6.9 covers it. |
| `auth` | Neutral on form factor, **wrong on model.** Gap C30. See Phase 5 step 5.2. |
| `media-capture` | **Not neutral, and not yet written.** The Health Tracker half is a cache with no camera, no picker, and no import. The capture front end is QML only, and no video recorder exists. TripPlanner authors the library. §6.8.8. |
| `speech` | **Not neutral, and correctly so.** `SpeechController` recognizes on Android and reports `available() == false` on Windows. The null back end is the design, not a gap. A Windows caller must degrade to typed text. |

`secretstore` is the reverse case. It protects Windows with DPAPI and leaves Android with a
cleartext `keys.json`. Gap C31 records the evidence. **Kelby ruled on 2026-08-15 that the gap
does not warrant work of its own** (§12 D12). The fix rides along with this extraction as a
cheap improvement, and it gates nothing.

#### Still out of scope

| Candidate | Reason |
|---|---|
| UI kit | product-spec §16.3 already ranks this last. A nutrition tracker and a trip planner want different components. Kelby's Christmas draws QtWidgets and the Stock Tracker draws Flutter, so a shared kit is further away, not nearer. |
| A shared domain model | product-spec §16.4 forbids it, correctly. |
| A separate PocketBase client library | A false friend. See below. |
| A shared gate script | A false friend. See below. |

**Voice left this table on 2026-08-15.** The row read "one implementation, and TripPlanner has
no capture design yet. Revisit at Phase 4." The owner negated it. Voice is now in scope, and it
splits across two scheduled libraries: `speech` recognizes, and `media-capture` records. Both
sit in the "Extract now" table above.

**Two rejections, stated with the reason.**

1. **A separate PocketBase client library is a false friend.**
   `D:\projects\xmas\qt\src\sync\pocketbase_client.h:16` describes itself as "Diet-shaped
   endpoint usage". It is still 488 lines against the Health Tracker's 848. It carries a bespoke
   `PbRecordIdFromUuid`, and it lacks file upload, OAuth adoption, and session-expiry reporting.
   Fold the shared portion into `sync`. Do not raise a second library beside it.
2. **A shared gate script is a false friend.** All three gates print one pass line. The floors
   differ, 0.85 against 0.99, and the tools differ, OpenCppCoverage against `node --test`. The
   shared part is the one printed line, and one line is not a library.

**`media-capture` stays at two consumers.** Kelby's Christmas has no camera, no image cache, and
no asset manifest. The Stock Tracker has none of the three either. **Count neither of them
here.**

#### The Stock Tracker false friends

This paragraph exists so a later reader does not survey the Stock Tracker a second time. Four
capabilities read as shared and are not. `lib/settings.dart` is about sixty `SharedPreferences`
calls with no SQLite, so it is no `store` consumer. `lib/drive_sync.dart:9-15` writes one
`portfolio.json` into a Google Drive appdata folder and settles collisions by last writer on
`modifiedTime`, so it is no `sync` consumer. Authentication is Google OAuth, not PocketBase, so
it is no `auth` consumer. `lib/reconcile/` is 2,379 lines of brokerage-lot domain logic, and
product-spec §16.4 excludes exactly that.

#### Screening is a blocking precondition, not out of scope

Screening left the table above. product-spec §10.7 requires on-device screening. That is a
product requirement, so no plane may decline it.

No plane owned it when this document was first drafted. Brief 15 hands screening to brief 18.
Brief 18 hands it back, and then both hand it to a brief nobody has written. Zero
implementations exist in any of the four codebases.

**Screening now has a plane. It is Plane 8, at §6.8.1.** The interfaces, the frame-sampling
table, the classifier contract, and the tier-2 host are specified there. The split against the
shared `media-capture` library is at §6.8.8.

**The rule stands: no media promotion path and no share path ships until screening has an
implementation.** This blocks the promotion step and the share step only. It does not block
capture itself, because raw capture with correct timestamps is the thing nobody can recreate.
§6.8.9 draws the line, and Phase 4 enforces it with four gate assertions.

#### Two prerequisites

1. **Align the toolchains. DONE, 2026-08-14.** The Health Tracker is C++20 and Qt 6.11
   (`D:\Projects\Diet\CMakeLists.txt:5,36`). TripPlanner was C++17 and Qt 6.8. No shared C++
   target serves both until one moves. Kelby approved the move and BLUE executed it against
   the installed `C:\Qt\6.11.1\msvc2022_64` kit. The client now builds as C++20 against
   Qt 6.11.1 with a clean 136/136 build and no source change. The gate reports:

   ```
   PASS verify-ui  tests 11/11  coverage line 99.34 floor 99  branch n/a (MSVC reports no branch number)
   ```

   Changed: `client/CMakeLists.txt`, `client/tools/verify-ui.ps1`,
   `client/tools/check-qt-runtime.ps1`, `client/README.md`, `CLAUDE.md`. BLUE deleted the
   stale `client/build-android-x86_64/` tree. This prerequisite is closed.

   **The third C++ codebase costs one line.** Kelby's Christmas is already C++20
   (`D:\projects\xmas\qt\CMakeLists.txt:4`). `qt/CMakeLists.txt:19` declares a Qt 6.8 floor, and
   the application builds against Qt 6.11.1 today, so a raise of that floor is a one-line
   change. Make the change in the step that first shares a C++ target with it.
2. **Give the Health Tracker a coverage floor. Owned by Grok.**
   `D:\Projects\Diet\Tools\verify.ps1` runs build, ctest, qmllint, and a six-second smoke, and
   emits `VERIFY PASS`. It measures **no coverage at all**, so a refactor's blast radius in a
   shipped application is unmeasured. Kelby assigned this to a Grok session on 2026-08-14. **No
   C++ extraction lands before that floor reports a number.** This TDD does not schedule the
   work. It depends on it.

### 6.7 Plane 7 - the domain rules

**Job:** hold the business rules of the product as pure functions over domain values.

**The six-plane list had no home for the largest body of code in the repository.** Planes 1 to
6 name access, dispatch, derivation, the client, verification, and shared libraries. None of
them names where a packing recommendation, a cash plan, an entry requirement, a timeline
expansion, or a reminder schedule lives. Five libraries were therefore orphans, and the quota
engine would have been the sixth:

| Library | Owns |
|---|---|
| `pb/pb_hooks/packing_lib.js` | packing recommendation over climate and occasions |
| `pb/pb_hooks/cash_planner_lib.js` | cash need per country, per port day, per person |
| `pb/pb_hooks/entry_rules_lib.js` | entry regimes, document deadlines, visa prompts |
| `pb/pb_hooks/timeline_lib.js` | day and occasion expansion |
| `pb/pb_hooks/reminders_lib.js` | watch definitions and the notice schedule |
| `pb/pb_hooks/quota_lib.js` (new) | attribute quotas, product-spec §7.6 |
| `pb/pb_hooks/license_lib.js` (new) | source licensing, product-spec §9.5 |

**Three rules define the plane.**

1. **Pure, per I4.** No `app`, no clock, no `console`, no file. Every input arrives as an
   argument. `reminders_lib.js`, `cash_planner_lib.js`, `entry_rules_lib.js`,
   `timeline_lib.js`, `task_cutover_lib.js`, and `prompt_bundle_lib.js` already meet this.
   `reminders_eval_lib.js` does not, and §6.5 records why.
2. **Vocabulary is data, per I3.** Every enumeration and every rule table is a twinned pack
   under `data/*/packs/`.
3. **One shared shape, not seven copies.** The pack loader, the version literal, the country
   normalizer, and the prompt-object builder are written once.

**The quota engine is this plane, and it is not Plane 3.** It has no provider, no lease, and no
review step. It is deterministic and cheap. `quota_lib.js` exposes
`evaluate({packRules, targets, items, outfits, occasions})` and returns
`{feasible, shortfalls[], closingItem, assignment[]}`. One `routerAdd` read route loads
scope-filtered rows and calls the library. The schema already exists and the engine does not:
`attribute_packs` T3 (`002_collections.js:232-235`), `quota_targets` T3 (`:237-241`), and
`PARENT_OF.quota_targets -> attribute_packs` (`catalog.js:54`).

**The quota schema cannot express product-spec §7.6's own three examples.** `target` is a bare
number. "60% of evening outfits at formality 3 or more" needs a unit, a comparator, and a
subset filter. "At least two per required dress code" needs a group-by. "No more than three
from one colour family" needs a maximum. One number field cannot carry three shapes. The field
becomes a typed rule object before the engine is written.

**Split the twin mechanism for quotas.** Curated vocabulary uses the existing twin:
`data/attribute_quota/packs/*.json`, `pb/pb_hooks/attribute_quota_pack.js`, and
`tools/sync-attribute-quota.mjs` on `makeTwin` at `tools/sync-pack-twin.mjs:121`. User-authored
packs and targets stay rows. **The private pack is never a twin**, because a twin ships in the
source tree and I6 forbids that.

**Four repairs the audit found in the existing four libraries.**

- **Timeline has no pack.** `timeline_lib.js:85-224` is a 140-line `if` chain holding twelve
  occasion templates. Six packs are twinned; timeline is the one subsystem that never got one.
  `DAY_KINDS` includes `drive` and `rest`, and `:223` returns `[]` for both, so a legal day
  kind silently produces no occasions.
- **Five enumerations are written twice with no twin gate.** `documents.kind`
  (`002_collections.js:153`) against `DEFAULT_WATCH` (`reminders_lib.js:12-18`); `days.kind`
  (`:74`) against `DAY_KINDS` (`timeline_lib.js:20`); `occasions.kind` (`:102`) against
  `OCCASION_KINDS` (`:10-18`); `exposure` (`:112`) and `activity_level` (`:119`) against
  `timeline_lib.js:22-23`; `tasks.status` (`:187`) against `statusFromState`
  (`reminders_util.js:67-71`). A new document type is two code edits and a migration.
- **Hardcoded branch sets.** `COUNTRY_TO_REGIME` (`entry_rules_lib.js:19-25`) is a code table
  the pack must agree with. `resolveDeadline` (`:465-481`) and `isPassportKind` (`:493-499`)
  are hardcoded sets. `task_cutover_lib.js:16-18` keys policy on the substring `":cash_order"`.
- **`cash_planner_lib.js` and `entry_rules_lib.js` are the same program twice.** Both hold an
  `ACTIVE_*_PACK_VERSION` literal (`:11` and `:16`), a pack-loading validator (`:33-52` and
  `:43-55`), a static country map plus a case-fold index (`:14-31` and `:19-34`), a `normalize*`
  function with identical exact-then-alias-then-case-fold structure (`:57-73` and `:57-69`), a
  pack-iteration loop that emits prompt bags (`:175-301` and `:504-660`), and a
  1000-character detail truncation (`:420` and `:428`). That is about 120 lines of shared
  shape. `cmpDate` is byte-identical at `reminders_lib.js:51-55` and `entry_rules_lib.js:99-103`.
  Six copies of the prompt-object literal sit at `reminders_lib.js:251-268,295-306`,
  `cash_planner_lib.js:423-436`, and `entry_rules_lib.js:532-552,583-610,632-656`. This is gap
  S1 one layer earlier.

Two more findings belong to this plane and are recorded as gaps rather than repairs here. The
notice-to-task field map exists twice with fifteen fields each and nothing compares them
(`reminders_eval_lib.js:101-122` in production, `reminders_lib.js:316-339` in seeds and tests).
`passportMeetsRule` (`entry_rules_lib.js:358-401`) and `assertParentScope`
(`timeline_lib.js:424-429`) read as enforced rules and have no production caller.

### 6.8 Plane 8 - the media plane

**Job:** carry a captured photograph or recording from the device to a consented audience,
without ever crossing a scope boundary.

**It spans the client and the server, so it is a plane rather than a Plane 4 subsection.**
Screening runs on the device. Consent, promotion, albums, and backup run on the server. One
state machine covers both halves.

**A photograph enters the plane by one of two routes.** TripPlanner captures it, or the traveler
imports it from another camera application. §6.8.10 names the two source classes, and it records
the reference-only model this plane rejects.

#### 6.8.0 I6 binds client storage too

I6 was written against server exports. The device carries the same risk, and three device paths
move a derived artifact across a scope boundary with nobody's consent.

| Path | How the boundary is crossed |
|---|---|
| Android storage | A file written to shared storage, the gallery, or the `MediaStore` leaves the application. Every other application on the device then reads it, and a cloud photo backup uploads it. |
| EXIF and sidecar metadata | A derived image carries the origin scope, the subject, coordinates, and the device id in its own bytes. The file travels; the metadata travels with it. |
| Share targets | An `Intent` or a drag-and-drop hand-off gives the bytes to an application that has no scope model at all. |

**Three rules close them.**

1. **Every derived artifact lives in application-private storage.** No shared-storage write, no
   `MediaStore` insert, and no gallery scan. A per-scope subdirectory names the scope in the path,
   so a wrong-scope read is a wrong-path read and the test can see it.
2. **The writer strips metadata.** A derived artifact ships with EXIF, XMP, and every sidecar key
   removed, except the fields the traveler asked for. The stripper is an allow-list, never a
   drop-list, for the reason §6.8.2 already gives: a drop-list fails open on a new key.
3. **A share target is a promotion, and it goes through the §6.8.2 gate.** Handing bytes to
   another application is exactly the audience decision `share_proposals` records. No screen
   offers a raw share of an unpromoted artifact.

**Revocation reaches the device through a tombstone the client pulls.** Server-side revocation
deletes the promoted copy (§6.8.3), and the device still holds the bytes. `media_tombstones` is a
new collection, T1 and scoped, carrying `subject_ref`, `reason`, and `revoked_at`. Sync pulls it
on every reconciliation. The client deletes the local file, the cache entry, and the manifest row,
then acknowledges. **A tombstone is never soft-deleted and never expires**, because a device that
syncs after a long offline stretch must still learn about it. This is the device half of
product-spec §10.7 rule 5.

**The three rules above cover the write side. Import is the read side, and the same rules bind
it.** An import brings a photograph in from another camera application, per §6.8.10. Rule 1 puts
the imported bytes in application-private storage, under the per-scope subdirectory. Rule 2 strips
the metadata from every derivative of them. Rule 3 sends any share of one through the §6.8.2 gate.
An import is an inbound path, and no inbound path opens an exemption from a storage rule.

**A photograph imported into an existing row takes the scope of that row.** The traveler imports
into a day, an occasion, or a memory, and that row already names exactly one scope. The import
never sets a second scope, and the imported bytes never cross a scope boundary, per I6. A copy
into another scope is a promotion, and it goes through §6.8.2 like every other promotion.

**The library scan of §6.8.11 is the other import route, and it lands in the traveler's own
scope.** The scan correlates each item to a trip day, per §6.8.12. The day names the date and the
event; it never names the scope. §12 D29 records the ruling, and §6.8.11 states the reason. Both
routes obey the three rules above, and neither route crosses a scope boundary.

#### 6.8.1 Screening

No implementation exists in either application. Brief 15 K10 and brief 18 K5 both refuse the
work, and product-spec §10.7 requires it. §6.6 already records screening as a blocking
precondition. This is its plane.

Under `client/src/screen/`:

- `IFrameSampler` - `QVector<int> framesFor(kind, durationMs)`. Pure. It implements app-spec
  §10.2's table: first frame, last frame, one second to sixty seconds, two seconds after, plus
  scene change.
- `IMediaClassifier` - `QVector<Verdict> classify(const QImage&)`, with
  `Verdict { Class cls; float score; }` and
  `Class in { nudity, intimate_context, document, screenshot, medical, quality }`.
- `MediaScreen::screen(CaptureRecord) -> ScreenResult { state, verdicts[], firstFlagMs }`. One
  flagged frame holds the whole clip.

**Screening never runs on the capture write path.** Capture is radio-off and non-blocking, per
brief 15 K1 and K2. Screening is an idle job. It runs after the ledger row exists and before
any promotion call is admitted. A tier-2 classifier on dad2023 is a second `IMediaClassifier`
behind the same interface. Documents are the highest-value catch, so the document head runs on
every kind and its threshold over-flags, per product-spec §10.7 rule 6.

#### 6.8.2 The promotion gate

Brief 15 writes `screened: false`. Brief 18 K5 drops the key on ingest. Both are wrong for
three reasons. A boolean cannot express "still checking", and app-spec §10.2 forbids enabling
share by timeout. `false` conflates not-classified with clean. The key sits in a row a future
exporter would serialize, which I6 forbids.

Two orthogonal fields replace it. Neither one joins the `memories` row.

| Field | Home | Values |
|---|---|---|
| `screen_state` | the `index.json` entry, device only | `unscreened` \| `screening` \| `screened` \| `held` |
| `screens[]` | a new top-level `index.json` array, keyed by entry id | verdicts, scores, `firstFlagMs` |

Verdicts leave the entry row entirely. A **serializer allow-list** enforces that, never a
drop-list. A drop-list fails open on a new key, and I5 forbids that.

**Per-audience state is not local state.** product-spec §10.7 rule 4 makes approval per item
per audience, and that pair already exists as `share_proposals`
(`002_collections.js:295-305`), with `status in pending|approved|rejected|revoked` at
`:300-304`. The state machine lives on the server:

```
captured -> screening -> screened | held -> (per audience) pending -> approved -> published -> revoked
```

`held` is advisory. An owner override moves `held` to `pending`, and the application does not
warn twice.

**The admission check contradicted itself, and the fix is to move the check.** §6.8.1 admits a
promotion only after screening, and the table above puts `screen_state` on the device alone. The
server therefore cannot evaluate the condition it enforces. A client-side check is a user
interface affordance, and product-spec §2.3 forbids it as an access decision.

**Decision: the check runs on the server, and one value syncs.** The verdicts stay on the device.

| Value | Home | Syncs |
|---|---|---|
| `screens[]`: verdicts, scores, `firstFlagMs` | the device `index.json` | no. This is the sensitive detail, and no audience needs it. |
| `screen_state`: `unscreened` \| `screening` \| `screened` \| `held` | a new `media_screen_state` collection | yes, one row per memory |

`media_screen_state` is T4, so only the photographer reads it, and it is classified `never` in
`EXPORT_OF`. It carries `memory`, `state`, and `screened_at` and nothing else. The `memories` row
is untouched, so the I6 objection to a `screened` key on the entry row still holds.

The promotion route reads `media_screen_state` and admits `screened`, or `held` with an owner
override. An absent row reads as `unscreened` and the route refuses, per I5. A device that has not
synced its screening result cannot promote, which is the correct answer rather than a delay.

#### 6.8.3 Share, publish, and revoke

`share_proposals` is T4 (`collection_rules.js:37-43`), so only the photographer sees and writes
their own proposals. That is correct, because the photographer is the only consenter.
`docs/access-control-contract.md:325-340` already specifies promotion as a copy, because
`scope` is immutable.

Add `decided_at` (text), `published_memory` (relation memories, nullable), and `revoked_at`
(text) to `share_proposals`. The row is the consent record.

Approval writes a new row in `target_scope` with `source_memory` set
(`002_collections.js:277-283`) and stamps `published_memory`. Revocation deletes that copy and
stamps `revoked_at`. The original never moves.

**Known blocker, and its fix.** Contract §7.4 states that promotion cannot work while
`memories` is a single T4 collection, because a promoted copy in a shared scope stays
author-only. Resolve it with a separate **`published_media` collection, defined T1**, carrying
`source_memory` and `scope`. T4 `memories` stays the unpromoted default-deny store. **This is a
Plane 1 change and it lands in Phase 1.**

Revocation propagates only if two things hold. `album_media` (`:290-293`) must carry
`cascadeDelete` on `memory`, and gap C6 records that no cascade exists anywhere.
`albums.chapters` (`:287`) must hold day keys and layout only. **An embedded memory id or file
URL there is a cache that survives revocation** and defeats product-spec §10.7 rule 5.

#### 6.8.4 Albums per audience

`albums` is T1 with `audience_label` and `chapters` (`:285-288`). Audience membership is the
album scope's `members` list (`001_access_spine.js:50-56`). There is no second membership
concept.

Render resolves `album_media` joined to `published_media`, minus a new `album_exclusions` row
set of `album`, `memory`, and `reason`. The system evaluates that **server-side, inside the T1
scope rule**. product-spec §2.3 forbids a client-side filter for exactly this. Exclusion is
reversible. Revocation is not.

#### 6.8.5 Purge

Brief 18 K12 already specifies device trash at 7 days, `purgeExpired` writing a tombstone,
`ingestRemote` refusing a tombstoned id, and `listVisible` and `listTrash` never returning one.
Three additions:

1. Purge deletes the media file, the poster, and the `entries` row. It **must not** delete that
   entry's `clocks[]` observations. The DeviceClock reading is the one record nobody can
   recompute.
2. Purge must never delete a `published_media` row or another traveler's copy, per product-spec
   §10.6 rule 5. Un-sharing is revocation.
3. `isProtected` gates on hero, album, and wardrobe links, per product-spec §10.6 rule 3. Brief
   18 K18 hardcodes `false`, which is correct only while no album exists.

#### 6.8.6 The export chokepoint - where I6 is enforced

I6 has one enforcement point, and both licensing and the private pack use it. Build it once.

- **M1.** Add `EXPORT_OF: { <collection>: "shareable" | "scoped-only" | "never" }` to
  `catalog.js`. The generic table validator of §6.2 validates it at boot. An unlisted
  collection defaults to `never`, per I5.
- **M2.** `tools/pipeline/publish.mjs` takes a mandatory `--scope`, refuses any row whose
  `scope` differs, and consults `EXPORT_OF`. The filter lives in shared code, so no tool can
  forget it.
- **M3.** Extend the contract §8 test from read to export. Run every export tool and every
  backup tool with Scope B populated, and assert that no Scope B row, byte, or manifest entry
  appears.

**Classify the three unscoped collections, or the offline download cannot happen.** `facts`,
`places`, and `sources` are T5 and carry no scope. The `never` default blocks them, and §6.4.15
tier 2 must pre-download them. product-spec §17.3 priority 5 requires that download.
`scoped-only` is meaningless for a row that has no scope, so each one is classified by hand.

| Collection | Class | What ships, and what does not |
|---|---|---|
| `places` | `shareable` | Reference geography. A port is the same port for every traveler. |
| `facts` | `shareable`, licence-checked | The folded value ships. `mayRedistribute(source)` decides per source and `attributionFor(source)` rides along, per §6.3b. A fact whose source forbids redistribution is dropped, and the drop is reported, per I5. |
| `sources` | `shareable`, attribution fields only | `name`, `url`, `attribution`, and `class` ship. `may_store_raw`, any credential, and the fetched bytes never ship. |

**`shareable` never means unfiltered.** Every `shareable` collection still passes M2's `--scope`
filter. On a T5 collection that filter is vacuous, because no row carries a scope, so the licence
check is the whole gate. That is why `facts` and `sources` are classified with a qualifier and
not with a bare word.

#### 6.8.7 Per-scope backup

`tools/backup-export.mjs`, one process invocation per scope, run on SERVER-2019.

A new collection `backup_targets`, T3 and therefore owner-only (`001_access_spine.js:43`),
carries `scope`, `provider`, `account_id`, `folder_id`, `token_ref`, `encrypt` (bool,
default false), `key_ref`, `last_run_at`, and `last_verified_at`.

**A destination is a cloud account, not a file path (Kelby, 2026-08-15).** `provider` is
`google_drive`. `account_id` names the Google account the traveler connected. `folder_id`
names the destination folder inside that Drive. `token_ref` names the stored OAuth token in
the credential store below; it is a reference, never a token. The former `destination_path`
field is superseded, with Kelby's own OneDrive destination, on 2026-08-15. The app offers the
connection at first run, after invite redemption, per `app-spec.md` §3.5.

**TripPlanner uses its own Google OAuth client, and never the Stock Tracker's.** Gap C37
records a committed Google OAuth client secret in that separate repository. TripPlanner's
client secret is not committed; it lives in the credential store below, with the refresh
tokens.

**The OAuth scope is the narrowest scope that does the job:
`https://www.googleapis.com/auth/drive.file`.** That scope reaches only the files the
application itself created, plus a file or folder the traveler picked through Google's own
picker. It reads nothing else in the traveler's Drive. `folder_id` therefore names a folder the
exporter created, or one the traveler picked. The broad `drive` scope is refused: a backup writer
has no reason to read a document it did not write, and a wrong read is the accident §4.1 asks the
architecture to prevent. The scope is pinned here, so no later session widens it for convenience.

**Google Photos is never a backup destination.** Android backs a photograph up to Google Photos,
and this backup writes to Google Drive. The two are separate products that share one storage
quota, and Drive for desktop stopped pushing photographs into Photos on 2026-08-10. A traveler who
sees their camera roll inside Photos therefore holds no TripPlanner backup. `provider` stays
`google_drive` for that reason, and a Photos album never satisfies §14.6.

**The access kernel enforces scope filtering. The exporter never does.** The exporter
authenticates as a member of the scope it exports and reads through the ordinary API rules. It
never runs as superuser. A superuser export with a `WHERE scope = ...` clause is exactly the
leak path product-spec §2.3 names. The post-condition is fail-closed, per I5: assert that every
exported row's `scope` equals the target, and abort the whole export otherwise. The gate test
runs the export as Clint and asserts zero Scope B rows.

Encryption is per scope and off by default, per product-spec §14.6 rule 2. A scope with no
`backup_targets` row is reported as unbacked. It is never defaulted to Kelby's Google Drive,
per §14.6 rule 3.

**Size the destination against these numbers.** About 200 selected shots per traveler is about
900 MB, and four travelers give about 3.6 GB, per §6.8.10. A free Google account gives 5 GB since
March 2026, or 15 GB if the account has a phone number linked. One traveler's media therefore fits
a free account, and the app reports the space a backup needs against the space available. That
report informs the traveler and gates nothing, per §12 D26.

**`backup_targets` replicates to ops configuration outside `pb_data`.** The collection stays,
because it is the row the access kernel filters and it prevents the cross-scope backup accident.
It is also stored inside the database it exists to protect. A database loss would therefore
destroy the list of destinations at the moment that list is needed. The exporter writes the
current target list to an ops configuration file on SERVER-2019, beside
`register-and-start.ps1` and outside `pb_data`, on every run. The collection stays authoritative
for the running system, and the file is the copy a restore reads. The file carries the provider,
the account, the folder, and the two references only. It carries no key, no OAuth token, and no
other credential.

**The exporter's credential store, named.** Member authentication with no named store is not yet
a design. One store answers it: a DPAPI-protected credential file in the same ops directory, read
by the exporter under the SERVER-2019 service account, with one lookup key per scope. Three rules
bind it.

- **No credential appears in a source default.** §6.3 already bans a baked production host, and
  this is the same rule for the same reason.
- **No credential lives in `pb_data`.** A database backup must never carry the credential that
  reads the database.
- **A missing credential aborts the export for that scope and reports it**, per I5. The exporter
  never falls back to superuser and never skips the scope in silence.

`key_ref` and `token_ref` on `backup_targets` each name a row in this store. Both are
references, never a key and never a token. The store also holds TripPlanner's own Google OAuth
client secret, so no source file carries it.

#### 6.8.8 The split against `media-capture`

| Shared library (Phase 5 step 5.4) | TripPlanner only |
|---|---|
| The atomic ledger and unmatched-file recovery (brief 15 K25), one row per pending upload | `scope_kind`, `ship_at`, `clocks[]`, day and occasion binding |
| `IUploadQueue`, the cache root, the thumbnail prune | `share_proposals`, `published_media`, albums, exclusions |
| `IFrameSampler`, `IMediaClassifier`, the bundled models | The verdict-to-promotion mapping and the `held` policy |
| Tombstones as a ledger primitive | Per-scope backup, `backup_targets`, the exporter |

A nutrition tracker photographs prescriptions, so document and screenshot detection generalize.
Consent does not generalize. Consent needs scopes, and the Health Tracker has none.

**`media-capture` covers photo, voice, and video, and `speech` is separate.** One `MediaCapture`
API serves all three media. A medium is a row in a media-kind table, never a class and never a
library, per I3. `speech` is a different library because it produces a different thing:
`media-capture` produces files, and `speech` produces text. §6.6 records the owner's ruling of
2026-08-15 and rejects a `voice-capture` library by name.

**The Health Tracker half is a cache, and it is mis-scoped for this plane.**
`D:\Projects\Diet\src\services\cookbook\cookbookimagecache.cpp:27-29,65-72,99-121` is a cache
over an injected `cacheDir`. It contains no camera, no picker, and no import. Its photo capture
is QML only, at `D:\Projects\Diet\qml\addfood\CameraCapture.qml`, and no video recorder exists
anywhere in that tree. TripPlanner therefore authors `media-capture` and the Health Tracker
adopts it second.

**Neither front end exists, and neither is owned.** app-spec §3.3 needs two: capture on the
phone, and folder plus drag-and-drop import on Windows. No application in the four codebases
ships either one for this plane.

#### 6.8.9 Build order inside the plane

**Nothing here waits for the sailing.** One ordering constraint remains, and it is a dependency
rather than a date: **no promotion path and no share path lands until screening has an
implementation.** §6.6 states that rule and Phase 4 enforces it with the four assertions below.

**First:** capture, the local ledger with `screen_state = unscreened`, trash plus tombstones,
`TimeDomain`, `IPlatformServices`. Raw capture with correct timestamps is the one record nobody
can recreate, so it goes first.

**Second, gated on screening:** classifiers, promotion, `published_media`, albums, exclusions,
backup export.

**Until the second group lands, the minimum that keeps media safe is negative, not positive.**
Four gate assertions carry it:

1. No code path copies a `memories` row into another scope.
2. `memories` stays T4.
3. No exporter exists.
4. `screens[]` is absent from every serialized payload, and `screen_state` appears on
   `media_screen_state` and nowhere else.

An unscreened, unpromoted photograph in a personal scope is the correct resting state until
promotion lands.

#### 6.8.10 Media source classes

**Kelby ruled this on 2026-08-15**, and §12 D27 records the ruling. He asked whether the
application needs its own copy of a photograph, or whether it could point at the copy in his
Google account. The answer splits by how the photograph was taken.

| Class | What it means | Where the original lives |
|---|---|---|
| `app_capture` | The traveler took the photograph through TripPlanner. | The device and the server only. §6.8.0 rule 1 keeps it out of the camera roll, so Google never holds it. The server copy is the only copy, and it is not a duplicate of anything. |
| `imported` | The traveler took the photograph with another camera application, then picked it for the trip. | Google Photos holds one copy. TripPlanner imports a second, at full resolution. |

**`source_class` is a field on the media row, never a branch in code, per I3.** A third source,
such as a scanner or a file another person sends, is a third value in the same field. Every rule
in this plane reads the field; no rule forks on it.

**Import is selective, and it takes the full resolution.** The traveler picks the photographs that
become trip memories. The application never imports a whole camera roll, and it never downscales
on import. The print size sets that rule. A full-page photograph in the Blurb 10 by 8 album needs
about 3000 pixels on the long edge for 300 DPI. A 2048 pixel copy gives 205 DPI and prints soft. A
phone original carries about 4000 pixels, so the original is the thing worth keeping.

**The storage cost is affordable, and these are the numbers to check it against.** About 200 of
800 shots per traveler become memories. That is about 900 MB per traveler, and about 3.6 GB for
four travelers, against a 78 TB pool. A reader who measures a different figure has found either a
changed import rule or a defect.

**What an imported row stores besides the bytes.** It stores the original filename, the capture
time, and the device. A person can use those three fields to find the Google copy by hand. The
application cannot fetch that copy, for the reasons in the rejected design below. The three fields
are a trail for a person to follow, never a handle for the application to call.

**Display derivatives and thumbnails are renderings, not duplicates.** The pipeline generates each
one from whichever original the application holds, and it treats both source classes the same way.
Every derivative obeys §6.8.0 rule 1 and rule 2, so it lives in application-private storage with
its metadata stripped.

**Rejected: point at the Google original instead of holding a copy.** A later reader will propose
this design again, so this document records the facts that kill it. A session verified every one
of them against current Google documentation on 2026-08-15.

| Fact | Effect |
|---|---|
| Since 2025-03-31 a third-party application cannot enumerate or address a photograph the stock camera application took, through the Google Photos APIs. The library scopes are withdrawn, and the sharing endpoints return 403. | There is no library to list and no item to name. The application cannot even find the photograph it would point at. |
| An item picked through the Photos Picker returns a base URL. The documentation calls that URL active for 60 minutes and says not to store it. Whether a picked item id stays stable between sessions is undocumented. | The application cannot reliably fetch the original later. A reference is not a substitute for a copy. |

**The reference-only model fails three ways, and each one breaks an invariant.**

1. **It shows nothing at sea.** There is no network on the crossing, and the phone's own upload to
   Google has not run either, so neither end holds the photograph the reference names. I2 requires
   the local database to answer without a network.
2. **It puts visibility under a Google sharing setting.** The application can neither read that
   setting nor set it, so the audience of a trip photograph would stop being the application's
   decision. I1 governs who sees a row, and I6 governs which scope an artifact may reach. A
   reference breaks both.
3. **It dangles in silence.** Somebody tidies their photograph library six months later, and the
   trip loses the picture with no message. I5 forbids that silence.

**Design principle D11 does not rescue this design.** D11 removes a control aimed at an attacker.
A mis-shared album is an accident, and an accident is the failure D11 keeps controls for. §4.1
states the same thing directly: the principle removes work aimed at an attacker, and it removes no
work aimed at a mistake.

#### 6.8.11 The device library scan

**Kelby ruled this on 2026-08-15.** §12 records the three rulings as D28, D29, and D30. The
application scans the device library on every open. It shows the traveler the new photographs and
the new video from the trip. It groups near-identical frames, and it suggests one frame per group.
The traveler approves, and the application imports the approved items. Each imported item
correlates to a trip day and, where one window contains it, to an occasion. §6.8.12 states the
correlation rule.

**The scan writes `imported` rows and adds no source class.** §6.8.10 defines the class, and this
subsection adds no third value and no second code path. The scan is the user interface over the
import route §6.8.0 already binds. `source_class` stays a field, per I3.

**Video is in scope from the first version.** D16 already rules that a medium is a table row and
never a class, and D30 applies that ruling here. A video carries the same capture metadata as a
photograph, so step A of §6.8.12 reads it unchanged. The near-duplicate hash and the sharpness
score run on the poster frame. Video that waits for a second version would need a second scan, a
second review tray, and a second import path, which is the copy defect I3 forbids.

**Where the scan runs.** It runs on a worker thread, on every open. It never blocks the interface,
per I2. The interface paints the trip from the local database while the scan runs behind it, and a
slow library delays only the review tray.

**Every step is local.** The table names them in order.

| Step | What it does | What it reads |
|---|---|---|
| Library query | Lists items newer than the last scan mark. | The device library index |
| Metadata parse | Reads the EXIF and container tags step A of §6.8.12 needs. | The item's own bytes |
| Near-duplicate hash | Groups near-identical frames into one group. | The pixels |
| Sharpness score | Picks the frame the application suggests for each group. | The pixels |
| Day and occasion lookup | Applies §6.8.12 steps B and C. | The local `days` and `occasions` rows |
| Byte copy | Copies the approved original into application-private storage, at full resolution. | The item's own bytes |
| Index write | Writes the `index.json` entry with `screen_state = unscreened`. | Nothing remote |

**The whole feature works with no network.** No step in the table opens a socket, and every input
sits on the device. This is I2 read at its strongest: the traveler imports a photograph at sea, on
the crossing, with the radio off, and the review tray behaves the same way it behaves in port.

**One step can fail without a network, and its cause is local data rather than connectivity.**
Step B of §6.8.12 fails when a `days` row lacks its offset. It then fails closed: the item takes
no day, and it waits for the traveler to choose one. Gap C13 covered the schema half of that
dependency. Step 1.16 refuses a missing `ship_time_offset_min` key on the request body and on
push `changed`. Gap C45 covered the data half and resolved on 2026-08-15.

**An imported item takes the traveler's own scope, never the shared trip scope.** The item is
private until a deliberate act shares it, and that act is a promotion through the §6.8.2 gate.
D11 gives the reason. A photograph that reaches four people cannot be unseen, and that permanent
accident is exactly the failure D11 keeps controls for. §4.1 states it: the principle removes work
aimed at an attacker, and it removes no work aimed at a mistake. A default of the trip scope would
publish every candid frame, every screenshot, and every accidental shot to three other people
before the traveler saw the review tray.

**Invariant I6 holds on import.** The bytes move from the device library into one scope, and they
enter no second scope. The correlated day gives the item a date and an event; it does not give the
item a scope. Nothing derived from the item, and no thumbnail of it, reaches another scope until a
promotion admits it.

**Screening runs after the index row exists, and before any promotion or share is admitted.** It
does not run before the import, and it does not run during the import. §6.8.1 already states the
timing for capture, and import takes the same timing for the same reason.

**The reason is that the review tray protects nobody.** The tray shows the traveler photographs
that already sit on the traveler's own phone, taken by the traveler's own camera. Screening there
would hide from a person what that person already holds. Promotion is the boundary that matters,
because promotion is the first moment another person can see the item. §6.8.2 is that gate, and
`screen_state` on `media_screen_state` is the value the server checks there.

#### 6.8.12 The correlation rule

This is the part of the scan most likely to be got wrong, so every clause below carries its
reason. Correlation runs in three steps, and each step consumes the step before it.

**Step A. Resolve one UTC instant.** Read the four sources in this order, and stop at the first
one that resolves. Each source carries a confidence, and the confidence rides on the index row.

| Order | Source | Confidence | Why it ranks here |
|---|---|---|---|
| 1 | EXIF `DateTimeOriginal` with `OffsetTimeOriginal` | high | The two tags together name the local instant and the offset the camera recorded at that instant. The conversion to UTC adds no assumption. |
| 2 | `GPSDateStamp` with `GPSTimeStamp` | high | Both are UTC by definition, so the instant needs no offset at all. It ranks second only because fewer items carry it. |
| 3 | `DATE_TAKEN` | low. It is order 4 refined, not a third source. | The value is milliseconds from the epoch, in UTC, and it is zone-independent. `ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java` name where its offset came from, in order: `OffsetTimeOriginal`, then GPS time, then the file modification time rounded to 15 minutes and refused past 24 hours, then null. Order 1 consumes the first case and order 2 consumes the second. A `DATE_TAKEN` that answers here therefore carries an offset the platform derived from the file modification time. |
| 4 | File modification time | low | It records the last write, not the exposure. A copy, an edit, a restore, or a sync moves it. It is a floor, not a fact. |

**Order 3 is order 4 with a refinement, so record where its offset came from.** BLUE verified this
against the Android source on 2026-08-15. The earlier ranking called order 3 an independent source
at medium confidence, and that was wrong. Write `offset_source = mtime_derived` on the index row,
beside the confidence. Also record that the value is **re-derivable**: Android computes it again on
a re-scan, so a file touch can move the answer after the traveler read the first one. An
independent measurement cannot move that way. This one can.

**The exact path is narrow, and everything else is an estimate.** Two kinds of item resolve
exactly. The first is a photograph whose camera writes `OffsetTimeOriginal`. The second is a
photograph that carries GPS timestamps. Orders 3 and 4 both rest on the file modification time, so
both produce an estimate. This sets the expectation for the whole feature: most items carry an
estimate, and every later step must carry an estimate without painting it as a measurement.

**The device's current time zone is never consulted, at any step.** It is not a fifth source, it
is not a tie-breaker, and it never fills a missing offset. The device zone is the zone the phone
sits in now, not the zone the camera sat in then. A traveler who flies home and then opens the
application would restamp the whole trip against a zone the trip never visited.

**Gap C13 is the record of that mistake in this project.** It exists because a reader may take an
absent `ship_time_offset_min` for zero, and a clock assumption then substitutes for a measurement.
§6.4.3 answers it in the same direction: `offsetFor` returns `nullopt` rather than `0`, so a
missing offset paints a blocked state instead of a wrong time. **A wrong hour is unrecoverable.**
The true offset dies with the moment. No later step can derive it, no re-scan can recover it, and
no traveler can testify to it a week later.

**The itinerary never decides a zone, and it does corroborate a measured jump.** Kelby asked
whether the itinerary could decide the zone, so the answer belongs here. The two clauses below
divide the one job the itinerary may take from the one it may not.

1. **It never adjusts a phone's displayed time.** The itinerary knows when the **ship** advances
   its clock. It says nothing about when a **phone** changes its zone. At sea with the radio off, a
   phone's zone does not change at all. Using the itinerary to adjust a displayed time writes an
   assumption where a measurement belongs. Gap C13 is the record of that mistake in this project.
2. **It corroborates a clock jump the client already measured.** The reference trip advances the
   ship clock by exactly 60 minutes on six scheduled nights; the constant
   `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`
   holds the table. A measured 60-minute jump on a scheduled night is explained. The same jump on an
   unscheduled night is not. The itinerary never narrows a value inside a gap. It agrees or
   disagrees with a measurement somebody already took.

**The ladder that implements this rule lives in design brief 15.** This section states the rule.
`D:\projects\tripplanner\docs\design-brief-15-capture.md` K39 section 3 states the ladder, as seven
rungs. R0 is a self-dating file. R1 and R2 are epoch timestamps inside a no-jump bracket, trusted
and untrusted. R3 is the invariant-day test above. R4 is the anchor-recorded zone. R5 is the jump
bracket. R6 fails closed. Edit the brief when a rung changes. Edit this section when the rule
changes. Neither document restates the other's half, so one ladder never carries two vocabularies.

**Rungs R1, R2, and R5 need a counter that keeps counting through sleep, and Windows has no
verified one.** Those three read elapsed time across a device sleep. R0, R3, R4, and R6 read none,
so all four stay live on Windows. Android gives `SystemClock.elapsedRealtime()`, which counts while
the device sleeps. The Windows equivalent is unverified in this client today. **R1, R2, and R5
therefore stay disabled on Windows until the brief 15 check W4 verifies such a counter.** The
reason is the size of the error: a counter that stops during sleep loses the whole night, so the
client reads every night as an eight-hour jump and writes a clock correction that never happened.

**Step B. Resolve the trip day.** Day D covers the half-open UTC interval below.

```
[  D 00:00 - offset(D)  ,  (D+1) 00:00 - offset(D+1)  )
```

`offset(D)` is the ship-time offset of day D, in minutes from UTC. It is
`days.ship_time_offset_min` today, and Phase G renames it with the rest of the `ship_time`
vocabulary, per D14. The interval is half-open, so the start instant belongs to D and the end
instant belongs to D+1. No instant lands in two days, and no instant between the first and the
last day lands in none.

**The end boundary reads the next day's offset, never the current day's.** The traveler reads the
new day's clock at the moment the new day starts, so `offset(D+1)` is the offset that defines that
moment.

**On an eastbound sea day the interval is 23 hours, not 24.** The ship advances its clock overnight
on most Escape sea days. The constant `ESCAPE_SHIP_TIME_OFFSET_MIN` in
`D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` holds the frozen table, and it runs from
-240 to +120 minutes. It carries the 17 trip days and one closing row for 2026-10-13. A day whose successor advances one hour is 23 hours long. A
westbound crossing gives the mirror case at 25 hours.

Two errors follow from that, and both are forbidden:

1. **Never add 24 hours to the start to get the end.** That computes a 24-hour day, so every
   eastbound advance pushes an hour of one day into the next day.
2. **Never use one fixed offset at both ends.** Using `offset(D)` at the end boundary is the same
   error written a second way, and it produces the same wrong hour.

**Run the invariant-day test before you fail closed.** An estimate carries a set of candidate
offsets rather than one. Map the reading under every candidate, and read each result through the
interval above. Then apply the two rules below.

1. **Every candidate lands on the same trip day.** Publish that day as a fact, and leave the
   ship-clock hour blank. The day is the one value every candidate agrees on.
2. **The candidates split across two days.** Publish nothing. The item takes no day, and it waits
   for the traveler to choose one.

**Never interpolate the hour.** The test publishes what the candidates agree on, and it publishes
nothing else. A midday photograph collapses this way, because an hour either side of the reading
stays inside the same day. A photograph near midnight does not collapse, because one candidate
lands on one day and the next candidate lands on the next. The test therefore earns its place: it
settles the items it can settle, and it guesses on none of them.

**If either offset is missing, fail closed.** The item takes no day, and it waits for the traveler
to choose one. **Never fall back to zero, to UTC, or to the device zone.** All three read as an
answer and carry no measurement, and I5 forbids a path that fails open. §6.4.3 already binds the
client to the same behavior.

**This creates a data dependency, and it must hold before the sailing.** Every `days` row needs its
offset, and the end boundary of the last trip day needs the offset of the day that follows the
trip. Gap C13 covered the schema half. Step 1.16 refuses a missing `ship_time_offset_min` key on
the request body and on push `changed`. The field stays `required: false`, because PocketBase
number required bans `0`. The reader already fails closed.

**The data half is closed.** Gap C45 covered it and resolved on 2026-08-15.
`ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` now
carries a closing row for `2026-10-13`, and
`D:\projects\tripplanner\tests\timeline\ship_time_offset.test.js` pins it with two tests. **The
history is worth keeping, because it shows how the rule bites.** Before that row existed, the last
day's end boundary asked for an offset the table did not hold, and the day test broke for the
whole of `2026-10-12` rather than for its last hours alone. The interval needs both ends, so a
missing `offset(D+1)` refuses every instant on day D. No rung of step A rescues that, because the
failure sits in step B: a high-confidence EXIF instant fails there exactly as an estimate does. A
later trip therefore extends its own offset table one day past its end, or it loses its
disembarkation day the same way.

**Step C. Resolve the occasion.** Convert the instant to ship time with the day from step B.

```
t_ship = t_utc + offset(D)
```

Then read the occasion windows of day D:

| Case | What the application suggests | Why |
|---|---|---|
| The instant falls inside exactly one occasion window | That occasion | One window contains it, so one event is the answer. |
| The instant falls inside two or more windows, because the windows overlap | Neither one | An ambiguity is not a decision the application may take on the traveler's behalf. Two windows over one instant mean the application cannot know which event the item belongs to. |
| The instant falls between two windows, inside neither | Neither one. **Never the nearer window.** | Proximity is not membership. A photograph taken ten minutes before dinner is not a dinner photograph, and snapping to the nearer window would invent an event the traveler never confirmed. |
| The instant falls inside no window at all | Nothing. The day stands, and the occasion stays null. | A photograph taken between two events is still a photograph taken on that day. Discarding a correct day to punish a missing occasion loses information the application did resolve. |

**The application never writes an unconfirmed occasion.** A suggestion is a suggestion until the
traveler approves it. The occasion drives the caption, the album, and the story the trip tells, so
a wrong occasion written silently propagates into every derived artifact that reads it.

**Step C needs step B.** Without a day there is no offset, so there is no ship time and no window
to test. An item with no day therefore carries no occasion suggestion either, and both wait on the
traveler's choice of day.

### 6.9 The conflict mechanism

This is a mechanism, not a plane. It spans Plane 1's schema, Plane 4's repository, and the
`sync` library of Phase 5 step 5.3. §12 records the decision it replaces.

**What exists today.** `conflicts` sits at `pb/pb_migrations/002_collections.js:307-314` on
template T1, with `entity_ref` (text 200), `field` (text 80), `versions` (json),
`participants` (relation users, maxSelect 50), `thread` (json), `resolution` (text 200), plus
T1's `scope` and `created_by`. **Nothing writes it.**

The Health Tracker's last-write-wins rule is two file-local free functions over
`(local, remote)` JSON, at `D:\Projects\Diet\src\sync\syncengine.cpp:51` and
`sqlsynclocalstore.cpp:445-452`, called at `syncengine.cpp:1074` and
`sqlsynclocalstore.cpp:547,560,573,586,599,615`. product-spec §13.2 forbids last-write-wins.

#### 6.9.1 Detection - base revision plus changed-field set

Add `rev` (integer) to every synced collection. The server increments it on each write. `rev`
is a causal marker, because PocketBase is the single authority and a total order therefore
already exists. A version vector solves multi-master and buys nothing here, at one entry per
device per row. Per-field timestamps are cheaper and wrong: they record when two edits
happened, never whether the second writer saw the first.

The local store keeps three values per dirty row: `base_rev`, `base_json` (the changed fields
as they stood at `base_rev`), and `dirty_fields`. The push envelope carries `uuid`, `user_id`,
`updated_at`, `deleted`, `device_id`, plus `base_rev` and `changed`.

**The merge has one server surface: `POST /api/tp/sync/push`.** The route takes the envelope,
runs the merge, appends the versions, opens or updates the conflict row, writes
`contested_fields`, and returns a per-field outcome. It is the only place the three-way merge
runs.

**The merge never runs on an `app.save()` model hook.** A model hook has no request body, so
`base_rev`, `base_json`, and `changed` are unreachable from it. §6.1 already records that
`requestBody(e)` does not exist on a model hook. A merge attempted there would compare a row
against itself and silently apply every write, which is last-write-wins under another name. The
access kernel still fires on every `app.save()` the route makes, so I1 holds by construction and
the route repeats no access decision.

The server runs a three-way merge per changed field `f`:

| `base_rev` against `rev` | server `f` against `base_json[f]` | Outcome |
|---|---|---|
| equal | - | sequential: apply |
| lower | equal | independent: apply, merges |
| lower | differs, incoming equals server | convergent: apply, no conflict |
| lower | differs, incoming differs | conflict on `f` |
| envelope `deleted`, `base_rev` equal | - | sequential delete: apply |
| envelope `deleted`, `base_rev` lower, server row changed | - | conflict on `__deleted` |
| not deleted, `base_rev` lower, server row deleted | - | conflict on `__deleted` |

**Delete against edit, which the first draft omitted.** The envelope carries `deleted` and
`ConflictSite` had no delete case. One rule covers both directions: **a delete never wins over an
unseen edit.** The row survives, `contested_fields` gains the sentinel `__deleted`, and a conflict
row opens with `field: "__deleted"`. The deleting device sees its delete did not settle, and the
editing device sees its row marked contested. A person then chooses. A server-side delete that
meets an incoming edit restores the row the same way, and the tombstone joins `versions[]` rather
than replacing the edit.

`ConflictSite` gains the case:

```cpp
enum class ConflictSite { RowApply, NaturalKeyOccupant, RowDelete };
```

**What the field holds while it is contested.** The table above stops at "conflict on `f`" and
never says what a reader sees. One rule answers it.

- **The server row keeps the value it already held.** The incoming value is appended to
  `versions[]` and is not applied. `contested_fields` gains `f`.
- **Every other device paints the server value with the contested marker**, never as settled.
  product-spec §13.2 rule 6 requires that marker.
- **The writing device keeps its own value on screen**, also marked contested, per §6.9.7 step 5.
- **Neither value is the answer.** `resolved_value` on the `conflicts` row stays empty until a
  person decides, and only that decision clears `contested_fields`.

Two devices therefore paint different values for one field at the same moment, and both paint the
marker. That is the intended behavior. Nothing is discarded, and no screen claims a settled value.

One schema constraint makes "photographs merge" free: any set-valued thing is child rows, never
a JSON array on the parent. Where an array must stay, the spec names it in `mergeSetFields` and
the policy unions it.

#### 6.9.2 Granularity

Field-level. The wire format is a partial `changed` map, not a whole-row PUT. The local store
gains `base_rev`, `base_json`, `dirty_fields`, and `contested_fields`.
`D:\Projects\Diet\src\sync\isynclocalstore.h:66-70` mandates a verbatim whole-row
`applyRemote`, so a field-subset overload is required.

#### 6.9.3 `IConflictPolicy`

```cpp
enum class ConflictSite { RowApply, NaturalKeyOccupant };
struct ContestedField { QString field; QJsonValue local, remote;
                        QString localBy, remoteBy, localAt, remoteAt; };
struct ConflictContext { const SyncCollectionSpec *spec; ConflictSite site;
                         QJsonObject local, remote, base;
                         QStringList localDirtyFields; qint64 baseRev = 0; };
struct ConflictDecision { enum class Action { ApplyRemote, KeepLocal, ApplyMerged, Preserve } action;
                          QJsonObject merged; QVector<ContestedField> contested; };
class IConflictPolicy { public: virtual ~IConflictPolicy() = default;
                        virtual ConflictDecision Decide(const ConflictContext &) const = 0; };
```

`RemoteEnvelopeWinsPolicy` is a thin adapter, and the Health Tracker's behavior stays
byte-identical. `ConflictRecordPolicy` returns `ApplyMerged` with a contested list, and returns
`Preserve` at `NaturalKeyOccupant`. It never performs the soft delete at
`sqlsynclocalstore.cpp:508-520`.

**Registration is data, per I3.** `SyncCollectionSpec` gains `conflictPolicy`, `autoResolve`,
`mergeSetFields`, and `ignoreFields`. The table is a twinned pack:
`data/sync/packs/conflict_policy.json` to `pb/pb_hooks/conflict_policy_pack.js` to a client
resource, synced by `tools/sync-pack-twin.mjs`. "Money and bookings never auto-resolve" is
`"autoResolve": false` on the expenses, bookings, and cash specs. No branch names a collection.

#### 6.9.4 The conflict record lifecycle

The server hook opens one row when the merge finds a contested field. `entity_ref` stays
`"<collection>/<uuid>"`. `versions` is append-only, holding
`[{ rev, value, by, at, device_id }]`. That array is the "nothing is discarded" guarantee.

Fields to add to `conflicts`: `subject_collection` (text, indexed), `status` (select
`open|proposed|agreed|resolved|overridden`), `base_rev` (number), `proposal` (json
`{value, by, at, agreed_by[]}`), `owner_decide_after` (date), `decided_by` (relation users),
`decided_at` (date), `decision_reason` (text 500), `resolved_value` (json, because `resolution`
at 200 characters cannot hold a typed value), `auto_resolvable` (bool, copied from the spec at
creation so the sheet cannot offer a control money must not have), and `notified_at` (date).
Add a unique index on `(subject_collection, entity_ref, field)` where `status != "resolved"`.

`participants` is the union of `versions[].by`. It is not scope membership. T1 denies a
non-editor participant the reply, so **add template T6**:

```
@request.auth.id != ""
  && scope.members.id ?= @request.auth.id
  && ( participants.id ?= @request.auth.id || scope.owners.id ?= @request.auth.id )
```

**The membership conjunct is load-bearing.** Without it, `participants` alone grants read, and a
person removed from a scope keeps reading `versions[]` on every conflict they ever touched. That
widens past scope membership, which I1 forbids. `conflicts` is T1 and carries a `scope` field, so
the conjunct is available and costs nothing. A removed participant loses the sheet and keeps
their entries in `versions[]`, which is correct: the record survives, the reader does not.

#### 6.9.5 Propagation

**Denormalize; do not query.** Every synced collection gains `contested_fields`, a json array,
written by a `conflicts` entry in `catalog.js` `AFTER_WRITE` and carried by ordinary sync.
`define()` adds the column to all collections at once, beside the `created` and `updated` work
of gap C3. A ViewModel answers `isContested(field)` from the row it already holds. Only the
sheet reads `conflicts`, and only on a tap.

#### 6.9.6 Notification

Recipients are the `push_tokens` rows whose `user` is in `participants`.

**Blocker, observed.** `notice_log.task` is required at `pb/pb_migrations/003_reminders.js:109`.
Make it optional, and add `conflict` (relation) plus `subject_ref` (text). The generic push
text helps here: it leaks no contested money value to a lock screen.

#### 6.9.7 Offline ordering

1. The phone edits offline. The store records `base_rev`, `base_json`, and `dirty_fields`.
2. The phone pushes days later. **The push never fails.** The server merges, appends every
   version, opens the conflict, and sets `contested_fields`.
3. The server enqueues notices from the conflict row. A phone with no connectivity notifies
   nobody, which is correct, because that phone has not synced either.
4. Each participant pulls the merged row plus the conflict row.
5. Pull-apply keeps a local dirty value visible when the incoming row marks that field
   contested. It still pushes, and it becomes another version.

#### 6.9.8 Ship order - two passes

**Pass 1, the minimum correct system.** `rev`, `base_rev`, and `changed`; the server three-way
merge; the `versions` append; the conflict row create; the `contested_fields` denormalization;
the seam with both policies registered; and a sheet that renders versions side by side so a
participant taps one. No thread, no proposal timer, no auto-resolve. Nothing is discarded, and
no field reads as settled.

**A Pass 1 tap is a proposal, not a resolution.** The first draft settled the conflict on the
first tap. product-spec:976-977 requires agreement between the participants, or a decision by the
scope owner. Pass 1 obeys that rule with the parts it already has, and defers only the timer.

| Actor | What a tap does in Pass 1 |
|---|---|
| A participant | Writes `proposal` and sets `status` to `proposed`. `contested_fields` stays set. A second, different proposal replaces the first and records both in `versions[]`. |
| Every other participant | Tapping the same version adds them to `proposal.agreed_by[]`. When `agreed_by[]` covers every participant, the server writes `resolved_value`, sets `status` to `agreed`, and clears `contested_fields`. |
| The scope owner | Decides at any time. The server writes `resolved_value`, `decided_by`, and `decided_at`, sets `status` to `overridden`, and clears `contested_fields`. |

**Only the timer waits for Pass 2.** `owner_decide_after` is the period after which the owner may
decide without agreement, and Pass 1 has no timer, so the owner may decide at once. Pass 2 adds
the period, the thread, the notification, `mergeSetFields`, and `decision_reason`. The two
documents then agree in both passes.

**Pass 2.** The thread, proposal and agreement, the `owner_decide_after` override,
notification, `mergeSetFields`, and `decision_reason`.

#### 6.9.9 Verdict on the adopted `sync`

**Viable. Conflict handling does not force a different design.** The Health Tracker's rule is
two free functions rather than logic smeared through the engine, and
`sqlsynclocalstore.cpp:497-510` already runs a non-envelope resolver above last-write-wins. The
extension point is therefore precedented.

Three real costs sit inside the library:

1. `isynclocalstore.h:66-70` mandates a whole-row `applyRemote`. A field-subset overload must
   join it.
2. `syncengine.cpp:1043-1046` advances the watermark over skipped rows. `KeepLocal` must
   therefore emit a version rather than skip.
3. `sqlsynclocalstore.cpp:508-520` soft-deletes the losing local row. That is the exact silent
   discard product-spec §13.2 forbids.

---

## 7. Gap register

**C = correctness. S = structure.** The number is an identifier, not a rank. The table is
ranked by risk, so Critical rows sit at the top and the two letters interleave.

**Numbering note.** Three investigators proposed rival sequences: C14-C26 with S13-S18, C14-C21
with S13-S17, and F1-F15. This register assigns one sequence. The F group is folded into C and
S rather than kept, because the register's axis is correctness against structure and the
form-factor rows split cleanly across both. A third letter would give the table two axes. Two
former F rows, F7 and F8, merge into C12 rather than taking new numbers, because both describe
the same `devices` rule defect.

**Withdrawal note, 2026-08-15.** C39 is withdrawn. It faulted the Health Tracker's HMAC-SHA256
manifest signature as forgeable from any installed copy. BLUE now accepts that control as
adequate for this audience, because the signature matters only if GitHub is compromised, and a
compromised GitHub account also replaces the shipped public key. §6.6 carries the reasoning. No
other row is renumbered, so an earlier version of this document still lines up row for row.

**Re-measurement note, 2026-08-15.** BLUE re-derived this register from the working tree, file
by file. Six changes follow, and each names its evidence in the row itself:

- **C2, C4, and C5 move to Resolved.** C22 supersedes C2 and stays live.
- **C13 drops from Critical to Medium.** Its two cited writers were the wrong lines.
- **C17 splits into C17a and C17b.** The rule bypass is Critical; the flat bundle is Medium.
- **S30 rises from Medium to Critical**, because the client must ship to Android before
  2026-09-26 and no Android build has ever been proven. It moves into the Critical table and
  keeps its number.
- **C14's count is corrected** from eight to a measured twenty-three files, thirteen of them
  measurable today.
- **Six rows are new:** C40 to C44 and S37. Numbers 40 and above were free; C39 is withdrawn.

### Critical

| # | Gap | Evidence | Risk |
|---|---|---|---|
| S30 | **No packaging exists for either platform, and no Android build has ever been proven** | BLUE searched `D:\projects\tripplanner\client\` on 2026-08-15 for `AndroidManifest.xml`, any `*.gradle` or `*.gradle.kts` file, and `gradle.properties`. It found none. `client/CMakeLists.txt` names no Android target and no packaging target; it builds a Windows `.rc` and `.ico` at `:103-112` and calls `install(TARGETS ...)` at `:129`. `client/tools/` holds nine scripts, and none packages anything. | **Critical. Raised from Medium on 2026-08-15.** D6 commits the client to Windows **and** Android from one codebase. The sailing starts 2026-09-26. An unproven Android build is not a packaging chore; it is an unmeasured risk against a fixed date, and every client phase depends on it. Prove one Android build before any other client work claims done. |
| C1 | `app.save()` skips all scope enforcement | 4 sites, §5 I1. C24 adds three more. | **Critical.** Security invariant. |
| C16 | No production backup exists and none is scripted, while PocketBase applies migrations automatically on serve | `tools/start-pocketbase.ps1:66-68` runs `serve --dir=<root>\pb_data`. `tools/register-and-start.ps1` has no copy, no snapshot, and no verification. | **Critical.** Deploying a hook and restarting **is** the migration event, unattended. No phase may land until a backup step exists. §8 Phase A. |
| C14 | The coverage include list is an allowlist, and **twenty-three** hook files sit outside it | `tools/verify.ps1:174-215` builds `$coverageIncludes` with 18 `pb/pb_hooks/` entries; `:291` passes each as `--test-coverage-include`. `pb/pb_hooks/` holds 41 `.js` files, so **23 sit outside the list**. Ten of the 23 are `.pb.js` files that no include can reach (gap C9). The other **thirteen are plain libraries an include could measure today**. §6.5 names ten of the thirteen and calls the count eight: **ten named, and more unmeasured.** The three §6.5 omits are `days_artwork_lib.js`, `occasions_artwork_lib.js`, and `scope_lib.js`. BLUE measured this on 2026-08-15. | **Critical.** Measured reality is **84.34% line and 61.34% branch**, against a 99/95 floor. `reminders_eval_lib.js` is **33.58%** line. The gate's 99.64% describes a subset the gate chose. A hand-written allowlist drifts each time a library lands, and it has. §6.5. |
| C15 | A failed `scopes` fetch returns `[]` **and caches it** | `tools/deliver-notices.mjs:49-58`, same shape at `:70`, `:107-109`, `:121` | **Critical.** One transient error suppresses every task in that scope for the whole run, logged as "no enabled push_tokens". Priority-1 document alerts vanish silently. |
| C17a | Every tool authenticates as `_superusers`, and the export libraries carry no scope dimension | `tools/artwork-cli-bootstrap.mjs:47-49` authenticates every tool as `_superusers`, so no API rule and no template constrains any tool. `export-artwork-bundle-lib.mjs`, `artwork-review-lib.mjs`, and `artwork-worker-lib.mjs` contain zero occurrences of `scope`. | **Critical.** Security invariant, and I6. product-spec §7.7 promises the private pack is never exportable. Any export tool written from the current template is scope-blind by construction. §6.8.6. **C17 split into C17a and C17b on 2026-08-15.** The two halves carry different risk and different fixes. |

### High

| # | Gap | Evidence | Risk |
|---|---|---|---|
| C19 | A country added to the cash pack gets `portDays = 0`, so the traveler is told to carry no cash | `cash_planner_lib.js:191` calls `portDaysByCountry`, which at `:85` calls `normalizeCashCountry(d.country)` with **no** `knownKeys`. It falls back to the hardcoded `KNOWN_COUNTRY_KEYS` (`:14-20`), while `:211` uses the pack keys. | **High. User-visible.** Every `per_port_day` and `per_person_per_port_day` line computes to zero. Entry has `assertCountryMapsConsistent` (`entry_rules_lib.js:215-257`) for exactly this drift. Cash has no equivalent. |
| C20 | A port day whose `country` field is **absent** validates clean | `timeline_lib.js:413-420` gates the port-country check on `day.country != null`. The redundant `kind === "port"` conjunct at `:414` and `:417` shows the condition was never exercised. | **High. User-visible.** That day then produces no cash plan (`cash_planner_lib.js:212`) and no entry checks (`entry_rules_lib.js:132-133`). One missing field silently removes a country from two subsystems. |
| C3 | No `created`/`updated` on 32 of 33 collections | `collection_rules.js` | **High.** Blocks sync entirely. |
| C40 | **The occasion artwork subject key is derived from the record id, so the client cannot compute it offline** | `pb/pb_hooks/catalog.js:27` sets `subjectKey: ["id"]` for `occasions`. The day entry at `:21` sets `subjectKey: ["country", "port_name"]`, which is content-derived and works. A record id exists only after the server writes the row, so an offline client can name a day's artwork and can never name an occasion's. | **High. User-visible, and reported.** This is the cause of the occasion image failures Kelby reports. Every subject key must derive from content the client already holds. Replace `["id"]` with a content tuple, and re-key the existing rows in the same change. Breaks I3's promise that a subject type is one table entry, because this entry cannot behave like the other. |
| C41 | **The artwork bundle exporter stamps `day.artworkKey` only, while its own validator reads `occ.artworkKey`** | `tools/export-artwork-bundle-lib.mjs:245-254` is `stampFixtureArtworkKeys`. It maps over days and returns `{ ...day, artworkKey: String(stamped) }` at `:254`. Nothing in that file writes `occ.artworkKey`. The validator reads it at `:200`: `if (occ.artworkKey) keys.push(occ.artworkKey)`. | **High.** The check can never fire, so a missing occasion key passes the export silently. The validator reads as coverage and provides none. Pair the fix with C40: the exporter cannot stamp an occasion key until the key is computable. |
| C42 | **`conflicts.participants` exists and nothing populates it, so a T6 rule matches no row** | `pb/pb_migrations/002_collections.js:311` creates `rel("participants", users.id, { maxSelect: 50, required: false })`. §6.9.4 defines it as the union of `versions[].by`, and §6.9.4's template T6 reads `participants.id ?= @request.auth.id`. BLUE searched `pb/pb_hooks/`, `tools/`, and `tests/`: the only writers are `tests/fixtures/reference-trip.js:677` and `:686`. No hook and no tool sets the field. | **High.** The earlier draft of this row said the field does not exist. **It exists; nothing fills it.** The consequence is the same and the fix is different. `required: false` plus no writer means a real conflict row carries an empty `participants`, so T6 grants read to the scope owner alone and hides the conflict from the two people in it. The field needs a writer in the same change that first writes a `conflicts` row. §6.9. |
| C43 | **Six hook libraries hard-code the cruise vocabulary, so a road trip needs new code** | Four branch on the literal strings, and two more key data tables on them. Branching: `timeline_lib.js:20,87,151,414,417,452,469`; `cash_planner_lib.js:84,210` (`if (kind !== "port" && kind !== "disembark") continue`); `caption_lib.js:126,129,191,266,279,281,398,399,450,702`; `artwork_prompt_lib.js:62-64`, where `TIME_OF_DAY` keys on `port` and `sea`. Keyed tables: `packing_climate_pack.js:134,140` and `caption_voice_pack.js:18-19`. `pb/pb_migrations/002_collections.js:34` already declares `trips.type` as `["cruise", "road", "general"]`, and BLUE found **no code anywhere in `pb/pb_hooks/` that branches on `trips.type`**. | **High. Breaks I3.** The schema promises three trip types and the logic serves one. A road trip is not a configuration change today; it is an edit to four libraries and two packs. Move the day-kind vocabulary into a pack, per §6.7, and make `trips.type` select the pack. |
| C44 | **`days_artwork_lib.js` and `occasions_artwork_lib.js` are near-duplicates; the second subject type cost about 241 lines** | `days_artwork_lib.js` is 221 lines and `occasions_artwork_lib.js` is 241 lines. `git diff --no-index` between them reports **62 insertions and 42 deletions**, so about 179 lines are identical. `pb/pb_hooks/catalog.js:14-16` states the promise in the tree: "A new subject type is a table entry, never a new branch (Brief 08 K5)." | **High. Breaks I3, in the file that documents the rule.** The second subject type was a whole library, not a table row. The third will be another. §6.3 folds both into one enqueue library driven by `ARTWORK_OF`. Gap S1 is the same defect one layer up. |
| C12 | `devices` rules key on `created_by`, and the `user` relation is referenced by no rule | `002_collections.js:16-17`; `collection_rules.js:37-43` makes T4 list, view, update, and delete `created_by = @request.auth.id`. | **High.** Two consequences, not the contract drift alone. **It breaks the device-revoke path:** app-spec §3.5 requires a device to appear in Settings on every other device of that user and any device to revoke another, but a device Kelby registers for Jill is Kelby's row and stays invisible to Jill. **And no device can create its own registration row:** the T4 `createRule` requires an authenticated scope member, while a joining device has no token by definition (app-spec §3.5 steps 3-4). Raised from Low. This is a usability defect, not a security one; §6.4.14 states it and §4.1 states why it still earns the work. **The invite design closes this row, and the work is scheduled.** §6.4.14 moves `devices` off T4 and onto a new template T7. T7 keys list, view, update, and delete on `user = @request.auth.id`, so every device of one person is visible to every other device of that person. T7's `createRule` is `null`, so no rule admits an unauthenticated write. `POST /api/tp/register` creates the row with server privilege and is the only writer. That deletes the token-less premise: the device never creates its own row. Phase 1 lands the template and the route. |
| C21 | The delivery script exits 0 whatever `failed` holds, and defaults `TP_URL` to the gate's port | `tools/deliver-notices.mjs:166`; `:24` defaults to `http://127.0.0.1:18091` | High. The scheduled task reports success after a total failure. A missing variable points production ops at nothing. |
| C22 | The model-level `status` derivation catches, logs, and calls `e.next()`; it also skips on a falsy `state` | `pb/pb_hooks/reminders_deliver.pb.js:32-35` and `:45-48` wrap each body in a `try` and then call `e.next()`. `:29` and `:42` guard on `if (state)`. | High. **This row supersedes C2 and stays live.** C2's symptom returns silently on any raise. A task written without `state` keeps a stale `status`. |
| C23 | Entry checks drop on a parse failure or an unknown key | `entry_rules_lib.js:581,629` (unparsable `deadline`), `:153` (country matches no regime), `:480` (unknown `deadline_mode` maps to `first_regime_entry`) | High. A pack typo removes a visa prompt with no trace. |
| C25 | Migration ordering hazard, and Phase 1 itself creates it | PocketBase sorts `pb_migrations` by filename, so `012_*` sorts **before** `1786677406_*`. On the clean replay step 1.5 mandates, `012` adds `created` and `updated` to `artworks`, then `1786677406_*` tries to add them again. Its down (`:30-40`) has **no** try/catch and calls `removeById` on two literal autodate ids. | High. Retire the file in the same change that introduces `012`. §8, Phase 1. |
| C26 | Every migration down is destructive, and nearly all are silent | `001_access_spine.js:73-84` deletes `scopes` then **invents** users' original rules. `002_collections.js:357-373` loops twenty-six collection names calling `app.delete` inside a bare `catch`. `003`, `009`, `010`, and `011` do the same. `007` and `008` drop fields silently. `define()` (`collection_rules.js:73-121`) has no revert path and throws if a collection exists (`:92-104`). | High. A down that half-fails reports success, and the up cannot repair it. Treat every down as a development tool. The production rollback mechanism is the `pb_data` restore. §8, Phase A. |
| C27 | No collection carries a per-scope backup destination, credential, or key | product-spec §14.6 rules 1-3 need all three. `scopes` holds `label`, `enabled_modules`, `members`, `editors`, and `owners` and nothing else (`001_access_spine.js:46-64`). | High. I6. `backup_targets` closes it. §6.8.7. |
| C29 | Try-on has no likeness-consent gate and no input provenance | `travelers` carries `sizes`, `preferences`, `dietary`, and `loyalty` only (`002_collections.js:138-144`). `reproduceCheck` (`artwork_prompt_lib.js:565`) and `provenanceComplete` (`:487`) cover prompt, seed, model, and params only. Nothing pins a provider to a host. | High. product-spec §7.5. Reproducibility is meaningless until `source_media[]` and `input_sha256` join the provenance set. §6.3. |
| C30 | The `auth` library slated for adoption is password and OAuth; app-spec §3.5 forbids passwords | `D:\Projects\Diet\src\sync\pocketbaseclient.h:38,40,54,113` and `ioauthflow.h:44-50`. app-spec §3.5 says "no password on any platform... no login screen, no password field, no recovery path." `pocketbaseclient.h:28` re-authenticates from stored email and password on a 401. | High. **The adoption target does not exist.** The OAuth mechanics are salvageable, because `pocketbaseoauthflow.h:25-30,46,51` uses an injected `UrlOpener` and returns the redirect over PocketBase SSE. The 401 re-authentication path must become a visible blocked-sync message, per I5. |
| C37 | The Stock Tracker commits a Google OAuth client secret, and stores the refresh token as cleartext | `D:\Projects\Stocks\kvp-stock-tracker\lib\drive_sync.dart:60` hardcodes `desktopClientSecret` in a committed file. `:279-321` writes the refresh token as cleartext JSON into `SharedPreferences`. | **High.** Security. Same defect class as C31, the Health Tracker's cleartext `keys.json` off Windows: a credential sits in the clear on a platform that ships today. The secret needs rotation before that repository becomes public. **The rotation is Kelby's action, not this plan's.** §12 decision D23 records it as a handoff to another repository, with Kelby as the owner. **No §8 step carries this row**, because TripPlanner cannot schedule work in the Stock Tracker's tree. |
| C38 | Kelby's Christmas ships an updater that stores no payload hash, so the client trusts whatever the download URL returns | `D:\projects\xmas\qt\src\sync\update_manifest.h:65` `ParseManifest` reads `setupUrl`, `packageUrl`, and `msixUrl`, and the manifest carries no hash field. `qt/src/sync/silent_updater.{h,cpp}` (510 lines) then installs the downloaded file. §6.6 records the same finding. | **High.** A truncated or a corrupted download reaches the installer unchecked, and that failure needs no attacker. Authenticode proves who built a file. It does not prove the file is the one the manifest named. The updater is silent, so it applies the result with no user present. §6.6 layer 2 closes it. |
| S1 | Two asset pipelines built as copies; a third in flight | ~355 + ~450 lines | **High.** Compounds weekly. |
| S2 | No client repository seam | `TodayViewModel.h:161` | **High.** Blocks I2. |
| S13 | No plane owned the pure domain libraries | `packing_lib.js`, `cash_planner_lib.js`, `entry_rules_lib.js`, `timeline_lib.js`, `reminders_lib.js`, and the proposed `quota_lib.js` had no home in the six-plane list. | High. The largest body of business logic in the repository had no stated owner, no shared shape, and no pack rule. §6.7 adds Plane 7. |
| S15 | The media path has no owner, and screening has no implementation | Brief 15 K10 and brief 18 K5 both refuse screening. Zero implementations exist in either application. Contract §7.4 blocks promotion while `memories` is a single T4 collection. | High. product-spec §10.7 requires on-device screening. §6.8 adds Plane 8. |
| S16 | `reminders_eval_lib.js` carries a `_lib.js` name over a `.pb.js` body | `findAllRecords` (`:25`), `findRecordById` (`:74,:81,:90`), `findFirstRecordByFilter` (`:138,:210`), `findCollectionByNameOrId` (`:191`), `app.save` (`:204,:237`), `app.delete` (`:167,:232`), `console.log` throughout | High. This is why the gate never listed it for coverage (C14), and why it sits at 33.58% line. Breaks I4. |
| S17 | `tools/deliver-notices.mjs` is top-level `await` with no exports | `:34-166` | High. The real delivery path is structurally untestable. |
| S18 | `cash_planner_lib.js` and `entry_rules_lib.js` are the same program twice | An `ACTIVE_*_PACK_VERSION` literal (`:11` / `:16`); a pack-loading validator (`:33-52` / `:43-55`); a static country map plus case-fold index (`:14-31` / `:19-34`); a `normalize*` function (`:57-73` / `:57-69`); a pack-iteration loop (`:175-301` / `:504-660`); a 1000-character truncation (`:420` / `:428`). `cmpDate` is byte-identical at `reminders_lib.js:51-55` and `entry_rules_lib.js:99-103`. Six copies of the prompt-object literal sit at `reminders_lib.js:251-268,295-306`, `cash_planner_lib.js:423-436`, and `entry_rules_lib.js:532-552,583-610,632-656`. | High. About 120 lines of shared shape. Gap S1 one layer earlier. |
| S19 | Timeline has no pack | `timeline_lib.js:85-224` is a 140-line `if` chain holding twelve occasion templates. Six packs are twinned under `data/*/packs/`; timeline is the one subsystem that never got one. `DAY_KINDS` includes `drive` and `rest`, and `:223` returns `[]` for both. | High. A legal day kind silently produces no occasions. Breaks I3. |
| S20 | Adaptation keys on the operating system, not on width | `client/qml/theme/Theme.qml:37` - `phoneChrome: Qt.platform.os === "android"`. app-spec §3.1 keys on width in dp, three classes. | High. An Android tablet gets Compact. A 500 px Windows window gets non-phone. §6.4.4. |
| S21 | No layout seam; the desktop draws a 400 px phone card | `client/qml/AppFrame.qml:26-27,32-36` with `Theme.qml:36`. `AppFrame.qml:46-79` is one `StackLayout` with one child visible; detail is an overlay bool at `:81-85,14`. `AppFrame.qml:88-98` fixes `JillBottomNav` at 64 px inside a `ColumnLayout`. | High. Windows today is a phone emulator by construction. The shell is 116 lines and two of three screens are stubs, so the rewrite is cheap now and dearer per brief 10-18 screen. |
| S22 | The persistent frame of app-spec §4.2 is entirely absent | No top bar, no scope chip, no bell, no status strip. Screens draw their own heads (`client/qml/screens/TodayScreen.qml:47-55`). | High. This is a phone defect as well as a desktop one. Added late, it re-lays out every screen. §6.4.13. |
| S23 | The destination table is four rows and lives only in QML | `client/qml/Destinations.qml:5-13` against app-spec §4.1's five. `Ctrl+1..Ctrl+5` has no table to bind. | High. A QML singleton is unreadable from a ViewModel, and both `ActionRegistry` and `LayoutService` need it. §6.4.5. |
| S24 | The `conflicts` collection exists and nothing writes it | `pb/pb_migrations/002_collections.js:307-314`, template T1 | High. product-spec §13.2 forbids last-write-wins and requires a record that preserves every version. §6.9. |

### Medium

| # | Gap | Evidence | Risk |
|---|---|---|---|
| C6 | No `cascadeDelete` anywhere, and no deletion contract | `collection_rules.js:53-62`. Brief 18 K12 purges local files and never deletes the server row. | Medium. Orphans block updates permanently. A purged local file re-pulls once `sync` lands with a collection registry, so the traveler's deletion does not stick. Tombstones are needed alongside the `created` and `updated` fields of C3. Revocation propagation also needs it on `album_media.memory` (§6.8.3). See §8, step 5.3. |
| C7 | Synchronous transport blocks the interface | `QNetworkArtworkTransport.cpp:42-44` | Medium. Violates I2. |
| C8 | Rule audit accepts wrong non-empty rules | `verify.ps1:420-430` tests each of the five rules against `""` only. The earlier citation of `:411-418` pointed at the superuser login and the collection fetch. | Medium. Gate blind spot. |
| C9 | `*.pb.js` files are unmeasured, and no include can reach them | `verify.ps1:173-212`. They execute inside PocketBase's JSVM rather than node. | Medium. 176 lines of policy uncovered in `artwork.pb.js:112-170`. This is the smaller half of the coverage hole; C14 is the larger half. |
| C32 | `reminders_eval_lib.js` fails open on load and on lookup | `:24-29` (`loadAll` returns `[]`), `:143-145` (a failed `findFirstRecordByFilter` reads as "no existing task"), empty catches at `:77,:86,:96,:233` | Medium. The engine creates a duplicate task. C4's shape in the oldest subsystem. |
| C33 | A total evaluation failure is swallowed, and an ambiguous bank scope removes the cash-order prompt | `pb/pb_hooks/reminders.pb.js:15-17`; `cash_planner_lib.js:462-463` returns `null`, so `prompt_bundle_lib.js:35` emits nothing | Medium. |
| C34 | The reminder engine reads the wall clock, and the injection seam exists | `reminders_lib.js` takes `today` as an argument, as designed. `reminders_eval_lib.js:375` calls `u.todayUTC()` with no argument, and `reminders_util.js:46-47` reads `new Date()`. Same at `reminders_deliver.pb.js:67` and `deliver-notices.mjs:38`. | Medium. The one production caller does not use the seam, so the engine cannot be tested against a fixed date without patching the module. |
| C35 | Same-user multi-device conflict is unmodelled | Every conflict path in app-spec §5.3 is between people. `D:\Projects\Diet\src\sync\remoteenvelopewins.h:8` resolves a same-user collision silently. | Medium. Windows makes two devices of one person routine. §6.9. |
| C36 | The quota schema cannot express product-spec §7.6's own three examples | `quota_targets.target` is a bare number (`002_collections.js:237-241`). "60% of evening outfits at formality 3 or more" needs a unit, a comparator, and a subset filter. "At least two per required dress code" needs a group-by. "No more than three from one colour family" needs a maximum. | Medium. One number field, three shapes. Fix the field before writing the engine. §6.7. |
| S4 | ~450 lines of duplicated test setup | 8 files | Medium. |
| S5 | 7 copies of PocketBase auth; host baked in 5 files | §6.3 | Medium. |
| S7 | ComfyUI protocol implemented twice | `comfy-http.mjs` and `comfy_food_image_lib.js` | Medium. Two real consumers, diverging. |
| C17b | One flat manifest ships per build, so the client bundle has no scope dimension | One `artwork_manifest.json` ships per build. `tools/export-artwork-bundle-lib.mjs:34-53` chooses the publish set by `subject_key\|role` and by nothing else. | **Medium. Split from C17 on 2026-08-15.** This is a single-scope bundle problem, not a rule-bypass problem. Today one scope exists, so nothing leaks. The moment a second scope holds art, one bundle carries both. The fix is a `--scope` argument on the shared publish module and one manifest per scope. §6.8.6. |
| S37 | `D:\Projects\Diet\Tools\server\pb_hooks\comfy_client_lib.js` is a full vendored copy that nothing requires | The file is 459 lines. BLUE searched every `.js` file under `D:\Projects\Diet\Tools\server\`: the only mention of the name is its own docblock at `:18`. `comfy_food_image.pb.js:23,28` requires `comfy_food_image_lib.js` instead, and that file is 486 lines that reimplement the same protocol inline. | Medium. Dead code that reads as the shared library. A later reader edits the copy nobody loads, and the edit changes nothing. It also hides the true state of the `comfy-client` extraction: the Health Tracker has not adopted it. Delete the vendored copy, or make `comfy_food_image_lib.js` require it. §6.6 step 5.7. |
| S9 | Health Tracker gate measures no coverage | `D:\Projects\Diet\Tools\verify.ps1` | Medium. Blast radius unmeasured in a shipped app. |
| S11 | `kvp_core` mixes generic types with the Health Tracker's domain | `D:\Projects\Diet\src\core\models.h`, 774 lines of food and meal structs | Medium. Every C++ extraction needs the new `core-kernel` artifact first. See §8, step 5.0. |
| S25 | Five enumerations are written twice with no twin gate | `documents.kind` (`002_collections.js:153`) vs `DEFAULT_WATCH` (`reminders_lib.js:12-18`); `days.kind` (`:74`) vs `DAY_KINDS` (`timeline_lib.js:20`); `occasions.kind` (`:102`) vs `OCCASION_KINDS` (`:10-18`); `exposure` (`:112`) and `activity_level` (`:119`) vs `timeline_lib.js:22-23`; `tasks.status` (`:187`) vs `statusFromState` (`reminders_util.js:67-71`) | Medium. A new document type is two code edits and a migration. Breaks I3. |
| S26 | The notice-to-task field map exists twice, fifteen fields each, and nothing compares them | `reminders_eval_lib.js:101-122` (production) and `reminders_lib.js:316-339` (seeds and tests) | Medium. They can drift such that tests pass while production writes different fields. |
| S27 | The attribute vocabulary is code, not data | `FORMALITY_MAP` and `CATEGORY_DEFAULTS` at `pb/pb_hooks/packing_attributes.js:6-30` | Medium. An I3 violation already in tree. The quota engine is its second consumer. |
| S29 | One hardcoded `Shortcut`, and it fires on Android | `client/qml/main.qml:28-31`. app-spec §2.7 makes Ctrl+T a Windows action. | Medium. Both hardcoded and mis-scoped. `ActionRegistry` replaces it. §6.4.5. |
| S31 | No dp unit and no 200% text-scale seam | Fixed px throughout: `client/qml/theme/Theme.qml:12-27`, `client/qml/screens/LeaveByScreen.qml:107`. app-spec §2.3-2.4 require both. | Medium. |
| S32 | The client gate exercises one form factor only | `client/tools/verify-ui.ps1`; no layout test exists | Medium. |
| S33 | The gate never sees production data | `tools/verify.ps1` runs against a temporary instance on port 18091. No read-only production probe exists. | Medium. A wrong live rule, a missing autodate field, or a lost row is invisible to the gate. §8, Phase A: `tools/verify-prod.ps1`. |
| S34 | Entry regimes and task-source policy are hardcoded branch sets | `COUNTRY_TO_REGIME` (`entry_rules_lib.js:19-25`) is a code table the pack must agree with. `resolveDeadline` (`:465-481`) and `isPassportKind` (`:493-499`) are hardcoded sets. `task_cutover_lib.js:16-18` keys policy on the substring `":cash_order"`. | Medium. Breaks I3. |

### Low

| # | Gap | Evidence | Risk |
|---|---|---|---|
| C31 | `secretstore` protects nothing off Windows and returns a `dpapi:` blob as a secret | `D:\Projects\Diet\src\services\common\secretstore.cpp:28-45` wraps the secret in DPAPI on Windows only. `:44` returns plaintext unchanged on every other platform, and `:73` returns the stored string unchanged. `secretstore.h:9` states it. `:52-53,72-73` returns a `dpapi:` blob verbatim off Windows. | **Low. Lowered from High on 2026-08-15.** **Kelby read this row and ruled that it does not warrant work,** because the application is private to four named people and a cleartext token is reachable only by someone who already holds the device. §4.1 states the principle. The gap stays on the register so the evidence survives; it is not a phase step. Two facts stay true and do not change the ruling: the `dpapi:` blob returned verbatim off Windows fails as a 401 rather than an error, which is an I5 violation inside an adopted library; and C37 is the same defect class in a fourth codebase. **Cheap improvement, not a phase step:** if the shared `auth` library of §6.6 gains an Android Keystore backend when it is built, TripPlanner takes it for near-zero extra cost. Do not re-raise this row without a new argument. |
| C10 | `register-deliver-task.ps1:36` generates a script into `tools/` at run time and hardcodes the production host at `:26` | `tools/run-deliver-notices.ps1` is absent from the repository by design | Low. Not broken. Generated code lands in a source directory. |
| S6 | Color resolution split across 3 layers | catalogue, ViewModel, `Theme.qml`. `SkinController` mirrors the 16-token struct twice, at `SkinController.h:22-36` and `:57-71`. | Low. §6.4.10 removes it. |
| S10 | Health Tracker repeats its rule string in ~27 migrations | `1751500010_guard_share_read_rules.js:5-16` | Low. Data-exposure risk on edit. |
| S35 | Two functions read as enforced rules and have no production caller | `passportMeetsRule` (`entry_rules_lib.js:358-401`); `:572` records the decision to ignore it. `assertParentScope` (`timeline_lib.js:424-429`) has test callers only. | Low. |
| S36 | The occasion sheet already implements the wide behavior on the phone | `client/qml/components/OccasionSheet.qml:36-40` centres at 360 px. The bottom sheet is what is missing. | Low. **No §8 step carries this row.** The compact bottom sheet is one screen's presentation, and design brief 11 owns the occasion sheet. It writes against `LayoutService` from step 3.7, and §8 runs the briefs after Phase 3. |

### Resolved

| # | Gap | Evidence | Risk |
|---|---|---|---|
| C45 | **The correlation rule needs an offset on every trip day and on the day after the last one, and the offset table stopped at the last day** | §6.8.12 step B ends day D at `(D+1) 00:00 - offset(D+1)`, so the last trip day's end boundary reads the offset of the day after the trip. The table held `2026-09-26` through `2026-10-12` and no `2026-10-13`, and `escapeShipTimeOffsetMin` throws on a date the table does not hold. The consequence was the whole of disembarkation day: step B's interval needs both ends, so a missing `offset(D+1)` refused **every** instant on `2026-10-12`, and no rung of step A rescued it. | **Resolved 2026-08-15.** `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` now carries the row `"2026-10-13": 120`. A comment beside the row names the rule that needs it and tells a later reader not to delete it. Two tests in `D:\projects\tripplanner\tests\timeline\ship_time_offset.test.js` pin it. The second builds the day-after date arithmetically from `ESCAPE_END`, so it reproduces the rule rather than a literal, and a change to the trip end carries the test with it. The server gate passes at 1103 assertions, up from 1101. **C13 is now Resolved**: presence is enforced on the body and on push `changed`; the field stays `required: false` so Azores `0` stays legal. |
| C13 | `ship_time_offset_min` is optional in the schema | PocketBase 0.39.5 `NumberField.required` means non-zero, so schema required would ban Azores `0`. The Escape table stores `0` for `2026-10-03` and `2026-10-04`. The writer is `buildEscapeDayDrafts` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`, fed by `escapeShipTimeOffsetMin` and `ESCAPE_SHIP_TIME_OFFSET_MIN`. `D:\projects\tripplanner\tests\timeline\ship_time_offset.test.js` pins the table. `pb/pb_migrations/002_collections.js` keeps the field `required: false`. | **Resolved 2026-08-18.** Presence is enforced on the HTTP request body and on push `changed` by `D:\projects\tripplanner\pb\pb_hooks\days_offset_lib.js`. A missing key is refused. An explicit `0` is stored as `0`. The two Then-cell tests live in `D:\projects\tripplanner\tests\access\days_offset_required.test.js`. No migration. The reader already fails closed. |
| C11 | T5 reference data has no read path | no reference-data `routerAdd` existed | **Resolved 2026-08-18.** `D:\projects\tripplanner\pb\pb_hooks\reference_lib.js` serves `GET /api/tp/reference`. The two Then-cell tests live in `D:\projects\tripplanner\tests\access\reference_route.test.js`. T5 rules stay null. No migration. |
| C28 | Nothing enforces source licensing | product-spec §9.5 requires it. `sources.class` (`002_collections.js:329-334`) is `required: false` and describes provenance, not permission. | **Resolved 2026-08-18.** `D:\projects\tripplanner\pb\pb_hooks\license_lib.js` exposes `mayStore`, `mayRedistribute`, `attributionFor`, and `requiresAttribution`. `AFTER_WRITE.sources` is `assertSourceLicenseFields`. `AFTER_WRITE.facts` is `assertFactSourceAttribution`. `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` runs AFTER_WRITE on an unscoped collection the catalog names. The Then-cell tests live in `D:\projects\tripplanner\tests\access\license_fields.test.js` and `D:\projects\tripplanner\tests\access\reference_route.test.js`. Wikivoyage is CC BY-SA (`product-spec.md:645`: "CC licensed, attribution required"). |
| S14 | Enrichment was mis-assigned to Plane 3 | `idx_artworks_live` on `(subject_key, role)` (`010_artworks.js`) is exactly the constraint enrichment must not have. Trigger, output, gate, provenance, and scope all differ. | **Resolved 2026-08-18 as schema landed.** Step 1.19 adds Plane 3b's collections and columns through `002` `define()` plus `024` skip-if-exists. `idx_artworks_live` in `010_artworks.js` is untouched. `ENRICH_OF` and the fold stay out. The Then-cell tests live in `D:\projects\tripplanner\tests\access\enrichment_schema.test.js`. |
| S28 | Enrichment has no schema | No `claims` collection existed. `facts.source` was `maxSelect: 1` (the `rel()` default at `collection_rules.js:86`). No `rule_version`, no `derivation`, no current-versus-superseded marker. No `ships`, `decks`, or `cabins`. | **Resolved 2026-08-18.** `002` `define()` plus `024` skip-if-exists add `claims`, `ships`, `decks`, and `cabins` at T5. `facts.source` is `maxSelect: 20`. `facts` carries `rule_version` and `derivation`. `claims` carries extract fields plus `status` (`current` \| `superseded`). Identity uniques only. The Then-cell tests live in `D:\projects\tripplanner\tests\access\enrichment_schema.test.js`. |
| S12 | `items.state` has no trip dimension | `pb/pb_migrations/002_collections.js` held a trip-less select. Design brief 17 line 296 flags it. | **Resolved 2026-08-18.** `025_packing_item_states.js` adds `packing_item_states` at T1, grain `(packing_plan, item)`. Migration copies each `items.state` onto matching traveler plans, then drops the field. Check-off writes `packing_item_states`. It never PATCHes `packing_plans`. The Then-cell tests live in `D:\projects\tripplanner\tests\access\schema_packing_item_states.test.js`. |
| S3 | `scope_lib.js` mixes access and dispatch | 12 of 54 commits | **Resolved 2026-08-18.** Step 1.21 deletes `scope_lib.js`. Membership I/O is `access_membership_lib.js`. Dispatch is `dispatch_lib.js`. Nested one-line re-exports live under `access/` and `dispatch/`. The Then-cell tests live in `D:\projects\tripplanner\tests\access\dispatch_split.test.js`. |
| C24 | Three further write paths skip enforcement, beyond C1's four hand-stamps | Live persist: `reminders_deliver.pb.js:56`, `reminders_eval.pb.js:132,169,187,191`. The 1.1 phrase grep in `D:\projects\tripplanner\tests\access\access_model_hooks.test.js` now covers `sync_push_lib.js` and `register_lib.js`. | **Resolved 2026-08-18.** Step 1.22 locks the phrase grep. Persistence stays (K10). A hand-stamp is a copied kernel phrase, not `app.save` / `app.delete` / `set("scope")`. §11 item 3 is not this step. |
| S8 | Toolchain mismatch blocked any shared C++ library | C++17/Qt 6.8 against C++20/Qt 6.11 | **Resolved 2026-08-14.** The client is C++20 and Qt 6.11.1. See §6.6, prerequisite 1. **No §8 step carries this row**, because decision D1 already landed the change. |
| C2 | `tasks.status` never derived for engine-written tasks | The derivation moved to the model hooks. `pb/pb_hooks/reminders_deliver.pb.js:25-49` registers `onRecordCreate` and `onRecordUpdate` on the `tasks` tag, and both call `u.statusFromState(state)`. A model hook fires for `app.save()`, so the engine write at `reminders_eval_lib.js:204` now derives status. The docblock at `:8-13` records the reason. | **Resolved 2026-08-15.** BLUE verified it against the working tree. **Superseded by C22, which stays live.** The repair catches, logs, and calls `e.next()` (`:32-35`, `:45-48`), and it skips when `state` is falsy (`:29`, `:42`). The symptom returns on any raise. Read C22 with this row. |
| C4 | `loadLiveRows` fails open | `pb/pb_hooks/days_artwork_lib.js:131-134` now logs the real cause and rethrows. `:118-120` raises when `app.findRecordsByFilter` is absent, so a missing method can no longer read as "no rows". The docblock at `:108-116` states the policy: an empty list and a failure stay distinct outcomes. | **Resolved 2026-08-15.** BLUE verified it against the working tree. |
| C5 | Enqueue failures reach no log | All four wrappers now read the returned `{ok:false, error}` and log it: `pb/pb_hooks/days_artwork.pb.js:19-21`, `days_caption.pb.js:14-16`, `occasions_caption.pb.js:18-20`, and `occasions_artwork.pb.js:19-21`. Each docblock names gap C5 as the reason. | **Resolved 2026-08-15.** BLUE verified all four against the working tree. |
| C18 | The platform target contradicted across three documents, and HANDOFF contradicted itself | `docs/app-spec.md:25-30` recorded a dated reversal on 2026-08-12. `docs/HANDOFF.md:86` said "Android only"; `:246` said "Windows installer". `docs/product-spec.md:1053` was stale. `002_collections.js:21-23` already carried `"desktop"`; `client/CMakeLists.txt:104-112` builds a Windows `.rc` and `.ico`. | **Resolved 2026-08-15.** Kelby confirmed the 2026-08-12 reversal: Windows and Android from one codebase, no iOS. §12 decision D6 records the ruling. `docs/HANDOFF.md` sections 1, 3, and 4, `docs/product-spec.md` §14.4 and §17.1, and `CLAUDE.md` are corrected. HANDOFF no longer contradicts itself. **No §8 step carries this row.** Decision D6 is the closure, and no code change remains. |

---

## 8. The plan

Every phase is test-first, per CLAUDE.md §1. Each step names the failing test that must exist
and fail before anyone writes the code.

**Run the phases in this order.** The phase numbers below stay as they are. The order of work
is:

1. Phase A at depth 1. Steps A.1 to A.4 gate Phase 0. Phase P, the Android package proof, runs
   beside it and waits for nothing.
2. Phase 0.
3. Phase A at depth 2. Steps A.5 and A.6 gate Phase 1 and every later schema phase.
4. Phase 3, steps 3.1 to 3.4.
5. Design brief 10.
6. Phases 1, 2, and 2b. Phases 2 and 2b run beside Phase 1.
7. Phase G, trip generalization. It runs after Phase 2b, because both rewrite the same packs.
8. Phase 5 steps 5.0 to 5.5. Steps 5.1 and 5.3 gate Phase 3 steps 3.5 and 3.6. Steps 5.4 and 5.5
   gate Phase 4.
9. Phase 3, steps 3.5 to 3.12. Phase 4, capture, runs beside them.
10. Phase 5 steps 5.6 to 5.10.
11. Briefs 11 to 18.

The reason is the client seam. Client briefs 10 to 18 write against the client transport and
the ViewModel shape. Each brief that lands before step 3.4 writes against a seam that Phase 3
then moves. Phases 1 and 2 are server-only. They do not block any client brief, so they run
beside the brief work rather than ahead of it.

Phase A carries a letter rather than a number on purpose. It is not a work phase in the same
sense. It is the precondition every other phase depends on. Phase P and Phase G carry letters
for the same reason: each is one focused proof over an existing tree, not a plane.

#### What constrains this plan

**This plan is measured in dependency waves, verification cycles, owner decisions, and rework
risk. It is never measured in person-days.** Kelby ruled it on 2026-08-15, and §12 decision D24
records the ruling. Agents execute every step, so a person-day measures nothing. The four
constraints below are the units. Each phase is expressed against all four.

##### 1. Dependency depth

The spine is what a step must wait for. The order of work above is one line drawn through that
spine. The waves below un-flatten it. Everything inside one wave may run at the same time, and no
wave starts until the wave above it exits.

| Wave | Runs at the same time |
|---|---|
| 1 | Phase A, depth 1; Phase P |
| 2 | Phase 0 |
| 3 | Phase A, depth 2 |
| 4 | Phase 3, steps 3.1 to 3.4 |
| 5 | Design brief 10 |
| 6 | Phase 1; Phase 2; Phase 2b |
| 7 | Phase G |
| 8 | Phase 5, steps 5.0 to 5.5 |
| 9 | Phase 3, steps 3.5 to 3.12; Phase 4 |
| 10 | Phase 5, steps 5.6 to 5.10 |
| 11 | Design briefs 11 to 18 |

**The plan is eleven waves deep, and three waves hold a sibling.** Wave 1 runs Phase P beside
Phase A depth 1. Wave 6 runs Phases 2 and 2b beside Phase 1. Wave 9 runs Phase 4 beside Phase 3
steps 3.5 to 3.12. Steps 5.7 and 5.8 are the one further exception: both are JavaScript with no
dependency, so they may join any wave.

**Phase P sits in wave 1 because nothing gates it.** It builds an Android package and a model
probe. It touches no server, no production data, and no migration, so nothing Phase A protects is
at risk from it. It also carries no owner decision, which makes it the one phase that starts
before Kelby rules anything.

**Phase P's wave-1 exit is its stage 1, which needs no device.** The phase proves the package by
opening it as an archive, and a file answers questions about itself. Stage 2 boots a phone and
gates design brief 15 PR 6 in wave 11 alone. Wave 2 therefore never waits for hardware.

**Phase 4 sits in wave 9 because its real dependency is wave 8.** It adopts `media-capture` from
step 5.4 and `speech` from step 5.5. It does not depend on step 3.5 or step 3.6, because it writes
to `CaptureIndex` rather than to `LocalStoreRepository` or `SyncEngine`.

**Wave 11 executes each brief's pull-request plan verbatim, in the order that brief gives.** A
brief's own plan is the authoritative step list for its own screens. This section does not
duplicate one, and it never will. A copied plan is a second source of truth that ages the moment
its brief changes, and the brief is where the screen, the strings, and the acceptance checks
already live. Read the brief; do not read a summary of it here.

**The counts are named here, so a reader can tell whether a brief's plan is complete.** Design
brief 15, at `D:\projects\tripplanner\docs\design-brief-15-capture.md`, carries eleven pull
requests, numbered PR 0 to PR 10. Design brief 18, at
`D:\projects\tripplanner\docs\design-brief-18-memories.md`, carries seven, numbered PR 1 to PR 7.
A brief that has lost a pull request is short against these counts. Brief 15's PR 0 is the one
exception to the verbatim rule: Phase P owns that job in wave 1, so PR 0 restates this plan's
ruling and adds nothing.

**Wave 11 therefore delivers the import path, the device library scan, face enrolment and
matching, the day shortlist, and the review tray.** None of the five is unscheduled, and none of
them earns a step of its own in this section. §6.8.10, §6.8.11, and §6.8.12 state the architecture
each one must obey; the two briefs state the steps that build them.

**Depth is the number to attack.** A step that leaves its wave shortens the plan. A step that
needs a wave of its own lengthens it. Nothing else in this section moves the plan.

##### 2. Verification cycles

A verification cycle is wall-clock time that no agent can compress. It is the second real cost.

| Cycle | Command | Wall clock |
|---|---|---|
| Server gate | `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1` | 21 seconds, measured 2026-08-15. It starts a temporary PocketBase, runs the pack twins, runs the node test list, measures coverage, and audits the rules. |
| Client gate, warm build tree | `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1` | 32 seconds, measured 2026-08-15 against an up-to-date `client/build-tests`. `ctest` alone is 13 seconds of it. |
| Client gate, cold build tree | the same command against an empty build directory | unmeasured. The Ninja build of the Qt target dominates it. Measure it once and record the number here. |
| Android package cycle, stage 1 | `D:\projects\tripplanner\client\tools\build-android.ps1` with no device | unmeasured, and the script does not exist. No Android build has ever run, per gap S30. Phase P step P.3 writes the script, and its stage-1 pass line produces the first number. |
| Android package cycle, stage 2 | the same script with a phone attached, per physical prerequisite PP1 | unmeasured. It adds an install and an application launch to stage 1. It runs rarely: once in Phase P, and again before design brief 15 PR 6. |

**Measure a cycle before you quote it.** The two numbers above rest on timed runs of 2026-08-15.
Both runs failed when they were timed, and a failing run is not always the length of a passing
one, so treat each number as a floor. Every other row above is marked unmeasured on purpose, per
CLAUDE.md §2: report the real number, or report that no number exists.

**Both gates pass in the tree this plan starts from.** The session of 2026-08-15 fixed the two
failures at merge commit `1565045`, on branch `master`, with a clean working tree:

```
PASS  migrations 12/12  collections 33/33 ruled  assertions 1101/1101  coverage line 99.49 branch 95.69
PASS  verify-ui  tests 11/11  coverage line 99.07 floor 99
```

**The branch number moves slightly between runs.** A re-run of the server gate on 2026-08-15
reported `branch 95.72` against the same tree. Quote the number your own run printed. Do not treat
a small branch difference as drift, and do not copy an older line in place of a fresh measurement.

**A green gate is not a solved coverage number, and the distinction is load-bearing.** The 99.49
above measures the hand-written include list at `D:\projects\tripplanner\tools\verify.ps1:174`.
Twenty-three production files sit outside that list, so the gate never reads them. The measured
reality across every production file is **84.34 percent line and 61.34 percent branch**, and
`reminders_eval_lib.js` sits at 33.58 percent. Gap C14 records the hole. Step 0.9 generates the
list from the tree, step 0.10 splits the file that cannot be covered, and step 0.11 climbs to the
floor. Until step 0.11 exits, read the gate as green over a subset, never as coverage solved.

**The warm client gate is cheap; the cold one is not.** A step that edits one QML file pays 32
seconds. A step that changes a CMake target, adds a Qt component, or lands a new library pays a
full configure and build. Phase 3, Phase 4, Phase 5, and Phase P all carry the second shape.

The phase table below names which phases carry an expensive cycle. Three cycle shapes are
expensive, and each for its own reason:

- **The client gate**, because it configures and builds a Qt target before it asserts anything.
- **The Android package cycle**, because it adds `androiddeployqt` and archive assertions to the
  client build at stage 1, and an install and a boot on a physical phone at stage 2.
- **The production cycles of Phase A and Phase 1**, because a restore rehearsal, `verify-prod.ps1`,
  and a canary write each run against a copy of production rather than against a scratch instance.

##### 3. Owner decision points

**Kelby is the only true bottleneck in this plan.** An agent runs a phase unattended when the
phase needs no ruling. A phase that needs a ruling stops at that point and waits. Ten points
exist. Nine sit inside a phase; the tenth bounds every server phase.

| # | Where | The ruling | What waits |
|---|---|---|---|
| K1 | Phase A, depth 1 | Stop the TripPlanner service and take the dated copy. Kelby is the only person who can touch `Z:\Dad\Coding\TripPlanner\pb\`. | Phase 0, and therefore every phase. |
| K2 | Phase A, depth 2 | Run the restore rehearsal against a copy of production, and accept the three checks of step A.5. | Phase 1 and every later schema phase. |
| K3 | Phase 1, steps 1.1 to 1.3 | Declare the quiet window. Only Kelby knows when no traveler is at sea or in transit. | The whole migration wave. |
| K4 | Phase 1, step 1.15 | Enable `cascadeDelete` per relation. The first cascading delete is unrecoverable. | The delete path stays disabled until he rules. |
| K5 | Phase 2, step 2.2 | Tell the Grok session whether the occasions artwork slice or Phase 2 lands first, per the D4 coordination note. | Both plans edit the same three files. |
| K6 | Phase G | Declare a second quiet window, or land the three renames inside migration `012` while Phase 1 has not yet run. | Steps G.3, G.4, and G.5. |
| K7 | Phase 5, entry | Confirm that the Health Tracker gate reports a coverage number, per D3. That gate is another session's work. | All of Phase 5, and through it Phase 3 steps 3.5 and 3.6, and all of Phase 4. |
| K8 | Phase 5, every extraction | Approve each change to a shipping application that has live users. Phase 5 rule 2 requires that application's own gate green. | The extraction in front of it. |
| K9 | Phase 5, step 5.5 | Rule the `speech` model delivery: shipped in the package, or downloaded on first run. It trades package size against the offline promise. | The decoder, and Phase 4 step 4.4 behind it. |
| K10 | Before departure | Set the server freeze date, per §10. No hook deploy and no migration lands inside the sailing window. | Every server phase after that date. |

**K7 is the widest.** One ruling gates three phases across four waves. K1 is the earliest, and
every phase except Phase P waits for it. Phase P is the one exception, and that is why it sits in
wave 1: it needs no server, no backup, and no ruling, so it starts while K1 is still pending.

##### Physical prerequisites, which are not decisions

**A physical prerequisite is a hand on a cable, not a ruling.** It carries no judgment and no
design call, so it does not belong in the table above. It still stops work when nobody does it, so
it is written down rather than left to surface at a pass line. One exists.

| # | Owner | The act | What waits |
|---|---|---|---|
| PP1 | Kelby | Attach a physical `arm64-v8a` phone on API 33 or later over USB, and give its `adb` serial to `build-android.ps1` as `TP_ANDROID_SERIAL`. | Phase P stage 2 alone, and through it design brief 15 PR 6 in wave 11. **Nothing in waves 1 to 10 waits for it.** Phase P's wave-1 exit is stage 1, which opens the package as an archive and needs no device. |

**PP1 has a long runway on purpose.** It is named in wave 1 and it binds in wave 11, so Kelby sees
it ten waves before it costs anything. A reader who meets it at the pass line has met it too late.

##### 4. Rework risk

A wrong call early forces a re-run of everything downstream. These are the steps where a wrong
call is expensive, and what makes it expensive.

| Step | A wrong call costs |
|---|---|
| 1.2, `created` and `updated` | Step A.2 calls it irreversible in substance. A re-apply restarts every timestamp, so every device sees the whole database as changed. The only repair is a `pb_data` restore, and every phase that landed after it re-runs. |
| 1.A.1, the synced set | `rev` and `contested_fields` land on the wrong collections. Steps 3.6 and 5.3 write against that set, so the error surfaces three waves later and it rewrites the collection registry. |
| 1.3 and 1.15, cascade delete | The first cascading delete on a wrong relation destroys child rows. Nothing but a `pb_data` restore returns them, and the restore discards every write since the copy. |
| 2.7, the artwork subject key | The client computes the same key. A wrong key shape invalidates every exported bundle, and every artwork renders again on dad2023. |
| 3.1, `ITripRepository` | Design brief 17 and every later brief write against it. A late change edits every ViewModel and every brief that shipped against the old shape. |
| 3.7 to 3.10, the form-factor architecture | Every brief 10 to 18 screen writes against all four items. Retrofitting one of them edits every screen. |
| G.3 to G.5, the renames | 46 sites carry `ship_time` alone, and all three renames touch a column on live rows. A wrong field name is paid twice, and the second payment needs a second quiet window. |
| 5.0, `core-kernel` | Three C++ consumers depend on the subset it draws. A wrong subset drags `models.h` and the Health Tracker's whole domain into every library extracted after it. |
| 5.3, `sync` | `collections()` order is load-bearing, and pull advances the watermark over skipped rows, so a loss is never re-pulled. The cost is a traveler's data, not effort. |
| P.0 to P.5, the Android package | A toolchain surprise found late means every client phase wrote code that nobody compiled for the target. Phase P sits in wave 1 for this reason alone. **Stage 1 is what buys the early warning**, because it needs no phone: a missing native library, a missing model, or a wrong manifest fails in wave 1 rather than in wave 11. |

##### The phase table

| Phase | Wave | Beside its wave siblings | Owner decisions | Expensive verification cycle |
|---|---|---|---|---|
| A, depth 1 | 1 | yes, beside Phase P | 1 (K1) | no. A service stop, a copy, and a `sha256`. |
| P | 1 | yes, beside Phase A depth 1 | 0, plus physical prerequisite PP1 for stage 2 | yes. Stage 1 is an Android configure, build, and `androiddeployqt`, then archive assertions with no device. Stage 2 adds an install and a boot on a physical `arm64-v8a` phone, and it does not gate wave 2. |
| 0 | 2 | no sibling | 0 | yes. Step 0.11 re-runs the server gate against every file it newly covers. |
| A, depth 2 | 3 | no sibling | 1 (K2) | yes. A full restore rehearsal on a copy of production. |
| 3, steps 3.1 to 3.4 | 4 | the four steps run in order | 0 | yes. Each step re-runs the client gate. |
| Design brief 10 | 5 | no sibling | 0 | yes. Client gate. |
| 1 | 6 | yes, beside Phases 2 and 2b | 2 (K3, K4) | yes, and the heaviest. A rehearsal on a restored copy, `verify-prod.ps1`, and a canary write, on top of the server gate. |
| 2 | 6 | yes, beside Phases 1 and 2b | 1 (K5) | no. Server gate only. |
| 2b | 6 | yes, beside Phases 1 and 2 | 0 | no. Server gate only. |
| G | 7 | no sibling | 1 (K6) | yes. The road-trip fixture makes every server-gate run cover two trips. |
| 5, steps 5.0 to 5.5 | 8 | one C++ extraction at a time; 5.7 and 5.8 may float | 3 (K7, K8, K9) | yes. Every extraction runs a second application's gate as well as this one. |
| 3, steps 3.5 to 3.12 | 9 | yes, beside Phase 4. 3.12 measures steps 3.7 to 3.10 | 0 | yes. Step 3.12 runs the client gate at three width classes. |
| 4 | 9 | yes, beside Phase 3 steps 3.5 to 3.12. Its own seven steps run in order | 0 | yes. Client gate, plus an Android run for the offline capture path at step 4.6. |
| 5, steps 5.6 to 5.10 | 10 | 5.7 and 5.8 may float | 0 | yes. Same shape as wave 8. |
| Design briefs 11 to 18 | 11 | each brief writes against the wave 9 seams | 0 | yes. Client gate. |

**Two phases hold the most unknown work, and neither has a measurement behind it.** Phase 0 holds
a coverage climb from 84.34 percent line to 99, over ten files that no test has ever touched.
Phase 5 moves more than 10,000 lines of C++ across three shipping applications, one library at a
time. Report the wave exit, the verification-cycle result, and the real coverage number at every
phase exit.

**The plan does not cut scope to fit a date.** Decision D5 gives Kelby the schedule, and decision
D15 states that nothing defers past the sailing. The sailing on 2026-09-26 stays a real deadline
for the trip, and it stays Kelby's to manage. It is not the unit the phases are measured against.

### Phase A - production safety (waves 1 and 3, blocking, at two depths)

**No phase may land until a backup step exists.** Gap C16 states why. `tools/start-pocketbase.ps1:66-68`
runs `serve --dir=<root>\pb_data`, and PocketBase applies pending migrations automatically on
serve. `tools/register-and-start.ps1` has no copy, no snapshot, and no verification. Deploying
a hook and restarting **is** the migration event today, and it runs unattended.

#### A.1 The backup step

Stop the TripPlanner service only. Copy `Z:\Dad\Coding\TripPlanner\pb\pb_data\` whole to a
dated folder. Record the `sha256` of `data.db`. Port 8090 is a separate process with a separate
data directory, so leave the Health Tracker running. Never stop the host.

Two depths apply:

- **Depth 1, before Phase 0:** the hook tree plus a `data.db` copy.
- **Depth 2, before Phase 1 and every later schema phase:** a full `pb_data` copy plus a
  **content manifest**. The manifest records, per collection, the row count and the `sha256` of
  the ids sorted ascending. It is written to `docs/` as a dated file.

**Steps A.5 and A.6 belong to depth 2. They gate Phase 1, not Phase 0.** Phase 0 is code only,
and the A.2 table below calls it fully reversible. The restore rehearsal, `tools/verify-prod.ps1`,
and the canary write each run against a copy of production, and each needs Kelby at the console
(decision point K2). Gaps C15, C19, and C21 hide document alerts and cash lines
today, and each fix is a hook or a script. Blocking an accident fix behind a restore rehearsal
buys nothing. Depth 1 alone gates Phase 0; depth 1 plus steps A.5 and A.6 gate Phase 1.

#### A.2 Reversibility per phase

| Phase | Revert | Verdict |
|---|---|---|
| 0 | Redeploy the previous `pb_hooks/` tree and restart | Fully reversible. Code only. |
| 1.1 model hooks | Redeploy the previous hooks | Reversible in code, **not in data**. The writes the request hooks let through and the model hooks reject are absent afterwards. |
| 1.2 `created`/`updated` | A migration down removes the fields | **Irreversible in substance.** Dropping an autodate field destroys every timestamp. Re-applying restarts every row at the re-apply moment, so delta sync sees the whole database as changed. One-way. |
| 1.3 `cascadeDelete` | Flag flip | Reversible **before** any delete runs. After a cascading delete the children are gone. Land it with deletes disabled. |
| 1.4 rule audit | Git revert | Fully reversible. Gate only. |
| 1.5 retire the machine-named migration | Restore the file | Reversible only if the fields it added are not dropped. |
| 2 pipeline consolidation | Git revert | Reversible while row shapes are unchanged. Any new column moves it into Phase 1's class. |
| 3 client | Build revert | Fully reversible. Step 3.5 adds a phone-local database, and a downgrade must delete it, never read it. |
| 4, 5 | Library version pin | Reversible. "Nothing lands alone" means each revert is two repositories at once. |

#### A.3 The downs are not trustworthy

Every migration has a down. Most are destructive and nearly all are silent, per gap C26.
`001_access_spine.js:73-84` deletes `scopes` and then **invents** users' original rules rather
than restoring them. `002_collections.js:357-373` loops twenty-six collection names calling
`app.delete` on each, every call inside a bare `catch`. `003`, `009`, `010`, and `011` delete
data-bearing collections the same way. `007` and `008` drop fields silently. A down that
half-fails reports success. `define()` (`collection_rules.js:73-121`) has no revert path and
throws if a collection exists (`:92-104`), so a partially applied down cannot be repaired by
re-running the up.

Two downs refuse, and both refusals are the right shape.
`005_entry_requirements.js:78-81` throws `cannot down 005_entry_requirements: tasks with
source=entry still exist`, and its up throws at `:48-50` when the `tasks.source` select field
is missing. `006_unique_concern_key.js:53-59` throws and names up to five duplicate
`concern_key` values before applying the unique index; its down (`:74-86`) is a true inverse.

**Treat every down as a development-only tool. The production rollback mechanism is the
`pb_data` restore, never `migrate down`.**

#### A.4 The migration ordering hazard Phase 1 creates

PocketBase sorts `pb_migrations` by filename. `0` (0x30) precedes `1` (0x31), so today's order
is `001` through `011`, then `1786677406_*` last. That last position is the only reason it
finds `artworks`. It resolves the collection by the literal `pbc_3803077854` at `:3` and `:31`,
with no name fallback.

1. A rename is safe. The `pbc_` id is fixed at creation.
2. A delete-and-recreate under the same name and type is safe **by coincidence**. The id is
   `crc32("base" + "artworks")` and regenerates identically. Depending on a hash property is
   not a design.
3. A recreate under a different name, or with an explicit id, breaks it. Line 3 throws.

**The real hazard is Phase 1's own step.** Step 1.2 claims migration `012`, and `012_*` sorts
BEFORE `1786677406_*`. On the clean replay step 1.5 mandates, `012` adds `created` and `updated`
to all 33 collections including `artworks`, then `1786677406_*` runs and tries to add them
again. Its down (`:30-40`) has **no** try/catch and calls `removeById` on two literal autodate
ids.

**Retire the file in the same change that introduces `012`.** Add two gate assertions: no
migration filename sorts after a numbered one, and no migration resolves a collection by a
generated id.

#### A.5 Restore verification

A restore is verified, never assumed. Three checks run before the service is advertised:

1. The row count matches per collection, all 33.
2. The id hash matches per collection.
3. `tools/check-foundation.ps1` returns healthy on `100.102.12.105:8091` **and** confirms 8090
   still answers.

Phase 1 adds a fourth check: fetch one representative row per collection and compare it field
by field against the pre-phase capture. A count match with corrupt field values is the failure
mode a count alone misses.

#### A.6 Validating a phase on production

The gate runs against a temporary instance on port 18091 and never sees production data, per
gap S33. Three additions close that.

1. **Rehearse on a copy.** Restore the production `pb_data` into a scratch instance on a third
   port, apply the phase, and run the gate against it. This is mandatory for Phase 1.
2. **`tools/verify-prod.ps1`, a read-only probe.** It authenticates as superuser. It asserts
   that every collection's live API rules match `RULES` string for string, which is gap C8's
   fix pointed at production. It asserts that every collection carries `created` and `updated`
   after step 1.2. It asserts that row counts match the manifest. It asserts that the `006`
   unique index exists and holds. It writes nothing and exits nonzero on any mismatch.
3. **A canary write in one scope, after Phase 1 only.** Create, update, and delete one task in
   a disposable scope. Assert scope stamping, `status` derivation from `state`, and cascade
   behaviour. Then delete the scope. This is the only way to prove step 1.1 fires on
   production, because model hooks are the path no request-level probe reaches.

#### A.7 The quiet window

**Can land while travelers use the app:** Phase 0; Phase P, which touches no server; steps 1.4
and 2.5; Phase 2, provided no schema change rides along; Phase 2b; Phase G, provided its renames
ride the Phase 1 window; Phase 3 client steps, because they ship as a build the traveler chooses
to install; Phase 4 client steps; Phase 5 library extractions.

**Need a quiet window:**

- Step 1.2, because adding autodate fields rewrites 33 collections. Every row's timestamp is
  set at that instant, so any device mid-sync sees the whole database as changed.
- Step 1.3, because the first cascading delete is unrecoverable.
- Step 1.1, because for the duration of the deploy the enforcement rules differ between hook
  families. A write landing in that gap is stamped by neither.

Define the window concretely: no traveler at sea or in transit, the delivery task disabled, and
both `reminder-eval-daily` (06:15 UTC) and the delivery run (06:30 UTC) outside it.

**Phase 1 lands before departure, not during the sailing, and preferably in one window.**

**Exit, depth 1:** a dated hook-tree copy and a dated `data.db` copy exist, and the `sha256` of
`data.db` is recorded in `docs/`. Phase 0 may start.

**Exit, depth 2:** a dated full `pb_data` copy exists, a content manifest exists,
`tools/verify-prod.ps1` runs green against production, and the restore procedure has been
executed once and verified by the three checks of step A.5. Phase 1 may start.

### Phase 0 - stop the bleeding (wave 2, no sibling)

Correctness only. No restructuring. These are bugs in shipped code. Phase A depth 1 runs first.

**This phase is re-derived from the live tree, 2026-08-15.** An earlier Phase 0 chased C2, C4,
and C5. All three are fixed in the working tree, and §7 moves them to Resolved. The caption
fallback the earlier step 0.4 named is fixed too: `days_caption_lib.js:167` sets `tripStart = ""`
and `:169-178` throw. An implementer who ran the earlier list would have written four tests that
pass on the first run. The live defects are C1, C15, C19, C20, C21, C22, C23, C33, C34, C10, and
C14. Steps 0.10 and 0.13 close the two structural rows that block the coverage climb, S16 and S4.

C1 is the one live defect this phase does not close. It needs the access kernel, which is
restructuring, so Phase 1 step 1.1 closes it. C22 supersedes C2: the model hooks exist now, and
they still catch, log, and call `e.next()`.

| Step | Test written first | Then |
|---|---|---|
| 0.1 | A test makes the `scopes` fetch throw and asserts the run aborts rather than caching `[]`. It fails to import: `deliver-notices.mjs` is top-level `await` and exports nothing. | Give the file an exported `run()` entry point first. Fix S17. Then fix C15 at `deliver-notices.mjs:49-58`, and the same shape at `:70`, `:107-109`, `:121`. |
| 0.2 | A test asserts a failed delivery run exits nonzero, and that a missing `TP_URL` aborts rather than defaulting. It fails. | Fix C21 at `deliver-notices.mjs:166` and `:24`. |
| 0.3 | A test makes the `status` derivation throw and asserts the write is rejected. A second test writes a task with no `state` and asserts the stale `status` is not kept. Both fail. | Fix C22 at `reminders_deliver.pb.js:29,32-34,42,45-47`. |
| 0.4 | A test adds a country to the cash pack and asserts the plan reports nonzero port days. It fails. | Fix C19. Pass `knownKeys` at `cash_planner_lib.js:85`, and add an `assertCountryMapsConsistent` equivalent to cash. |
| 0.5 | A test validates a port day whose `country` field is absent and asserts the validator rejects it. It fails. | Fix C20 at `timeline_lib.js:413-420`. Drop the redundant `kind === "port"` conjunct at `:414` and `:417`. |
| 0.6 | A test feeds an unparsable `deadline`, an unmapped country, and an unknown `deadline_mode`, and asserts each throws. All three fail. | Fix C23 at `entry_rules_lib.js:153,480,581,629`. |
| 0.7 | A test drives `runEvaluation` against a fixed date with no module patching. It fails. | Fix C34. Thread `today` through `reminders_eval_lib.js:375`, `reminders_util.js:46-47`, `reminders_deliver.pb.js:67`, and `deliver-notices.mjs:38`. |
| 0.8 | A test asserts no script writes generated code into `tools/`. | Move the generated `run-deliver-notices.ps1` out of the source tree. Fix C10. |
| 0.9 | A test asserts every production `pb/pb_hooks/*.js` and `tools/*.mjs` file appears in the measured set. It fails for twenty-three files. | Generate `$coverageIncludes` from the tree rather than by hand. Fix C14. Report the real number. |
| 0.10 | A test drives the pure half of `reminders_eval_lib.js` with no `app` handle, no clock, and no `console`. It fails to resolve. A second test makes the record load raise, and asserts the engine raises rather than creates a duplicate task. Both fail. | Split the file into a pure library and a thin wired half. Fix S16. Close the four empty catches and both fail-open reads in the same change. Fix C32. |
| 0.11 | The gate asserts 99 percent line and 95 percent branch over the generated include list. It fails at 84.34 and 61.34. | Cover the newly exposed files to the floor. This is the coverage step, and it re-runs the server gate more times than every other step of this phase together. |
| 0.12 | A test makes the whole evaluation raise and asserts the hook rejects rather than swallows. A second test gives one traveler two banks in one scope and asserts the cash-order prompt still appears. Both fail. | Fix C33. Rethrow at `reminders.pb.js:15-17`. Make the ambiguous bank scope at `cash_planner_lib.js:462-463` return a prompt that names the ambiguity, never `null`. |
| 0.13 | A new test file bootstraps its fixtures from `tests/support/` alone. It fails to resolve; no such module exists. | Extract the eight copies of the setup into one shared harness. Fix S4. It lands before step 0.11, because the coverage climb writes against it. |

**Exit:** the gate passes with the generated include list at the unchanged floor, and a new test
covers each repaired path.

**Step 0.9 turns the gate red, and that is the point.** The measured start is 84.34% line and
61.34% branch against a 99/95 floor. Do not lower the floor to turn the gate green; CLAUDE.md §2
forbids it. Report the real number at every checkpoint.

**Steps 0.10 and 0.11 carry most of this phase's cost.** An earlier version of this phase covered
the thirteen fixes and excluded its own exit condition. `reminders_eval_lib.js` sits at
33.58% line, and gap S16 says why: it carries a `_lib.js` name over a `.pb.js` body. It cannot be
covered until it splits, so the split is step 0.10 and it comes before the climb.

**Collision with step 0.8.** Design brief 13 PR 1 writes a generated `LeaveByWalkPack.cpp` into
`client/src/leaveby/`. Step 0.8's test forbids generated code in a source directory. The brief
takes its own qrc alternative instead. Step 0.8 does not move.

**C15 and C19 are the two a traveler would notice.** One suppresses every document alert in a
scope. The other tells the traveler to carry no cash.

### Phase P - the Android package proof (wave 1, beside Phase A depth 1)

**The client must ship to Android, and no Android build has ever run.** Decision D6 makes Android
a first-class target. Gap S30 records the hole. Nothing under
`D:\projects\tripplanner\client\` holds an Android manifest, a gradle file, or a packaging
script. Every later client phase writes code that nobody has compiled for the target.

**The toolchain is installed. The gap is configuration, not tooling.** The Qt
`android_arm64_v8a` kit sits at `C:\Qt\6.11.1\android_arm64_v8a`. `androiddeployqt.exe` ships in
the host kit at `C:\Qt\6.11.1\msvc2022_64\bin\androiddeployqt.exe`. NDK 28 and NDK 29, the full
SDK, and JDK 17 are present. This phase writes the missing files and proves the result. **That is
why this phase is small.** Nothing here installs a toolchain or resolves a version conflict. Every
step writes a file or runs a command against tooling that already sits on the machine.

**This phase runs beside Phase A depth 1, and nothing gates it.** It touches no server, no
production data, and no migration, so no backup protects anything it can damage. It needs no quiet
window and no owner decision. It is therefore the work that starts first, before Kelby rules K1.

**It does need one physical act from Kelby, and that is not a decision.** Stage 2 of the pass
condition installs the package on a phone, so somebody must attach one. §8 records it as physical
prerequisite **PP1**, with Kelby as its owner, in a table of its own beside the owner-decision
table. A decision is a ruling that work waits on; a physical prerequisite is a hand on a cable. The
two are separated so a reader sees PP1 coming rather than meeting it at the pass line. Stage 1
needs no device, so PP1 blocks nothing in wave 1 and nothing in wave 2.

**Phase P owns the Android package proof for the whole plan.** Design brief 15 PR 0 describes the
same work at
`D:\projects\tripplanner\docs\design-brief-15-capture.md`. That brief executes in wave 11, and a
wave-11 brief cannot own a wave-1 job. This section is the authority. The brief points here and
adds nothing of its own. Where the two disagree on a value or on a pass line, this section wins.

##### The package identity, ruled here

**These values are settled now, so no later phase edits the manifest.** A manifest change forces a
new package build and a new device run, which is the most expensive cycle in the plan.

| Setting | Value | Why this value |
|---|---|---|
| Package name | `com.kelbyvp.tripplanner` | A reverse-domain name Kelby controls. It is the identity Android and the update channel key on, so it never changes after the first install. |
| Minimum SDK | 33, Android 13 | `READ_MEDIA_IMAGES` and `READ_MEDIA_VIDEO` first exist at API 33. A lower minimum forces the retired `READ_EXTERNAL_STORAGE` beside them, which is two permission models for one feature. |
| Target SDK | 35, Android 15 | The current target Qt 6.11 supports. |
| ABI | `arm64-v8a`, one ABI | Every phone in scope is arm64. A second ABI doubles the package and the native runtime for no reader. |
| Version name | The `VERSION` of `project(TripPlannerClient ...)` at `D:\projects\tripplanner\client\CMakeLists.txt:2` | One version number for both targets. |

##### The permission list, declared in full now

**The manifest declares all eight permissions in Phase P.** Later phases request them at run time;
none of them adds a permission. The scan, the capture, and the channel are all known today, so
declaring them one at a time buys nothing and costs a package cycle each time.

| Permission | Which feature needs it |
|---|---|
| `android.permission.CAMERA` | Photograph and video capture, Phase 4. |
| `android.permission.RECORD_AUDIO` | Voice capture and transcription, Phase 4. |
| `android.permission.READ_MEDIA_IMAGES` | The device library scan, §6.8.11. |
| `android.permission.READ_MEDIA_VIDEO` | The same scan over video, per decision D30. |
| `android.permission.READ_MEDIA_VISUAL_USER_SELECTED` | The partial-access state of the scan. It first exists at API 34. Android ignores an unknown permission at API 33, so one manifest serves both levels. |
| `android.permission.INTERNET` | The artwork and caption channel of Brief 06b. It is the one network path the client holds. |
| `android.permission.POST_NOTIFICATIONS` | The reminder deliveries of `reminders_deliver.pb.js`. It is a run-time permission from API 33. |
| `android.permission.ACCESS_NETWORK_STATE` | Qt reads reachability through it. The Qt Android template declares it, so omitting it now means adding it later. |

**The manifest declares nothing else.** It refuses `READ_EXTERNAL_STORAGE` and
`WRITE_EXTERNAL_STORAGE`, which the media permissions replaced. It refuses every location
permission: §6.8.12 reads a GPS timestamp out of a photograph's own metadata and never asks the
device where it is.

##### The face runtime and the models, ruled here

**Nothing in the tree ships a runtime or a model today.**
`D:\projects\tripplanner\client\assets\models\` does not exist. Decision D21 named the runtime and
the detector-recognizer pair and stopped there. The rows below add the eye-state model and close the
rest, and §6.6 carries the same ruling beside the `local-ai` library. **Three models ship, not two.**

| Item | Source | Licence | How it arrives |
|---|---|---|---|
| ONNX Runtime, Android | `com.microsoft.onnxruntime:onnxruntime-android`, Maven Central. Version is `TP_ONNXRUNTIME_VERSION`. Gradle reads it as `tpOnnxRuntimeVersion`. The gradle file must not contain a version literal. | MIT | The gradle file of step P.1 declares the coordinate. P.3 passes the property. Gradle puts `libonnxruntime.so` in the package. |
| ONNX Runtime, Windows | The `onnxruntime-win-x64-1.21.0` release asset of `https://github.com/microsoft/onnxruntime` | MIT | Step P.0 pins the version and records the `sha256`. The build fetches, verifies, and caches. The archive never enters the repository. |
| YuNet, the detector | `face_detection_yunet_2023mar.onnx`. Do not take `face_detection_yunet_2026may.onnx`. Raw: `https://github.com/opencv/opencv_zoo/raw/refs/heads/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx`. LFS: `https://media.githubusercontent.com/media/opencv/opencv_zoo/refs/heads/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx`. Model directory MIT, not the zoo repository. | MIT | `D:\projects\tripplanner\client\assets\models\yunet.onnx` |
| SFace, the recognizer | `face_recognition_sface_2021dec.onnx`. Raw: `https://github.com/opencv/opencv_zoo/raw/refs/heads/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx`. LFS: `https://media.githubusercontent.com/media/opencv/opencv_zoo/refs/heads/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx`. | Apache 2.0 | `D:\projects\tripplanner\client\assets\models\sface.onnx` |
| OCEC, the eye state | `https://github.com/PINTO0309/OCEC/releases/download/onnx/ocec_p.onnx` (112 KB, F1 0.9924). Do not take N, S, C, M, or L. | MIT | `D:\projects\tripplanner\client\assets\models\ocec.onnx`. Brief 15 K41 uses it. Phase P proves the file is in the archive. Brief 15 PR 9 loads it. |

**Phase P ships all three models as package assets, plus one bundled test image. A later phase
consumes them.** Neither `D:\projects\tripplanner\client\assets\models\` nor any of the four files
exists today, so step P.0 creates the directory, the three models, and the test image. Design brief
15 lists the same paths and annotates each one "Phase P ships it; this PR consumes it": PR 6 lists
`yunet.onnx` and `sface.onnx`, and PR 9 lists `ocec.onnx`. So the two documents name one artifact
each and neither claims to create it twice. Read the split the same way from either side: **Phase P
ships; brief 15 consumes.**

**Version 1.21.0 is pinned, and a later version is a decision rather than an accident.** One
variable in `D:\projects\tripplanner\client\CMakeLists.txt` holds it.
`build-android.ps1` reads that variable rather than a second copy. The gradle file names the
coordinate `com.microsoft.onnxruntime:onnxruntime-android` and the property
`tpOnnxRuntimeVersion`. It does not name `1.21.0`. The pass line prints the version the run
resolved, so a drift shows itself in the line rather than in a crash on a phone. A version change
re-runs Phase P in full.

**Every licence here is permissive, and none of them forces source disclosure.** MIT and Apache 2.0
both ask for attribution alone. The application reaches four named people, so a copyleft runtime
would be a real constraint; neither of these is one. Each model carries its upstream `LICENSE`
file beside it in `D:\projects\tripplanner\client\assets\models\`. `verify-ui.ps1:226` skips any
file whose name holds `LICENSE`, so a licence file needs no row in the CMake file.

**A licence travels with the artifact, not with the repository it was found in.** The OpenCV Zoo
repository is Apache 2.0, and the YuNet model directory inside it carries its own MIT licence file,
so YuNet is MIT. SFace sits in the same repository and carries an Apache 2.0 file of its own, so it
is Apache 2.0 by its own file rather than by inheritance. Read the artifact's own file every time.
**Step P.0 stores each artifact's own upstream licence text** beside the artifact, which is what
the four `LICENSE` files are.

**The ONNX Runtime archive is a build input, never a repository file.** Do not commit it.
`D:\projects\tripplanner\client\CMakeLists.txt` pins version 1.21.0 and records the `sha256` of the
Windows archive. The build fetches that archive and verifies the hash before it uses one byte.
**The fetch caches**, so a rebuild needs no network. A later rebuild reads
`%LOCALAPPDATA%\TripPlanner\ort-cache`. The cache key is version plus `sha256`. Android takes the
same package through gradle by the same pattern: gradle resolves the pinned coordinate, verifies
it, and caches it. The `sha256` lives in the CMake file; the bytes live in a build cache. This is
why the P.0 asset test counts four files under `client\assets\models\` and no runtime archive.

| Step | Test written first | Then |
|---|---|---|
| P.0 | An asset test asserts that `D:\projects\tripplanner\client\assets\models\` holds the three models and the one bundled test image, that each `sha256` matches a recorded value, and that `D:\projects\tripplanner\client\CMakeLists.txt` names every one of them. The same test asserts `TP_ONNXRUNTIME_VERSION` equals `1.21.0` and that the recorded Windows zip `sha256` appears in `D:\projects\tripplanner\client\CMakeLists.txt`. It fails; the directory does not exist. | Fetch `https://github.com/microsoft/onnxruntime/releases/download/v1.21.0/onnxruntime-win-x64-1.21.0.zip` once. Record its `sha256` in `D:\projects\tripplanner\client\CMakeLists.txt` beside `set(TP_ONNXRUNTIME_VERSION "1.21.0")`. The zip does not enter the tree. A later rebuild reads `%LOCALAPPDATA%\TripPlanner\ort-cache`. The cache key is version plus `sha256`. The rebuild does not need the network when the cache holds a matching file. P.0 plants the pin and the hash. It does not write the fetch helper, gradle, or `build-android.ps1`. Add the directory, the three models, `probe_face.jpg`, and the four `LICENSE` files. Name each of those four asset files in the CMake `RESOURCES` list. `verify-ui.ps1:225-231` walks `client\assets` and fails on any file the CMake file does not name. An unnamed model or an unnamed test image breaks the client gate rather than the Android build. `verify-ui.ps1:226` skips any file whose name holds `LICENSE`. |
| P.1 | A build test asserts that `D:\projects\tripplanner\client\android\AndroidManifest.xml` exists and declares the package name `com.kelbyvp.tripplanner` and all eight permissions of the table above. The same test asserts that the manifest text does not contain `<uses-sdk`. Minimum SDK 33 and target SDK 35 live in CMake as `QT_ANDROID_MIN_SDK_VERSION` and `QT_ANDROID_TARGET_SDK_VERSION`. It fails; the directory does not exist. | Seed `D:\projects\tripplanner\client\android\` from the Qt template. Add the manifest and the gradle files. The gradle file declares `com.microsoft.onnxruntime:onnxruntime-android`. The version comes from the required project property `tpOnnxRuntimeVersion`. The gradle file must not contain a version literal. `1.21.0` lives only in `TP_ONNXRUNTIME_VERSION`. P.3 reads that pin and passes `-PtpOnnxRuntimeVersion`. |
| P.2 | A CMake test configures the client for Android and asserts the configure step succeeds. It fails. | Add an `if(ANDROID)` block to `D:\projects\tripplanner\client\CMakeLists.txt`, beside the existing `if(WIN32)` block at `:104`. Set `QT_ANDROID_PACKAGE_SOURCE_DIR`, the ABI, and the deployment settings. |
| P.3 | A script test runs `D:\projects\tripplanner\client\tools\build-android.ps1` with no device and asserts a nonzero exit on any failed sub-step. It fails; the script does not exist. | Write `build-android.ps1`. Stage 1 configures, builds, runs `androiddeployqt`, then opens the package as an archive and asserts the four facts of the stage-1 table. It fails closed on the first failed sub-step. Stage 1 never touches `adb`. |
| P.4 | A probe test loads all three models on the device and asserts the reported embedding dimension. It fails; no probe is linked. | Link a probe into the package. It loads the YuNet detector, the SFace recognizer, and the OCEC eye-state model through ONNX Runtime, per decision D21, and prints the embedding dimension. YuNet and SFace produce the detection count and the dimension; OCEC only proves it loads, because design brief 15 K41 consumes it later. The stage-2 half of `build-android.ps1` installs, launches, and reads that line. Stage 2 needs physical prerequisite PP1, so it may land after the wave-1 exit. |
| P.5 | A gate test runs `verify-ui.ps1` with the probe source in the tree and asserts a pass. It fails. `verify-ui.ps1:425-437` fails closed on any file under `D:\projects\tripplanner\client\src\` that no ctest binary loads, and `:426` exempts `main.cpp` alone. The probe is device-only arm64 code, so no ctest binary can load it. | Extend the exemption in `verify-ui.ps1` to the device-only probe source, named file by file, never by a wildcard. The comment above `:422` states the reason for each name. Land this in the same change as the probe. Without it the client gate breaks on the first pull request of the phase. |

##### The pass condition runs in two stages

**Most of what this phase proves needs no hardware, so the phase does not wait for hardware.** A
package is a file, and a file answers questions about itself. `build-android.ps1` therefore runs
two stages, and each prints one line and fails closed.

**Stage 1: no device. This is the phase's gating exit.** The script configures, builds, and
packages. It then opens the package as an archive and asserts four facts about the file:

| Assertion | Read from |
|---|---|
| The package exists, and its size is reported in bytes. | The file itself. |
| The package holds the ONNX Runtime native library for `arm64-v8a`. | The `lib/arm64-v8a/` entry for `libonnxruntime.so` inside the archive. |
| The package holds all three model assets at their declared paths. | The asset entries for `yunet.onnx`, `sface.onnx`, and `ocec.onnx`. |
| The manifest declares the eight permissions, the package name, the minimum SDK, and the target SDK. | The manifest inside the archive. |

```
PASS  stage 1  abi arm64-v8a  package 88214016 bytes  onnxruntime lib present  models 3/3  manifest ok
```

**Wave 2 starts when stage 1 passes.** Nothing in the rest of the plan waits for stage 2. Stage 1
catches every failure that would otherwise let a client phase write code nobody compiled for the
target, which is the whole reason §8 rework puts Phase P in wave 1.

**Stage 2: device attached. It confirms the runtime runs on real hardware.** The script installs
the package, launches it, and runs the probe:

```
PASS  stage 2  device <model> api <level>  qt loaded  onnxruntime 1.21.0  yunet faces 1  sface dim 128
```

**Stage 1 cannot prove any of that, and the difference is the point.** A native library present in
an archive is not a native library that resolved its symbols on a device. A model file at a
declared path is not a model the runtime parsed. Stage 1 proves the package carries the right
bytes; stage 2 proves the bytes work.

**Stage 2 does not block wave 2, and it is not left floating.** It must pass before any face work
ships. **The named step that waits on it is design brief 15 PR 6**, global enrolment, face
detection, embedding, and the per-scope index, in wave 11. PR 6 does not start until stage 2
prints its `PASS` line. Between wave 1 and that point, a stage-2 failure costs a fix and no
rework, because no shipped code depends on the runtime yet.

**The size is bytes, and never megabytes.** A rounded megabyte hides a regression of several
hundred kilobytes, and package size is the number decision point K9 trades against the offline
promise. Design brief 15 PR 0 prints megabytes today; it follows this line instead. §11 condition
P4 states the same unit.

**Stage 2 names one target.** It is a physical `arm64-v8a` phone on API 33 or later, attached over
USB, chosen by its `adb` serial in the environment variable `TP_ANDROID_SERIAL`. The script reads
the model and the API level from the device and prints both, so the line records which device
answered rather than which device somebody meant.

**The emulator is a fallback, and it never prints `PASS`.** A Windows x86_64 host cannot boot an
`arm64-v8a` system image, so an emulator run cannot prove the native library on the shipping ABI.
The AVD `tp_api35_x86_64`, from `system-images;android-35;google_apis;x86_64`, exercises the Qt
runtime and the probe logic on the wrong ABI. It prints `PARTIAL` in place of `PASS`, it prints
`abi x86_64`, and it exits nonzero. **A `PARTIAL` line is not a broken toolchain.** It is the
expected result of this host, and a reader who sees one should attach a phone rather than debug
the build.

**Proof of the package alone would prove the wrong half, and that is why stage 2 exists.** An
`.apk` that installs and shows a blank window says nothing about whether ONNX Runtime resolved its
`.so` on the device. Stage 1 closes the cheap half of that hole without hardware: it reads the
archive, so a missing native library, a missing model, or a wrong manifest fails in wave 1 rather
than in wave 11. Stage 2 closes the rest. Neither stage is the whole proof, and the plan ships
both. What the split buys is timing, never a lower standard.

**This is why the probe reads one bundled test image.** The image ships beside the models in
`D:\projects\tripplanner\client\assets\models\`, and step P.0 names it in
`D:\projects\tripplanner\client\CMakeLists.txt` with them. The probe runs YuNet on that image and
runs SFace on the face YuNet found, so the pass line reports a detection count and an embedding
dimension rather than "the library loaded". A load says the `.so` resolved. A detection and a
dimension say the runtime, the models, and the ABI all agree on the device.

**Naming the image in CMake is a requirement, not a tidiness.** §11 condition P5 states it too.
`verify-ui.ps1:225-231` walks `client\assets\` and fails on any file the CMake file does not name,
so an image added and not named breaks the client gate on the first pull request of the phase.

**Exit, and it is the stage-1 line.** The stage-1 `PASS` line prints from one command on a clean
checkout, with no device attached. The artifacts of steps P.0 to P.5 are in the tree. Wave 2 starts
there. Gap S30's Android half closes there. Its Windows half closes at step 5.10, where `packaging`
publishes the Windows installer and its download page.

**Stage 2 is a second exit with a later deadline.** It is not part of the wave-1 exit. It gates
design brief 15 PR 6 in wave 11, and nothing before it.

**Phase P exits on neither gate, and that is deliberate.** Every other phase in §11 exits on
`D:\projects\tripplanner\tools\verify.ps1` or on
`D:\projects\tripplanner\client\tools\verify-ui.ps1`. Phase P exits on the pass lines of
`D:\projects\tripplanner\client\tools\build-android.ps1`, and no gate calls that script. Two
reasons, one per stage. **Stage 2** installs a package on a physical phone, so a gate that called
it would put a device attach in front of every pull request in the repository. **Stage 1** needs no
device but pays a full Android configure, build, and package, which no other gate run pays. Step
P.5 keeps the client gate green through the phase, so the two gates still guard everything they
guarded before. Phase P is the one phase whose own proof a person runs by hand.

### Phase 1 - the access kernel and one migration wave (wave 6, beside Phases 2 and 2b)

**This is now the heaviest phase, and it is the highest-risk plane.** The gap review moved
seven further schema changes into it. The traceability pass of 2026-08-15 moved six more, and
table 1.A names each one. Every one of them touches all 33 collections or adds a
collection, so they must travel together. A second wave over the same tables costs a second
quiet window, a second full backup, and a second rehearsal on a copy.

**Treat Phase 1 as one migration wave.** One `012` migration carries every column change. One
rehearsal proves it. One window lands it.

**Steps 1.16 to 1.20 join this migration wave rather than forming a second one.** They add a
presence check on `days.ship_time_offset_min`, one read route, the source licensing fields, four
enrichment collections, and the per-trip packing state. A second wave over the same tables would cost a second quiet window
(decision point K3), a second full backup, and a second rehearsal. One larger phase is therefore
cheaper than two phases, measured in owner decisions and production verification cycles alike.

Phase A runs first. Step A.4 states the ordering hazard this phase creates.

#### 1.A The migration wave, migration `012`

| Change | Applies to | Gap |
|---|---|---|
| `created` and `updated` autodate fields, through `define()` | all 33 collections | C3 |
| `cascadeDelete` on `rel()`, landed with deletes disabled | every parent relation, plus `album_media.memory` | C6 |
| `rev`, integer, server-incremented on each write | the synced set, defined in 1.A.1 | §6.9.1 |
| `contested_fields`, json array | the synced set, defined in 1.A.1 | §6.9.5 |
| `invites`, a new collection defined T5, unscoped, carrying `code`, `user`, `home_scope`, `granted_scopes`, `redeemed`, `created_by` | new | D13, D25, contract §5 |
| `devices` moves from template T4 to template T7, and keys on `user` | `devices` | C12, contract §5.0 |
| `published_media`, a new collection defined T1, carrying `source_memory` and `scope` | new | S15, contract §7.4 |
| `backup_targets`, a new collection defined **T3, owner-only**, carrying the per-scope destination as `provider`, `account_id`, and `folder_id`, plus `token_ref` and `key_ref`. **T3, not T1, and nobody flips it back.** The row holds `token_ref`, which points at a credential for one person's own cloud account. T1 grants every member of the scope a read, and a couple scope has two members, so T1 would let one partner read the other's backup credential. That is the accident this design exists to prevent. Product-spec §14.6 rule 1 gives each user their own destination for their own data. The scope owner sets the destination, and nobody else needs to read it. | new | C27, §6.8.7, D26 |
| `album_exclusions`, a new collection defined T1 | new | §6.8.4, contract §5 |
| `conflicts` moves from template T1 to template T6 | `conflicts` | S24, §6.9.4, contract §5 |
| Template T6: read and update where `participants.id ?= @request.auth.id \|\| scope.owners.id ?= @request.auth.id`, and the caller is a current scope member | `conflicts` | §6.9.4 |
| `notice_log.task` becomes optional; add `conflict` (relation) and `subject_ref` (text) | `notice_log` | §6.9.6 |
| `ship_time_offset_min` stays a number with `required: false`; presence is enforced on the body and on push `changed` | `days` | C13 |
| Licensing fields on `sources`: license, terms URL, attribution line, retention flag, redistribution flag, and `fetched_on`. Landed as `002` extraFields plus `023` `addIfMissing`. | `sources` | C28, §6.3b |
| `claims`, a new collection defined T5, carrying extract fields plus `status`. `facts` carries `rule_version`, `derivation`, and multi-select `source`. `ships`, `decks`, and `cabins` are T5. Landed as `002` `define()` plus `024` skip-if-exists / `addIfMissing`. | new | S28, S14, §6.3b |
| `likeness_consent` on `travelers`; `source_media` and `input_sha256` on `artworks` | `travelers`, `artworks` | C29, step 2.9 |
| `quota_targets.target` becomes a structured expression carrying a unit, a comparator, a subset filter, a group-by, and a bound | `quota_targets` | C36, step 2b.7 |
| `items.state` moves onto `packing_item_states` as a per-trip row | `items`, `packing_plans`, `packing_item_states` | S12 |
| Retire `1786677406_updated_artworks.js` in this same change | `artworks` | C25 |

`join_codes` is **not** in this wave and is not built. Decision D13 replaces it with an invite
code plus a username. The `invites` collection above is the replacement, and the contract
already carries it at §5 and §7.5.

`conflicts.participants` needs **no** migration. The field exists at
`D:\projects\tripplanner\pb\pb_migrations\002_collections.js:311`. Nothing populates it: the only
writers are `D:\projects\tripplanner\tests\fixtures\reference-trip.js:677` and `:686`. Gap C42
records it, and step 1.9 closes it with a hook, not with a column.

##### 1.A.1 The synced set, named

**Table 1.A and the earlier step 1.2 disagreed.** The table said `rev` and `contested_fields`
land on "every synced collection". The step tested "every collection". A `contested_fields`
column on `places` is noise, and a `rev` column on reference data invites a later sync of that
data as if it were a traveler row.

**The synced set is every collection that `define()` creates with a `scope` relation.** Three
groups are excluded:

1. **T5 reference data:** `places`, `facts`, `sources`, `invites`, and the four collections step
   1.19 adds, `claims`, `ships`, `decks`, and `cabins`. These are unscoped and
   server-only. Contract §7.2 gives reference data its one scoped read route, and step 1.17
   builds it. Step 1.19 does not put those four on the 1.17 route.
2. **`users`.** It is the PocketBase auth collection, not a traveler row.
3. **`scopes`.** It is the scope itself, so it cannot conflict inside a scope.

`created` and `updated` still land on all 33 collections, because a delta probe needs them
everywhere. `rev` and `contested_fields` land on the synced set alone.

#### 1.B The step list

| Step | Test written first | Then |
|---|---|---|
| 1.1 | For each scoped collection, a test writes through `app.save()` and asserts scope stamping, immutability, and after-write checks all run. These fail today. | Register model-level hooks. Fix C1 and C24. |
| 1.2 | A test asserts all 33 collections carry `created` and `updated`, and that every collection of the 1.A.1 synced set carries `rev` and `contested_fields`. A second test asserts that no excluded collection carries either. Both fail. | Add the fields through `define()`. Migration `012`. |
| 1.3 | A test asserts deleting a parent cascades rather than orphaning. A second test asserts an `album_media` row dies with its `memory`. Both fail. | Add `cascadeDelete` to `rel()`. Land with deletes disabled. |
| 1.4 | A test compares every live rule to `RULES` string for string. A second test asserts `devices` is template T7 and keys on `user`. Both fail. | Replace the empty-rule audit. Move `devices` to T7. Fix C8 and C12. |
| 1.5 | Migration replay tests: apply, revert, re-apply on a clean data directory. A test asserts no migration filename sorts after a numbered one, and that no migration resolves a collection by a generated id. | Retire `1786677406_updated_artworks.js` in the same change that introduces `012`. Fix C25. |
| 1.6 | A test asserts `published_media` is T1 and that a promoted copy is readable by the target scope's members. It fails, because no such collection exists. | Add `published_media`. Keep `memories` at T4. Unblocks §6.8.3. |
| 1.7 | A test posts to `POST /api/tp/invite` as a scope owner and asserts an `invites` row lands with a code, a username, and `redeemed` false. A second test asserts no client rule can list `invites`. A third test asserts the collection carries no `expires` field, per D25. All three fail. | Add the mint route and the `invites` collection at T5, per contract §5 and §7.5. The invite grants no scope by itself. |
| 1.8 | A test posts to `POST /api/tp/register` with a username and a valid invite code, and asserts a `devices` row lands with `user` set and `redeemed` stamped. A second test asserts a re-post of the same code is refused. Both fail. | Add the registration route. Issue a key-bound long-lived device token, distinct from a session. Fix the token-less registration half of C12. |
| 1.9 | A test appends a version to a `conflicts` row from a second traveler and asserts `participants` now holds both users. It fails; nothing populates the field. | Add the hook that maintains `conflicts.participants` from `versions[].by`. Fix C42. |
| 1.10 | A test asserts template T6 lets a current-member participant update a `conflicts` row, that a departed member is refused, and that `notice_log` accepts a row with no `task`. All three fail. | Add T6 and move `conflicts` onto it. Make `notice_log.task` optional and add `conflict` plus `subject_ref`. |
| 1.11 | A test asserts a `backup_targets` row is readable by its scope's owners and by nobody else. A second test asserts the row carries `provider`, `account_id`, `folder_id`, and `token_ref`, and that no `destination_path` field exists. A third test asserts a second member of the same scope, who does not own it, is refused the read. All three fail; no such collection exists. | Add `backup_targets` at **T3, owner-only**, carrying the Google Drive destination as `provider`, `account_id`, and `folder_id`, plus `token_ref` and `key_ref`. T1 would let one partner in a couple scope read the other's backup credential; see the Phase 1 change table row for the reason. Fix C27. It is the schema half of invariant I6; step 2.6 builds the classification half. |
| 1.12 | A test asserts an `album_exclusions` row keeps one memory out of one album, and that the exclusion never crosses a scope. It fails. | Add `album_exclusions` at T1. Unblocks §6.8.4. |
| 1.13 | A test parses the collection inventory of `D:\projects\tripplanner\docs\access-control-contract.md` §5 and asserts it names exactly the collections `RULES` defines, with the same template letter for each. It fails on six rows. | Amend the contract in the same change as migration `012`. |
| 1.14 | A test posts a field-level envelope to `POST /api/tp/sync/push` carrying `base_rev` and `changed`, and asserts a three-way merge. A second test asserts a raw collection PUT that skips the route is refused for a synced collection. Both fail. | Add the route. It authenticates as the device user. The merge stays off the model hooks, because a model hook sees no request body. |
| 1.15 | An orphan audit reports zero orphans per relation. Then a delete test asserts each relation behaves as its own row of the deletion table says: cascade, block, or null-and-tolerate. | Enable deletes, per relation, never as one flag flip. Fix C6. |
| 1.16 | Superuser creates a `days` row with `trip`, `date`, `kind`, `created_by`, and no `ship_time_offset_min` key. Assert 400 and the token `days.ship_time_offset_min is required`. A peer create with `ship_time_offset_min: 0` asserts 200 and stored `0`. | Keep `required: false`. Refuse a missing key on the request body and on push `changed`. Accept an explicit `0`. No migration. Fix C13. |
| 1.17 | Superuser seeds one `places` row, one Scope A itinerary (`trips` / `days` / `occasions` / `activities` with `activities.place` set), and one `facts` row whose `subject_ref` is `places/<placeId>`. A scope member `GET /api/tp/reference?scope=<scopeA>` with a users token. Assert 200. The place and the fact arrive. A second test asserts the same member cannot list `places`, `facts`, `sources`, or `invites` through the collection API (`getFullList` and `getOne`). | Add `GET /api/tp/reference`. Authenticate as `users`. Take `scope` from the query. Derive allowed tokens from the itinerary allow-list only (`trips`, `days`, `occasions`, `activities`, plus `places/<id>` from `activities.place`). Return matching `places` and `facts` only. Do not return `sources`. Do not return `invites`. Do not add a `listRule`. Add no migration. Fix C11. |
| 1.18 | Superuser creates a `sources` row with `license: "CC-BY-SA-4.0"`, empty `attribution`, valid `terms_url`, valid `fetched_on`, and explicit `may_store_raw` / `may_redistribute` booleans. Superuser writes a `facts` row whose `source` is that id. Assert the facts write is refused with token `source attribution is required`. A second test reads collection `sources` and asserts fields `license` (text), `terms_url` (url), `may_store_raw` (bool), `may_redistribute` (bool), `attribution` (text), `fetched_on` (date) exist. A third test, the 1.17 member `GET /api/tp/reference?scope=<scopeA>` fixture with the happy-path source filled so its license may attach to a fact, asserts 200 and that the body has `sources`. The cited source arrives as `{ id, name, url, attribution, class }` only. | Add the six fields on `sources` through `define()` in `002_collections.js` and through `023` `addIfMissing`. Schema-require `license`, `terms_url`, and `fetched_on`. Leave both bools and `attribution` schema-optional. Name `AFTER_WRITE.sources = "assertSourceLicenseFields"` and `AFTER_WRITE.facts = "assertFactSourceAttribution"`. Change `denorm.pb.js` so an unscoped collection still runs `runAfterWriteChecks`. Add `D:\projects\tripplanner\pb\pb_hooks\license_lib.js` as a pure Plane 7 lib. On a source update, refuse a clear of attribution when any fact cites that id and the license still requires a line. Put cited `sources` on `GET /api/tp/reference` with five payload keys. Fix C28. Wikivoyage is CC BY-SA (`product-spec.md:645`: "CC licensed, attribution required"), so the attribution travels with every derived line. |
| 1.19 | Superuser writes two current `claims` on one `(subject_ref, key)` with two sources. Superuser writes one `facts` row whose `source` is both ids, plus `rule_version` and `derivation`. Read-back holds both ids and both columns. A superseded claim stays readable by id. A second test walks cabin → deck → ship. Both fail on tip `cdc73f3`. | Add `claims`, `ships`, `decks`, and `cabins` at T5 through `002` `define()` and `024` skip-if-exists. Add `facts.rule_version` and `facts.derivation`. Set `facts.source` `maxSelect: 20`. Walk every cited id. Emit `facts.source` as an id array on `GET /api/tp/reference`. Do not add those four collections to the payload. Fix S28. Mark S14 Resolved as schema landed. |
| 1.20 | A test creates two concurrent trips, one traveler, one wardrobe item, and one `packing_plans` row per trip. It writes `packed` on trip A and `owned` on trip B through `packing_item_states`. Each trip reads its own state. The test fails first: `packing_item_states` does not exist, and `items.state` is one field with no trip dimension. | Add `packing_item_states` via `define()` at T1, grain `(packing_plan, item)` — per plan, hence per trip and per traveler. Migration `025` copies each existing `items.state` onto every matching traveler plan, then drops `items.state`. A `to_buy`, `packed`, or `worn` item with no matching plan fails migrate. `items` keeps `traveler`, `category`, `name`, and `attributes`. Check-off writes `packing_item_states`. It never PATCHes `packing_plans` and never sets `user_edited`. Fix S12. |
| 1.21 | `tests/access/dispatch_split.test.js` asserts `scope_lib.js` is absent, `dispatch_lib.js` owns `AFTER_WRITE_IMPL`, and `access_membership_lib.js` does not. `tests/access/dispatch_lib.test.js` and `tests/access/access_membership_lib.test.js` take the split cases. `tests/artwork/catalog.test.js` and `tests/caption/catalog.test.js` parse `dispatch_lib.js`. They fail first: `scope_lib.js` still mixes both planes. | Split `scope_lib.js` by job. Membership I/O moves to `access_membership_lib.js`. Dispatch engine moves to `dispatch_lib.js`. Retarget every `require`. Delete `scope_lib.js`. No shim. Fix S3. |
| 1.22 | Extend the 1.1 grep in `tests/access/access_model_hooks.test.js` to `sync_push_lib.js` and `register_lib.js`. Same three phrases. On tip `09f9f69` those files are already clean, so the test is **green on write**. Do not invent a failing hit. | Lock the grep. **Do not edit engine files.** Keep every `app.save` / `app.delete` / `set("scope")` (K10). Mark C24 Resolved with the live persist paths plus the phrase grep. Do not implement §11 item 3. |

**Migration number collision at step 1.2.** Design brief 12 claims `012_day_ashore_window.js`.
Step 1.2 claims migration `012` for the wave. Phase 1 keeps `012`. Brief 12 renumbers.

**Why the two invite routes land here.** Step 1.4 freezes the live rules against `RULES`. A rule
set frozen with `devices` at T4 freezes the wrong rule, and the device-revoke path stays broken
behind a green gate. Contract §5 rules that T6 and T7 land with their fields in one migration or
not at all. C12, the `invites` collection, and both routes therefore land inside this wave.

**Why the contract amendment is a step, not a follow-up.** `access-control-contract.md` §5 says
"Any collection absent from this table must not ship." Migration `012` adds `invites`,
`published_media`, `backup_targets`, and `album_exclusions`, and it moves `devices` and
`conflicts` to new templates. Landing the migration without the amendment lands a violation of
the document that is authoritative for access. The amendment is already written; step 1.13
asserts that the two agree, and it fails when either side drifts.

**Why cascade deletes get their own step.** Step 1.3 lands them disabled, which is the reversible
half. Nothing turned them on. A blanket flip is itself an accident vector: cascade on the `trip`,
`day`, and `occasion` relations turns one mis-tapped delete into an unrecoverable chain. Step
1.15 therefore decides per relation and audits for existing orphans first.

**Exit:** no `*Request` hook performs enforcement. Sync has the timestamps, the revision counter,
the contested-field column, and the push route it needs. The device-revoke path works. A traveler
joins with a username and an invite code. `published_media`, `backup_targets`, and
`album_exclusions` exist, and nothing writes them yet. The contract and `RULES` agree row for row.

### Phase 2 - the derivation pipeline (wave 6, beside Phases 1 and 2b)

**This phase and the occasions artwork slice touch the same three files, and neither one owns the
order.** Decision D4 gives that slice to a Grok session, and it rules the sequence: whichever lands
first, the other rebases onto it. If the occasions slice lands first, Phase 2 absorbs it as the
third subject row and deletes it with the other two. If Phase 2 lands first, the occasions slice
becomes one `ARTWORK_OF` row and no new file. Kelby tells the Grok session which it is, at decision
point K5. Do not assert an order here that the owner declined to set.

| Step | Test written first | Then |
|---|---|---|
| 2.1 | The existing artwork and caption suites are re-pointed at one engine plus two descriptors. They fail to compile. | Build `pipeline/` in `pb_hooks/`. |
| 2.2 | A test adds a third subject type by adding **only** an `ARTWORK_OF` row, and asserts enqueue works. It fails today. | Delete `days_artwork_lib.js`, `occasions_artwork_lib.js`, `days_caption_lib.js` and their `.pb.js` wrappers. One table-driven enqueue replaces the two copied pipelines. Fix S1 and C44. |
| 2.3 | A test asserts no `.pb.js` file exceeds 40 lines, and that the moved policy appears in the measured coverage set. Both fail. | Move lifecycle policy out of `artwork.pb.js` and `caption.pb.js`. Fix C9: a `.pb.js` file runs inside the JSVM and no include can reach it, so the 176 uncovered lines at `artwork.pb.js:112-170` move into a library that `node --test` measures. |
| 2.4 | Worker tests re-pointed at `tools/pipeline/`. | Consolidate the tool halves. |
| 2.5 | A test asserts no source file contains a production hostname, and that one module holds the PocketBase authentication. Both fail. | Adopt `artwork-cli-bootstrap.mjs` in the seven copies. Fix S5: seven copies of the authentication, and the host baked into five files. |
| 2.6 | A test asserts that every collection carries an `EXPORT_OF` classification, that an unlisted collection defaults to `never`, that an export tool called without `--scope` exits nonzero, and that two scopes produce two manifests rather than one. All four fail. | Add `EXPORT_OF` to `catalog.js`. Classify all 33 collections plus the eight the Phase 1 wave adds. Give the four exporters under `D:\projects\tripplanner\tools\` a mandatory `--scope`. Fix C17a. Write one manifest per scope, per §6.8.6, and fix C17b in the same module. |
| 2.7 | A test derives the occasion artwork subject key from stable occasion fields and asserts the client computes the same key. It fails; the key comes from the record id. | Fix C40. Move the subject key into the descriptor. |
| 2.8 | A test exports a bundle for an occasion and asserts the validator finds the stamped key. It fails; the exporter stamps `day.artworkKey` only. | Fix C41 inside the consolidated exporter. |
| 2.9 | A test enqueues a try-on render from a traveler photograph that carries no recorded likeness consent, and asserts the enqueue is refused. A second test asserts `provenanceComplete` refuses a record with no `source_media` and no `input_sha256`. Both fail. | Fix C29. Gate the enqueue on the `travelers.likeness_consent` field of table 1.A, and add `source_media` plus `input_sha256` to the provenance set at `artwork_prompt_lib.js:487,565`. Reproducibility means nothing until the inputs are pinned. |

**`EXPORT_OF` is the work behind invariant I6's done condition.** §11 item 11 made a classified
exporter a condition of done, and no step built the classification. Step 2.6 builds it. Step 1.11
builds the `backup_targets` schema it writes to. Three collections need an explicit row rather
than the `never` default: `places`, `facts`, and `sources` are `shareable`, because product-spec
§13.1 requires a dock pre-download of every enrichment fact. They reach the client through the
contract §7.2 scoped route, never as a whole-table dump.

**Exit:** the occasions subject type ships as a table row. About 800 duplicated lines are gone,
including the near-duplicate pair of C44. Every export path names a scope.

### Phase 2b - the domain rules plane (wave 6, beside Phases 1 and 2)

Plane 7 exists as code today and as no stated plane. Gap S13 records the hole: the largest body
of business logic in the repository had no owner, no shared shape, and no pack rule. This phase
gives it a shape. It runs after Phase 0, because Phase 0's steps 0.4 to 0.7 repair the same files.

| Step | Test written first | Then |
|---|---|---|
| 2b.1 | A twin test asserts that `documents.kind`, `days.kind`, `occasions.kind`, `exposure`, `activity_level`, and `tasks.status` match their code tables. It fails five times. | Move each enumeration into a twinned pack. Fix S25. |
| 2b.2 | A test asserts a `drive` day and a `rest` day each produce occasions from a pack. It fails; `timeline_lib.js:223` returns `[]`. | Give timeline a pack. Replace the 140-line `if` chain at `:85-224`. Fix S19. |
| 2b.3 | A test drives one shared pack loader, one country normalizer, and one prompt-object builder from both the cash library and the entry library. It fails to resolve. | Extract the shared shape. Fix S18. |
| 2b.4 | A test asserts the production notice-to-task field map equals the seed map, field for field. It fails or it passes by luck; either way it did not exist. | Make one map. Fix S26. |
| 2b.5 | A test adds an entry regime, a passport kind, and a task source by data alone. All three fail. | Move `COUNTRY_TO_REGIME`, `resolveDeadline`, `isPassportKind`, and the `task_cutover_lib.js:16-18` substring into packs. Fix S34. |
| 2b.6 | A test asserts `packing_attributes.js`'s `FORMALITY_MAP` and `CATEGORY_DEFAULTS` come from a pack. It fails. | Move the attribute vocabulary to data before the quota engine reads it. Fix S27. |
| 2b.7 | A test expresses each of product-spec §7.6's three quota examples and asserts each one round-trips: 60 percent of evening outfits at formality 3 or more; at least two per required dress code; no more than three from one colour family. All three fail against a bare number. | Fix C36. Read the structured `quota_targets.target` of table 1.A, and validate the unit, the comparator, the subset filter, the group-by, and the bound. Fix the field before writing the engine. |

`passportMeetsRule` and `assertParentScope` are decided in this phase, not deferred. Either a
production path calls each one, or each one is deleted. Gap S35.

**Exit:** every enumeration and every rule table in Plane 7 is a twinned pack. The gate fails on
drift.

### Phase G - trip generalization (wave 7)

**The model says cruise in six hook libraries, and most trips are not cruises.** Kelby ruled it
on 2026-08-15, and §12 decision D14 records the ruling: the trip model covers any trip kind, and
a new trip kind is a pack row rather than a branch. Gap C43 carries the evidence.

**This phase is built now, not after the sailing.** Decision D15 states that nothing defers past
2026-09-26. The rename touches every hook that reads a day, so it gets cheaper the earlier it
lands and dearer with every brief 11 to 18 screen. Phase G runs after Phase 2b, because 2b moves
the same enumerations into packs and Phase G then generalizes their contents.

| Step | Test written first | Then |
|---|---|---|
| G.1 | A twin test asserts `data/day_kinds/packs/*.json` and `pb/pb_hooks/day_kinds_pack.js` agree on `pack_version` and content hash. It fails; neither file exists. | Add the `day_kinds` pack and its JS twin. Kinds include `port`, `sea`, `drive`, `rest`, `flight`, `rail`, `hotel`, `embark`, and `disembark`. Add `tools/sync-day-kinds.mjs` and name it in `tools/verify.ps1`. |
| G.2 | The same twin test for `data/place_kinds/packs/*.json` and `pb/pb_hooks/place_kinds_pack.js`. It fails. | Add the `place_kinds` pack, its twin, and `tools/sync-place-kinds.mjs`. |
| G.3 | A test reads a day and asserts the field is `segment_time`, and that no source file names `ship_time`. It fails at 46 sites. | Rename `ship_time` to `segment_time` across the migrations, the hooks, the tools, the tests, and the client. |
| G.4 | A test reads a day and asserts the field is `place_name`, and that no source file names `port_name`. It fails. | Rename `port_name` to `place_name` everywhere. |
| G.5 | A test reads a segment and asserts the field is `segments.vehicle_name`, and that `trips.ship` is gone. It fails. | Rename `trips.ship` to `segments.vehicle_name`. |
| G.6 | A test adds a trip kind by adding **only** a `day_kinds` row, and asserts every subsystem produces output for it. It fails in six libraries. | Delete the `kind === "port"` branches from `timeline_lib.js`, `caption_lib.js`, `cash_planner_lib.js`, `artwork_prompt_lib.js`, `caption_facts_pack.js`, and `packing_climate_pack.js`. Each reads the pack instead. Fix C43. |
| G.7 | The whole suite runs against a second fixture trip that is a road trip: no ship, no port, `drive` and `hotel` days, one country. It fails. | Add the second fixture trip under `D:\projects\tripplanner\tests\fixtures\`, and add it to the gate. |

**Why the second fixture is a step and not a nicety.** CLAUDE.md §2 sets the floor at 99 percent
line and 95 percent branch. Every fixture in the tree today is the Escape sailing. The `drive`
and `rest` branches of `timeline_lib.js:223` return `[]`, and no test proves otherwise, because
no fixture ever produces a `drive` day. A generalization with one cruise fixture behind it is a
rename, not a capability. The road-trip fixture is the measurement.

**The renames ride the Phase 1 quiet window when they touch a column.** `segment_time`,
`place_name`, and `vehicle_name` are column renames on live rows. Land them inside migration
`012` when Phase 1 has not yet run, or inside one later migration with its own window.

**Exit:** a road trip and a cruise both run the full suite green from the same code. No hook
library branches on `kind === "port"`. `day_kinds` and `place_kinds` are twinned packs, and the
gate fails on drift.

### Phase 3 - the client data layer (waves 4 and 9)

| Step | Test written first | Then |
|---|---|---|
| 3.1 | ViewModel tests are re-pointed at `ITripRepository` with a fake. They fail to compile. | Extract the interface. `FixtureRepository` implements it. Fix S2: the ViewModel reads the fixture directly today, at `TodayViewModel.h:161`, and that blocks I2. |
| 3.2 | A transport test asserts a call returns immediately and delivers by signal. It fails. | Make `IAssetTransport` asynchronous. Delete the nested `QEventLoop`. Fix C7 at `QNetworkArtworkTransport.cpp:42-44`, where the synchronous transport blocks the interface. |
| 3.3 | A caption test runs against `AssetChannel` plus a descriptor. It fails. | Merge `ArtworkChannel` and `CaptionChannel`. |
| 3.4 | A link test asserts `TripPlannerCore` does not link `Qt6::Network`. It fails. | Split `TripPlannerNetwork`. |
| 3.5 | A store test asserts a read is answered with the network disabled. It fails. | Adopt the `store` library from step 5.1. The library supplies the implementation. TripPlanner supplies its own DDL and step array, and wires `LocalStoreRepository` onto it. |
| 3.6 | A sync test asserts a queued write replays after reconnection. It fails. | Adopt the `sync` library from step 5.3. The library supplies the implementation. TripPlanner registers the synced set, including `packing_item_states`, and its conflict-record policy, against the Phase 1 timestamps. It pushes through `POST /api/tp/sync/push` of step 1.14. |
| 3.7 | A pure test drives `LayoutService` across the three width classes of app-spec §3.1 with no window. It fails to compile. A second test asserts every size derives from a dp unit, and that a 200 percent text scale reflows without clipping. It fails against the fixed pixels at `client/qml/theme/Theme.qml:12-27` and `client/qml/screens/LeaveByScreen.qml:107`. | Add `LayoutService`. Delete `Theme.qml:36-37`. Split the capability axis from the width axis. Add the dp unit and the text-scale seam of app-spec §2.3-2.4. Fix S20, S21, and S31. |
| 3.8 | A test reads the destination table from a ViewModel and asserts five rows. It fails to compile, and it would report four. | Move `Destinations.qml` to C++ as `RowModel<Destination>`. Add the fifth destination. Fix S23. |
| 3.9 | A test asserts `ActionRegistry` yields no keyboard row when `hasKeyboard` is false, and that `Ctrl+1..5` derive from the destination table. It fails. | Add `ActionRegistry`. Delete the hardcoded `Shortcut` at `main.qml:28-31`. Fix S29. |
| 3.10 | A test asserts the persistent frame paints the top bar, the scope chip, and the status strip on every screen. It fails. | Add the frame of app-spec §4.2 to `AppFrame.qml`. Remove the per-screen heads at `screens/TodayScreen.qml:47-55`. Fix S22. |
| 3.11 | A test asserts one colour token table answers every skin query, and that `SkinController` mirrors no struct of its own. It fails; the tokens resolve across the catalogue, the ViewModel, and `Theme.qml`, and the 16-token struct is mirrored twice at `SkinController.h:22-36` and `:57-71`. | Collapse colour resolution onto the catalogue, per §6.4.10. `Theme.qml` keeps geometry, motion, and derived alphas alone. Fix S6. |
| 3.12 | A gate run asserts the layout suite executes at all three width classes, and that it fails when one screen clips at the narrowest. It fails; the gate exercises one form factor. | Add the width-class matrix to `D:\projects\tripplanner\client\tools\verify-ui.ps1`. Fix S32. The matrix is what keeps steps 3.7 to 3.10 measured rather than claimed. |

**Steps 3.7 to 3.10 carry the form-factor architecture.** Kelby ruled the platform target on
2026-08-15, per §12 decision D6: Windows and Android from one codebase. Three of the four items
that ruling settles are steps 3.7, 3.8, and 3.10; §6.4.4, §6.4.5, and §6.4.13 specify them. The
fourth is `devices` ownership, at Phase 1 steps 1.4 and 1.7, specified in §6.4.14. Every brief
10 to 18 screen writes against all four, and retrofitting any one of them edits every screen.

**Steps 3.5 and 3.6 depend on steps 5.1 and 5.3.** TripPlanner builds neither a store nor a
sync engine from nothing. Phase 5 supplies both as libraries, so steps 5.1 and 5.3 land first.
Steps 3.1 to 3.4 carry no such dependency and run in the order §8 states above.

**Design brief 17 is the first consumer of `ITripRepository`, at step 3.1.** Without that, the
brief adds `PackingChannel` as a third hand-written channel, and it hand-rolls a write queue
with retry classes in `pendingPatches`. That queue duplicates the `SyncEngine` of step 3.6 for
one collection. `PackViewModel` depends on the interface instead, which turns throwaway work
into Phase 3 progress. This is the cheapest correction the brief review found.

**Exit:** the client answers from local state. The fixture becomes one repository among three,
not the only one.

### Phase 4 - capture (wave 9, beside Phase 3 steps 3.5 to 3.12)

Voice capture, photo capture, video capture, transcription, and return-to-ship alerts. See §9.

**What this phase depends on.** It adopts `media-capture` from step 5.4 and `speech` from step 5.5,
so wave 8 gates it. It needs `TimeDomain` and `IPlatformServices` from §6.4. It does **not** depend
on step 3.5 or step 3.6: it writes to `CaptureIndex`, the sanctioned interim store of brief 15 K3,
and it waits for neither `LocalStoreRepository` nor `SyncEngine`. That is why it runs beside Phase
3's second half rather than behind it.

**One library covers all three media; a second library covers transcription.** Decision D16
rules that photo, voice, and video live in one `media-capture` library, and that a medium is a
table row rather than a class. Decision D17 rules that transcription is built, and it lives in a
separate `speech` library, because a recorder and a recognizer have different dependencies and
different failure modes. Phase 4 adopts `media-capture` from step 5.4 and `speech` from step 5.5.
Both ship for this trip.

**Capture is the one input nobody can recreate.** §9 states it, and product-spec §17.3 states it:
raw captured data with correct timestamps is recoverable later; data never captured is gone. That
is why this phase holds positive work and not only a fence.

| Step | Test written first | Then |
|---|---|---|
| 4.1 | A ViewModel test records ten seconds of audio through a fake `IMediaCapture` and asserts one ledger row, one file, and one `DeviceClock` record. It fails to compile. | Adopt `media-capture` from step 5.4. Add `CaptureViewModel` over `CaptureIndex`. |
| 4.2 | A test captures a photograph and asserts the ledger row carries the device clock, the offset, and `screen_state = unscreened`. It fails. | Add the photo path. One medium is one row of the medium table, never a new class. |
| 4.3 | A test captures a video clip and asserts the same ledger shape with no new code path. It fails. | Add the video row. If it needs a new class, D16 is broken and the medium table is wrong. |
| 4.4 | A test transcribes a fixed audio fixture and asserts the transcript lands beside the recording, and that a failed transcription leaves the recording intact and flags itself. It fails to compile. | Adopt `speech` from step 5.5. The recording is the memory; the transcript is a convenience, per D17. |
| 4.5 | A test asserts a return-to-ship alert fires at the all-aboard time minus the walk time, against a fixed clock and a missing offset. It fails. | Add the alert over `IPlatformServices.scheduleAlarm`. A missing `segment_time` offset raises a visible blocked state, never a silent alarm at the wrong hour. |
| 4.6 | A test asserts capture works with the radio off, across four consecutive fixture days, and that nothing queues to the network. It fails. | Prove the offline path. This is the sea-day case. |
| 4.7 | A test asserts `screens[]` and `screen_state` are absent from every serialized payload. It fails while brief 15 writes `screened: false`. | Replace the boolean with `screen_state` and `screens[]`, behind a serializer allow-list. Never a drop-list; I5 forbids one. |

**Phase 4 is Plane 8's first slice, and the rest of Plane 8 stays out.** §6.8.9 sets the line.
Ships: capture, transcription, the local ledger with `screen_state = unscreened`, trash plus
tombstones. Does not ship: classifiers, promotion, `published_media` writes, albums, exclusions,
and backup export. Three gate assertions hold that line, and each is falsifiable:

| Guard | The assertion |
|---|---|
| G1 | The kernel refuses a write that changes `memories.scope`, and a test drives that refusal on the model hook. Scope immutability is the mechanism; an enumeration of code paths is not. |
| G2 | `memories` resolves to template T4 in `RULES`, and the live rule audit of step 1.4 proves it against production. |
| G3 | Every entry point under `D:\projects\tripplanner\tools\` appears in one allowlist, and each entry whose `EXPORT_OF` class is not `never` refuses to run without `--scope`. No path copies a `memories` row or a private-pack row across a scope or into a client bundle. |

**G3 replaces the earlier "no export tool exists" assertion.** Four exporters exist today:
`export-artwork-bundle.mjs`, `export-artwork-bundle-lib.mjs`, `export-caption-bundle.mjs`,
`export-caption-bundle-lib.mjs`, and `artwork-auto-export.mjs` beside them. The old wording would
have forced an implementer to delete the Brief 08 and Brief 09 publish path to keep a media gate
green. Those exporters stay, and step 2.6 gives them `--scope`.

An unscreened, unpromoted photograph in a personal scope is the correct resting state. The
promotion path, the album path, and the backup exporter of §6.8 all wait for screening to have
an implementation, per §6.6.

**Exit:** see §11, Phase 4 conditions P4.1 to P4.6.

### Phase 5 - shared libraries (waves 8 and 10)

Kelby approved all six on 2026-08-14. The second codebase survey added `release-channel`. Kelby's
rulings of 2026-08-15 added `local-ai`, `speech`, and `packaging`. The steps are renumbered by run
order, and every cross-reference in §8 to §12 now uses the new number.

| Step | Library | Why here |
|---|---|---|
| 5.0 | `core-kernel` | The pathfinder. Every C++ library needs it. Three consumers exist. |
| 5.1 | `store` | Phase 3 step 3.5 blocks on it, and the local store is the core product promise. |
| 5.2 | `auth` | `pocketbaseoauthflow.*` lives inside `kvp_sync` today and would otherwise travel with `sync`. |
| 5.3 | `sync` | Phase 3 step 3.6 blocks on it. It carries pass 1 of the conflict mechanism. |
| 5.4 | `media-capture` | Phase 4 steps 4.1 to 4.3 block on it. Photo, voice, and video in one library, per D16. |
| 5.5 | `speech` | Phase 4 step 4.4 blocks on it. Transcription, per D17. |
| 5.6 | `local-ai` | The Ollama half of the dad2023 dependency. It has no client consumer, per D19. |
| 5.7 | `comfy-client` | Adoption and vendor-sync verification. The library is already built. May run in parallel. |
| 5.8 | `pb-rules` | JavaScript, no dependencies. May run in parallel. |
| 5.9 | `release-channel` | Moved after `sync`. Updater drift in family applications costs nothing before the sailing; a missing local store costs the product. |
| 5.10 | `packaging` | Ruled in by Kelby on 2026-08-15. It lands after `release-channel`, because it publishes what that contract defines. |

**Renumber map from the previous version of this document:** `store` 5.3 to 5.1; `auth` 5.4 to
5.2; `sync` 5.5 to 5.3; `media-capture` 5.7 to 5.4; `comfy-client` 5.1 to 5.7; `pb-rules` 5.6 to
5.8; `release-channel` 5.2 to 5.9. `core-kernel` keeps 5.0. The three review appendices quote the
old numbers verbatim, and they are left as written, because an appendix records what a reviewer
read.

**Steps 5.7 and 5.8 may run in parallel with any other step.** Both are JavaScript, both have no
dependencies, and neither touches a C++ target. The one-at-a-time rule below governs the C++
extractions, which is what it was written for.

**Three rules govern every extraction in this phase.**

1. **Nothing lands alone.** Each library ships together with its TripPlanner adoption. That
   turns a one-consumer guess into a two-consumer abstraction. It is the whole reason the
   product-spec §16.5 objection does not apply.
2. **Every shipping consumer's suite is green before and after.** The Health Tracker has live
   users, and its gate must report a coverage number first (D3, owned by Grok; gap S9). Kelby's
   Christmas and the Stock Tracker also ship, so an extraction that touches one of them lands
   with that application's own gate green. The gates stay separate. The floors differ, 0.85
   against 0.99, and the tools differ, OpenCppCoverage against `node --test`.
3. **One C++ library at a time.** No two C++ extractions are in flight together. Steps 5.7 and
   5.8 are JavaScript and are exempt.

#### 5.0 `core-kernel`

Not a new capability, and not one of the six. It is the generic subset of `kvp_core` that all
four C++ libraries need. It must exist first, because `kvp_core` also contains
`D:\Projects\Diet\src\core\models.h` - **774 lines of food and meal structs**. Any library that
links `kvp_core` today drags the Health Tracker's entire domain into TripPlanner. Gap S11 records
it, and this step is its fix.

Moves: `result.h` (106), `timestamp.h` (40), `writebatch.h` (95), `ikeyvaluestore.h` (24),
`chunkedtask.h` (79), `deviceid.h`, `appstatekeys.h`. Stays: `models.h`, `imageorigin.h`,
`healthsourcerank.h`.

**It has three C++ consumers, so it goes first as the pathfinder.**
`D:\projects\xmas\qt\src\sync\result.h:24` defines `Result<T>` plus `ErrorCode` and near-
duplicates the Health Tracker's `kvp_core/result.h`. Each is about 100 lines. The risk is near
zero, and the extraction proves the shared-target mechanics before a large library depends on
them.

| | |
|---|---|
| **Test first** | drive `Result<T>` success, failure, and every `ErrorCode` value against the merged header, from the Health Tracker's suite and from the Kelby's Christmas suite |
| **One check before the merge** | `Result<T>` holds `T m_value{}`, so it requires a default-constructible `T`. The Health Tracker's variant may not satisfy that. Settle it before the headers merge, not after. |

Dependency order for the rest:

```
core-kernel
   |
   +--> auth ------+
   |               |
   +--> store <----+---> sync ---> media-capture ---> speech

release-channel  (language-neutral contract first, C++ library second) --> packaging
local-ai         (new, injected transport, no C++ dependency)
comfy-client     (JavaScript, already built; adoption plus vendor sync)
pb-rules         (JavaScript, no dependencies)
```

`speech` follows `media-capture` because it transcribes what the capture ledger holds, and it
reads a ledger row rather than a file path. `packaging` follows `release-channel` because it
publishes what that contract defines.

`auth` moves **before** `sync`, because `pocketbaseoauthflow.*` currently lives inside
`kvp_sync` and would otherwise travel with it. `sync` links `store` today only for
`IAppStateRepo` and `SqlWriteBatch`; a reduction to `IKeyValueStore` makes the two
independent. `media-capture` does not call `sync` at all. `compositionroot.cpp:685` invokes
`queueImageUpload`, not the cache, so that edge inverts at no risk.

#### 5.1 `store`

| | |
|---|---|
| **Moves** | `database.{h,cpp}` (131), the generic half of `database_migrate.cpp`, `sqlhelpers.h` (117), `sqlwritebatch.{h,cpp}` (113), `sqliterepositories.h` (16) |
| **Stays** | all 31 `CREATE TABLE` statements in `schema.sql`, every `migrateV2` to `migrateV29` body, all of `irepositories.h` (615), every `sql*repositories` file, `cookbookseedloader` |
| **Seam to introduce** | `Database::migrate()` hardcodes `":/sql/schema.sql"` and a compiled-in `kMigrationSteps[]`. Replace both with an injected `SchemaProvider { QByteArray baseDdl; std::span<MigrationStep> steps; }`. `IWriteBatch` is already the transaction seam. |
| **Test first** | `tst_data_schema_parity.cpp` (299 lines, fresh-versus-migrated column-set equality) is the single most valuable existing guard. Extend it to run against an injected provider before the injection lands. |
| **Protection today** | ~7,294 lines across `D:\Projects\Diet\tests\data\` |
| **TripPlanner adoption** | its first local database. Supplies its own DDL and step array. |
| **Second consumer** | Kelby's Christmas. `D:\projects\xmas\qt\src\data\store_db.cpp:63` `EnsureSchema` is a flat wall of about eighteen `CREATE TABLE IF NOT EXISTS` statements with **no version ladder at all**: no `user_version` and no `schema_migrations`. It contributes demand, not design. It is a live example of the bug this library prevents. |
| **The second adoption is a migration project** | Installed copies of Kelby's Christmas sit at an unversioned schema. The ladder must treat that schema as the baseline, and the first step must detect it rather than assume version 0. Write that detection test before the ladder lands. |
| **Exit condition** | an `index.json` to `store` import runs and passes. `CaptureIndex` rows land in the local database with their `DeviceClock` records intact. Step 5.1 is not done until that import is green. |
| **Riskiest change** | `latestVersion` is read from the **last element** of the step array. Hand over an empty or truncated span and either every launch replays ~150 DDL statements, or real upgrades are skipped and shipped devices silently run v14 columns against v29 queries. Second: moving `qt_add_resources(kvp_data "sql" PREFIX "/sql")` changes the resource path, and a stale `":/sql/schema.sql"` lookup at `database_migrate.cpp:1291` means the application cannot open its database at all. |

#### 5.2 `auth`

| | |
|---|---|
| **Moves** | `src/services/common/secretstore.{h,cpp}` (97), `src/sync/ioauthflow.h` (56), `pocketbaseoauthflow.{h,cpp}` (414), `oauth2util.{h,cpp}` (166), and the auth half of `pocketbaseclient.cpp` (`authenticate`, `createAccount`, `adoptOAuthSession`, `refreshSession`, `setCredentials`, `token`, `changePassword`) |
| **Stays** | `AppConfig`'s FatSecret, FDC, Gemini, and image-search fields - about 80% of the struct |
| **Seam to introduce** | split `AppConfig` into `PocketBaseConfig` (url, email, password, token, tokenUser, keysPath) plus app-owned extras. `IOAuthFlow` already exists and is deliberately layered. |
| **Test first** | a `keys.json` read-modify-write suite. **This surface has no dedicated test today** and is the thinnest-covered code in the whole phase. Write it before touching anything. |
| **The adoption target does not exist** | `pocketbaseclient.h:38,40,54,113` and `ioauthflow.h:44-50` are password and OAuth. app-spec §3.5 says "no password on any platform... no login screen, no password field, no recovery path." Gap C30. The OAuth mechanics are salvageable: `pocketbaseoauthflow.h:25-30,46,51` uses an injected `UrlOpener` and returns the redirect over PocketBase SSE, so there is no loopback listener and the flow is neutral on both platforms. `pocketbaseclient.h:28` re-authenticates from a stored email and password on a 401; a device token has nothing to re-authenticate with, so that path must become a visible blocked-sync message, per I5. |
| **`ISecretStore` is a cheap improvement, not a precondition** | `secretstore.cpp:28-45` wraps the secret in DPAPI on Windows. `:44` returns plaintext unchanged on every other platform, and `:73` returns the stored string unchanged. `secretstore.h:9` states it. `:52-53,72-73` returns a `dpapi:` blob verbatim off Windows, so a `keys.json` moved from Windows to a phone yields a base64 string used as a bearer token and fails as a 401 rather than an error. Gap C31. **Kelby ruled on 2026-08-15 that this does not warrant work of its own** (§12 D12, §4.1). The interface is worth introducing anyway while this library is built, with a DPAPI backend, an Android Keystore backend, and a **fail-closed** null backend, because the extra cost inside the extraction is near zero. It blocks no step. |
| **Second real consumer** | Kelby's Christmas. `D:\projects\xmas\qt\src\data\secure_store.h:35` already defines `ISecureStore` with a `MemorySecureStore` test double, and it backs the interface with plain `QSettings` (`secure_store.cpp:50`). The shared library upgrades that application rather than deduplicating it. |
| **The upgrade needs a read-old-write-new path** | A swap from `QSettings` to DPAPI invalidates every credential already stored on a user's machine. Land the read-old-write-new path first. Ship the backend swap only after it reads the old value and rewrites it. |
| **TripPlanner adoption** | replaces the ad-hoc bearer token in `ArtworkSession` and the three environment reads duplicated at `TodayViewModel.cpp:213,226-229,289-295` |
| **Riskiest change** | the DPAPI entropy `L"KVPHealthTracker"` is baked into `CryptProtectData` at `secretstore.cpp:34`. It must become a constructor parameter, and no two applications may share a value. Ship a build whose parameter differs and `CryptUnprotectData` fails, `UnprotectSecret` returns empty, `isConfigured()` goes false, and **`syncNow()` becomes a silent no-op** - shipped users stop syncing with no error shown. |

#### 5.3 `sync`

| | |
|---|---|
| **Moves** | `syncengine.{h,cpp}` (1,907), `pocketbaseclient` minus its auth half, `ipocketbaseclient.h` (181), `isynclocalstore.h` (114), `sqlsynclocalstore.{h,cpp}` (1,168), `pullpagecap`, `syncmissingcollection`, `remoteenvelopewins`, `pbuseragent.h` |
| **Stays** | `SqlSyncLocalStore::collections()` (24 named tables), `payloadSpecs()`, `isHealthDayCollection`, `catalogImageAuthorIds`, `pullScope`'s hardcoded table list, all of `syncpushsanitize.cpp` (30 collection branches), the `meal_sends` recipient exemption, the `meal_images` 404 carve-out, and `refreshGarmin`/`linkGarmin`/`userDirectory` |
| **Seam to introduce** | `ISyncLocalStore` and `IPocketBaseClient` are **already clean** - the header says so. What is missing is a collection registry. Introduce `SyncCollectionSpec { name, columns, scope, sanitizers, naturalKey }` and drive `SqlSyncLocalStore` from a vector of those. The spec also carries `conflictPolicy`, `autoResolve`, `mergeSetFields`, and `ignoreFields`, as a twinned pack. `IConflictPolicy` is specified in full at §6.9.3. The policy seam sits at **both** call layers: `syncengine.cpp:50,53` and `sqlsynclocalstore.cpp:445,446,448,508,516`. `RemoteEnvelopeWinsPolicy` becomes the Health Tracker's registered policy, byte-identical in behavior. TripPlanner registers `ConflictRecordPolicy`. |
| **Conflict mechanism** | §6.9 is the design, not a seam alone. Step 5.3 ships **pass 1** of §6.9.8: `rev`, `base_rev`, and `changed`; the server three-way merge; the `versions` append; the conflict row create; the `contested_fields` denormalization; both policies registered; and a sheet that renders versions side by side. Pass 2 - thread, proposal and agreement, `owner_decide_after`, notification, `mergeSetFields`, `decision_reason` - follows separately. `rev` and `contested_fields` arrive from Phase 1 step 1.2, so step 5.3 adds no column of its own. **Gap C35 closes here.** Two devices of one person collide like any other pair: `ConflictRecordPolicy` records a version, where `remoteenvelopewins.h:8` resolves the same-user collision silently. Windows makes two devices of one person routine, so the policy may not read the author as the resolution. |
| **Three library costs** | All three sit inside the adopted code. `isynclocalstore.h:66-70` mandates a verbatim whole-row `applyRemote`, so a field-subset overload must join it. `syncengine.cpp:1043-1046` advances the watermark over skipped rows, so `KeepLocal` must emit a version rather than skip. `sqlsynclocalstore.cpp:508-520` soft-deletes the losing local row at a natural-key collision, which is the exact silent discard product-spec §13.2 forbids; `ConflictRecordPolicy` returns `Preserve` there instead. |
| **Test first** | assert `collections()` order and every `payloadSpecs()` column against a golden snapshot, taken before the registry lands |
| **Protection today** | ~9,722 lines across `D:\Projects\Diet\tests\sync\` - the strongest of the four |
| **TripPlanner adoption** | its offline queue and replay. Registers its own 33 collections. Closes I2. |
| **Riskiest change** | `collections()` order is **load-bearing** - `meal_images` before `meal_entries`, `lab_draws` before `lab_results`. A dropped column or reordered pair writes NULLs over live data or applies rows out of dependency order, and because pull advances watermarks, **the loss is never re-pulled**. Separately, `syncengine.h:64-75` says of `PbRecordIdFromUuid`: "Do not change this algorithm." A change to it orphans every already-pushed record on live accounts. |
| **Second risk** | `D:\Projects\Diet\src\sync\remoteenvelopewins.h:8` reads "Shared last-write-wins total order for sync row envelopes." product-spec §13.2 forbids last-write-wins and requires a `Conflict` record that preserves every version. If TripPlanner adopts `RemoteEnvelopeWins` unchanged, it silently discards a traveler's edit. The policy seam above is the guard. |
| **Third consumer, second implementation** | `D:\projects\xmas\qt\src\sync\sync_engine.h:139` defines `RemoteWinsWish(RemoteMs, LocalMs, RemoteDevice, LocalDevice)`, with the same signature and the same device-id tiebreak as `RemoteEnvelopeWins`. Two codebases converged on one policy independently. **The forbidden last-write-wins behavior therefore ships in two applications, not one.** Both register the existing policy at extraction, and both then move to a conflict-preserving policy. |
| **What moves and what stays** | The policy and the driver move: conflict resolution, the push-outcome ladder, and `Result` plus `ErrorCode`. The storage half stays per-application. Kelby's Christmas has no outbox table and re-reads dirty rows on each run. The Health Tracker has `SqlSyncLocalStore` at 1,101 lines. The collection registry is the seam that lets one driver serve both stores. |
| **The PocketBase client stays inside this library** | `D:\projects\xmas\qt\src\sync\pocketbase_client.h:16` calls itself "Diet-shaped endpoint usage", yet it is 488 lines against the Health Tracker's 848, carries a bespoke `PbRecordIdFromUuid`, and lacks file upload, OAuth adoption, and session-expiry reporting. Fold the shared portion in here. Do not raise a separate PocketBase client library. |
| **Deletion contract** | The registry must carry deletion, not only rows. A purged local file must not re-pull once `sync` lands. Brief 18 K12 purges local files and never deletes the server row, so the next pull restores what the traveler removed. Tombstones join the `created` and `updated` fields of gap C3, and pair with the `cascadeDelete` work of gap C6. |

#### 5.4 `media-capture`

| | |
|---|---|
| **Moves** | `icookbookimagecache.h` (66), `cookbookimagecache.{h,cpp}` (292), the cache half of `imageservice.cpp`, and TripPlanner's `client/src/artwork/ArtworkCache.*` (248) |
| **Stays** | `IImageService::requestImage(const MealEntry&, ...)`, `packArtPath(foodKeys)`, `generateDishImage`, `proposeImageAlternatives`, `FoodArtPack`, `MealImageRef`, `ImageOrigin` |
| **Seam to introduce** | `ICookbookImageCache` is the ready-made API. Rename `recipeUuid` to `subjectKey` and it serves verbatim. Separately, lift the pending-upload queue out of `SyncEngine` into an `IUploadQueue` the cache owns, so a client can capture without linking `sync`. |
| **Test first** | `tst_cookbook_image_cache.cpp` is only 180 lines and 5 cases, and the upload-queue behavior is tested in `tst_sync_engine.cpp:2834-3040` rather than in any image test. Write the queue's own suite before inverting the dependency. |
| **Consumer count** | Two, and it stays two. Kelby's Christmas has no camera, no image cache, and no asset manifest. The Stock Tracker has none of the three. Count neither here. |
| **TripPlanner adoption** | `ArtworkCache` merges into it and gains an upload half it does not have today. This is the library capture needs in Phase 4. |
| **TripPlanner contributes** | The flow runs both ways. TripPlanner contributes `CaptureIndex` as well as `ArtworkCache`. Brief 15 K25 specifies an atomic ledger with unmatched-file recovery. That ledger is the cure for the file-existence pending marker in the risk row below. The library requires one ledger row per pending upload. File existence alone is never the marker. |
| **Riskiest change** | the pending-upload marker is **file existence**, with no database row behind it (`imageservice.cpp:50-73`). Relocate the cache root or flatten the layout and every existing `pending/<uuid>.*` becomes invisible: `pendingUploadPath()` returns empty, queued uploads drop as `FileMissing`, and **users' unsynced photos are destroyed**. The thumbnail prune (400-file cap, `*.jpg` in the root) will also delete `pack/` art if the layout flattens. |
| **One library, three media** | Decision D16 rules that photo, voice, and video all live here. A medium is a row of a medium table carrying the file extension, the container, the maximum duration, and the thumbnail rule. A separate voice library is rejected: a recorder, a camera, and a video recorder share the permission prompt, the storage root, the ledger row, the tombstone, and the upload queue. Splitting them would copy all six. |

#### 5.5 `speech`

Transcription is a separate library on purpose. It carries a model file, a decoder, and a
language selection that `media-capture` does not need, and it fails in ways a recorder does not:
a wrong model, an out-of-memory abort, an empty transcript. Decision D17 rules that it is built
for this trip, and it reverses design brief 15 K11.

| | |
|---|---|
| **New capability** | No codebase holds one. This library is written, not extracted. |
| **Seam to introduce** | `ISpeechRecognizer { Result<Transcript> transcribe(const AudioRef&, const Language&) }`, with the runtime injected. |
| **Test first** | transcribe a fixed audio fixture and assert the transcript text. Then assert that a missing model file, a corrupt audio file, and an empty recording each return a typed failure and leave the recording untouched. |
| **The recording is the memory** | The transcript is a convenience. A failed transcription never blocks capture, never deletes audio, and never silently substitutes an empty string. It flags itself and the traveler retries. |
| **TripPlanner adoption** | Phase 4 step 4.4. |
| **Second consumer** | The Health Tracker. Voice entry of a meal is the same shape. The adoption lands with that application's gate green, per rule 2. |
| **Riskiest change** | a model file that ships in the package inflates the Android package past the store limit, and a model file that downloads on first run breaks the offline promise. Decide the delivery before the decoder, and prove the choice in Phase P's package-size line. |

#### 5.6 `local-ai`

**The dad2023 dependency has two halves, and this is the second.** Image generation runs through
ComfyUI, and `comfy-client` at step 5.7 owns that half. Language work runs through Ollama, and
nothing owns it today. One library per protocol beats one library per vendor, because the two
protocols share nothing but a host name.

| | |
|---|---|
| **New capability** | An Ollama transport plus a request and response contract. |
| **Seam to introduce** | `ILanguageProvider { Result<Completion> complete(const Request&) }`, with an injected transport, the same shape `comfy-client` uses. The host is a parameter, never a literal. |
| **Open to more media** | The request carries a media kind. Video and voice generation join as a kind and a provider, never as a new library. |
| **Test first** | drive a completion, a timeout, a refusal, and a malformed response through a fake transport. |
| **The client never posts a request** | Decision D19. The client asks for an artifact by key and receives it through the existing manifest path. Generation stays a server-side pipeline: request, lease, render, review, export. The client-sends-prompt shape was considered and rejected, because it puts a provider host, a model name, and a prompt on a device that must work with the radio off. |
| **TripPlanner adoption** | The caption pipeline of Plane 3 replaces its ad-hoc calls with this library. |

#### 5.7 `comfy-client` (JavaScript, adoption, may run in parallel)

**This library is already built and already consumed.** It lives at
`D:\projects\kvp-shared\js\comfy-client\comfy-client.js`. This step is therefore adoption and
vendor-sync verification, not extraction. An earlier version of this plan described an extraction
that had already happened.

| | |
|---|---|
| **State today** | The shared library exists. TripPlanner's `tools/artwork-providers/comfy-http.mjs` and the transport half of `sdxl-comfyui.mjs` still hold their own copies. Gap S7 records the second implementation: `comfy-http.mjs` and `comfy_food_image_lib.js` speak the same protocol, and the two diverge. |
| **Gap S37** | `D:\Projects\Diet\Tools\server\pb_hooks\comfy_client_lib.js` is a full vendored copy that no longer matches the shared source. A vendored copy with no sync check is the drift this library exists to stop. |
| **Test first** | a vendor-sync test compares each vendored copy against `D:\projects\kvp-shared\js\comfy-client\comfy-client.js` by content hash, and fails on drift. Then drive `postPrompt`, `pollHistory`, and `fetchView` through a fake transport from both applications. |
| **Then** | Delete TripPlanner's two copies and require the shared library. Re-vendor the Health Tracker's copy from the shared source, under the sync test. Fix S7 and S37. |
| **Riskiest change** | a parse error in a required goja lib disables the whole hook file, including its access guards. Ship pure functions only. Keep every `$http` and `$os` call in the Health Tracker's own file. Require the library inside each handler body, never at module top level. |

#### 5.8 `pb-rules` (JavaScript, no dependencies, may run in parallel)

| | |
|---|---|
| **Moves from TripPlanner** | `pb/pb_hooks/collection_rules.js` (124) |
| **Moves from Health Tracker** | the rule string duplicated across ~27 migrations, ~250 lines. Gap S10 records it: one edit to a repeated rule string exposes one user's rows to another. |
| **Moves from Kelby's Christmas** | hand-written rule strings across ten migrations in `D:\projects\xmas\tools\server\pb_migrations\`, ~90 lines. A search for `define(` in that directory returns nothing. |
| **Seam to introduce** | `define(app, name, template, extraFields)` takes a **caller-supplied template table**. The rule strings stay in each application. |
| **Test first** | apply a template table and assert the exact produced rule strings, for all three applications' tables |
| **Riskiest change** | a regression exposes one user's rows to another, and it fails **silently**. Tests cannot be the only guard. Re-run the Health Tracker's non-superuser impersonation smoke, and renumber no migration below an applied one. |

#### 5.9 `release-channel` (a contract first, then a C++ library)

This step extracts a library that already exists in three copies. It does not create one. It runs
after `sync`, because updater drift in family applications costs nothing before the sailing while
a missing local store costs the core promise of the product.

| | |
|---|---|
| **Moves from Kelby's Christmas** | `qt/src/sync/update_manifest.h` (98), `qt/src/core/version_compare.h` (76), `qt/src/sync/update_checker.{h,cpp}` (~180), `qt/src/sync/silent_updater.{h,cpp}` (510), `qt/src/sync/distribution_channel.h` (32), `qt/src/sync/install_paths.h` (116), `qt/src/sync/qt_deploy_names.h` (32), `scripts/*.ps1` (746). About 1,790 lines. |
| **Moves from Health Tracker** | `src/services/update/*`, about 1,000 lines, plus `Tools/*.ps1`, about 1,942 lines |
| **Stays in the Stock Tracker** | `lib/updater.dart`. Dart cannot link the C++ library. It consumes the contract and keeps its own implementation until a Dart port is worth writing. |
| **The artifact is a contract first** | Publish the manifest schema, the version order, and the integrity model as a language-neutral specification with its own conformance suite. The C++ library is one implementation of that contract. The Dart updater is a second. |
| **Conflict 1, the manifest schema** | Kelby's Christmas writes a flat document with `setupUrl`, `packageUrl`, and `msixUrl`. The Health Tracker nests a `platforms` map. Ship a parser that reads **both** shapes before the library publishes a manifest in either shape. Neither application's readers may break on the other's file. |
| **Conflict 2, the integrity model** | **Decided by BLUE, 2026-08-15, then cut back the same day.** The contract requires four layers together: HTTPS transport; a SHA-256 payload hash checked after download and before execution; operating-system code signing; and a client-side monotonic version check. The manifest signature is withdrawn, and the Health Tracker keeps its HMAC-SHA256 signature as that application's own control, outside this contract. §6.6 carries the four layer definitions, the reasons for the cut, and the two triggers that reopen the decision. **The payload hash closes gap C38.** `D:\projects\xmas\qt\src\sync\update_manifest.h:65` parses `setupUrl`, `packageUrl`, and `msixUrl` and no hash, and `silent_updater.{h,cpp}` then installs whatever the download returned, with no user present. The contract adds the hash field, the parser reads it, and the installer refuses a mismatch. |
| **Test first** | one conformance suite over the contract. Parse a flat manifest. Parse a nested manifest. Order three released version strings against all three current implementations. Then one case per kept layer. A payload URL of scheme `http` is refused, even when the manifest supplies it. A payload whose SHA-256 does not match the manifest value is refused, before anything runs. A manifest naming a version lower than the installed one is refused. A valid installer whose SHA-256 matches the manifest value is accepted. The three version comparators must agree on the same input set before any of them is deleted. |
| **Version comparison, the three implementations** | `D:\projects\xmas\qt\src\core\version_compare.h:53` `CompareVersions` and `:71` `IsNewerVersion`; `D:\Projects\Diet\src\services\update\versioncompare.cpp:34` `IsNewerVersion`; `D:\Projects\Stocks\kvp-stock-tracker\lib\updater.dart:68-90` `compareVersions`. |
| **Manifest fetchers, the three implementations** | `D:\projects\xmas\qt\src\sync\update_manifest.h:65` `ParseManifest`; `D:\Projects\Diet\src\services\update\`, 946 lines; `D:\Projects\Stocks\kvp-stock-tracker\lib\updater.dart:24-33`. |
| **TripPlanner adoption** | TripPlanner gains the capability outright. It writes no updater and no manifest parser of its own. |
| **Net effect** | about 2,000 to 2,500 lines saved across the three shipping applications. |
| **Riskiest change** | a wrong version comparison ships a downgrade to every installed copy, and a silent updater applies it without a user present. `D:\projects\xmas\scripts\publish-release.ps1:107-151` refuses an Android `versionCode` downgrade today. That refusal must survive the extraction as a per-application parameter, never as a shared constant. Second: three applications read the same `latest.json` tree, so a schema change lands on installed copies that were built against the old parser. Ship the both-shapes parser first, and publish the new shape only after every consumer reads both. |

#### 5.10 `packaging`

**Ruled in by Kelby on 2026-08-15.** An earlier version of this document left it as an open item
for Kelby, and §12 D7 held the question. The ruling is recorded as decision D22.

| | |
|---|---|
| **Moves** | `D:\Projects\Diet\Tools\auto-publish.ps1` and `D:\Projects\Stocks\kvp-stock-tracker\scripts\auto-publish.ps1`. The two scripts are the same capability written twice, and they save about 400 lines. |
| **Why after step 5.9** | `packaging` publishes what `release-channel` defines. Publishing against an undefined manifest contract would bake the flat shape in twice. |
| **Stays per application** | The MSIX certificate, the Android upload keystore, and every signing identity. These are per-application parameters, never shared constants. §6.6 states it. |
| **Test first** | run the publish path against a scratch destination and assert the produced manifest parses under the step 5.9 conformance suite, for both applications. Assert that the manifest carries the SHA-256 of every payload it names. A reader that checks a hash no writer emits closes nothing, so the writer half of gap C38 lands here. |
| **TripPlanner adoption** | TripPlanner's own Windows installer and Android package publish through it, against the Phase P build. |

Each extraction lands with every shipping consumer's suite green before TripPlanner adopts it,
per product-spec §16.5. That means the Health Tracker for every C++ library, and Kelby's
Christmas for `core-kernel`, `store`, `auth`, `sync`, `pb-rules`, and `release-channel`.

---

## 9. Capture, and what the architecture must support

**Effort drifted away from the specification's own priority list.**

product-spec §17.3 ranks what must ship before the ship sails:

| Priority | Capability | State |
|---|---|---|
| 1 | Document and entry prompts | shipped |
| 2 | Cash planner | shipped |
| 3 | Trip, day, and occasion model | shipped |
| 4 | Packing recommender | in tree |
| 5 | **Offline pre-download** | **not started.** §8 step 2.6 classifies `places`, `facts`, and `sources` as `shareable`, which is the permission half. §8 step 3.5 answers a read with the network disabled, which is the storage half. |
| 6 | **Port plans and excursions** | **not started.** §8 Phase G gives it a home: `place_kinds` carries the vocabulary, and a place is no longer a port by assumption. The screen is brief work on top of that. |

product-spec §17.3 then lists what must work at sea: voice journal capture, photo capture
with device-clock records, return-to-ship alerts, and offline operation across consecutive
mid-Atlantic sea days. **None of the four is built, and all four are now phase steps:**
Phase 4 steps 4.1, 4.2, 4.5, and 4.6. Decision D17 adds transcription beside the voice journal.

Artwork and captions appear nowhere on either list. Briefs 06b, 08, and 09 went to them, and
drafts 10 through 18 continue in the same direction.

The specification is unambiguous about the cost of that trade. product-spec §17.3: "Raw
captured data with correct timestamps is recoverable later; data never captured is gone."
HANDOFF.md §2: "Capture beats polish."

TripPlanner can generate artwork after the trip from photographs. The eastbound clock advance
happens once. A missed voice note is gone permanently.

**What this means for the architecture.** Kelby owns the schedule decision and took it.
The architectural point stands on its own. Capture is the one subsystem whose input nobody
can recreate. It is also the subsystem with the thinnest design.

**Correction: capture does not wait for the store.** An earlier reading of this section said
capture is the first consumer of Plane 4 and therefore follows it. That was wrong. Brief 15
§Alternatives A1 rejects SQLite, and brief 15 K3 chooses `AppDataLocation/captures/index.json`
instead. Briefs 14 and 18 forbid SQLite as well. Brief 15's choice is correct for the sailing,
and the architecture was wrong.

The plan therefore carries three statements:

1. `CaptureIndex` is a sanctioned interim store, not a deviation.
2. Capture does not depend on Phase 3 step 3.5 or step 3.6. It waits for neither
   `LocalStoreRepository` nor `SyncEngine`. Phase 4 therefore runs beside Phase 3's second half,
   in wave 9. Its own dependency is wave 8, because it adopts `media-capture` from step 5.4 and
   `speech` from step 5.5.
3. An `index.json` to `store` import becomes an exit condition of Phase 5 step 5.1.

Capture still needs `TimeDomain` and the `DeviceClock` model of §6.4. Those are pure and land
early. Capture is therefore not a rival priority, and it is not blocked by the store either.

---

## 10. Risks

| Risk | Mitigation |
|---|---|
| **A green gate measures the files the gate was told to read, not every production file.** Both gates pass at merge commit `1565045` on branch `master`, with a clean working tree. The two failures measured earlier on 2026-08-15 are fixed: the server assertion "unfiltered list returns only rows in the user's scopes (with positive control)", and the client binary `tst_today_view_model`. The server gate now reports `coverage line 99.49 branch 95.69` over the hand-written include list at `D:\projects\tripplanner\tools\verify.ps1:174`. Twenty-three production files sit outside that list. The measured reality across every production file is **84.34 percent line and 61.34 percent branch**. | **No phase may report a pass until both gates are green, and no reader may read the current number as coverage solved.** Gap C14 records the hole. Step 0.9 generates the include list from the tree, step 0.10 splits `reminders_eval_lib.js` at 33.58 percent, and step 0.11 climbs to the 99/95 floor. The gate turns red at step 0.9 by design. Do not lower the floor to turn it green. Re-measure both gates and record the real numbers at every phase exit. |
| Model-level hooks fire in contexts request hooks did not, including migrations and seeds. | Phase 1 step 1.1 covers every collection before any hand-stamp is deleted. Seeds run through the gate. |
| A pipeline merge regresses artwork or captions during a live render. | The existing suites are re-pointed before the old files are deleted. The descriptor carries every difference the surveys identified. |
| The work consumes the run-up to departure. | Kelby owns this trade and accepted it (D5). **A stop does not always leave the system coherent.** Step A.2 calls step 1.2 irreversible in substance, and the work order puts Phase 3 steps 3.1 to 3.4 before Phase 1, so a stop there leaves the client mid-seam. Two stop points are coherent: after Phase 0, and after Phase 1's window closes with step 1.15 green. Stop at one of those, never between them. |
| `cascadeDelete` deletes rows that are orphaned today but retained. | Audit for existing orphans before the migration. Report counts. |
| `1786677406_updated_artworks.js` resolves `artworks` by generated id `pbc_3803077854`. | The id is `crc32("base" + "artworks")` and replays on a clean database. BLUE verified this. Replace it in Phase 1 step 1.5 rather than deleting it blind. |
| An extraction breaks KVP Health Tracker, a shipped application with live users. | Phase 5 rule 2 blocks every extraction until the Health Tracker's gate reports a coverage number (D3). Every library lands with the Health Tracker's suite green before TripPlanner adopts it. |
| The goja engine disables a whole hook file on a parse error, including its access guards. | `comfy-client` ships as pure functions only. `$http` and `$os` calls stay in the Health Tracker's own file. The library is required inside each handler body, never at module top level. |
| A `pb-rules` regression silently exposes one user's rows to another. | This fails quietly rather than loudly, so tests cannot be the only guard. Step 5.8 re-runs the non-superuser impersonation smoke, and no migration is renumbered below an applied one. |
| A `release-channel` regression ships a downgrade to every installed copy, unattended. | Step 5.9 runs one conformance suite over all three version comparators before it deletes any of them. The Android `versionCode` refusal at `D:\projects\xmas\scripts\publish-release.ps1:107-151` stays a per-application parameter. |
| A manifest schema change breaks installed copies built against the old parser. | Step 5.9 ships a parser that reads the flat shape and the nested shape first. The new shape publishes only after every consumer reads both. |
| A hook deploy applies a schema migration unattended, with no backup. | Phase A blocks every phase until the backup step exists. `serve` applies pending migrations, so the deploy **is** the migration event. |
| Step 1.2 is one-way. Dropping an autodate field destroys every timestamp. | Rehearse on a restored copy first, per step A.6. The rollback mechanism is the `pb_data` restore, never `migrate down`. |
| A migration down half-fails and reports success. | Step A.3 records that most downs are destructive and silent. Downs are development-only tools. |
| Phase 1 grew to nineteen schema changes over 33 collections. | They ship as one migration wave, one rehearsal, and one quiet window. A second wave would cost a second backup, a second rehearsal, and a second window. |
| The coverage number in this document was measured on a subset the gate chose. | Step 0.9 generates the include list from the tree. A file joins the measurement by existing, never by an editor remembering it. |
| **A defect surfaces mid-Atlantic, with no connectivity.** Port 8091 answers over Tailscale only. The ship crosses consecutive sea days with no usable link. No hook fix, no migration, and no rebuilt client can reach the traveler. | The client answers from local state after Phase 3 step 3.5, so a server defect degrades one feature rather than the application. Every capture path is proved offline at Phase 4 step 4.6. Before departure, freeze the server: no hook deploy and no migration inside the sailing window. Carry the last known-good `pb_data` copy and the installers on a laptop that sails, so a rollback needs no network. Every failure the traveler can see states what failed, per I5; a silent degradation at sea is undiagnosable. |
| **PocketBase on SERVER-2019 is a single point of failure.** One host runs the instance, and Kelby is the only person who can touch `Z:\Dad\Coding\TripPlanner\pb\`. A disk failure, a Tailscale outage, or an unavailable developer takes the server out for the whole trip. | Phase A makes a dated `pb_data` copy plus a content manifest, and it rehearses the restore once. Keep one copy off SERVER-2019. The client's local store is the real mitigation: after step 3.5 the traveler reads and writes with the server unreachable, and step 3.6 replays the queue when it returns. Write the restore procedure so a second person can run it, and store it beside the copy rather than in one head. |
| **The client must ship to Android and no Android build has ever run.** Nothing under `D:\projects\tripplanner\client\` holds an Android manifest, a gradle file, or a packaging script. Gap S30 is Critical. Every client phase writes code that nobody has compiled for the target. | Phase P is the mitigation, and it is work with a pass condition rather than a watch item. It runs in wave 1, beside Phase A depth 1, so a toolchain surprise surfaces as early as the plan allows. Nothing gates it: it touches no server, no production data, and no migration, and it carries no owner decision. Its pass line proves the ABI, the package size, the runtime load, and all three models. Windows packaging closes at step 5.10. |
| A brief 10 to 18 screen writes against a phone-only assumption after the platform ruling. | §12 D6 settles the target: Windows and Android. §6.4.4, §6.4.5, §6.4.13, and §6.4.14 specify the four form-factor items. Steps 3.7, 3.8, 3.10, and Phase 1 step 1.4 land them before those briefs. |

---

## 11. Definition of done

Phase A is done when all of the following hold:

A1. A dated `pb_data` copy exists, and the `sha256` of its `data.db` is recorded.
A2. A content manifest exists: per collection, the row count and the `sha256` of ids sorted
    ascending.
A3. `tools/verify-prod.ps1` exists, runs read-only, and exits nonzero on any mismatch.
A4. The restore procedure has been executed once and verified by the three checks of step A.5.
    **Named artifact:** a dated log file under `docs/`, holding the three check outputs verbatim
    and the operator's name. Absence of the file is failure; a remembered rehearsal is not
    evidence.
A5. A gate assertion holds that no migration filename sorts after a numbered one, and that no
    migration resolves a collection by a generated id.

**A1 lands before Phase 0. A1 to A5 land before Phase 1 and every later schema phase.** Step A.1
states the two depths. A3's autodate clause and A5 both describe state that step 1.2 creates, so
they are asserted at the Phase 1 exit rather than before Phase 1 starts.

Phase P is done when all of the following hold:

P1. `D:\projects\tripplanner\client\android\AndroidManifest.xml` and the gradle files exist in
    the tree.
P2. `D:\projects\tripplanner\client\CMakeLists.txt` holds an `if(ANDROID)` block, and a clean
    configure for Android succeeds.
P3. `D:\projects\tripplanner\client\tools\build-android.ps1` exists and exits nonzero on any
    failed sub-step.
P4. **Stage 1, with no device attached.** One command prints one `PASS` line naming the ABI and the
    package size **in bytes**, and asserting that the package holds the ONNX Runtime native library
    for `arm64-v8a`, all three model assets at their declared paths, and a manifest declaring the
    eight permissions, the package name, the minimum SDK, and the target SDK.
P5. `D:\projects\tripplanner\client\assets\models\` holds the three pinned models, the one bundled
    test image, and the four `LICENSE` files. `D:\projects\tripplanner\client\CMakeLists.txt`
    names **every model file and the test image**. It also pins the ONNX Runtime version `1.21.0`
    in one variable and records the `sha256` of the Windows archive; that archive is a build input
    and never a repository file. **The test image is named for a stated reason.**
    `D:\projects\tripplanner\client\tools\verify-ui.ps1:225-231` walks `client\assets\` and fails
    on any file the CMake file does not name. An unnamed image therefore breaks the client gate on
    the first pull request of the phase. `verify-ui.ps1:226` skips any name holding `LICENSE`, so
    the four licence files need no row. §8 step P.0 states the same requirement.
P6. `D:\projects\tripplanner\client\tools\verify-ui.ps1` passes with the device-only probe source
    in the tree, and its exemption names that source file by file rather than by a wildcard.

**Conditions P1 to P6 are the whole of Phase P's gating exit. Wave 2 starts there.** None of the
six needs hardware.

P7. **Stage 2, with a phone attached, per physical prerequisite PP1.** One command prints one
    `PASS` line naming the device model and API level, the resolved ONNX Runtime version, that the
    Qt runtime loaded, that the face detector found one face in the bundled test image, and that
    the recognizer returned a 128-value result. A `PARTIAL` line from the emulator fallback is not
    done.

**P7 does not gate wave 2, and it is not optional.** It gates design brief 15 PR 6, in wave 11. No
face work ships until it prints. §8 Phase P states the split and the reason.

**Phase P alone exits on no gate.** Its exits are the two pass lines of
`D:\projects\tripplanner\client\tools\build-android.ps1`, and no gate calls that script. §8 Phase P
states why. Condition P6 is what keeps the client gate green in spite of that.

Phase 0 to 2b, and Phase G, are done when all of the following hold:

1. `tools/verify.ps1` passes with real coverage numbers and no tautological counters. **The
   include list is generated from the tree, not hand-written**, and the gate fails when a
   production file is absent from the measured set. The measured start is 84.34% line and
   61.34% branch; the floor stays at 99 and 95. No file sits below the floor.
2. No `onRecord*Request` hook performs scope enforcement. **Named assertion:** no file matching
   `pb/pb_hooks/*.pb.js` names `onRecord*Request` in the same file as `set("scope"` or
   `assertScopeImmutable`. The kernel module is the one file allowed to name either.
3. No hook file hand-stamps scope. **Named assertion:** a grep for `app.save(` and `app.delete(`
   over `pb/pb_hooks/**` and `tools/**` returns only files under the kernel path. The earlier
   wording grepped for `app.save skips`, which is prose from the title of gap C1 and never
   appears in code, so it returned nothing whatever the code did.
4. All 33 collections carry `created` and `updated`. Every collection of the §8 step 1.A.1 synced
   set carries `rev` and `contested_fields`, and no collection outside that set carries either.
5. A new artwork or caption subject type requires exactly one table row and zero new files.
6. No `.pb.js` file exceeds 40 lines. **No `_lib.js` file calls `app`, the clock, or
   `console`.**
7. No source file contains `100.102.12.105`.
8. The rule audit compares live rules to `RULES` exactly. `devices` is template T7 and keys on
   `user`. `conflicts` is template T6.
9. A clone detector reports no duplicated block of 20 or more lines between any two pipeline
   libraries, or between `cash_planner_lib.js` and `entry_rules_lib.js`. **Named tool:**
   `jscpd --min-lines 20 --threshold 0`, run from the gate and failing on any clone. The earlier
   wording used `git diff --no-index`, which reports differences rather than identical blocks,
   so it computed the opposite of the assertion.
10. Every enumeration and every rule table in Plane 7 is a twinned pack, and the gate fails on
    drift.
11. Every export tool under `D:\projects\tripplanner\tools\` takes a mandatory `--scope` and
    consults `EXPORT_OF`. An unlisted collection classifies as `never`. I6 holds.
12. `day_kinds` and `place_kinds` are twinned packs. The whole suite passes against the road-trip
    fixture and against the cruise fixture, from the same code. No hook library branches on
    `kind === "port"`.
13. The contract inventory at `D:\projects\tripplanner\docs\access-control-contract.md` §5 names
    exactly the collections `RULES` defines, with the same template letter for each, and the gate
    asserts it.

Phase 3 is done when all of the following hold:

14. Every ViewModel test compiles and passes against `ITripRepository` with a fake, and no
    ViewModel names `FixtureTrip`. **Named assertion:** a grep for `FixtureTrip` over
    `client/src/**` returns only the repository implementation file.
15. A transport call returns before its reply arrives, and no `QEventLoop` appears anywhere under
    `client/src/`. **Named assertion:** a grep for `QEventLoop` returns nothing.
16. `TripPlannerCore` and `TripPlannerDomain` do not name `Qt6::Network` in their direct link
    sets. **Named assertion:** parse the CMake link properties of those two targets. The
    transitive set is not testable, because `Qt6::Qml` always pulls Network in; a runtime kill
    switch on the QML network access manager covers that hole instead.
17. A read is answered with the network disabled, across four consecutive fixture days.
18. A write made offline replays after reconnection, through `POST /api/tp/sync/push`, and no
    write is discarded.
19. `LayoutService` resolves the three width classes of app-spec §3.1 with no window, and
    `Theme.qml` names no operating system. **Named assertion:** a grep for `Qt.platform.os` over
    `client/qml/**` returns nothing.
20. The destination table holds five rows, lives in C++, and `Ctrl+1` to `Ctrl+5` derive from it.
    `ActionRegistry` yields no keyboard row when `hasKeyboard` is false.
21. The persistent frame paints the top bar, the scope chip, the bell, and the status strip on
    every screen, and no screen draws its own head.

Phase 4 is done when all of the following hold:

P4.1. Audio, photograph, and video each produce one ledger row, one file, and one `DeviceClock`
      record, through one `media-capture` code path. Adding the video medium added a table row
      and no class.
P4.2. A transcript lands beside its recording. A failed transcription leaves the recording
      intact, flags itself, and never writes an empty transcript.
P4.3. A return-to-ship alert fires at the all-aboard time minus the walk time against a fixed
      clock. A missing `segment_time` offset raises a visible blocked state.
P4.4. Capture works with the radio off across four consecutive fixture days, and nothing queues
      to the network.
P4.5. Guards G1, G2, and G3 of §8 Phase 4 all pass: the kernel refuses a `memories.scope` change,
      `memories` resolves to T4 in the live rule audit, and every `tools/` entry point sits in the
      allowlist with `--scope` enforced where its class is not `never`.
P4.6. No serialized payload carries `screen_state` or `screens[]`, and the serializer uses an
      allow-list rather than a drop-list.

Phase 5 is done when all of the following also hold:

22. `D:\Projects\Diet\Tools\verify.ps1` reports a coverage number and enforces a floor. **This
    condition belongs to decision D3, which another session owns.** It gates Phase 5 and it is
    not TripPlanner's work.
23. The TripPlanner client builds as C++20 against Qt 6.11 with its suite green. **Done,
    2026-08-14.** See §6.6, prerequisite 1.
24. Each extracted library is named by two or more consuming build targets, and every consuming
    application's own gate passes against it. **Named assertion:** count the build targets that
    link or require the library. "Real consumer" was the reviewer's judgment; a build-target count
    is a measurement.
25. No ComfyUI protocol code remains in any application outside `comfy-client`, and every
    vendored copy matches `D:\projects\kvp-shared\js\comfy-client\comfy-client.js` by content
    hash.
26. `core-kernel` carries the generic types, and no TripPlanner target links `kvp_core`.
    `models.h` stays in the Health Tracker.
27. `auth` ships `ISecretStore` with a fail-closed null backend, or it ships no `ISecretStore`.
    Per §12 D12 this is a cheap improvement that rides along, and either outcome is done.
28. `sync` ships pass 1 of §6.9.8. **Named assertion:** a test drives a two-writer collision and
    asserts that both values survive in `versions[]`, that the field appears in
    `contested_fields`, that one `conflicts` row exists, and that no row was overwritten. A second
    test asserts that a resolved field leaves `contested_fields` and an unresolved one does not.
29. One manifest and integrity contract exists, with a conformance suite. No version comparison
    code remains outside `release-channel`, apart from the Stock Tracker's Dart implementation,
    which passes the same suite. The contract carries no signing layer; decision D10 withdrew it.
30. Every `latest.json` reader parses the flat shape and the nested shape. The four D10 layers
    pass by refusal: an `http` payload URL is refused, a payload whose SHA-256 does not match is
    refused, an unsigned or wrongly signed binary is refused by the operating system, and a
    manifest naming a lower version is refused. The Health Tracker's HMAC-SHA256 signature stays
    that application's own control and is not a layer of this contract.
31. `packaging` publishes both applications through one script, and every produced manifest parses
    under the condition 29 conformance suite. Each signing identity stays a per-application
    parameter.

---

## 12. Decisions

### Taken by Kelby, 2026-08-14

| # | Decision | Effect |
|---|---|---|
| D1 | Move the TripPlanner client to C++20 and Qt 6.11. | Done, 2026-08-14. See §6.6, prerequisite 1. Unblocks every shared C++ target. |
| D2 | Transition all six shared libraries. Defer none. | §6.6 rewritten. Plane 4 becomes adoption, not new construction. The second codebase survey adds `release-channel` as a seventh extraction. `packaging` joins as an eighth, ruled in by D22. |
| D3 | A Grok session adds the coverage floor to the Health Tracker's gate. | **Owner: a Grok session, not this plan.** It gates Phase 5, and §11 item 22 states so. TripPlanner does not schedule another application's gate. Phase 5 does not start until that gate reports a number. |
| D4 | A Grok session owns the occasions artwork slice. | BLUE does not hold it. See the coordination note below. |
| D5 | The schedule risk against the 2026-09-26 sailing is Kelby's to manage. | The plan is ordered by dependency, not rationed by date. |

**Coordination note on D4.** Phase 2 step 2.2 deletes `days_artwork_lib.js`,
`occasions_artwork_lib.js`, and `days_caption_lib.js` and replaces them with one table-driven
enqueue library. The Grok session edits `occasions_artwork_lib.js` now. Both outcomes are
fine, and they need one hand-off rather than a negotiation: whichever lands first, the other
rebases onto it. If the occasions slice lands first, Phase 2 absorbs it as the third subject
row and deletes it with the other two. If Phase 2 lands first, the occasions slice becomes one
`ARTWORK_OF` row and no new file. BLUE recommends that Kelby tells the Grok session which it
is. The two plans touch the same three files.

### Taken by BLUE, 2026-08-15

| # | Decision | Effect |
|---|---|---|
| D8 | **WITHDRAWN and superseded by D10, 2026-08-15.** The `release-channel` integrity model required five layers together, and the manifest signature became asymmetric. | The reasoning is kept, because a withdrawn decision that shows its reasoning beats a gap. D8 read "both supported" as a deferral that shipped both applications' gaps. It was right about the payload hash and wrong about the signature: a manifest signature defends against a compromised GitHub account, and that same account also replaces the shipped public key. D10 keeps four layers and drops the signature. |
| D9 | **WITHDRAWN and superseded by D10, 2026-08-15.** The update-signing private key lived on `SERVER-2019`, under DPAPI, with two public-key slots per client and an offline backup. | The reasoning is kept. D9 answered a question that D10 removed: no signing key exists, so no key store, no rotation, and no backup are needed. The former D7 item 3 is moot rather than decided. |
| D10 | The `release-channel` contract keeps four integrity layers: HTTPS transport, a SHA-256 payload hash, operating-system code signing, and a client-side monotonic version check. It drops asymmetric manifest signing and every key that signing needs. | BLUE over-specified the model in D8 and D9. HTTPS already prevents tampering in transit. A signature defends only against a compromised GitHub account, and that account also replaces the public key. The audience is four family members (`docs/HANDOFF.md:17`). The cost is a key to store, back up, and rotate, a migration for a shipped application, and a new failure mode where a lost key stops every installed copy from updating. The Health Tracker keeps its HMAC-SHA256 signature unchanged. §6.6 carries the four layers and the two triggers that reopen this. §8 step 5.9 tests the four layers. §7 keeps C38 and withdraws C39. |

**D10 supersedes D8 and D9, and nothing under it stays open.** Kelby ruled the remaining
questions on 2026-08-15; decisions D22 and D23 record them.

### Taken by Kelby, 2026-08-15

| # | Decision | Effect |
|---|---|---|
| D6 | **The client targets Windows and Android, from one Qt/QML codebase. No iOS.** The 2026-08-12 reversal stands. | Gap C18 is resolved. Four form-factor items become architecture in §6.4. Three documents are corrected. See below. |
| D11 | **Design against accidents, not adversaries.** A control that prevents a mistake earns its place. A control that defends against someone who already holds a machine Kelby controls does not. | §4.1 states the principle and names the two calibrating examples. I1, I5, and I6 are unchanged. `CLAUDE.md` carries it as working agreement 5. |
| D12 | **Gap C31, the cleartext token store off Windows, does not warrant work.** | §7 lowers C31 from High to Low and keeps the row. `ISecretStore` stops being a precondition for Phase 5 step 5.2 and becomes a cheap improvement. §11 item 27 follows. See below. |
| D13 | **Join codes are replaced by an invite code and a username.** Kelby sends a link to the installer with a username and an invite code. The device asks for both at first launch. A traveler mints a further code on a device they already hold, or asks Kelby. A traveler may also mint a username and a code to invite another person. | The `join_codes` collection is not built and leaves §8 table 1.A. `invites` replaces it at template T5, per contract §5 and §7.5. `POST /api/tp/invite` mints; `POST /api/tp/register` redeems. **The code proves the device and grants no scope by itself.** An owner grants membership on the `scopes` record, the ordinary way, so there is one membership path to audit. §8 steps 1.7 and 1.8 carry the work. |
| D14 | **The trip model covers any trip kind.** Plane and hotel, road trip, rail, and cruise are the same model. **A new trip kind is a pack row, never a branch.** | §8 Phase G is the work. `day_kinds` and `place_kinds` become twinned packs. `ship_time` becomes `segment_time`, `port_name` becomes `place_name`, and `trips.ship` becomes `segments.vehicle_name`. Six hook libraries lose their `kind === "port"` branches. Gap C43 closes. A second fixture trip that is not a cruise joins the gate, because the 99/95 floor cannot be met on a branch no fixture exercises. |
| D15 | **Build sequencing is all now. Nothing defers past the sailing.** The application is finished before departure on 2026-09-26. | §8 carries no deferral. Phase 4, Phase 5, Phase G, and Phase P are all in the plan. §8 states its own shape in waves, verification cycles, owner decisions, and rework risk, per D24. The plan does not cut scope to fit a date; D5 leaves the schedule with Kelby. Every "for later" note is resolved and removed, because "for later" means "forgotten". |
| D16 | **One `media-capture` library covers photo, voice, and video.** A medium is a table row, never a class. **A separate voice library is rejected.** | §8 step 5.4 carries all three media. A recorder, a camera, and a video recorder share the permission prompt, the storage root, the ledger row, the tombstone, and the upload queue; splitting them would copy all six. §8 Phase 4 step 4.3 is the test of the ruling: adding video must add a row and no class. |
| D17 | **Voice transcription is built.** This reverses design brief 15 K11, which refused it. **The recording is the memory and the transcript is a convenience.** | §8 step 5.5 adds the `speech` library, separate from `media-capture`, because a decoder carries a model file, a language selection, and failure modes a recorder does not have. §8 Phase 4 step 4.4 adopts it. A failed transcription never blocks capture, never deletes audio, and never writes an empty transcript in place of a real one. |
| D18 | **Person search ships.** A face signature is an attribute of the person. The matches stay inside one scope, per invariant I6. | `users` carries `enrollment_photos`, `face_signature`, and `face_signature_model`, per contract §5. Phase P step P.4 proves the runtime on Android before any client code depends on it. No match, no cluster, and no derived index crosses a scope boundary. |
| D19 | **The client never posts a generation request.** Generation stays a server-side pipeline: request, lease, render, review, export. | §8 step 5.6 keeps `local-ai` server-side. The considered alternative was a client that posts a media kind, a prompt, and an id, then receives the artifact by id. It is rejected: it puts a provider host, a model name, and a prompt on a device that must work with the radio off, and it opens a second write path past the access kernel. The client asks for an artifact by key and receives it through the existing manifest path. |
| D20 | **A person is enrolled once, globally.** The face signature lives on the `users` row. The face matches stay inside one scope. | **Invariant I6 reads by flow direction.** The signature travels into a scope and carries nothing out, because nothing from any scope ever entered it. A person attribute may cross a scope boundary; a scope-derived artifact may not. Effect: no per-scope tagging, and the client never re-asks who a person is. §4 carries the clause on I6 itself. |
| D21 | **The face runtime is ONNX Runtime, with the YuNet detector and the SFace recognizer.** | The reason is correctness, not convenience. A second recognizer on a second platform gives a second embedding space, so a signature enrolled on Windows would not match on Android. One runtime and one detector-recognizer pair keep one embedding space across both targets. Phase P step P.4 proves all three models load, and that YuNet and SFace report the expected embedding dimension inside the Android package. **§8 Phase P and §6.6 carry the rest of the ruling**: the pinned version 1.21.0, the package source for each target, the OCEC eye-state model, the licence of each artifact read from that artifact's own licence file, and the directory `D:\projects\tripplanner\client\assets\models\` that holds them. **Three models ship; D21 rules the pair that fixes the embedding space.** |
| D22 | **`packaging` joins Phase 5, after the release-channel step.** | §8 gains step 5.10. `D:\Projects\Diet\Tools\auto-publish.ps1` and `D:\Projects\Stocks\kvp-stock-tracker\scripts\auto-publish.ps1` are the same capability written twice, and they save about 400 lines. It lands after step 5.9 because it publishes what that contract defines. Signing identities stay per-application parameters. §11 item 31 proves it. This replaces the former open item D7.1. |
| D23 | **The Stock Tracker OAuth secret is a handoff, not an item on this register.** | Gap C37 records the evidence: `D:\Projects\Stocks\kvp-stock-tracker\lib\drive_sync.dart:60` commits `desktopClientSecret`, and `:279-321` stores the refresh token as cleartext. That is a different repository with a different threat model. **Owner: Kelby.** The rotation happens before that repository becomes public. This plan does not schedule it and does not perform it. This replaces the former open item D7.2. |
| D24 | **The plan is measured in dependency waves, verification cycles, owner decisions, and rework risk. Never in person-days.** | Agents execute the plan, so a person-day measures nothing. §8 drops every duration and states the four constraints instead: eleven dependency waves, four verification cycles of which two are measured, ten owner decision points named K1 to K10, and ten steps where a wrong call is expensive. The wave count read twelve until the dependency corrections of 2026-08-15 moved Phase P into wave 1 and Phase 4 into wave 9. Every phase heading and the phase table carry the new units. Hours, minutes, and agent-hours are refused too, because they repeat the same error in a smaller unit. The sailing on 2026-09-26 stays a real deadline for the trip and stays Kelby's to manage, per D5, but it is no longer the thing phases are measured against. The appendix finding that the plan cannot fit six weeks is void in its estimate half, and its scope-cut half was already refused under D5. |
| D25 | **An invite code never expires.** Single use stays. | The `invites` collection loses its `expires` field. `POST /api/tp/register` checks `redeemed` alone. Design principle D11 removes the expiry, because an expiry defends against a person who finds an old code, and that is an attacker rather than a mistake. `redeemed` stays, because a spent code cannot register a second device by mistake, and that is an accident. §6.4.14 carries the field table and the reason. §8 table 1.A and step 1.7 drop the expiry, and step 1.7 gains a test that asserts no `expires` field exists. |
| D26 | **Every backup goes to the traveler's own Google Drive.** The app offers the connection at first run, straight after invite redemption. **Kelby's destination moves there too. No traveler needs a paid Google plan.** | The offer stays an offer, and a traveler who declines gets no offsite copy and reads that plainly, per product-spec §14.6 rule 3. Kelby's personal OneDrive at `E:\OneDrive` is superseded on 2026-08-15: one destination type gives one mechanism, one credential shape, and one code path, rather than two. `backup_targets` drops `destination_path` and gains `provider`, `account_id`, `folder_id`, and `token_ref`; it stays T3 and owner-only. §6.8.7 carries the fields, the credential store, and the rule that TripPlanner uses its own Google OAuth client rather than the Stock Tracker's of gap C37. §8 step 1.11 carries the schema work. `app-spec.md` §3.5 carries the first-run offer. Per-scope destinations, optional encryption, and invariant I6 are all unchanged. **Kelby ruled the storage shortfall on 2026-08-15: "If they don't have room on Google Drive, then they just have to rely on their phone."** A free Google account gives 5 GB across Gmail, Photos, and Drive since March 2026, or 15 GB if the account has a phone number linked. A trip's media can exceed either figure: about 200 selected shots per traveler is about 900 MB, and four travelers give about 3.6 GB. The app reports the space a backup needs against the space available, and that report gates nothing. A traveler with no room keeps their media on the device and on SERVER-2019, which is the same unbacked state as a decline, so rule 3 covers it. The ruling exposes one hazard, and product-spec §10.6 rule 7 closes it: a scope with no offsite backup gets no purge suggestion for media held only on the device and on SERVER-2019, because the purge would leave one copy on the single point of failure the offsite copy exists to cover. Rule 7 binds both purge paths, because closing the automatic one alone left the manual one open: the recommender withholds the proposal, and the manual purge warns in the same words and then proceeds. It warns and never blocks, per working agreement 5. Every purge path therefore reads `backup_targets` for the scope. Product-spec §14.4 adds the matching constraint on the per-trip device cache: a trim may evict only data the server still holds, never a captured original held on the device alone. |
| D27 | **Media carries two source classes.** A photograph taken through TripPlanner lives on the device and the server alone. A photograph taken with another camera application imports selectively, at full resolution. **A reference to a Google original is not available, and nothing relies on one.** | Kelby asked whether the application needs its own copy, or whether it could point at the copy in his Google account. §6.8.10 carries the answer, the source-class field, and the rejected reference-only model. `source_class` is a field on the media row with values `app_capture` and `imported`, never a branch, per I3. A captured photograph never enters the camera roll, per §6.8.0 rule 1, so Google never holds it and the server copy is the only copy. The traveler picks which camera-roll photographs become trip memories, and the import keeps the full resolution, because a 2048 pixel copy prints at 205 DPI in the Blurb 10 by 8 album and the album needs 300. About 200 of 800 shots per traveler, across four travelers, is about 3.6 GB against a 78 TB pool. An imported row stores the original filename, the capture time, and the device, so a person can find the Google copy by hand; the application cannot fetch it. The reference-only model is rejected on the record: the Photos library scopes were withdrawn on 2025-03-31, a picked base URL is documented as active for 60 minutes and as not storable, and the design breaks I2 at sea, I1 and I6 on visibility, and I5 on a silent dangling reference. Design principle D11 does not rescue it, because a mis-shared album is an accident. §6.8.0 gains the read side, and §6.8.7 pins the backup OAuth scope and bars Google Photos as a destination. |
| D28 | **The application scans the device library on every open.** It shows the new photographs and the new video from the trip, suggests one frame per near-identical group, takes the traveler's approval, and imports each approved item correlated to a trip day and an event. | §6.8.11 carries the feature and §6.8.12 carries the correlation rule. The scan writes `imported` rows and adds no source class, so §6.8.10 is unchanged. It runs on a worker thread and never blocks the interface, per I2. Every step is local: the library query, the metadata parse, the near-duplicate hash, the sharpness score, the day and occasion lookup, the byte copy, and the index write. The feature therefore works with the radio off, which is I2 read at its strongest. Correlation resolves one UTC instant from four ranked sources and **never consults the device time zone**, because the device zone is the zone the phone sits in now rather than the zone the camera sat in then. A day is a half-open UTC interval bounded by `offset(D)` and `offset(D+1)`, so an eastbound sea day is 23 hours and not 24. A missing offset fails closed and the item waits for the traveler, per I5. The application suggests an occasion inside exactly one window, suggests neither inside two, and keeps the day with a null occasion outside all. It never writes an unconfirmed occasion. §7 gains gap C45 for the one data dependency the rule creates. |
| D29 | **An imported item is private by default.** It takes the traveler's own scope, never the shared trip scope. | §6.8.11 carries the rule and §6.8.0 records that the library scan is the second import route. Design principle D11 gives the reason: a photograph that reaches four people cannot be unseen, and that permanent accident is the failure D11 keeps controls for. A trip-scope default would publish every candid frame and every accidental shot to three other people before the traveler saw the review tray. The correlated day names the date and the event; it never names the scope. Invariant I6 holds on import, because the bytes enter one scope and no second scope. Sharing stays a deliberate act through the §6.8.2 promotion gate. Screening runs after the index row exists and before any promotion is admitted, never before or during the import, because the review tray shows the traveler items already on the traveler's own phone. |
| D30 | **Video is in scope from the first version.** | §6.8.11 states it. D16 already rules that a medium is a table row and never a class, and this ruling applies that decision to the scan. A video carries the same capture metadata as a photograph, so §6.8.12 step A reads it unchanged; the near-duplicate hash and the sharpness score run on the poster frame. Deferring video would need a second scan, a second review tray, and a second import path, which is the copy defect I3 forbids. §8 Phase 4 step 4.3 is already the test of D16: adding video must add a row and no class. |

#### D6 - the platform target, ruled

**Kelby's words: "I never said this app will only run on Android. It's going to be on both
Windows and Android."**

**The two questions this answered:**

1. *Does the 2026-08-12 reversal stand?* **Yes.** The client targets Windows and Android from
   one codebase. "No iOS" stays true.
2. *Does Windows ship before 2026-09-26?* Windows is a first-class target from now on. The
   schedule against the sailing stays Kelby's to manage, per D5.

**The evidence already pointed one way.** `docs/app-spec.md:25-30` carried the named, dated
reversal. `docs/HANDOFF.md:246` named a Windows installer while `:76` and `:86` said "Android
only", so HANDOFF section 4 contradicted HANDOFF section 10.
`pb/pb_migrations/002_collections.js:21-23` already carries `devices.platform` value
`"desktop"`, and `client/CMakeLists.txt:104-112` already builds a Windows `.rc` and `.ico`.

**Three documents are corrected as of 2026-08-15:** `docs/HANDOFF.md` sections 1, 3, and 4;
`docs/product-spec.md` §14.4 and §17.1; and `CLAUDE.md`, where "phone UI" becomes a client for
Windows and Android. `docs/app-spec.md` §0.1 needed no correction and now records that the
others match it.

**No Android packaging exists yet.** There is no Android manifest, gradle file, or packaging
script anywhere under `client/`. Gap S30 covers both platforms and is unchanged by this ruling.

**Four decisions are now architecture, not options.** Every brief 10 to 18 screen writes against
them, and retrofitting any one of them edits every screen.

| # | Decision | Specified in | Where it lands |
|---|---|---|---|
| 1 | Layout resolves from window width, never from the operating system. Width decides structure; capability decides features. | §6.4.4 | Phase 3 step 3.7 |
| 2 | Destinations become five rows and move to C++. | §6.4.5 | Phase 3 step 3.8 |
| 3 | The persistent frame exists: top bar, scope chip, bell, status strip. It is required on the phone. | §6.4.13 | Phase 3 step 3.10 |
| 4 | `devices` keys on `user`, and registration is a route. Step 1.4 freezes the live rules, so a late fix freezes the wrong rule. | §6.4.14 | Phase 1 steps 1.4 and 1.7 |

**Unblocked by the ruling:** three-pane composition, the rail component, the centred-dialog
sheet variant, `Ctrl+K`, the installer and its download page, bulk import, and hover tooltips.
Each is now a scheduling question, not an open decision. TripPlanner's own updater and installer
follow the four-layer contract of D10.

#### D12 - the token store off Windows

**Kelby's words: "This is not going to be a public app. And if somebody, by weird chance,
decides to tinker with the data about our cruise, it's not the end of the world."**

`D:\Projects\Diet\src\services\common\secretstore.cpp:44` and `:73` return the credential as
readable text on every platform except Windows. Kelby read that evidence and ruled on
2026-08-15 that it does not warrant work. The application is private to four named people, and
the cleartext token is reachable only by someone who already holds the device.

Gap C31 stays on the register at Low so the evidence survives and no later reader re-raises it.
`ISecretStore` is no longer a precondition for Phase 5 step 5.2. If the shared `auth` library
gains an Android Keystore backend while it is built, TripPlanner takes it as a cheap
improvement. §4.1 states the principle this follows from.

### Retired: D7, the three rulings the second codebase survey opened

**All three are ruled, and this section holds no open item.** Kelby's standing instruction is
that "for later" means "will get forgotten", so nothing waits here.

| Former item | Where it went |
|---|---|
| D7.1, does `packaging` join Phase 5 | **Ruled in.** Decision D22. It becomes §8 step 5.10, after `release-channel`. The two `auto-publish.ps1` scripts save about 400 lines. |
| D7.2, the Stock Tracker OAuth secret | **Recorded as a handoff, owner Kelby.** Decision D23. It is a different repository with a different threat model, and it does not belong on TripPlanner's register as an open item. Gap C37 keeps the evidence. |
| D7.3, the update-signing private key | **Moot since 2026-08-15.** D10 drops asymmetric manifest signing, so no signing key exists and the question has no subject. The MSIX certificate and the Android upload keystore stay per-application parameters, per §6.6. |

### Ownership, assigned

Every phase has an owner tier, drawn from the model table in
`D:\projects\tripplanner\CLAUDE.md`. This is an assignment, not a question.

| Phase | Tier | Why |
|---|---|---|
| A | Opus | Production data is at stake, and the failure mode is unrecoverable. Judgment beats a script. |
| 0 | Sonnet, with a pinned brief | Thirteen defects with the cause pinned and the fix named. Steps 0.10 and 0.11 escalate to Opus, because the S16 split is a design call. |
| P | Opus | A first build for a new target. Nobody knows yet what will fail, and open-ended root-cause work is Opus work. |
| 1 | Opus | The heaviest and highest-risk phase. One migration wave, one window, nineteen schema changes. |
| 2 | Sonnet, with a pinned brief | The engine and descriptor shape are specified in §6.3. The work is prescriptive. |
| 2b | Sonnet, with a pinned brief | Six pack extractions with the target shape named. |
| G | Opus | A rename across five trees plus a new fixture trip. The vocabulary choices are design calls. |
| 3 | Opus | Seams, interfaces, and a form-factor architecture that every later screen writes against. |
| 4 | Opus | Capture is the irreplaceable input, and its failure modes are subtle. |
| 5 | Opus, one C++ library at a time | Three shipping applications with live users. Steps 5.7 and 5.8 are JavaScript and suit Sonnet. |

Phase 5 additionally requires the Health Tracker's gate to report a coverage number first,
per decision D3. That work sits with a Grok session and is not TripPlanner's.

### Ruled: the Health Tracker does not adopt Plane 3's pipeline

§6.6 L1 records that the Health Tracker's ComfyUI path has no queue, no lease, and no
provenance. TripPlanner has the cure.

**The ruling for this plan is no.** Plane 3's pipeline stays in TripPlanner. Adopting it would
add a fourth C++ and JavaScript migration to a phase that already moves 10,000 lines across three
applications, and it buys TripPlanner nothing before the sailing.

**It is filed as a defect in that application, with a pointer, so it is not lost.** The Health
Tracker's own register takes a row: "The ComfyUI render path has no queue, no lease, and no
provenance. The cure is TripPlanner's Plane 3 pipeline; see `docs/tdd-01-architecture.md` §6.3."
Owner: the Health Tracker's next session. A ruling of "no" with a filed defect is a decision. A
ruling of "no" with nothing filed is a deferral, and D15 forbids one.

### Ruled: both media front ends belong to Phase 4

§6.8.8 records that neither capture on the phone nor folder import on Windows exists in either
application. Decision D6 settled the platform, so both halves are in scope, and the remaining
question was ownership alone.

**Both belong to Phase 4, and Phase 4 is Opus work.** Capture on Android is steps 4.1 to 4.3.
Folder import on Windows is the same ledger, the same `media-capture` library, and the same
`screen_state = unscreened` resting state, reached through a file picker rather than a camera.
One library serves both, per decision D16. Neither waits for the other, and neither waits for a
later phase.

### Resolved: conflict handling

This was open question 1. Conflict handling is not optional, so it moves out of "Still open"
and into the plan.

**An earlier reading resolved this to a seam only. That was too little.** product-spec §13.2
forbids last-write-wins and requires a record that preserves every version. The `conflicts`
collection exists at `002_collections.js:307-314` and **nothing writes it** (gap S24). A seam
with no mechanism behind it writes nothing either.

**§6.9 is now the design.** It specifies detection by base revision plus changed-field set,
field-level granularity, `IConflictPolicy` at both call layers, the conflict record lifecycle,
denormalized propagation, notification, and offline ordering.

**It ships in two passes, per §6.9.8.**

- **Pass 1, the minimum correct system.** `rev`, `base_rev`, and `changed`; the server
  three-way merge; the `versions` append; the conflict row create; the `contested_fields`
  denormalization; both policies registered; and a sheet that renders versions side by side so
  a participant taps one. No thread, no proposal timer, no auto-resolve. Nothing is discarded,
  and no field reads as settled.
- **Pass 2.** The thread, proposal and agreement, the `owner_decide_after` override,
  notification, `mergeSetFields`, and `decision_reason`.

Pass 1 ships with `sync`, at Phase 5 step 5.3. Its two schema columns, `rev` and
`contested_fields`, arrive earlier in Phase 1 step 1.2, because they touch every synced
collection and Phase 1 is the migration wave.

**The evidence that a late seam is too late is already in the briefs.** Brief 18 K22 hand-rolls
a merge that silently overwrites a non-empty local caption with different non-empty server
text, and it writes no conflict row. The traveler's edit is lost with no trace.

**The adopted `sync` supports this.** §6.9.9 records the verdict and the three costs, all of
them inside the library.

### Nothing is open

**This document carries no open list, and it must not grow one.** Kelby's standing instruction is
that "for later" means "will get forgotten". Three items sat here on 2026-08-15, and each is now
a ruling above: who runs each phase, under "Ownership, assigned"; whether the Health Tracker
adopts Plane 3's pipeline, under its own heading, with the defect filed in that application; and
who owns the two media front ends, under its own heading, both in Phase 4.

A later reader who finds a question this document cannot answer records it as a decision with an
owner and a date, or as a phase step. Never as a note.

### What the brief review changed

Three reviewers compared design briefs 10 to 18 against this document. Most findings corrected a
brief. These corrected the architecture instead.

| Change | What it altered here |
|---|---|
| A | §8 now states the order of work. The client seam lands before briefs 10 to 18. |
| B | I3 in §4 now binds the client. One channel class per subject is forbidden. |
| C | §6.4 gains `TimeDomain`. The architecture had no home for time. |
| D | §6.4 gains `IPlatformServices`. The architecture had no home for the operating system. |
| E | §8, step 5.3 gains `IConflictPolicy` at both call layers, plus a risk row. |
| F | §12 moves conflict handling out of "Still open" and into Phase 5 step 5.3. |
| G | §9 withdraws the claim that capture is Plane 4's first consumer. `CaptureIndex` is sanctioned. |
| H | §8, step 5.4 records that TripPlanner contributes `CaptureIndex`, and requires a ledger row per pending upload. |
| I | §6.1 broadens the request-hook role to any client-supplied field. |
| J | §6.6 moves Screening from out-of-scope to a blocking precondition. |
| K | §8, step 5.3 and gap C6 gain a deletion contract with tombstones. |
| L | §7 gains gap C13, `ship_time_offset_min`, at Critical severity. |
| O | §7 gains gap S12. `items.state` has no trip dimension, and the target architecture had no answer. |
| P | Phase 3 step 3.1 names design brief 17 as the first consumer of `ITripRepository`. |
| Q | §5 records that a client-side permission check is an affordance, never a security claim. |

R and S came from a consistency pass over this document, not from the brief review. Each
corrected an internal contradiction.

| Change | What it altered here |
|---|---|
| R | §6.6 now states the six-library decision first. BLUE's rejected argument shrinks to a short note on why the override is stronger. |
| S | Phase 3 steps 3.5 and 3.6 become adoptions of `store` and `sync`, and they depend on steps 5.1 and 5.3. |

M and N corrected a brief, not this document. Brief 12 renumbers its migration. Brief 13 takes
its own qrc alternative. Both are recorded in §8 so the collisions stay visible.

### What the gap review changed

Six investigators read the gaps this document left open, on 2026-08-14. They returned file and
line evidence in the same form as the first wave. The rows below record what **changed** in the
architecture. Findings that only added evidence to a claim this document already made are not
listed.

| # | Change | What it altered here |
|---|---|---|
| T | The architecture gains a sixth invariant. | §4 gains I6: no derived artifact crosses a scope boundary. It is a security invariant beside I1 and I5. §5 records three live bypasses. |
| U | The plane list had three holes. | §6 grows from six planes to eight planes and one sub-plane. Plane 7 owns the pure domain libraries. Plane 8 owns media. Plane 3b owns enrichment. |
| V | Enrichment is withdrawn from Plane 3. | §6.3 no longer lists enrichment beside try-on. §6.3b gives the proof: `idx_artworks_live` is exactly the constraint enrichment must not have. Plane 3b reuses the lease and the worker, and nothing else. |
| W | The coverage claim was wrong, and the correction is large. | §6.5 and §11 item 1 now state that `--test-coverage-include` is an allowlist and that eight production libraries are absent. The measured reality is **84.34% line and 61.34% branch**, not 99.64%. `reminders_eval_lib.js` sits at 33.58%. Phase 0 step 0.6 generates the include list from the tree. |
| X | Conflict handling stops being a seam. | §6.9 is the mechanism: base revision plus changed-field set, field-level granularity, `IConflictPolicy`, the record lifecycle, denormalized propagation, and a two-pass ship order. §12 replaces the seam-only resolution. |
| Y | The plan gains a blocking phase. | §8 Phase A. No backup exists and none is scripted, while `serve` applies migrations automatically. No phase lands until A1 to A5 hold. It carries the rollback table, the untrustworthy downs, the restore verification, `tools/verify-prod.ps1`, the canary write, and the quiet-window rules. |
| Z | Phase 1 becomes one migration wave and the heaviest phase. | §8 Phase 1 now carries nine schema changes over 33 collections: `created`/`updated`, `cascadeDelete`, `rev`, `contested_fields`, `published_media`, template T6, `notice_log.task` made optional, `devices` rules keyed on `user`, and the registration route. One migration, one rehearsal, one window. |
| AA | Phase 1 creates its own ordering hazard. | Step A.4 records it: `012_*` sorts before `1786677406_*`, and that file's down has no try/catch. The file retires in the same change that introduces `012`. |
| AB | The plan gains Phase 2b. | The domain rules plane needs its own consolidation: the timeline pack, the five untwinned enumerations, the cash-and-entry duplication, the field-map drift, and the hardcoded branch sets. |
| AC | Phase 0 doubles. | Seven steps arrive from the audit of the four shipped subsystems, 0.7 to 0.13. Two are user-visible: a cached empty scope list suppresses every document alert in a scope (C15), and a pack-added country yields a cash plan of zero (C19). |
| AD | §6.4 becomes a specification rather than a sketch. | `ITripRepository`, `AssetDescriptor`, `TimeDomain`, `IPlatformServices`, the ViewModel rules, the `TripData` split, three QML moves, the skin boundary, a four-target link split, and a testability table. It gains `LayoutService` and `ActionRegistry`. |
| AE | Four client steps stop waiting for the Windows ruling. | Phase 3 steps 3.7 to 3.10. Two-axis layout resolution, five destinations in C++, the action registry, and the persistent frame all bind whichever way D6 goes. |
| AF | Phase 4 becomes Plane 8's negative slice. | Four gate assertions replace a boolean: no cross-scope copy, `memories` stays T4, no exporter exists, and no serialized payload carries `screen_state` or `screens[]`. The serializer uses an allow-list, never a drop-list. |
| AG | The gap register is renumbered and re-ranked. | One sequence replaces three rival ones. 23 new C rows and 24 new S rows join it. The F group folds into C and S. The table is now ranked by severity, so Critical rows sit at the top. |
| AH | C12 rises from Low to High. | It is not contract drift alone. It breaks the device-revoke path, and no device can create its own registration row. |
| AI | A stale citation is corrected. | `Qt6::Network` links to the whole core at `client/CMakeLists.txt:98`, not at `:95`. |
| AJ | §12 gains a decision Kelby must take. | D6, the platform target. The evidence is dated and one-sided; the ruling is not BLUE's. Five decisions cannot wait for it either way. |

### What the second codebase survey changed

Two more codebases were surveyed on 2026-08-15: Kelby's Christmas at `D:\projects\xmas`, and
KVP Stock Tracker at `D:\Projects\Stocks\kvp-stock-tracker`. Both ship today. The rows below
record what **changed** in the architecture.

| # | Change | What it altered here |
|---|---|---|
| AK | The plane covers four codebases, not two. | §6.6 opens with a codebase table and a five-column consumer table. Three codebases are C++; the Stock Tracker is Flutter and Dart, so it consumes no C++ library. |
| AL | `release-channel` moves from rejected to the strongest candidate. | Its old rejection rested on a false premise. Three applications ship an updater, three version comparators and three manifest fetchers exist, and one comment records the fourth hand-copy. §6.6 states it as an existing, undeclared, drifting shared library. Phase 5 gains step 5.2. |
| AM | The `release-channel` extraction must settle two conflicts. | The manifest schema differs, flat against nested, so the parser reads both shapes. The integrity model differs, HMAC-SHA256 against code signing. Row AU records how that second conflict resolved. The shared artifact is a contract first, a C++ library second. |
| AN | `packaging` joins §6.6 as a new candidate. | Two independently written `auto-publish.ps1` scripts share one design and 35 lines. It has no Phase 5 step. §12 D7 carries the ruling. |
| AO | `sync` gains a third consumer and a second implementation. | `sync_engine.h:139` `RemoteWinsWish` matches `RemoteEnvelopeWins` in signature and tiebreak. The last-write-wins behavior product-spec §13.2 forbids ships in two applications, not one. The storage half stays per-application. |
| AP | `core-kernel` gains a third C++ consumer and goes first. | `xmas` `result.h:24` near-duplicates `kvp_core/result.h`. It becomes the pathfinder extraction, with one default-constructibility check before the merge. |
| AQ | Three rows change without a promotion. | `store` gains a consumer with no version ladder at all, and its adoption is a migration project. `auth` gains a consumer whose `ISecureStore` is backed by `QSettings`, so the library upgrades it. `pb-rules` gains a third codebase of hand-written rule strings, and its confidence stays medium. |
| AR | Two rejections are stated with reasons. | A separate PocketBase client library is a false friend and folds into `sync`. A shared gate script is a false friend, because the floors and the tools differ. `media-capture` stays at two consumers, and neither new codebase counts. |
| AS | §7 gains gap C37 at High severity. | A committed Google OAuth client secret and a cleartext refresh token in the Stock Tracker. It is C31's defect class in a fourth codebase, and the rotation is Kelby's action. |
| AT | Phase 5 is reordered and renumbered. | `core-kernel`, `release-channel`, `store`, `auth`, `sync`, `pb-rules`, then `media-capture`. `comfy-client` keeps step 5.1 and may run in parallel. Every cross-reference to a Phase 5 step is updated. |
| AU | The update integrity model is decided, not deferred. | "Both supported" would have shipped both applications' gaps. §6.6 now requires five layers together: HTTPS transport, a signed manifest, a SHA-256 payload hash, operating-system code signing, and a client-side monotonic version check. The manifest signature becomes an Ed25519 key pair, with RSA-2048 or better as the fallback, and a both-fields migration protects the Health Tracker's installed base. §8 step 5.2 tests each layer by refusal. §12 D8 records the ruling. **Row AX later cut this model back to four layers, withdrew the manifest signature, and withdrew D8.** |
| AV | §7 gains gaps C38 and C39, both at High severity. | C38: Kelby's Christmas holds no payload hash, so the updater trusts whatever the download URL returns. C39: the Health Tracker's HMAC-SHA256 manifest signature checks with the secret that creates it, so every installed copy carries the means to forge an update. **Row AX later withdrew C39 and kept C38.** |
| AW | **WITHDRAWN the same day. See row AX.** Key custody was decided, not deferred, on 2026-08-15. | §6.6 gained five key-custody rules, §12 gained D9, §8 step 5.2 gained two key-custody gates, and §10 gained the key-loss risk. Row AX removed all of it, because the key it protected no longer exists. |
| AX | The update integrity model is cut to what the threat model justifies, on 2026-08-15. | §6.6 keeps four layers: HTTPS transport, a SHA-256 payload hash, operating-system code signing, and a client-side monotonic version check. It drops asymmetric manifest signing, Ed25519, the RSA fallback, key custody, the two key slots, the rotation procedure, the offline backup, and the Health Tracker migration. HTTPS already prevents tampering in transit, a signature defends only against a compromised GitHub account, that account also replaces the shipped public key, and the audience is four family members. The Health Tracker keeps its HMAC-SHA256 signature unchanged. §6.6 names the two triggers that reopen the decision. §8 step 5.2 drops to four test cases and loses the custody and migration rows. §7 keeps C38 and withdraws C39. §10 loses the key-loss risk. §12 withdraws D8 and D9, and gains D10. |

### What Kelby's rulings of 2026-08-15 changed

Kelby settled three matters on 2026-08-15: the platform target, a standing design principle, and
the token store off Windows. The rows below record what **changed** in the architecture.

| # | Change | What it altered here |
|---|---|---|
| AY | The platform target is ruled. | §12 D6 moves from "To be taken by Kelby" to "Taken by Kelby, 2026-08-15". The client targets Windows and Android from one Qt/QML codebase, with no iOS. The two questions D6 posed are answered in the same place. §7 moves C18 to Resolved. `docs/HANDOFF.md`, `docs/product-spec.md`, and `CLAUDE.md` are corrected, and `docs/app-spec.md` §0.1 records that they match it. |
| AZ | Four form-factor items become architecture, not options. | §6.4 opens by naming them. §6.4.4 states that layout resolves from window width and never from the operating system, and that width decides structure while capability decides features. §6.4.5 states five destinations in C++. §6.4.13 is new: the persistent frame, required on the phone. §6.4.14 is new: a device belongs to its user, and registration needs a route. §6.4.12 gains two testability rows. |
| BA | The conditional language goes. | Phase 3's note stops saying the steps "cannot wait" for a ruling and states the ruling instead. §10 replaces the unruled-Windows risk with a retrofit risk. §12's "Still open" item 3 stops waiting on D6. |
| BB | The architecture gains a standing design principle. | §4.1 is new: **design against accidents, not adversaries.** A control that prevents a mistake earns its place; a control that defends against someone who already holds a machine Kelby controls does not. It names two calibrating examples, D10 and I6. It states that I1, I5, and I6 are unweakened. `CLAUDE.md` carries it as working agreement 5. §12 records it as D11. |
| BC | Gap C31 drops from High to Low. | §7 keeps the row and the evidence, and records Kelby's ruling and its date so no later reader re-raises it. §12 gains D12. §6.6 and §8 step 5.2 restate `ISecretStore` as a cheap improvement that rides along with the `auth` extraction rather than a precondition. §11 item 17 stops being a condition of done. |
| BD | Two earlier change rows read as history. | Rows AE and AJ describe the state before D6 was ruled. They stay as written, because a change log records what happened. AY supersedes both. |

### What the plan rewrite of 2026-08-15 changed

Kelby ruled two standing matters: build sequencing is all now, and no open list survives. The
plan half of this document was rewritten against those two rulings, and against the three
adversarial reviews in the appendices. The rows below record what **changed**.

| # | Change | What it altered here |
|---|---|---|
| BE | The plan states its own size. **Superseded by row BY.** | §8 gained a phase-and-duration table, a serial total of 64 working days, a parallel total of 55, and a statement that every estimate is unvalidated. It did not cut scope; D5 leaves the schedule with Kelby. Row BY removed every day figure, because D24 rejects the unit. The row stays as written, because a change log records what happened. |
| BF | The ordered work list was missing two phases. | §8's order of work listed six items and omitted Phase 4 and Phase 5 entirely. It now lists thirteen, including Phase P and Phase G. |
| BG | Phase 0 is re-derived from the live tree. | Its old steps 0.1 to 0.4 chased C2, C4, C5, and a caption fallback that are all fixed. The new list closes C15, C21, C22, C19, C20, C23, C34, C10, and C14. C1 moves to Phase 1 step 1.1, because it needs the kernel. |
| BH | The coverage work gets its own step, and Phase 0 gets a truthful duration. **The duration half is superseded by row BY.** | Steps 0.10 and 0.11 split `reminders_eval_lib.js` and then climb to the floor. That half stands. Phase 0 moved from 2 days to 8 at the time, because the old estimate excluded its own exit condition. Row BY removed the day figure under D24. |
| BI | Phase A is stated at two depths. | The header no longer reads "before every other phase", which contradicted step A.1. Depth 1 gates Phase 0; steps A.5 and A.6 gate Phase 1. §11 splits the A conditions the same way. |
| BJ | The plan gains Phase P, the Android package proof. | The client must ship to Android and no Android build has ever run. Four artifacts and one pass line. It runs beside Phase 0, because a toolchain surprise must surface early. |
| BK | The synced set is defined. | Table 1.A said "every synced collection" and step 1.2 tested "every collection". §8 step 1.A.1 names the set and excludes T5 reference data, `users`, and `scopes`. |
| BL | Table 1.A gains six rows and loses one. | It gains `invites`, the `devices` move to T7, `backup_targets`, `album_exclusions`, the `conflicts` move to T6, and a note that `conflicts.participants` needs a hook rather than a column. It loses `join_codes`, which was never built and which D13 replaces. |
| BM | The contract amendment becomes a step. | `access-control-contract.md` §5 forbids a collection it does not list. Landing migration `012` without the amendment lands a violation of it. Step 1.13 asserts that the two agree. |
| BN | Cascade deletes are turned on by a step. | Step 1.3 landed them disabled and nothing enabled them. Step 1.15 audits for orphans and then decides per relation, never as one flag flip. |
| BO | Invariant I6 gains the work behind its done condition. | Step 1.11 adds `backup_targets`. Step 2.6 adds the `EXPORT_OF` classification and the mandatory `--scope`. §11 item 11 previously required a classification that no step built. |
| BP | The invite routes and the sync route are named steps. | `POST /api/tp/invite` at step 1.7, `POST /api/tp/register` at step 1.8, and `POST /api/tp/sync/push` at step 1.14. The three-way merge previously had no server surface. |
| BQ | Phase 4 stops being only a fence. **The duration half is superseded by row BY.** | It gains seven positive steps and six exit conditions. Its three guards are restated so each is falsifiable. Step 4.3's old "no export tool exists" assertion would have forced the deletion of four working exporters; it now forbids a `memories` row or a private-pack row crossing a scope or entering a client bundle. |
| BR | Phase 5 is reordered and renumbered again. | `store` 5.1, `auth` 5.2, `sync` 5.3, `media-capture` 5.4, `speech` 5.5, `local-ai` 5.6, `comfy-client` 5.7, `pb-rules` 5.8, `release-channel` 5.9, `packaging` 5.10. `comfy-client` becomes adoption and vendor-sync verification, because the library already exists at `D:\projects\kvp-shared\js\comfy-client\comfy-client.js`. Every cross-reference in §8 to §12 is updated; the appendices keep the numbers their reviewers read. |
| BS | The plan gains Phase G, trip generalization. | `day_kinds` and `place_kinds` packs, three renames, six hook libraries stripped of their `kind === "port"` branches, and a second fixture trip that is not a cruise. It is built now, per D15, and the second fixture exists because the 99/95 floor cannot be met on a branch no fixture exercises. |
| BT | §10 loses a false mitigation and gains three risks. | The run-up row no longer claims that a stop after any phase leaves the system coherent; step A.2 contradicts that. New rows: a defect at sea with no connectivity, SERVER-2019 as a single point of failure, and the packaging gap. |
| BU | §11 gains Phase 3 and Phase 4 exit criteria, and six judgment conditions become measurements. | Item 3 greps `app.save(` and `app.delete(` rather than a prose string that never appears in code. Item 9 names a clone detector rather than `git diff`, which computes the opposite. Items 19 and 20 become items 29 and 30 against D10's four layers, with the Health Tracker's HMAC as that application's own control. |
| BV | §12 gains eleven decisions and loses both open lists. | D13 to D23 record the invite model, the trip model, build sequencing, one media library, transcription, person search, server-side generation, global enrolment, the face runtime, `packaging`, and the Stock Tracker handoff. "To be taken by Kelby" and "Still open" are both resolved and deleted. |
| BW | The appendix block gains one adjudication table. | Every finding in the three reviews now carries a verdict and a landing place. Four findings are rejected for misapplying D11 or for overriding Kelby's schedule ruling. |
| BX | Appendix D is marked resolved, note by note. | Kelby's four notes each gain a pointer to the section that now carries the work. |

### What Kelby's rulings of 2026-08-15 on the unit and the invite changed

Kelby ruled two further matters the same day. The plan is not measured in person-days, and an
invite code never expires. Two corrections rode along: relative countdowns become absolute dates,
and §10 gained a row on the gate state. That row read "both gates are red" when it was written;
the later corrections of 2026-08-15 replaced it, because both gates now pass. The rows below record
what **changed**.

| # | Change | What it altered here |
|---|---|---|
| BY | The plan loses its duration model. | Kelby's words: "You're working in computer cycles. Twenty four hour days have nothing to do with it. You are not a person." §8 drops every person-day figure: the phase-and-duration table, the serial total, the parallel total, every phase heading, and every sentence that argued from a day count. A new subsection states the four real constraints and expresses each phase against them: dependency depth as twelve ordered waves; verification cycles with their measured wall-clock; ten owner decision points, K1 to K10; and ten steps where a wrong call is expensive. The phase table's day column becomes four columns: wave, parallel with wave siblings, owner decisions, and expensive verification cycle. §12 records it as D24. Rows BE, BH, and BQ describe the state before the ruling and stay as written. The plan itself is unchanged: no phase is cut, no scope is dropped, and no phase is reordered. |
| BZ | The appendix schedule findings lose their subject. | Every reviewer argued from a day total, so the estimate half of each schedule finding is void under D24. The adjudication table gains a *Void* verdict, a standing paragraph, and an amended line on Cursor A.3, Cursor A.8, Claude R1, Claude R3, and Claude R15. The scope-cut half was already refused under D5 and D15. The appendix text stays as its reviewers wrote it. |

### What the handoff pass of 2026-08-15 changed

A session wrote the build handoff at `D:\projects\tripplanner\docs\handoff-grok-build.md` and found
five contradictions inside §8. Kelby ruled all five the same day. The rows below record what
**changed**. Rows BF, BJ, and BY describe the state before these rulings and stay as written,
because a change log records what happened.

**The last three rows were renumbered on 2026-08-15.** They carried CA, CB, and CC, which the
first three rows of this table already carried, so a citation by letter resolved to two rows. They
are now CJ, CK, and CL, the next free letters. The first three rows keep their letters, so every
citation that meant them still resolves. Row CE cites rows CB and CC, and it means the first pair.

| # | Change | What it altered here |
|---|---|---|
| CA | The ordered work list disagreed with the wave table on Phase 3's second half. | Item 10 read "steps 3.5 to 3.10". The wave table and the phase table both read "3.5 to 3.12", and steps 3.11 and 3.12 exist in the step list. The ordered list now reads 3.5 to 3.12. |
| CB | Phase 4 claimed an order its dependencies do not support. | The phase text read "Capture runs ahead of Phase 3 steps 3.5 and 3.6" while the wave table put Phase 4 behind them, at wave 10. The sentence was left over from an older order. Phase 4's real dependency is wave 8: it adopts `media-capture` from step 5.4 and `speech` from step 5.5. It does not depend on step 3.5 or step 3.6, because it writes to `CaptureIndex`. Phase 4 moves to wave 9, beside Phase 3 steps 3.5 to 3.12, and the stale sentence is replaced by the real dependency. |
| CC | Phase P sat behind a decision that does not protect it. | Phase P was wave 2, behind Phase A depth 1, which waits on Kelby at K1. Phase P builds an Android package and a model probe. It touches no server, no production data, and no migration, so no backup protects anything it can damage. It moves to wave 1, beside Phase A depth 1. This matters beyond tidiness: it is the only phase that starts before Kelby rules anything, so it must not sit behind a ruling. |
| CD | The Phase 2 heading asserted an order the owner declined to set. | It read "Do this before the occasions artwork slice lands". Decision D4 gives that slice to a Grok session and rules that whichever lands first, the other rebases onto it. D4 wins, and the heading now states D4's sequence and points at decision point K5. |
| CE | The plan is eleven waves deep, not twelve. | Two waves merged into their siblings under rows CB and CC. Wave 1 now holds Phase P beside Phase A depth 1, and wave 9 holds Phase 4 beside Phase 3 steps 3.5 to 3.12. Three waves hold a sibling, where two did before. Every wave number after 9 shifts down by one: Phase 5 steps 5.6 to 5.10 move to wave 10, and design briefs 11 to 18 move to wave 11. §12 D24 carries the new count. |
| CF | The red-gate claim is stale, and the coverage distinction behind it is not. | Both gates pass at merge commit `1565045` on branch `master`, with a clean working tree. §8 and §10 no longer call either gate red. Both now carry the distinction that matters instead: the passing `coverage line 99.49` measures the hand-written include list at `D:\projects\tripplanner\tools\verify.ps1:174`, while the measured reality across every production file is 84.34 percent line and 61.34 percent branch. Gap C14 and steps 0.9, 0.10, and 0.11 close that hole. No reader may finish §8 believing coverage is solved. |
| CJ | The invite code loses its expiry. | Kelby's words: "I don't know why there's a seven day invite expiry. I didn't ask for that. Get rid of it. no reason for it to expire." §6.4.14 drops the `expires` field, drops the expiry check in `POST /api/tp/register`, and drops the sentence about an invite that expires unredeemed. §8 table 1.A drops the field, and step 1.7 drops it from its assertion and gains a test that asserts no such field exists. Single use stays: `redeemed` prevents a spent code registering a second device by mistake, and that is an accident control. Design principle D11 removes the expiry, because an expiry defends against a person who finds an old code. §12 records it as D25. |
| CK | Every relative countdown becomes an absolute date. | Three existed. §1 said "That is six weeks" and now names 2026-09-26 alone, with the standing rule beside it: write absolute dates, never an interval from today, because an interval ages every day the document sits unread. §6.6 said a paired adoption resolves the guess "in the week the library lands"; it now names the §8 step that does the merge, and Phase 5 rule 1. §6.6 said a misfit abstraction shows itself "in the same week it lands"; it now says the abstraction shows itself inside the step that extracts it, and never reaches a later wave undetected. A duration stays as written, because a duration does not age. The repository age at §2 and the rising price of consolidation stay for that reason. Appendix countdowns stay as their reviewers wrote them. |
| CL | §10 states that both gates are red today. | BLUE ran both gates on 2026-08-15. The server gate fails one assertion, "unfiltered list returns only rows in the user's scopes (with positive control)". The client gate fails `tst_today_view_model`. §10 gains a risk row naming each failure and stating that no phase may report a pass until both are green, because a green gate is the exit condition of every phase. §2's "the gate passes today" is corrected in place. Neither failure becomes a §8 step: each is a defect in uncommitted work, and its author closes it. |

### What Kelby's media ruling of 2026-08-15 changed

Kelby asked whether the application needs its own copy of a photograph, or whether it could point
at the copy in his Google account. He ruled the answer the same day, and §12 D27 records it. The
rows below record what **changed**.

| # | Change | What it altered here |
|---|---|---|
| CG | The media plane gains two source classes. | §6.8.10 is new. `app_capture` and `imported` are values of a `source_class` field on the media row, never a branch in code, per I3. A captured photograph never enters the camera roll, per §6.8.0 rule 1, so the server copy is the only copy rather than a duplicate. An imported photograph arrives at full resolution, because the Blurb 10 by 8 album needs about 3000 pixels on the long edge and a 2048 pixel copy prints at 205 DPI. The import is selective: the traveler picks, and the application never takes a whole camera roll. An imported row stores the original filename, the capture time, and the device, so a person can find the Google copy by hand. Display derivatives and thumbnails are renderings of whichever original the application holds, not duplicates. §6.8's opening points a reader at the new subsection. |
| CH | §6.8.0 gains the read side, and §6.8.7 pins the backup account. | §6.8.0 stated three client-storage rules against the write path alone. It now states that an import obeys the same three rules, and that an imported photograph takes the scope of the row it joins and never crosses a scope boundary, per I6. §6.8.7 pins the OAuth scope to `https://www.googleapis.com/auth/drive.file`, the narrowest scope that works, and refuses the broad `drive` scope. It also states that Google Photos is never a backup destination, because Android backs up to Photos, a backup writes to Drive, and the two are separate products that share one quota. |
| CI | The reference-only media model is rejected on the record. | §6.8.10 records the two Google facts that kill it: the Photos library scopes were withdrawn on 2025-03-31 and the sharing endpoints return 403, and a picked item returns a base URL documented as active for 60 minutes and as not storable. It then records the three invariants the design breaks: I2 at sea, where neither the network nor the phone's own upload has run; I1 and I6 on visibility, which would move to a Google sharing setting the application can neither read nor set; and I5 on a reference that dangles in silence when somebody tidies their library later. Design principle D11 does not rescue it, because a mis-shared album is an accident and not an attacker. |

### What Kelby's library-scan ruling of 2026-08-15 changed

Kelby ruled three matters the same day: the application scans the device library on every open, an
imported item is private by default, and video is in scope from the first version. §12 records them
as D28, D29, and D30. The rows below record what **changed**.

| # | Change | What it altered here |
|---|---|---|
| CM | The media plane gains a device library scan. | §6.8.11 is new. The application scans on every open, groups near-identical frames, suggests one frame per group, and imports what the traveler approves. It runs on a worker thread and never blocks the interface, per I2. A step table names every step and shows that all of them are local, so the feature works with the radio off. The scan writes `imported` rows and adds no source class, so §6.8.10 is unchanged and `source_class` stays a field per I3. Video rides in from the first version, per D30 and D16: the medium is a table row, and the hash and the sharpness score run on the poster frame. |
| CN | The correlation rule becomes architecture, clause by clause. | §6.8.12 is new, and it is written as three ordered steps with a reason on every clause. Step A ranks four instant sources by confidence and **forbids the device time zone at every step**, because a wrong hour is unrecoverable once the true offset dies with the moment; gap C13 is the record of that mistake in this project, and §6.4.3 already answers it the same way. Step B makes a day a half-open UTC interval bounded by `offset(D)` and `offset(D+1)`, so an eastbound sea day is 23 hours; it forbids adding 24 hours and forbids one fixed offset at both ends, and it fails closed on a missing offset rather than falling back to zero, to UTC, or to the device zone. Step C converts with `t_ship = t_utc + offset(D)`, suggests one occasion inside one window, suggests neither inside two, keeps the day with a null occasion outside all, and never writes an unconfirmed occasion. |
| CO | The import scope default is stated, and §6.8.0 no longer reads as one rule. | §6.8.0 said an imported photograph takes the scope of the row it joins. That sentence now covers the manual route alone, and a new paragraph names the library scan as the second route. An item from the scan takes the traveler's own scope and stays private until a deliberate act shares it, per D29. D11 gives the reason: a photograph that reaches four people cannot be unseen. The correlated day names the date and the event and never the scope, so I6 holds on import. §6.8.11 also fixes where screening sits: after the index row exists, before any promotion or share is admitted, and never before or during the import, because the review tray shows the traveler items already on the traveler's own phone. |
| CP | §7 gains gap C45 at High severity. | Step B's end boundary reads the offset of the day after day D, so the last trip day needs an offset from a row that follows the trip. `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` then froze seventeen entries and stopped at `2026-10-12`, and `escapeShipTimeOffsetMin` throws on any date the table does not hold. **Row DB closes this gap.** C13 already covered the schema half, `required: false` on `ship_time_offset_min`, and it does not reach this. C13 gains a pointer to C45 so neither row reads as the whole dependency. The failure is silent rather than wrong, because step B fails closed: every item from the disembarkation day would take no day and wait for the traveler. |

### What the Android source verification of 2026-08-15 changed

BLUE verified §6.8.12 step A against the Android source, in
`ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java`. One rung was ranked wrongly. The
rows below record what **changed**. Row CN describes the rule before the verification and stays as
written, because a change log records what happened. Rows CQ to CV use the next free letters after
CP.

| # | Change | What it altered here |
|---|---|---|
| CQ | Step A's third rung is not an independent source. | `DATE_TAKEN` is milliseconds from the epoch, in UTC, and zone-independent. Android derives its offset from `OffsetTimeOriginal` first, then from GPS time, then from the file modification time rounded to 15 minutes and refused past 24 hours, then it writes null. Orders 1 and 2 already consume the first two cases, so a `DATE_TAKEN` that answers at order 3 carries an offset derived from the file modification time. §6.8.12 drops the row's **medium** confidence to **low**, states that the rung is order 4 refined, and requires `offset_source = mtime_derived` on the index row. It also records that the value is re-derivable, because a re-scan after a file touch can move the answer. |
| CR | The exact path is stated as the narrow case it is. | §6.8.12 now says which items resolve exactly: a photograph whose camera writes `OffsetTimeOriginal`, and a photograph that carries GPS timestamps. Orders 3 and 4 both rest on the file modification time, so both produce an estimate. The statement sits where the rule is defined, because it sets the expectation for the whole feature: most items carry an estimate, and no later step may paint an estimate as a measurement. |
| CS | The correlation rule gains the invariant-day test. | §6.8.12 step B runs it between the instant resolution and the fail-closed. An estimate carries a set of candidate offsets. The rule maps the reading under every candidate and reads each result through the day interval. When every candidate lands on one trip day, the application publishes that day as a fact and leaves the ship-clock hour blank. When the candidates split, it publishes nothing and waits for the traveler. **It never interpolates the hour.** The reason is stated: a midday photograph collapses this way and a photograph near midnight does not, so the test settles what it can settle and guesses on nothing. Step lettering is unchanged, so every citation of steps A, B, and C still resolves. |
| CT | The itinerary's two roles are separated on the record. | Kelby asked whether the itinerary could decide the zone. §6.8.12 answers both halves. It never adjusts a phone's displayed time: it knows when the **ship** advances its clock and says nothing about when a **phone** changes its zone, and at sea with the radio off a phone's zone does not change at all. Using it that way would write an assumption where a measurement belongs, which is gap C13's mistake. It does corroborate a **measured** clock jump: the reference trip advances the ship clock by exactly 60 minutes on six scheduled nights, per the constant `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`, so a measured 60-minute jump on a scheduled night is explained and the same jump on an unscheduled night is not. It never narrows a value inside a gap. |
| CU | Gap C45's consequence is larger, and its severity is re-checked. | §6.8.12 and §7 now state that a missing `offset(D+1)` refuses **every** instant on `2026-10-12`, not the last hours alone, because the interval needs both ends. **No rung of step A rescues it**, because the failure sits in step B, where a high-confidence EXIF instant fails exactly as an estimate does. That is the whole of disembarkation day, which is the day of the last photographs of the trip. **BLUE re-checked the severity against that consequence and kept the row at High.** Step B fails closed, so nothing is lost and the traveler keeps a manual choice, and the two closing changes are known and small. Critical in this register means a broken security invariant, an unrecoverable loss, or an unmeasured risk against a fixed date, and this row is none of the three. The row now carries that reasoning, so no later reader re-opens the ranking without new evidence. |
| CV | One platform dependency is recorded against the elapsed-time rungs. | §6.8.12 states that an elapsed-time rung needs a counter which keeps counting while the device sleeps. Android gives `SystemClock.elapsedRealtime()`. The Windows equivalent is unverified in this client today, so **every elapsed-time rung stays disabled on Windows until a test verifies such a counter.** The reason is the size of the error: a counter that stops during sleep loses the whole night, so the client reads every night as an eight-hour jump and writes a clock correction that never happened. **Row CW later narrowed this constraint to the three rungs it governs.** |
| CW | The rule points at the ladder that implements it, and the platform constraint narrows to three rungs. | Design brief 15 K39 section 3 now holds a seven-rung ladder, R0 to R6. §6.8.12 names it and states the division: the architecture states the rule, and `D:\projects\tripplanner\docs\design-brief-15-capture.md` states the ladder, so a later reader knows which document to edit. R3 is the invariant-day test row CS added. Row CV's constraint read as though it covered every rung. It governs **R1, R2, and R5 alone**, because those three read elapsed time across a device sleep. R0, R3, R4, and R6 read none, so all four stay live on Windows. The three stay disabled there until the brief 15 check W4 verifies a counter that keeps counting through sleep. |

### What the plan-executability pass of 2026-08-15 changed

A readiness check found that §8 was not executable as written. Four holes blocked it. Three further
changes arrived while the pass ran: the session that closed gap C45 in code, the session that
struck design brief 15's PR 0, and a review that found Phase P's own pass condition needed a phone
in wave 1. The rows below record what **changed**. They use the next free letters after CW. Rows
CX and DB point forward to the rows that later narrowed them, because a change log records what
happened rather than only where it landed.

| # | Change | What it altered here |
|---|---|---|
| CX | Phase P owns the Android package proof, and it now holds every value that proof needs. | §8 Phase P and design brief 15 PR 0 both built the Android package, wrote the same five files, and disagreed on the pass line. Phase P is wave 1 and the brief is wave 11, so a wave-11 brief owned a wave-1 job. §8 Phase P now states that it is the authority and that the brief adds nothing. It gains the values it lacked: package name `com.kelbyvp.tripplanner`, minimum SDK 33, target SDK 35, one ABI, and a table of all eight permissions the manifest declares now, so no later phase edits the manifest. The five media and capture permissions are named there, including `READ_MEDIA_VISUAL_USER_SELECTED`, which API 33 ignores and API 34 honors. The pass line's unit is settled as **bytes**, never megabytes, because a rounded megabyte hides a regression of hundreds of kilobytes. The pass condition names its target: a physical `arm64-v8a` phone chosen by `TP_ANDROID_SERIAL`, with the AVD `tp_api35_x86_64` as a fallback that prints `PARTIAL` and exits nonzero. **Row DD later split that pass condition into two stages**, so the device target belongs to stage 2 alone. New step P.5 adds the client-gate exemption: `verify-ui.ps1:425-437` fails closed on any file under `client\src` that no ctest binary loads and exempts `main.cpp` alone, so the device-only probe would break the gate on the first pull request. |
| CY | The face runtime is ruled, and the claim that the project already ships one is corrected. | No document named where ONNX Runtime comes from, and `D:\projects\tripplanner\client\assets\models\` does not exist. §6.6 and §8 Phase P now carry the same table. The runtime is Microsoft's ONNX Runtime, MIT: Android takes `com.microsoft.onnxruntime:onnxruntime-android:1.20.1` from Maven Central, and Windows takes the `onnxruntime-win-x64-1.20.1` release asset. The version is pinned in one CMake variable and printed in the pass line, so a drift shows in a line rather than in a crash on a phone. The models are YuNet and SFace from the OpenCV Zoo, Apache 2.0, and OCEC for eye state, MIT. All live under `D:\projects\tripplanner\client\assets\models\`, and every one is named in `D:\projects\tripplanner\client\CMakeLists.txt`, because `verify-ui.ps1:225-231` fails on any asset the CMake file does not name. Each licence is stated, because the application is distributed to four people and a copyleft runtime would bind Kelby to publish; none of the three is copyleft. New step P.0 lands the directory before the probe of step P.4 needs it. **Row DG later corrected YuNet's licence to MIT**, read from the model directory's own licence file. |
| CZ | Wave 11's rule is stated, and the features that had a brief and no step are scheduled. | §8 scheduled `media-capture`, `speech`, `local-ai`, and video, and nothing for the import path, the library scan, face enrolment and matching, or the day shortlist. Wave 11 read as one row. §8 now states the rule where wave 11 is defined: wave 11 executes each brief's pull-request plan verbatim, in the order that brief gives, and a brief's plan is the authoritative step list for its own screens. §8 copies no plan, because a copy ages the moment its brief changes. The counts are named so a reader can tell whether a brief's plan is complete: design brief 15 carries eleven pull requests, PR 0 to PR 10, and design brief 18 carries seven, PR 1 to PR 7. Brief 15's PR 0 is the one exception, under row CX. One sentence names what wave 11 delivers: the import path, the device library scan, face enrolment and matching, the day shortlist, and the review tray. |
| DA | Phase P exits on neither gate, and that is recorded as deliberate. | §11 defines every other exit by `D:\projects\tripplanner\tools\verify.ps1` or `D:\projects\tripplanner\client\tools\verify-ui.ps1`. Phase P exits on the pass line of `D:\projects\tripplanner\client\tools\build-android.ps1`, and no gate calls that script. §8 Phase P and §11 both say so now, and both give the reason: the pass condition installs a package on a phone and boots it, so a gate that called it would put a device attach in front of every pull request. Step P.5 keeps the client gate green through the phase. §11 gains conditions P5 and P6 for the models and the exemption, and P4 gains the byte unit, the device model, and the resolved runtime version. |
| DB | Gap C45 is closed, and seven rotted line citations are repaired. | `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` now carries the row `"2026-10-13": 120`, with a comment naming the rule that needs it. Two tests in `D:\projects\tripplanner\tests\timeline\ship_time_offset.test.js` pin it, and the second builds the day-after date arithmetically from `ESCAPE_END`. The server gate passes at 1103 assertions, up from 1101. §7 moves C45 from High to Resolved. §6.8.11 and §6.8.12 now read the disembarkation-day consequence as history rather than as a live risk, and they keep it, because it shows how the rule bites and warns the next trip. C13 stays open and keeps the schema half. Seven citations named a line range in that file, carrying nine spans between them, and every one had rotted as the file grew: §6.8.12 twice at `:65-83`, §7 C13 at `:125`, `:90-97`, and `:65-83`, Appendix A at `:65-80`, Appendix C at `:115-126`, and change-log rows CP and CT at `:65-83`. Each now cites the constant `ESCAPE_SHIP_TIME_OFFSET_MIN` or the function by name. The constant sits at lines 69 to 94 as of 2026-08-15, and that number is written once, in Appendix A, beside the reason it is written at all. **Prefer the named constant to a line range wherever the sentence allows it.** A line span rots whenever the file grows; a name does not. |
| DC | Design brief 15 struck its PR 0, and the four facts it carried land here. | The brief now points at §8 Phase P and describes no Android package work of its own, per row CX. Four facts PR 0 held and Phase P did not are added. **One**: step P.2 names the anchor, the `if(WIN32)` block at `D:\projects\tripplanner\client\CMakeLists.txt:104`, so a builder does not hunt for it. **Two**: the model paths are written in full, `D:\projects\tripplanner\client\assets\models\yunet.onnx` and `...\sface.onnx`, and Phase P states that neither the directory nor either file exists today, so step P.0 creates all three. **Three**: the probe reads one bundled test image, and Phase P states the reason. A load says the `.so` resolved; a detection count and an embedding dimension say the runtime, the models, and the ABI agree on the device. **Four**: the toolchain is installed, so the gap is configuration rather than tooling, and that is why this phase is small. **The ownership split reads the same from both sides.** Phase P **ships** the two models; design brief 15 PR 6 **consumes** them and annotates them so. Neither document claims to create the same artifact. **Row DE later corrected the count**: Phase P ships three models and the test image, and brief 15 PR 9 consumes `ocec.onnx`. |
| DD | Phase P's pass condition splits into two stages, so wave 1 no longer waits for a phone. | Row CX left the pass condition booting a device, and a Windows x86_64 host cannot boot an `arm64-v8a` image. Phase P is the first job anybody does, so as written nobody could finish it without Kelby at the machine with a cable. **Most of what the probe proves needs no hardware.** §8 Phase P now runs two stages. **Stage 1 attaches no device and is the phase's gating exit.** It configures, builds, packages, then opens the package as an archive and asserts four facts about the file: the package exists and its size is reported in bytes; it holds the ONNX Runtime native library for `arm64-v8a`; it holds all three model assets at their declared paths; and the manifest declares the eight permissions, the package name, the minimum SDK, and the target SDK. Wave 2 starts when stage 1 passes. **Stage 2 attaches a phone** and confirms the runtime runs on hardware: the runtime loads, the detector finds a face in the bundled test image, and the recognizer returns a 128-value result. Stage 1 cannot prove any of that, because a library in an archive is not a library that resolved its symbols. **Stage 2 does not block wave 2 and it is not left floating**: it gates design brief 15 PR 6, global enrolment and matching, in wave 11, and no face work ships before it. §11 splits its conditions the same way, P1 to P6 for stage 1 and P7 for stage 2. **The owner-decision claim is corrected rather than dropped.** Phase P still needs no ruling. It does need one physical act, so §8 gains a table of physical prerequisites beside the owner-decision table, holding **PP1**: Kelby attaches an `arm64-v8a` phone on API 33 or later and gives its `adb` serial as `TP_ANDROID_SERIAL`. A decision is a ruling work waits on; a physical prerequisite is a hand on a cable. PP1 is named in wave 1 and binds in wave 11, so a reader sees it ten waves early rather than at a pass line. The emulator note stays and gains a sentence: a `PARTIAL` line is the expected result on this host, not a broken toolchain, so a reader attaches a phone rather than debugging the build. |

### What the first-pull-request pass of 2026-08-16 changed

A Grok session read this document, `D:\projects\tripplanner\docs\handoff-grok-build.md`, and
`D:\projects\tripplanner\docs\design-brief-15-capture.md` to open the first pull request, Phase P
step P.0. It found four clashes and routed all four to the reviewer, which is what section 5 of the
handoff requires. All four were defects in the documents rather than judgment calls. The reviewer
ruled all four and the rows below record what **changed**. They use the next free letters after DD.
Rows CY and DC describe the state before these rulings and stay as written, because a change log
records what happened.

| # | Change | What it altered here |
|---|---|---|
| DE | The model count was stale in five places, and it is now three everywhere. | The count is left over from the design before decision K41 adopted the OCEC eye-state model. §8 Phase P said step P.0 "creates the directory and both files"; it now creates the directory, the three models, and the bundled test image. Four more places are corrected: §6.6 and §8 Phase P each open by naming the detector-recognizer pair that D21 rules and then state that three models ship; §8 step P.4 loads all three rather than two, with YuNet and SFace producing the detection count and the dimension and OCEC only proving it loads; §10's Android risk row says "all three models" in place of "the two face models"; and §12 D21 says step P.4 proves all three load. The stage-1 assertion table, the `models 3/3` pass line, and §11 conditions P4 and P5 already read three and are unchanged. **The split with design brief 15 is restated per model**: PR 6 consumes `yunet.onnx` and `sface.onnx`, PR 9 consumes `ocec.onnx`, and Phase P ships all three. |
| DF | Step P.0's Then-cell omitted the ONNX Runtime, and the runtime's storage rule was never written down. | This document and the handoff both assigned three things to P.0 — fetch the Windows archive, record its `sha256`, and pin version 1.20.1 — while P.0's own Then-cell listed only the directory, the models, the test image, the licence files, and the CMake names. A builder had to infer the rest. P.0 now names the runtime in both cells, and §6.6 and §8 Phase P both state the rule plainly: **the runtime archive never enters the repository.** `D:\projects\tripplanner\client\CMakeLists.txt` pins the version and records the `sha256`, and the build fetches the archive and verifies that hash before it uses one byte. **The fetch caches, so a rebuild needs no network.** Android takes the same package through gradle by the same pattern: gradle resolves the pinned coordinate, verifies it, and caches it. §11 condition P5 carries the same two facts. |
| DG | YuNet's licence was wrong, and the rule that prevents the error is now written where the licences are. | Both runtime tables recorded YuNet as Apache 2.0. That is the OpenCV Zoo **repository's** licence. The model directory `models/face_detection_yunet/` carries its own MIT licence file, copyright Shiqi Yu, so **YuNet is MIT**. Both tables are corrected. The other two models were checked the same way and both hold: `models/face_recognition_sface/LICENSE` is Apache 2.0, so SFace stays Apache 2.0 by its own file rather than by inheritance, and the OCEC repository's own licence file is MIT. The general rule now sits in §6.6 and in §8 Phase P, beside the tables: **a licence travels with the artifact, not with the repository it was found in.** Read the artifact's own file every time. **Step P.0 stores each artifact's own upstream licence text** beside the artifact, which is what the four `LICENSE` files are. Every sentence arguing that no licence here is copyleft still holds, because MIT and Apache 2.0 both ask for attribution alone. |
| DH | §11 condition P5 omitted the bundled test image, and it now carries the reason as well. | §8 step P.0 and the handoff both require the CMake file to name the test image. P5 named only the model files, so a builder reading §11 alone would ship an unnamed image. P5 now requires the three models, the test image, and the four `LICENSE` files, and it requires the CMake file to name every model and the image. **The reason sits in the same place, because it is not obvious**: `D:\projects\tripplanner\client\tools\verify-ui.ps1:225-231` walks `client\assets\` and fails on any file the CMake file does not name, so an unnamed image breaks the client gate on the first pull request of the phase. `verify-ui.ps1:226` skips any name holding `LICENSE`, so the four licence files need no row. §8 Phase P states the same requirement where the probe's test image is introduced. |
| DI | Four Phase P leftovers close, and the fetch cache is recorded. | Claude ruled on 2026-08-15 that Grok's four readings were correct and that the defects sat in these documents. **One:** the P.0 Then-cell now names the ORT fetch, the CMake pin `1.20.1`, the recorded Windows zip `sha256`, the rule that the zip does not enter the tree, and the fetch cache at `%LOCALAPPDATA%\TripPlanner\ort-cache`. **Two:** every live ship sentence names three models. "Both files" is gone. D21's embedding reason stays YuNet plus SFace. **Three:** §11 P5 now requires a CMake name for `probe_face.jpg`. **Four:** YuNet's licence column is MIT. A licence travels with the artifact, not with the repository it was found in. The P.1 Then-cell and both Android runtime rows now name `com.microsoft.onnxruntime:onnxruntime-android` and `tpOnnxRuntimeVersion`. They do not name `1.20.1`. Both OCEC rows now name `ocec_p.onnx`, 112 KB, F1 0.9924, and the rejected variants. Row CY's "Apache 2.0" for YuNet and row DC's "two models" are superseded by this row. The docs PR that lands DI is not step P.0 and adds no model. |
| DJ | The one CMake pin moves from 1.20.1 to 1.21.0. | Kelby ruled on 2026-08-16 that the pin moves to 1.21.0 because Maven Central has no `onnxruntime-android:1.20.1`. GitHub has no `onnxruntime-android-1.20.1.aar`. Both channels publish 1.21.0. One pin. D21 requires one runtime and one embedding space. A version change re-runs Phase P proofs. This pull request is not P.4. |
| DK | P.1 repair removes `<uses-sdk>` from the Android manifest. | Kelby did not need a new pin ruling. AGP 9.0.0 rejects the tag. The Qt 6.11.1 template has no `<uses-sdk`. Min SDK 33 and target SDK 35 live in CMake as `QT_ANDROID_MIN_SDK_VERSION` and `QT_ANDROID_TARGET_SDK_VERSION`. |
| DL | C13 closes. Presence, not schema required. | PocketBase number required bans Azores `0`. The Escape table stores `0` for two dates. Step 1.16 refuses a missing key on the body and on push `changed`. Table 1.A and the Then-cell match. No migration. |
| DM | C11 closes. Scoped T5 reference read. | `GET /api/tp/reference` authenticates as `users`. Tokens come from the itinerary allow-list. The response is `places` and `facts`. T5 rules stay null. No migration. |
| DN | C28 closes. Source license fields and the store-time attribution check. | Six fields land as `002` extraFields plus `023` `addIfMissing`. Schema-require `license`, `terms_url`, and `fetched_on`. Bools and `attribution` stay optional. `license_lib.js` is pure. `AFTER_WRITE.sources` and `AFTER_WRITE.facts` run on T5 because denorm runs AFTER_WRITE on an unscoped collection. A fact may not cite a source that requires a line and carries none. A cited-source update may not clear that line. Cited sources join `GET /api/tp/reference` as `{ id, name, url, attribution, class }`. Wikivoyage is CC BY-SA (`product-spec.md:645`). |
| DO | S28 and S14 close as schema. | Four T5 collections land as `002` `define()` plus `024` skip-if-exists. `facts.source` is `maxSelect: 20`. Fold columns sit on `facts`. Extract fields plus `status` sit on `claims`. Attribution walks every cited id. `GET /api/tp/reference` emits `facts.source` as an id array. The four new collections stay off that payload. |
| DP | S12 closes. Per-trip packing item state. | `025_packing_item_states.js` adds `packing_item_states` at T1, grain `(packing_plan, item)`. `items.state` is copied onto matching plans and dropped. Check-off writes the child collection. It never PATCHes `packing_plans`. Step 3.6 syncs `packing_item_states.state`. |
| DQ | S3 closes. `scope_lib.js` splits into membership I/O and dispatch. | Step 1.21 deletes `scope_lib.js`. `access_membership_lib.js` holds membership I/O. `dispatch_lib.js` holds `AFTER_WRITE_IMPL` and parent-scope copy. Nested one-line re-exports sit under `access/` and `dispatch/`. Then-cell 1.22 is the C24 lock-and-close. |
| DR | C24 closes. Phrase grep locked. Persist stays. | Step 1.22 extends the 1.1 grep to `sync_push_lib.js` and `register_lib.js`. No engine edit. Live persist: `reminders_deliver.pb.js:56`, `reminders_eval.pb.js:132,169,187,191`. K10 keeps every `app.save` / `app.delete` / `set("scope")`. §11 item 3 stays out. |

Grok is right on all four, and it used the stop condition correctly rather than guessing. Here is the ruling — paste it back.

1. ORT fetch in P.0 — approved as Grok reads it. The runtime table wins. Pin 1.20.1 and record the sha256 in CMakeLists.txt; the zip does not enter the tree. Vendoring a runtime binary into git is the wrong shape, and the TDD's P.0 Then-cell is simply incomplete. One addition: make the fetch cache, so a rebuild does not need the network. The Android side takes the AAR through gradle by the same pattern.

2. Three models — approved. "Both files" is a leftover from when there were two. OCEC arrived later and D21 names all three. Ship three.

3. CMake names the test image — approved, and it is not optional. client/tools/verify-ui.ps1:225-231 fails on any file under client/assets/ that CMakeLists.txt does not name. An unnamed image breaks the client gate on the first pull request. §11 P5 is the stale one.

4. YuNet licence is MIT — approved, and Grok is more right than my document. The repository-level licence for the zoo is Apache 2.0, but the model directory carries its own MIT file. Store the upstream text per model rather than the repository's. That is the correct rule generally: a licence travels with the artifact, not with the repository it was found in.

All four are defects in my documents, not in Grok's reading. Fixing them so the next reader does not re-derive the same four.

---

## Appendix adjudication, 2026-08-15

**Three adversarial reviews follow. Every finding in all three is adjudicated here.** Read this
table first. The appendices below are left as their reviewers wrote them, including the Phase 5
step numbers they quote, because an appendix records what a reviewer read. Row BR of the change
log carries the renumber map.

**Verdicts.** *Correct* means the finding held and the plan changed. *Partly* means part of the
finding held. *Wrong* means the finding did not hold. *Duplicate* means an earlier finding in
another appendix already carried it. *Void* means the finding rests on a premise the owner later
rejected, so the finding has no subject to be right or wrong about.

**Every schedule finding below is void in its estimate half.** All three reviewers read a §8 that
priced each phase in working days, and each reviewer then argued from a day total. Kelby rejected
the person-day model on 2026-08-15, per decision D24: agents execute the plan, so a person-day
measures nothing. Where a schedule finding also proposed a scope cut, that half was already
refused under decision D5, which leaves the schedule with Kelby, and decision D15, which defers
nothing past the sailing. The appendix text stays as written, because an appendix records what a
reviewer read.

**Counts.** Cursor: 9 correct, 7 partly, 3 wrong, 1 void. Grok: 11 correct, 1 partly, 1 wrong.
Claude: 21 correct, 6 partly, 5 duplicates, 4 wrong, 1 void.

### Appendix A, Cursor / Grok 4.6 High

| Finding | Verdict | Where it landed |
|---|---|---|
| A.2.1 supersession | Partly | The governance point holds and is Kelby's, not this document's. The Brief 06 fixture rule stays until Phase 3 step 3.6 lands. |
| A.2.2 D2 against §17.3 | Partly | D15 settles it the other way: nothing defers past the sailing, so §17.3's deferral no longer binds. |
| A.2.3 the order drops the phases that matter at sea | **Correct** | §8's order of work now lists thirteen items, including Phase 4 and Phase 5. |
| A.2.4 I1 false in the target | Partly | §4 is another session's range. The T5 exception is real; the T4 half restates A.2.4 and R23. |
| A.2.5 the kernel does not cover delete | **Correct** | §11 item 3 now asserts `app.delete(` as well as `app.save(`. |
| A.2.6 contract §5 forbids the Phase 1 collections | **Correct** | §8 step 1.13 amends the contract in the same change as migration `012` and asserts the two agree. |
| A.2.7 C13's evidence is stale | Partly | §7 drops C13 to Medium and keeps the `required:false` half. The Critical ranking was wrong; the field defect is real. |
| A.2.8 step 4.3 will delete working tools | **Correct** | Phase 4 guard G3 replaces it. The four exporters stay and gain `--scope` at step 2.6. |
| A.2.9 done item 20 reopens D10 | **Wrong** | Item 20 named HMAC as a shared layer, which is a wording defect, not a reopening of D10. Item 30 now states the four layers and keeps the Health Tracker's HMAC as that application's own control. |
| A.2.10 counting errors | **Correct** | The coverage count is now measured from the tree at step 0.9, and §7 states twenty-three files. |
| A.3 the estimates are not believable | **Void** | The finding rests on a person-day model that Kelby rejected on 2026-08-15, per decision D24. Agents execute the plan, so a person-day measures nothing and no estimate in that unit can be believable or unbelievable. §8 now measures the plan in dependency waves, verification cycles, owner decisions, and rework risk. The row is kept because an appendix records what a reviewer read. |
| A.3 the suggested sailing cut | **Wrong** | Kelby ruled that the schedule is his (D5) and that nothing defers past the sailing (D15). A cut list loses to both. The cut was proposed to fit a six-week person-day total, and D24 voids that total as well. |
| A.4 skinny Phase 1 | **Correct** | The synced set is named at step 1.A.1, and `rev` and `contested_fields` no longer land on T5, `users`, or `scopes`. The rest of the wave stays, because a second wave costs a second window. |
| A.5 I3 is overstated | Partly | §4 is another session's range. The plan does not force one channel class onto memories; Phase 4 keeps capture on its own ledger. |
| A.6 I2 and I6 over-claimed | Partly | The I6 split is right: §7 now carries C17a and C17b. The I2 half restates the Brief 06 question of A.2.1. |
| A.6 `backup_targets` is an adversary control | **Wrong** | It prevents Scope B's backup landing in another traveler's destination. That is an accident, so D11 keeps it. Step 1.11 builds it. |
| A.7 sync is a fork, and the merge has no route | **Correct** | `POST /api/tp/sync/push` is now step 1.14. The three engine changes stay named at step 5.3. |
| A.8 priority hypocrisy | **Correct** | Phase 4 gains seven positive steps and six exit conditions. Capture no longer sits behind a fence. The duration it also gained is withdrawn under D24. |
| A.9 D11 is not applied consistently | Partly | The C37 half is right: D23 records it as a handoff with an owner. The C38 half is wrong: a payload hash prevents a corrupt download reaching an installer with no user present, which is an accident, so §7 keeps C38. |
| A.10 UI refactors are not planes | **Correct** | Phase 3 steps 3.7 to 3.10 keep the work and §11 items 19 to 21 measure it. `canEditChecklist` is an editors affordance. |

### Appendix A, Grok 4.6 High

| Finding | Verdict | Where it landed |
|---|---|---|
| Issue 1, T6 breaks I1 after a revoke | **Correct** | Table 1.A's T6 row and step 1.10 now require current scope membership as well as participant status. |
| Issue 2, §5 and the register describe a prior tree | Partly | C2, C4, and C5 move to Resolved and Phase 0 is re-derived. The C13 half is separate: §7 drops it to Medium rather than resolving it. |
| Issue 3, the merge has no server surface | **Correct** | `POST /api/tp/sync/push`, step 1.14. |
| Issue 4, step 4.3 forbids exporters I6 needs | **Correct** | Phase 4 guard G3, plus step 2.6. |
| Issue 5, Plane 4 reopens full sync | **Correct** | Step 3.6 authenticates as the device owner token and supersedes Brief 06b K1 explicitly. |
| Issue 6, I1 does not name the T5 exception | **Correct** | §4 is another session's range; the plan names the T5 exclusion at step 1.A.1. |
| Issue 7, I6 default-never blocks the fact download | **Correct** | Step 2.6 classifies `places`, `facts`, and `sources` as `shareable` through the contract §7.2 route. |
| Issue 8, 1.2 and table 1.A disagree | **Correct** | Step 1.A.1 names the synced set and step 1.2 tests it. |
| Issue 9, Phase A blocks hook-only fixes | **Correct** | Phase A is stated at two depths. Depth 1 gates Phase 0. |
| Issue 10, `join_codes` is missing from the wave | **Wrong** | `join_codes` was never built, and decision D13 replaces it with `invites` plus a username. The row is removed rather than added. |
| Issue 11, try-on machine binding is an adversary control | **Correct** | §6.3 is another session's range. The control is not a phase step here. |
| Issue 12, I3 forbids collection code Phase 1 writes | **Correct** | §4 is another session's range. The plan states that a new collection needs a `define()` row and a rule template. |
| Issue 13, C14 says eight and lists ten | **Correct** | Step 0.9 measures the count from the tree. §7 now states twenty-three. |

### Appendix C, Claude Opus 5

| Finding | Verdict | Where it landed |
|---|---|---|
| R1 the plan does not fit the runway | **Void** | The finding computes a person-day total against a calendar runway. Kelby rejected the person-day model on 2026-08-15, per D24, so the estimate half has no subject. The cut-list half was already refused under D5 and D15. §8 states its shape in waves, verification cycles, owner decisions, and rework risk instead. |
| R2 pre-download and port plans appear in no phase | **Correct** | Step 2.6 classifies the fact collections for the dock pre-download. Port plans ride Phase G's `place_kinds` pack. |
| R3 Phase 4 holds no work | **Correct** | Seven steps and six exit conditions. The six-day duration it also gained is withdrawn under D24. |
| R4 C13 closes nowhere | Partly | §7 drops C13 to Medium, so the Critical claim was overstated. §7 carries the remaining `required:false` half at Medium. |
| R5 Phases 3 and 4 have no done | **Correct** | §11 items 14 to 21, and P4.1 to P4.6. |
| R6 the client data layer has no write path | **Correct** | Step 1.14 names the route, and step 3.6 asserts a replayed offline write. |
| R7 C17 has a done condition and no step | **Correct** | Step 1.11 builds `backup_targets`; step 2.6 builds `EXPORT_OF`. |
| R8 §5's inventory is stale | **Correct** | Phase 0 is re-derived. C2, C4, and C5 are Resolved. |
| R9 Phase 3 depends on an unscheduled task | **Correct** | §11 item 22 names D3 as another session's work that gates Phase 5. |
| R10 Phase A cannot pass its own exit before Phase 1 | **Correct** | Two depths, and §11 splits the A conditions. |
| R11 the rollback discards live data | **Correct** | The at-sea risk row states the loss window and brackets the restore decision. |
| R12 §10 holds acknowledgements dressed as mitigations | **Correct** | The run-up row is rewritten, and three of its five missing risks are added. |
| R13 three "Still open" items block phases | **Correct** | All three are ruled, and the list is deleted. |
| R14 two done conditions cannot be executed | **Correct** | §11 items 3 and 9. |
| R15 Phase 0 excludes its own exit condition | **Correct** | Steps 0.10 and 0.11 make the coverage climb a step of its own. The re-estimate it also asked for is withdrawn under D24; §8 records instead that step 0.11 carries this phase's expensive verification cycle. |
| R16 Plane 1's job cannot be done where it lives | Partly | §6.1 is another session's range. The plan does not depend on the resolution. |
| R17 I3 is false for asset types | Duplicate | A.5 and Issue 12 carry it. |
| R18 try-on machine binding is an adversary control | Duplicate | Grok Issue 11 carries it. |
| R19 the merge never names the stored value | **Correct** | §6.9 is another session's range; step 1.14 makes the route the place that answers it. |
| R20 the CMake link assertion cannot be satisfied | **Correct** | §11 item 16 tests the direct link set and adds the runtime kill switch. |
| R21 the I6 chokepoint is server-side only | **Wrong** | The finding is sound in kind, and Phase P now proves the Android package, but the client-storage clause belongs to §6.8, which no plan step can add. It is not adjudicated here as a plan change. |
| R22 `release-channel` before `store` | **Correct** | `store` is step 5.1; `release-channel` is step 5.9. |
| R23 visibility is not scope membership for T4 and T5 | Duplicate | A.2.4 carries it. |
| R24 I5 does not define "loudly" | **Wrong** | The point is real and it belongs to §4 and §5, which are another session's range. No plan step turns on it. |
| R25 the descriptor cannot express facts assembly | **Correct** | Step 2.7 moves the subject key into the descriptor, and C40 records the defect. |
| R26 Plane 3b has no registration table | **Wrong** | Plane 3b has no phase step in this plan, so the finding has no plan consequence. §6.3b is another session's range. |
| R27 blanket `cascadeDelete` is an accident vector | **Correct** | Step 1.15 decides per relation and audits for orphans first. |
| R28 kernel rejections vanish into swallowed errors | **Correct** | Phase 0 closes C22 before Phase 1 registers the kernel, so the ordering dependency is satisfied by the phase order. |
| R29 first run and the empty store are unspecified | Partly | §11 item 17 asserts an offline read across four fixture days. The empty-state chip belongs to §6.4. |
| R30 screening rests on state the server never sees | **Wrong** | Phase 4 ships no promotion, so the admission check has nothing to gate. It reopens when promotion ships, and Phase 4 guard G2 keeps `memories` at T4 until then. |
| R31 the concurrency of `snapshot()` is unstated | Duplicate | §6.4 is another session's range; R29 carries the same seam. |
| R32 several done conditions are judgment | **Correct** | A4, and items 2, 3, 9, 24, and 28 all name an assertion now. |
| R33 items 19 and 20 require the withdrawn layer | **Correct** | Items 29 and 30, against D10's four layers. |
| R34 two Phase 4 assertions are not falsifiable | **Correct** | Guards G1, G2, and G3 replace them. |
| R35 "`scopes` holds nothing else" is false | Duplicate | §7 is another session's range; C27 already carries the substantive half. |
| R36 I2 says "phone" | **Correct** | §4 is another session's range. The plan says device throughout. |
| R37 three small contradictions | **Correct** | The parallel-extraction rule now names the JavaScript exemption, and `published_media` is stated as schema that lands unused. |

### Four findings rejected on principle

Three of these misapply decision D11. D11 removes controls that defend against an attacker who
already holds a machine Kelby owns. It does not remove controls that prevent an accident.

1. **Drop gap C38** (Cursor A.9). A payload hash catches a truncated or corrupt download before
   an installer runs it, with no user present. That failure needs no attacker. §7 keeps C38.
2. **`backup_targets` is an adversary control** (Cursor A.6). It prevents Scope B's backup
   landing in another traveler's destination. A person cannot unsee a private row. Step 1.11
   builds it.
3. **Done item 20 reopens D10** (Cursor A.2.9). Item 20's wording named HMAC as a shared layer.
   That is a stale sentence, not a reopened decision. Item 30 states the four layers and leaves
   the Health Tracker's HMAC as that application's own control.

The fourth is rejected on a different ground.

4. **The sailing cut list** (Cursor A.3). Kelby owns the schedule (D5) and ruled that nothing
   defers past the sailing (D15). A reviewer's cut list loses to both. The arithmetic behind the
   cut is void as well: it totals person-days, and D24 rejects that unit.

---

## Appendix A. Adversarial review (Cursor / Grok 4.6 High)

**Reviewer:** Cursor / Grok 4.6 High
**Date:** 2026-08-15
**Disambiguation:** This is the Cursor / Grok 4.6 High appendix. Later sessions also
appended reviews under nearby headings. Do not merge this block with those.
**Scope:** this document as it stood on this date, checked against `docs/product-spec.md`,
`docs/access-control-contract.md`, `docs/app-spec.md`, Brief 06, and the current tree.
This appendix does not change any decision. Another session should accept, reject, or
rewrite each finding.

**Verdict.** The diagnosis of the current tree is mostly right. The target is three
documents glued together: a production-safety plan for one PocketBase, a six-week sailing
cut, and a four-codebase shared-library program that the product spec already deferred past
departure. Until those are split, executing this TDD in order will spend the runway on the
wrong work.

### A.1 What holds

Keep these. They are load-bearing and the evidence still matches the tree.

1. Enforcement on `*Request` hooks is the I1 hole. `app.save()` skipping those hooks is
   real. Moving the kernel to `onRecordCreate` / `onRecordUpdate` is the right repair.
2. The coverage include list is an allowlist. `tools/verify.ps1:174-215` still omits the
   reminder, cash, entry, and timeline libraries. The gate's 99.64% is not a measurement of
   the production surface.
3. `tools/deliver-notices.mjs` fail-open plus exit 0 is a live ops defect. C15 and C21
   deserve to stay at the top of Phase 0.
4. Nested `QEventLoop` at `client/src/artwork/QNetworkArtworkTransport.cpp:42-44` is real.
   `Theme.qml:37` still keys layout on `Qt.platform.os === "android"`. `Qt6::Network` still
   links PRIVATE to `TripPlannerCore` at `client/CMakeLists.txt:98`.
5. CaptureIndex as a sanctioned interim store is the correct call against Brief 15 K3.
   Capture must not wait for SQLite.
6. Phase A is the right precondition. `serve` applying migrations with no backup is the one
   way this repo can destroy production `pb_data`.
7. D11 (accidents, not adversaries) is the right principle. Several later rows fail to
   apply it.
8. One enqueue engine plus descriptors for artwork and captions is the right I3 repair for
   that pair. Do not generalize it to capture, group positions, or memories.

### A.2 Blocking contradictions

Resolve these before anyone runs a phase.

#### A.2.1 This TDD supersedes things it claims not to

Header: "Supersedes: nothing." Body reverses two locked rules:

- Brief 06 A01 (2026-08-12): "no PocketBase client, no auth, no sync... Design fixture
  only." `CLAUDE.md` still repeats "design fixture, not sync. Syncing the trip from the
  server is a defect." Plane 4 plus Phase 3.6 make sync the architecture.
- product-spec §17.3: "the shared library extraction all move behind the departure date.
  None of them helps on 26 September." D2 says extract all six (now seven) now.

Either amend those documents in the same change that this TDD becomes binding, or this TDD
is a dissenting draft and must not govern `client/` yet. A TDD that governs five trees
while superseding nothing will be cited against the briefs it silently overrules.

#### A.2.2 D2 and §17.3 cannot both be true

Kelby can override the spec. This document never records that override as a spec amendment.
It also never offers the cut that §17.3 implies: Plane 1, Phase A, Phase 0, CaptureIndex,
TimeDomain, and a fixture repository seam before 2026-09-26; Plane 6 after Barcelona.

I2 (local database as source of truth) then has two honest forms:

- **Sailing cut:** last-good fixture plus CaptureIndex plus async asset transport. I2 is
  partially met. Say so.
- **Full I2:** SQLite plus sync. That is Brief 06b plus Phase 5, and it is blocked on D3.

Pretending both land in the same plan is how capture loses the runway again, which §9
already diagnosed.

#### A.2.3 The stated work order drops the two phases that matter at sea

§8 lists: A, 0, 3.1-3.4, brief 10, then 1/2/2b beside briefs 11-18.

Phase 4 (capture) is not in that list. Phase 5 (store, sync, media-capture) is not in that
list.

Later text says capture runs ahead of 3.5/3.6 and needs `TimeDomain` and
`IPlatformServices`. Phase 3 has no step for either. Phase 4 needs `media-capture` from
5.7. Step 5.7 is last in a "one library at a time" sequence that cannot start until D3
reports a coverage number, and D3 is "not scheduled here."

A plan whose ordered list omits capture, and whose capture path is blocked on unscheduled
work in `D:\Projects\Diet`, will not ship voice or photo capture.

#### A.2.4 I1 is already false in the target architecture

I1: "Every row belongs to exactly one scope. Visibility is scope membership."

Counterexamples this same document specifies:

- T5 `facts` / `sources` / `places` are unscoped. Contract §7.2 says enrichment is not
  scoped. product-spec §2.2 says "There is no unscoped data." The TDD takes both sides.
- T4 visibility is `created_by`, not membership. That is intentional for unpromoted media.
- T6 visibility is `participants` OR owners, and §6.9.4 says participants "is not scope
  membership."

I1 cannot be the security invariant and also admit T5, T4, and T6. Rewrite I1 as: every
*scoped* row belongs to exactly one scope; visibility is the template, not membership; T5
is the named exception and is never exported, never synced, and never served except through
a scope-filtered route. Until that rewrite, T6 is an I1 break, not an extension.

product-spec §2.4 also names `contributor` and `viewer`. Templates T1-T5 encode members,
editors, and owners only. Freezing the kernel in Phase 1.4 "never change" while two named
roles have no template is premature.

#### A.2.5 The kernel does not cover delete

§6.1 registers `onRecordCreate` and `onRecordUpdate` only. C24's `app.delete()` path is
named and then left outside the kernel. I1 "enforcement does not depend on the write path"
is not closed if delete is a write path with no model hook.

PocketBase model hooks may also fire during seeds and possibly during some migrate-time
saves. §10 mentions this and then gives no rule: disable the kernel during migrate, or make
it no-op when the record has no scope field, or require every seed to go through the
kernel. "Seeds run through the gate" is not a rule.

#### A.2.6 Access-control-contract §5 forbids the Phase 1 collections

"Any collection absent from this table must not ship." Phase 1 adds `published_media` and
`join_codes`. Plane 8 adds `backup_targets` and `album_exclusions`. T6 is a sixth template;
the contract has five. This TDD never schedules a contract amendment. A kernel "small
enough to test exhaustively and then never change" cannot be frozen in Phase 1.4 while T6
and three collections are still being invented.

#### A.2.7 C13's evidence is stale; it is still ranked Critical

C13 cites `tools/seed-escape-timeline.mjs:81` and `tests/fixtures/reference-trip.js:163` as
writers of literal `0`. On 2026-08-15:

- `seed-escape-timeline.mjs:81` is `"days"` in an `upsertByKey` call. Bodies come from
  `escapeDayBodies`.
- `reference-trip.js:163` is `tripId: trip.id`.
- `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` holds `ESCAPE_SHIP_TIME_OFFSET_MIN`
  from -240 to +120, at lines 69 to 94 as of 2026-08-15. The comment records Kelby's 2026-08-14
  override of brief 13 Q3. Cite the constant by name; the table grew when gap C45 closed, and the
  earlier citation of lines 65 to 80 rotted with that growth.
- `tests/timeline/ship_time_offset.test.js` already pins every day, the 360-minute
  advance, and both seed writers.

The remaining true claim is that `ship_time_offset_min` is still `required: false`. That is
Medium, not Critical, unless production `pb_data` still has zeros. The next session should
query production before keeping C13 at the top of the register. Ranking a fixed seed bug
Critical while C1 (the actual I1 hole) sits second trains the reader to distrust the
register.

#### A.2.8 Phase 4 step 4.3 will fail the current tree or delete working tools

"A test asserts no export tool exists in `tools/`." `tools/export-artwork-bundle.mjs` and
`tools/export-caption-bundle.mjs` exist today. DoD item 11 allows "no export tool, or every
export tool takes `--scope`." Step 4.3 takes only the first clause and would force deleting
the artwork pipeline's publish path to keep a media-safety gate green.

Rewrite 4.3: no path copies a `memories` row or a T3 private-pack row into another scope or
into a client bundle. Existing artwork and caption exporters stay, and they gain `--scope`
when I6 lands, not by vanishing.

#### A.2.9 Definition of done item 20 reopens D10

D10 dropped manifest signing. Item 20 still requires "Both integrity models pass:
HMAC-SHA256 and code signing." That is D8. Strike it or split: Health Tracker may keep
HMAC; the shared contract tests the four D10 layers only.

#### A.2.10 Arithmetic and counting errors in load-bearing prose

These are small and they undermine "BLUE verified every load-bearing claim personally":

- §6.5: "eight production libraries are absent" then names ten files. Step 0.6 says
  "fails for ten files."
- §5 I5: "broken in ten places" then tables 4 + 6, then adds three more write paths.
- Header "Today is 2026-08-14" while the document was last amended 2026-08-15 and treats
  "four days old" / 54 commits as if that date were still today.
- The §2 gate line (12/12, 33/33, 988/988) does not match `CLAUDE.md`'s recorded line. One
  of them is stale. Cite `tools/verify.ps1` output from a run, not a remembered string.

`days_artwork_lib.js`, `occasions_artwork_lib.js`, `scope_lib.js`, and most of `tools/*.mjs`
are also absent from `$coverageIncludes`. Generating the list from the tree (0.6) is right;
claiming the hole is "eight libraries" is not.

### A.3 The plan will not fit in six weeks, and the estimates hide that

Ship date 2026-09-26. From this review date that is six weeks.

| Claim | Why it is not believable |
|---|---|
| Phase 0 = 2 days | Step 0.6 turns the gate red at **84.34% line / 61.34% branch** and forbids lowering the floor. `reminders_eval_lib.js` is 33.58% and must be split before it can be covered. That is not a two-day bug-fix list. |
| Phase 1 = 5 days | Nine schema changes over 33 collections, T6, a join route, `published_media`, devices re-key, kernel move, hand-stamp deletion, migration replay, rehearsal on a restored copy, canary write, one quiet window. |
| Phase 5 = "one library at a time" after D3 | Seven extractions from two live apps. Diet's gate currently measures **no coverage**. Christmas has an unversioned schema. Sync must change Diet's apply / watermark / delete behavior and remain byte-identical for last-write-wins. |

D5 says Kelby owns the schedule. That does not make a 5-day Phase 1 true. Put calendar
estimates in a staffing note. Put "must land before 2026-09-26" on a cut list of ten items,
not on eight planes.

**Suggested sailing cut** (for Kelby, not for this reviewer to rule):

Must land: Phase A; Phase 0 fail-open repairs, not the full coverage climb; model-hook
kernel for scoped collections; `created`/`updated` if sync is in the cut, otherwise defer;
TimeDomain plus DeviceClock; CaptureIndex plus unscreened ledger; async asset transport;
`ITripRepository` plus FixtureRepository; LayoutService width axis; persistent frame
(already specified by Brief 06); C19 / C20 / C15 / C21.

Must not consume the runway: Plane 3b enrichment; quota engine; try-on descriptor;
`release-channel`; `packaging`; Christmas schema ladder; Stock Tracker OAuth rotation;
Plane 3 consolidation of occasions artwork (D4 already owns that slice); screening
classifiers; albums; backup exporter.

### A.4 Phase 1 is stuffing future product into an access wave

The justification for one wave is "a second wave costs a second quiet window." That is true
for columns every collection needs (`created`, `updated`). It is false for:

- `published_media` — Phase 4 forbids writing it; screening does not exist; contract §7.4
  is a later brief.
- `rev` and `contested_fields` on **all 33** collections — 1.2's test says every
  collection; §6.9.1 says every *synced* collection. T5 `places` / `facts` / `sources`
  should not grow conflict columns.
- `cascadeDelete` "landed with deletes disabled" — there is no later step that enables
  deletes. C6 is not closed; a flag exists.
- Template T6 and `notice_log.task` optional — only needed when pass 1 of conflicts ships,
  which is Phase 5.5, which is blocked on D3.

A skinny Phase 1: model hooks; `created`/`updated` on collections that will sync; retire
`1786677406_*`; devices re-key plus join route if Settings must work at sea. Everything
else waits for the brief that writes the first row.

### A.5 I3 is overstated and will produce the wrong abstraction

"A new subject type is never new code." The proposed `descriptor` includes `render()`,
`FilterFn`, `KeyFn`, `ProjectFn`. Those are code. The honest invariant is: shared mechanism
is not copied; genuine behavioral difference is named in one place.

`AssetChannel(descriptor)` for artwork and captions is plausible. Applying it to
`DayIdentityChannel`, `OccasionChannel`, `GroupChannel`, and `MemoriesChannel` is the
premature abstraction product-spec §16.5 warns about, pointed at the client. Memories is a
ledger with screening and tombstones. Group positions are live. Artwork is poll plus sha256
plus binary cache. One class with enough flags to cover those is a fourth copy of
`scope_lib.js`.

Nine briefs proposing nine channels is a smell. The cure is a small number of mechanisms
(trip repository, asset cache, capture ledger), not one class.

### A.6 I2 and I6 are over-claimed against today's client

**I2.** Brief 06 is fixture-only on purpose. The nested event loop is a real I2 violation
*inside the one allowed network exception* (Brief 06b artwork channel). Calling "no SQLite
yet" an I2 break is true against the product spec and false against the locked brief. Say
which document wins.

**I6 / C17.** Three paths are bundled:

1. Tools auth as `_superusers` — true, and the real leak for a private-pack export.
2. Export tools have no `scope` dimension — true for those files.
3. One flat `artwork_manifest.json` per build — correct for a single-trip fixture bundle.
   It becomes an I6 defect when one binary holds two scopes. That is not today.

C17 as one Critical row mixes a current superuser-export hole with a future multi-scope
client. Split it.

**Backup targets inside `pb_data`.** If the database is lost, the backup destinations are
lost with it. product-spec §14.6 wants per-scope destinations; they should live outside the
data directory (ops config on SERVER-2019), with the collection at most recording last-run
metadata. Storing `key_ref` next to the data it encrypts is also the adversary control D11
said not to build.

**Exporter "authenticates as a member of the scope."** A scheduled job on SERVER-2019 then
needs four traveler credentials, or four device tokens. That is an accident waiting to
happen (wrong credential, wrong destination). A member-auth exporter is not a design until
the credential store for the job is specified. Superuser plus `EXPORT_OF` plus a
post-condition assert (every row's scope equals `--scope`, else abort) is the accident
control; member-auth is extra.

### A.7 Sync is a fork, not an adoption

§6.9.9: "Viable. Conflict handling does not force a different design." Then it lists three
engine changes: field-subset `applyRemote`, `KeepLocal` must emit a version, stop
soft-deleting the losing row. Those are the design. Diet wants last-write-wins. TripPlanner
forbids it. A shared `IConflictPolicy` can hold both if and only if Diet's current behavior
stays byte-identical with `RemoteEnvelopeWinsPolicy`. The watermark and delete changes are
easy to get slightly wrong on live Health Tracker accounts.

Missing from §6.9: the **server** push endpoint. Three-way merge needs `base_rev` and
`changed` on the envelope. `onRecordUpdate` seeing a normal REST PUT cannot distinguish a
full-row editor save from a field-level sync push. Name `/api/tp/sync/push` (or equivalent)
or admit the merge does not fit in catalog `AFTER_WRITE`.

Same-user two-device conflict (C35) has no policy. Windows makes this routine. Pass 1 will
otherwise open a sheet against yourself or silently last-write-wins, which is the Diet
behavior product-spec §13.2 forbids.

S12 (`items.state` has no trip dimension) is admitted to have no answer, then Phase 3.6
copies it. An architecture TDD does not get to inherit a known ambiguity into the store
schema. Either add `trip` to the state row now, or keep packing fixture-only until it has a
model.

### A.8 Priority hypocrisy

§9 is the best page in the document. It quotes §17.3, names capture as the irreplaceable
input, and then the rest of the TDD designs:

- try-on as the third Plane 3 descriptor (spec: after the trip)
- enrichment Plane 3b, claims, licenses, ships/decks/cabins (spec: after the trip; deck-plan
  parsing explicitly displaced)
- quota engine field redesign
- `release-channel` for three shipping apps
- screening, albums, backup exporter

product-spec §17.3 priority 5 is **offline pre-download** (maps, deck plans, daily program,
facts). Plane 4 has `refresh()` and LastGood. That is not a pre-download planner: no size
budget, no dock-side pack, no "what to fetch before airplane mode." I2 is necessary and not
sufficient.

Priority 6 is **port plans and excursions**. No plane owns it. Plane 7 lists packing, cash,
entry, timeline, reminders. Ports is the next product, and it is missing.

Return-to-ship alerts are an `IPlatformServices.scheduleAlarm` stub. No quiet hours, no
all-aboard source, no alarm test against a missing offset. Brief 13 needs this more than
Plane 3b needs a `claims` collection.

### A.9 D11 is not applied consistently

Keep I1, I5, and I6. Then drop or downgrade:

- C29 "machine binding" so `TP_WORKER_PASSWORD` cannot lease on the wrong host — adversary
  (stolen password). Accident control is: workers are started on dad2023 by Kelby. Pinning
  a host is optional ops, not High.
- C37 Stock Tracker OAuth secret — different product, different threat, Kelby's action. It
  does not belong on TripPlanner's architecture register. It belongs on a Stocks handoff.
- C38 Christmas updater hash — belongs on the `release-channel` extraction, which §17.3
  deferred.
- Backup encryption with `key_ref` — adversary. The accident is writing Scope B to Clint's
  folder; `EXPORT_OF` plus a post-condition catch that.
- HMAC as a required shared layer (item 20) — adversary, already withdrawn by D10, then
  reintroduced.

C31 staying Low per D12 is consistent. Do not let C37 and C38 sneak the same class back in
at High.

### A.10 UI refactors are not planes

§6.4.9 (JournalGrain MINSTD, SwipeArbiter 8 dp / 40 dp) and the SemanticPalette mirror are
real defects. They do not belong in an architecture TDD at the same rank as the access
kernel. Move them to a client cleanup brief. Their presence is why this document is 2,800
lines and why a later reader cannot find the decisions.

Brief 06 already specified the persistent frame, five destinations, and scope chip
(2026-08-12). S22 and S23 are unfinished brief work, not new architecture from D6. D6 made
Windows first-class; it did not invent the frame.

`canEditChecklist` on `ITripRepository` restates brief 17 K25 (membership). The TDD's own
§5 says the client copied membership and T1 requires **editors**. The interface must name
`canEditChecklist` as an editors affordance, or the original 403 / silent-revert bug is
designed in.

### A.11 What the next session should do

In order. Do not start Phase 0 until 1-4 are ruled.

1. **Governance.** Record what this TDD supersedes. Amend Brief 06 / `CLAUDE.md` /
   product-spec §17.3, or mark Plane 4 and Plane 6 as post-sailing.
2. **Cut list.** Kelby picks a sailing cut vs a full I2. Put Phase 4 on the ordered work
   list. Put TimeDomain and IPlatformServices on Phase 3 as numbered steps.
3. **Register hygiene.** Re-verify C13 against production and against
   `escape-timeline-drafts.mjs`. Split C17. Remove C37. Fix eight-vs-ten. Strike DoD item
   20's HMAC requirement.
4. **I1 rewrite** so T4 / T5 / T6 are lawful. Add `onRecordDelete`. Schedule contract
   amendments for any new collection or template.
5. **Skinny Phase 1.** Stop shipping `published_media` and conflict columns before their
   writers exist. Define which collections are synced before adding `rev`.
6. **Name the sync route** or drop pass 1 from "adoption."
7. **Phase 0 estimates.** Split "stop the bleeding" (C2, C4, C5, C15, C19, C20, C21, C22)
   from "coverage floor on newly included files." The second is a multi-week program and
   will eat capture if it gates departure.

Findings the next session can accept without a Kelby ruling: A.2.7 (C13 citations), A.2.8
(step 4.3 wording), A.2.9 (DoD 20), A.2.10 (counts), A.4 (skinny Phase 1 recommendation),
A.5 (do not force AssetChannel onto memories), A.10 (`canEditChecklist` = editors).

Findings that need Kelby: A.2.1, A.2.2, A.3 sailing cut.

## Appendix A — Adversarial review (Grok 4.6 High, 2026-08-15)

This appendix is review feedback from **Grok 4.6 High** on 2026-08-15. It does not change the architecture. Another session will review these issues and handle them.

**Document reviewed:** `D:\projects\tripplanner\docs\tdd-01-architecture.md`

**Scratch notes:** `C:\Users\kelby\AppData\Local\Temp\grok-kelby\grok-design-review-8980f932.md`

### Summary

Verdict: **needs revision**. The eight-plane target and the I1/I5/I6 security bar are sound. An implementer cannot treat §5, §7, or §6.9 as a work order until the stale gap register, the T6/I1 clash, and the unnamed conflict-merge surface are fixed.

Counts: 1 critical, 8 major, 3 minor, 1 nit. Every issue below is **open**.

---

### Issue 1: Template T6 breaks I1 after a membership revoke

- **Severity**: critical
- **Section**: §4 I1; §6.9.4
- **Description**: I1 says visibility is scope membership. §6.9.4 adds template T6: read and update where `participants.id ?= @request.auth.id || scope.owners.id ?= @request.auth.id`. A participant who leaves the scope can still read `versions[]`. Those versions hold the contested field value. That is the accident product-spec §7.7 and §14.7 treat as permanent. A person cannot unsee a private row. T6 is an accident control that overshoots I1. It is not an adversary control. The TDD does not name T6 as an I1 exception. Phase 1 step 1.8 would ship this rule.
- **Suggestion**: Keep I1. Change T6 to require current scope membership as well as participant status. On member remove, drop that user from `participants` and from `versions[].by` display, or redact `versions[].value` for non-members. State the I1 exception in §4 if any non-member read remains.
- **Status**: open

### Issue 2: Section 5 and the gap register describe a prior tree

- **Severity**: major
- **Section**: §5 I1, I5; §7 C2, C4, C5, C13; §8 Phase 0.1–0.4
- **Description**: The TDD says the claims match the tree of 2026-08-15. The working copy has already moved.

  1. §5 I1 says model hooks registered are **0**. `D:\projects\tripplanner\pb\pb_hooks\reminders_deliver.pb.js:25` and `:38` register `onRecordCreate` and `onRecordUpdate` on `tasks`. The file comment at `:8-13` says those hooks exist to close C2.
  2. C2 says only `reminders_deliver.pb.js:18,51` derive `tasks.status`, and both are request hooks. Line 18 is a comment. Line 51 is the document-stamp request hook. Status derivation sits on the model hooks. C2 is not a live defect in this tree.
  3. C4 says `loadLiveRows` returns `[]` at `days_artwork_lib.js:124-126`. That function logs and **throws** at `:132-133`. The comment at `:110-115` records the old fail-open bug.
  4. C5 says four `.pb.js` files discard enqueue results. `days_artwork.pb.js:17-21`, `days_caption.pb.js:13-16`, `occasions_caption.pb.js:17-20`, and `occasions_artwork.pb.js:17-21` all read `{ok:false}` and write a log line.
  5. §5 I5 says `buildContext` falls back at `days_caption_lib.js:167`. Line 167 sets `tripStart = ""`. Lines 169-178 throw on a sibling-list failure.
  6. C13, ranked Critical, says `tools/seed-escape-timeline.mjs:81` and `tests/fixtures/reference-trip.js:163` write offset `0`. Line 81 is `body.date` in an upsert. Line 163 is `tripId: trip.id`. Both seeds call `escapeDayBodies()` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`, which calls `buildEscapeDayDrafts()`, which writes `escapeShipTimeOffsetMin`. `D:\projects\tripplanner\tests\timeline\ship_time_offset.test.js` pins the table. Halifax is -180. Barcelona is 120.

  Phase 0.1, 0.2, 0.3, and 0.4 say those tests fail. They pass against this tree. An implementer who follows §8 will chase closed bugs and miss the live ones (C1, C15, C19, C20, C21).
- **Suggestion**: Re-read the working tree. Move C2, C4, C5, the caption fallback, and C13 to Resolved. Rewrite the §5 I1 hook table. Count request, model, and after-success hooks again. Keep C22: the model hooks still catch, log, and call `e.next()` at `reminders_deliver.pb.js:32-35,45-48`.
- **Status**: open

### Issue 3: The conflict merge has no server surface

- **Severity**: major
- **Section**: §6.9.1; §6.1
- **Description**: §6.9.1 says the server runs a three-way merge on `base_rev` and `changed`. It does not name a hook, a route, or a collection field that carries that envelope. §6.1 says `requestBody(e)` does not exist on a model hook. The merge inputs are request-shaped. An implementer cannot place the merge on the Plane 1 model hooks. A PocketBase record update also has no `changed` map unless a custom route builds one. The Health Tracker store in `D:\Projects\Diet\src\sync\isynclocalstore.h` applies a whole remote row. That does not supply the missing server chokepoint.
- **Suggestion**: Name one surface. A `POST /api/tp/push` route that authenticates as the device user is the honest fit. Keep the merge off `app.save()` model hooks. State that request hooks reject a raw collection PUT that skips the route.
- **Status**: open

### Issue 4: Phase 4.3 forbids exporters that I6 needs

- **Severity**: major
- **Section**: §8 Phase 4 step 4.3; §6.8.6; §11 item 11
- **Description**: Step 4.3 says a test asserts no export tool exists in `tools/`. `D:\projects\tripplanner\tools\export-artwork-bundle-lib.mjs` and `D:\projects\tripplanner\tools\export-caption-bundle-lib.mjs` exist today. Neither file contains `scope`. §6.8.6 keeps those tools and adds mandatory `--scope` plus `EXPORT_OF`. §11 item 11 allows either no exporter or a scoped exporter. An implementer of 4.3 as written deletes the Brief 08/09 publish path, or the test fails on day one.
- **Suggestion**: Narrow 4.3 to media, album, and backup exporters. Name the two artwork and caption exporters as the first `EXPORT_OF` consumers. Do not delete them.
- **Status**: open

### Issue 5: Plane 4 reopens full sync and does not name Brief 06b K1

- **Severity**: major
- **Section**: §6.4; §8 Phase 3 steps 3.5–3.6; §8 step 5.5
- **Description**: Brief 06b K1 at `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md:117` forbids a store, device registration, and full collection sync. The artwork and caption channel under `D:\projects\tripplanner\client\src\artwork\` is the only `QNetwork` exception. `D:\projects\tripplanner\client\CMakeLists.txt:98` links `Qt6::Network` PRIVATE to the whole core. The TDD never cites K1. Phase 3.6 then registers all 33 collections on `SyncEngine`. That is a general client-to-PocketBase path. The TDD also never names the sync identity. Backup in §6.8.7 forbids `_superusers`. Client sync does not. A copy of `tools/artwork-cli-bootstrap.mjs:47-49` on the phone would read every scope. That is an I1 accident. It is not an adversary case.
- **Suggestion**: Add a boxed rule to §6.4. Until Phase 3.6, Brief 06b K1 still holds. `FixtureRepository` is the only legal `ITripRepository`. The artwork directory stays the only network exception. Phase 3.6 must say it supersedes K1. Sync must authenticate as the device owner token, never as `_superusers` and never as `artwork-client@tripplanner.local`. Pull only rows the API rules already allow.
- **Status**: open

### Issue 6: I1 does not name the T5 exception that Plane 3b keeps

- **Severity**: major
- **Section**: §4 I1; §6.3b
- **Description**: I1 says every row belongs to exactly one scope. product-spec §2.2 says the same. `places`, `facts`, and `sources` are T5. `D:\projects\tripplanner\pb\pb_hooks\collection_rules.js:44-50` gives T5 null rules and no `scope` field. Contract §7.2 at `D:\projects\tripplanner\docs\access-control-contract.md:305-313` requires that shape. Plane 3b keeps `facts` and `sources` T5 and unscoped. I1 as written is already false. An implementer who “fixes I1” by scoping `facts` will break the enrichment model the TDD itself requires.
- **Suggestion**: Rewrite I1. Scoped collections obey membership. T5 reference data has no scope and no client list. The §7.2 route is the only read path. Name T5 as the one I1 exception.
- **Status**: open

### Issue 7: I6 default-never blocks the offline fact download

- **Severity**: major
- **Section**: §6.8.6 M1; product-spec §13.1
- **Description**: M1 says an unlisted collection defaults to `never`. `facts` has no `EXPORT_OF` row. product-spec §13.1 requires a dock pre-download of every enrichment fact. I2 cannot hold for port facts if I6 refuses the export. The TDD does not classify `facts`, `places`, or `sources`.
- **Suggestion**: Put those three collections in `EXPORT_OF` now. Use `shareable` only through the §7.2 scoped route. Never dump the whole `facts` table into a client bundle.
- **Status**: open

### Issue 8: Phase 1.2 and table 1.A disagree on `rev` and `contested_fields`

- **Severity**: major
- **Section**: §8 Phase 1 table 1.A; step 1.2
- **Description**: Table 1.A adds `created` and `updated` to all 33 collections. It adds `rev` and `contested_fields` only to every synced collection. Step 1.2 then requires a test that every collection carries all four. `users`, `scopes`, `places`, `facts`, and `sources` are not sync rows in the sense of §6.9. A contested-fields column on `places` is noise. A `rev` column on `_superusers`-only T5 data invites a later sync of reference data as if it were a traveler row.
- **Suggestion**: Name the synced set. Exclude T5, `users`, and `scopes` unless a later decision says otherwise. Make the 1.2 test match that set. Keep autodate on all 33 if delta probes need it.
- **Status**: open

### Issue 9: Phase A blocks hook-only fixes of live fail-open bugs

- **Severity**: major
- **Section**: §8 Phase A; Phase 0; §7 C15, C19, C21
- **Description**: Phase A says no later phase may land until a production backup, a content manifest, `tools/verify-prod.ps1`, and a verified restore exist. Table A.2 says Phase 0 is code only and fully reversible. C15 at `D:\projects\tripplanner\tools\deliver-notices.mjs:49-58` still caches `[]` on a failed `scopes` fetch. C21 at `:24` and `:166` still defaults `TP_URL` to port 18091 and exits 0. C19 at `cash_planner_lib.js:85` still normalizes without pack keys. Those bugs hide document alerts and cash lines. They need no migration. Blocking them on a restore rehearsal delays accident fixes for ops work.
- **Suggestion**: Split Phase A. A.1 hook-tree plus `data.db` copy is enough for Phase 0. Keep the full `pb_data` rehearsal as the gate for Phase 1 and every schema phase.
- **Status**: open

### Issue 10: `join_codes` is missing from the one-wave table

- **Severity**: minor
- **Section**: §8 Phase 1 table 1.A; step 1.7
- **Description**: Step 1.7 adds `join_codes` and `POST /api/tp/join`. Table 1.A does not list that collection. The phase text says one `012` migration carries every column change. A second collection later costs a second quiet window, which §8 Phase 1 says to avoid.
- **Suggestion**: Add `join_codes` to table 1.A and to migration `012`. Keep the route in the same window as the `devices` re-key.
- **Status**: open

### Issue 11: Try-on machine binding is an adversary control

- **Severity**: minor
- **Section**: §6.3 “Four things the pipeline lacks”, item 3; §4.1 D11
- **Description**: Item 3 says any holder of `TP_WORKER_PASSWORD` can lease a job, so the pipeline must pin a provider to a host. That defends a stolen worker password on a machine Kelby owns. D11 says that control does not earn its place. Likeness consent and `source_media[]` prevent a traveler accident. Host pinning does not. The TDD does not say which side of the line this control falls on.
- **Suggestion**: Drop host pinning from the try-on must-have list, or mark it as an adversary control and leave it out. Keep consent and input hashes. Those prevent a wrong photo leaving Scope B.
- **Status**: open

### Issue 12: I3 forbids new collection code that Phase 1 then writes

- **Severity**: minor
- **Section**: §4 I3; §8 Phase 1
- **Description**: I3 says a new collection is new data and never new code. Phase 1 adds `published_media`, `join_codes`, template T6, and a join route. Those are code. The intended rule is: a new **subject type** is a catalog row. The written rule is broader and the plan breaks it.
- **Suggestion**: Narrow I3 to subject types, asset types, and enumerations. Say a new collection still needs a `define()` row and a rule template.
- **Status**: open

### Issue 13: C14 says eight libraries and lists ten

- **Severity**: nit
- **Section**: §6.5; §7 C14
- **Description**: The prose says eight production libraries are absent from `$coverageIncludes`. The list has ten names. `D:\projects\tripplanner\tools\verify.ps1:174-215` also omits `days_artwork_lib.js` and `occasions_artwork_lib.js`. The allowlist diagnosis is still true.
- **Suggestion**: Count the absent files from the tree. Generate the include list as step 0.6 already says.
- **Status**: open

---

### Strengths

- The I1 diagnosis is right in kind. Scope stamping still lives on `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js:19` and `:67` (`*Request` only). `app.save()` still skips those hooks at `days_artwork_lib.js:189`, `days_caption_lib.js:264,280`, `occasions_artwork_lib.js:206`, `reminders_eval_lib.js:204,237`, and `reminders_deliver.pb.js:68`. Moving enforcement to model hooks is the correct close.
- Plane 3 versus Plane 3b is proven. `idx_artworks_live` on `(subject_key, role)` cannot hold many claims. Contract §7.2 already requires T5 plus a scoped route. Do not merge the machines.
- I6 needs a chokepoint. `export-artwork-bundle-lib.mjs` and `export-caption-bundle-lib.mjs` contain no `scope`. Superuser tools bypass API rules. `EXPORT_OF` plus mandatory `--scope` is the right accident control. It does not defend a stolen admin token. D11 keeps it.
- Phase A is the right gate for schema work. `D:\projects\tripplanner\tools\start-pocketbase.ps1` serve applies migrations. Downs in `001_access_spine.js` and `002_collections.js` are not a restore. Use `pb_data` copy, not `migrate down`.
- C14, C15, C19, C20, and C21 match the files I read. The coverage list at `verify.ps1:174-215` is an allowlist. `deliver-notices.mjs` still caches an empty member list. Cash still counts port days against `KNOWN_COUNTRY_KEYS`. Timeline still accepts a port day with a null country at `timeline_lib.js:413-420`.
- D10, D11, and D12 match the house rule. Four update layers, no manifest-signing key, and C31 left at Low are the correct cost cut. I1, I5, and I6 stay.
- `CaptureIndex` as a sanctioned interim store matches Brief 15 K3. Capture must not wait for `store`.
- The four-target link split in §6.4.11 is the right way to enforce Brief 06b. A CMake assertion beats a grep. `TodayViewModel.cpp:27` already contains `http:` and the grep at `D:\projects\tripplanner\client\tools\verify-ui.ps1:52` misses that form.
- Alternatives on signing were cut, not listed for show. The Plane 3 versus 3b split records a withdrawn wrong reading. That is honest design work.

### What this review verified

Verified in the TripPlanner tree: migrations (12 files), `define()` collection count (33), hook registrations, `app.save()` sites, coverage include list, rule audit at `verify.ps1:421-425`, export tools, client CMake network rules, `QEventLoop` at `QNetworkArtworkTransport.cpp:42-44`, `FixtureTrip*` at `TodayViewModel.h:161` and `LeaveByViewModel.h:125`, `Theme.qml:37`, Brief 06b K1, Brief 17 K25 (editors, untracked draft), Brief 18 K22 (conflict record, untracked draft), product-spec §2.2, §7.7, §13.1, §13.2, §14.6, and contract §7.2 and §7.4.

Verified outside the repo: `D:\Projects\Diet\src\sync\pocketbaseclient.h:27-40,54` is password plus OAuth. C30 holds.

Not verified: the gate line `assertions 988/988` and coverage `99.64 / 95.45` (this review did not run `D:\projects\tripplanner\tools\verify.ps1`). Line counts and updater details in `D:\projects\xmas` and `D:\Projects\Stocks\kvp-stock-tracker`. PocketBase hook-family behavior against the installed 0.39.5 binary; this review trusts the comments in `reminders_deliver.pb.js` and `days_artwork_lib.js`.


---

## Appendix C - Adversarial review (Claude, Opus 5, 2026-08-15)

**Author:** Claude (Claude Code, Opus 5). This appendix is Claude's review of the document above.
It is not Kelby's ruling, and it is not part of the original TDD.
**Date:** 2026-08-15.
**Method:** Three review agents read the document under a scope split. Agent A read
Sections 1 to 5, 6.1, 6.2, 6.3, 6.3b, and 6.7. Agent B read Sections 6.4, 6.5, 6.6, 6.8, and 6.9.
Agent C read Sections 7 to 12. Each agent verified the cited `file:line` evidence against the
repository. Each agent had one instruction: attack the document. Findings that did not hold are
not reported here.
**Status:** for the next session to triage. Nothing here is decided.
**Note on numbering:** two earlier review appendices, both from Grok 4.6 High, already carry the
heading "Appendix A". This appendix takes the letter C to keep the three apart. A later session
should renumber all three.

Read this appendix as a challenge, not as a correction. The document above is strong work. The
declarative diagnosis in Section 3 is right, and the six invariants are the correct frame. This
review looks only for what is wrong, so it gives a one-sided picture on purpose.

Each finding has an id, a severity, a status, and a location. **CONFIRMED** means the agent
verified the finding against the document text or against the code. **PLAUSIBLE** means the agent
reasoned the finding is correct but could not verify it.

### C.1 Critical findings

**R1 - The plan does not fit the runway, and the document does not say so. CONFIRMED.**
Location: lines 1926, 2056, 2095, 2149, 2164, 2184, 2218, 2244.
Five phases carry a duration: Phase 0 at 2 days, Phase 1 at 5, Phase 2 at 4, Phase 2b at 3, and
Phase 3 at 1 week. The total is 19 working days. Phase A, Phase 4, and Phase 5 carry no estimate.
Phase 5 is the largest body of work in the document. It moves more than 10,000 lines of C++ across
three live codebases, one library at a time, per the rule at line 2272. At three days per library,
Phase 5 alone is 24 days. The period 2026-08-15 to 2026-09-26 holds about 30 working days. The
estimated 19 days already consumes two thirds of the runway, and it delivers no product capability.
Every phase is a refactor, a migration, or an extraction. Build brief 06b is still open. Design
briefs 10 to 18 are nine slices with no build brief. The trip content is not entered.
**Recommended change:** State the total. State that the total exceeds the runway. Then cut. Name
the minimum set that must land before departure, and move the rest past 2026-10-12.

**R2 - The two capabilities Section 9 calls unshippable-if-missed appear in no phase. CONFIRMED.**
Location: lines 2436, 2439 to 2441.
Section 9 quotes product-spec Section 17.3. Priority 5 is offline pre-download, and it is not
started. Priority 6 is port plans and excursions, and it is not started and not briefed. A search
of the whole document finds `pre-download` at line 2436 only, and finds `port plan` nowhere outside
Section 9. Neither capability has a phase step, a done condition, or a risk row. Section 9
diagnoses the drift, and Section 8 repeats it.
**Recommended change:** Give each capability a phase step, or state that it does not ship.

**R3 - Phase 4 carries the risk Section 9 calls unrecoverable, and it holds no work. CONFIRMED.**
Location: lines 2218 to 2242, and 1614 to 1619.
Phase 4 is capture. Line 2451 says a missed voice note is gone permanently. The phase holds four
steps. Steps 4.1, 4.2, and 4.3 are assertions that nothing is built. Only step 4.4 changes code. No
test-first row exists for voice capture, for photo capture, for the `DeviceClock` solve, or for
return-to-ship alerts. The phase has no duration. Line 2224 then makes Phase 4 adopt the
`media-capture` library at step 5.7, which is last in the serial extraction queue. Section 6.8.8
states that this library holds no camera, no picker, and no import. It also states that both front
ends are unbuilt and that neither is owned.
**Recommended change:** Give Phase 4 a positive step list, a duration, and an owner. Break its
dependency on step 5.7, or move step 5.7 first.

**R4 - Critical gap C13 closes nowhere. CONFIRMED.**
Location: line 1806. Other mentions at lines 667 to 668 and 2738.
C13 says `ship_time_offset_min` is always the literal `0`, and that the field is optional. The
leave-by alarm therefore computes against UTC across a six-hour eastbound advance. No step in any
phase touches it. Line 668 claims brief 13 closes C13 at the client by painting a blocked state.
That is a symptom mask, not a fix. The server still writes `0`. Brief 13 has no build brief and no
scheduled slice.
**Recommended change:** Add a server-side step that computes the offset, or restate C13 as accepted
with the consequence written out.

**R5 - Phases 3 and 4 have no definition of done. CONFIRMED.**
Location: lines 2500, 2512, 2534.
Section 11 covers Phase A as items A1 to A5, Phases 0 to 2b as items 1 to 11, and Phase 5 as items
12 to 20. A search for a Phase 3 done condition returns nothing. A search for a Phase 4 done
condition returns nothing. The client data layer and capture are the two phases nearest the
traveler. Every gap row they close has a step and no proof.
**Recommended change:** Write exit criteria for Phase 3 and Phase 4.

**R6 - The client data layer has no write path. CONFIRMED.**
Location: lines 593 to 609, 630 to 640, 2209 to 2213.
`ITripRepository` is read-only. It declares `selectDate`, `refresh`, and `canEditChecklist`. It
declares no setter, no mutation, and no queued-write call. `AssetDescriptor` carries a `readOnly`
flag, but it defines only pull-side functions: `FilterFn`, `KeyFn`, and `ProjectFn`. No push shape
exists. The first writable descriptor therefore forces the exact branch the design exists to
delete. Section 6.9.7 step 1 says the phone edits offline. Line 608 promises checklist editing for
brief 17. Lines 2209 to 2213 route brief 17 writes to the interface, and the interface has no write
call. Section 6.9 depends on this seam, so Section 6.9 cannot be assessed until the seam exists.
**Recommended change:** Define the write API before Section 6.9 is reviewed further.

**R7 - Critical gap C17 has a done condition and no step that builds it. CONFIRMED.**
Location: line 1811 for C17, line 2532 for done item 11.
C17 says invariant I6 is broken on three live export paths. Section 11 item 11 makes `EXPORT_OF` a
condition of done. `EXPORT_OF` appears at the done item and in Section 6 design prose only. No step
in any phase builds it. Phase 4 step 4.3 defers to Section 6.8.6, and Section 6.8.6 has no step
either. Gaps C27, C28, C29, and S14 each appear exactly once in the whole document, in their own
Section 7 row. C27 needs a `backup_targets` collection, and that collection is absent from the
Phase 1 migration wave table at lines 2109 to 2119. The wave is the cheapest chance to add it.
**Recommended change:** Add a step that builds `EXPORT_OF`. Add `backup_targets` to the Phase 1
wave. Give C28, C29, and S14 a step or an explicit deferral.

### C.2 High findings

**R8 - Section 5's defect inventory is stale and now contradicts itself. CONFIRMED.**
Location: lines 137 to 144, 152, 170 to 174, 253 to 254.
Three headline defects are already fixed in the working tree, and Section 5 still reports them as
live.
- Line 143 says zero `onRecord*` model hooks are registered.
  `D:\projects\tripplanner\pb\pb_hooks\reminders_deliver.pb.js:25` and `:38` register
  `onRecordCreate` and `onRecordUpdate` on `tasks`.
- Lines 170 to 174 say both hooks are request hooks, and that engine-created tasks carry a null or
  stale status. The model hooks above now derive `status`. The file header at lines 8 to 13 cites
  gap C2 as the reason.
- Line 253 says `loadLiveRows` returns `[]` on any error.
  `D:\projects\tripplanner\pb\pb_hooks\days_artwork_lib.js:117-134` now throws. Its comment cites
  gap C4 and calls the fail-open body "old".
- Line 254 says enqueue results are discarded.
  `D:\projects\tripplanner\pb\pb_hooks\days_artwork.pb.js:17-24` now reads the result. Its comment
  cites gap C5.
- Line 141 counts 10 request hooks. The tree holds 9.

Line 267 then analyzes "the new model-level derivation" that the table at line 143 says was never
registered. The document argues against itself. The repairs Section 6.1 and Section 6.3 still need
do survive: `days_artwork_lib.js:177` still hand-stamps scope, and `asId`, `fieldValue`,
`loadLiveRows`, and `thinCreateBody` still exist word for word in both artwork libraries.
**Recommended change:** Mark C2, C4, and C5 fixed. Refresh the hook-family table. Restate which
Section 6 repairs the fixes leave standing.

**R9 - Phase 3 depends on an unscheduled task that another session owns. CONFIRMED.**
Location: lines 2205 to 2206, 2270, 2536, 2564, and 1368 to 1373.
Steps 3.5 and 3.6 depend on steps 5.3 and 5.5. Phase 5 rule 2 blocks every extraction until the
Health Tracker gate reports a coverage number. That is decision D3. The document marks D3 "Not
scheduled here" and names a Grok session as its owner. An unscheduled task that this plan does not
control therefore sits on the critical path of the client data layer. D3 appears under "Taken by
Kelby" rather than under "Still open", and it appears in no risk row.
**Recommended change:** Mark D3 as blocking, and give it a date. Or break the dependency of steps
3.5 and 3.6 on steps 5.3 and 5.5.

**R10 - Phase A cannot pass its own exit condition before Phase 1. CONFIRMED.**
Location: lines 2023 to 2027, and 2500 to 2510.
A3 requires `tools/verify-prod.ps1` to exist and to pass. Phase A section A.6 item 2 specifies that this
script asserts that every collection carries `created` and `updated` after step 1.2. A5 requires a
gate assertion about migration filename order, and step 1.2 at line 1993 creates the hazard that
assertion guards. Line 2510 then states that no later phase lands before A1 to A5 hold. A1 to A5
cannot all hold before Phase 1 runs.
**Recommended change:** Split Phase A. Put A1, A2, and A4 before Phase 1. Put the A3 autodate
clause and A5 with step 1.2.

**R11 - The production rollback discards live data, and the document does not say so. CONFIRMED.**
Location: lines 1952, 1977 to 1978, 2490.
Line 1977 states that the production rollback mechanism is the `pb_data` restore, never
`migrate down`. Production at port 8091 is live, and it holds four travelers' rows. A restore
discards every write between the backup and the restore. The three checks in Phase A section A.5 compare
against the pre-phase manifest, so a successful restore is defined as one that threw the interim
writes away. No step captures the delta. No step reconciles it. No risk row names the loss.
**Recommended change:** State the loss window. Require the quiet window in Phase A section A.7 to
bracket the restore decision, not only the deploy.

**R12 - Section 10 holds four acknowledgements dressed as mitigations, and misses five real risks.
CONFIRMED.**
Location: lines 2481, 2483, 2491, 2493.
The row at line 2481 says the work consumes the run-up to departure, and gives the mitigation
"Kelby owns this trade and accepted it." That is not a mitigation, and it has no trigger. Its
second clause says a stop after any completed phase leaves the system coherent. Phase A section A.2
at line 1952 contradicts that: it calls step 1.2 irreversible in substance and one-way. The order at line
1913 also contradicts it, because it puts steps 3.1 to 3.4 before Phase 1, and a stop there leaves
the client mid-seam. The row at line 2491 mitigates a half-failed down only by recording it. The
row at line 2493 restates step 0.6.

Five risks appear nowhere in Section 10:
1. The ship sails with the app half-migrated. This follows directly from R1. There is no trigger,
   no cut line, and no minimum shippable set.
2. A defect surfaces mid-Atlantic. Port 8091 is reachable over Tailscale only, and the ship has no
   connectivity across consecutive sea days. There is no at-sea support story and no at-sea
   rollback story.
3. The sole developer is unavailable. Kelby is the only person who can touch
   `Z:\Dad\Coding\TripPlanner\pb\`. "Still open" item 1 at line 2709 says no phase has an owner.
4. PocketBase 0.39.5 behaves differently on SERVER-2019. Gap S33 at line 1879 states that the gate
   never sees production. Phase A section A.6 item 1 makes a copy rehearsal mandatory for Phase 1
   only.
5. The trip content is not entered, and no Android package exists. Gap S30 at line 1876 records the
   second point, and no phase step closes it.

**Recommended change:** Give every risk row a named mitigation and a trigger. Add the five rows
above.

**R13 - Three "Still open" items block scheduled phases and are not marked as blocking. CONFIRMED.**
Location: lines 2707 to 2718, and 2568 to 2575.
Item 1 asks who runs each phase. Section 8 is entirely work orders, and no phase has an owner. Item
3 asks who owns the two media front ends. That is Phase 4, which Section 9 calls the top priority.
The document describes item 3 as ownership alone, and ownership alone blocks the phase. The D4
coordination note ends with a recommendation that Kelby tell the Grok session which session owns
three colliding files. That is a live, unresolved collision, and it sits under decisions already
taken. It appears in no risk row.
**Recommended change:** Move these items to a blocking list, and give each an owner and a date.

**R14 - Two done conditions specify checks their own commands cannot perform. CONFIRMED.**
Location: lines 2519 and 2527 to 2528.
Item 3 says a grep for `app.save skips` returns nothing. That string is prose from the title of gap
C1. It is not a code string. The grep returns nothing today, and it returns nothing forever,
whatever the code does. Item 1 forbids exactly this kind of tautology. Item 9 says
`git diff --no-index` between any two pipeline libraries reports no block of 20 or more identical
lines. `git diff` reports differences, not identical blocks. The command computes the opposite of
the assertion.
**Recommended change:** For item 3, grep for `app.save(` and `app.delete(` outside the kernel path.
For item 9, use a clone detector, or script the common-run length.

**R15 - Phase 0's two days exclude its own exit condition. CONFIRMED.**
Location: lines 2056, 2076 to 2084, and 913 to 917.
The exit requires the gate green at 99 percent line and 95 percent branch. The defaults are
confirmed at `D:\projects\tripplanner\tools\verify.ps1:23-24`. The measured start is 84.34 percent
line and 61.34 percent branch across ten newly exposed files. One of them,
`reminders_eval_lib.js`, sits at 33.58 percent. Line 2084 says that file must split into a pure
half and a thin wired half before it can be covered at all. That split is gap S16. The note names
it. The step table does not hold it. Two days is the estimate for the thirteen fixes only. The
coverage work and the S16 split are unestimated and unlisted. Separately, lines 913 to 917 list ten
absent files and call them eight, twice. All ten are absent from `$coverageIncludes` in
`D:\projects\tripplanner\tools\verify.ps1:174-215`.
**Recommended change:** Add S16 as a step. Re-estimate Phase 0. Correct the count to ten.

**R16 - Plane 1's stated job cannot be done where Plane 1 lives. CONFIRMED for the document text,
PLAUSIBLE for the PocketBase semantics.**
Location: lines 306, 314, 366 to 371, 381 to 384.
Line 314 gives Plane 1 the job of deciding who may see and write each row. Line 306 promises one
job and one public surface per plane. The Section 6.1 module list holds only scope stamping, scope
immutability, and membership math. Model hooks carry no `@request.auth`. The questions "who may
see" and "which user may write" therefore stay in the RULES templates in
`D:\projects\tripplanner\pb\pb_hooks\collection_rules.js`. Section 6.1 never claims that file, and
no plane owns it. Plane 1 in fact spans three surfaces: API rules, model hooks, and the retained
request hooks at lines 381 to 384.
**Recommended change:** Pull `collection_rules.js` into Plane 1 explicitly, or narrow Plane 1's job
to write-path-independent integrity.

**R17 - Invariant I3 is false for asset types on its first use. CONFIRMED.**
Location: line 83, lines 420 to 434, lines 473 to 487.
I3 says a new subject type, asset type, or collection is new data, and never new code. The Section
6.3 descriptor contains `render(row, provider) { ... }` and three publish functions. Those are
code. Try-on then needs four separate code additions. I3 holds for subject types, which are a
`catalog.js` row. It fails for asset types.
**Recommended change:** Split the invariant. A subject type is a table row. An asset type is one
descriptor module against a fixed contract.

**R18 - The try-on machine binding is an adversary control by the document's own test. CONFIRMED
as an internal contradiction.**
Location: lines 484 to 485, against lines 111 to 114.
Lines 484 to 485 say nothing pins a provider to a host, and that any holder of
`TP_WORKER_PASSWORD` can lease a job. A credential holder on a machine Kelby controls is exactly
the attacker Section 4.1 rules out of scope. Section 4.1 requires every control to state which side
of the line it falls on. This one does not state a side, and as justified it falls on the forbidden
side. An accident framing is available and is not used: the SERVER-2019 P2000 cannot do image work,
so binding prevents an accidental render on the wrong host.
**Recommended change:** Re-justify the control as an accident control, or cut it.

**R19 - The conflict mechanism never says which value the row holds while a field is contested.
CONFIRMED.**
Location: lines 1662, 1668 to 1673, 1687, 1757 to 1761.
The merge table ends at "conflict on `f`". It never names the stored value. Section 6.9.7 says the
server merges and everyone pulls the merged row. If the incoming value is applied, the system is
last-writer-wins with a flag until a person acts. product-spec Section 13.2 at
`D:\projects\tripplanner\docs\product-spec.md:962-978` tolerates that only because rule 6 flags it.
The document must state the interim value and defend it. Two adjacent gaps: the push envelope
carries `deleted` at line 1662, but the merge table has no delete-against-edit row and
`ConflictSite` at line 1687 has no delete site; and Pass 1 resolves when a participant taps one
value, which is unilateral first-tap resolution, not the agreement-or-owner-timeout protocol of
product-spec rule 5. If Pass 2 slips, and R1 makes that likely, the shipped behavior breaks the
specification the section cites.
**Recommended change:** Name the stored value. Add the delete-against-edit row. State what Pass 1
ships if Pass 2 slips.

**R20 - The CMake link assertion cannot be satisfied as written. CONFIRMED.**
Location: lines 831 to 833, and the Section 6.4.12 table.
The document demands that the transitive link set of `TripPlannerCore` excludes `Qt6::Network`.
`TripPlannerCore` links Qml and Quick at line 827, and
`C:\Qt\6.11.1\msvc2022_64\lib\cmake\Qt6Qml\Qt6QmlDependencies.cmake` declares
`_Qt6Qml_MODULE_DEPENDENCIES "Core;QmlIntegration;Network"`. `Qt6::Network` is always in the
transitive set of any QML target. The check can test the direct link set only, which the existing
grep already approximates. A QML `Image { source: "https://..." }` also fetches through the engine
with no application-side link, so the assertion misses the same runtime hole the document criticizes
the grep for at lines 851 to 854.
**Recommended change:** Restate the check. Assert that the direct links of the Core and Domain
targets exclude Network, and add a runtime kill switch on the QML network access manager.

**R21 - The I6 chokepoint is server-side only, and the Android client is unexamined. CONFIRMED by
omission.**
Location: lines 1546, 1571 to 1582.
The M1 to M3 controls gate `catalog.js`, `publish.mjs`, and the backup tools. A search of the whole
document finds no occurrence of EXIF, MediaStore, allowBackup, scoped storage, share sheet,
gallery, or DCIM. Four questions are unanswered. Do capture files land in app-private storage or in
the shared MediaStore, where the operating-system gallery and Google Photos index them? Does
Android Auto Backup copy the local store and the media ledger to Google? Is the operating-system
share sheet suppressed before screening? Does promotion strip EXIF GPS? Each path crosses a scope
boundary without passing a chokepoint, and each is an accident, so Section 4.1 puts them in scope.
Separately, Section 6.8.3 revocation deletes the server copy, and other travelers' devices keep
pulled copies and image-cache entries. product-spec Section 10.7 rule 5 forbids a cache that
survives revocation. The document closes the `albums.chapters` cache at line 1546 and does not
close device caches.
**Recommended change:** Add a client-storage clause to Section 6.8. Add a revocation tombstone that
the client pulls.

**R22 - The extraction order puts `release-channel` ahead of `store`. CONFIRMED.**
Location: lines 1152, 2250, 2272.
`release-channel` is step 5.2. It moves about 2,800 lines across two shipping applications, and it
adds a language-neutral contract, a conformance suite, and a dual-shape parser. Line 2272 rules
that only one extraction is in flight at a time. Updater drift in family applications costs nothing
before 2026-09-26. A missing local store costs the core promise of the product. The document
quantifies the saving at 2,000 to 2,500 lines. It never quantifies the calendar cost of doing the
work now.
**Recommended change:** Move `release-channel` after `sync`, or move it past the sailing.

### C.3 Medium findings

**R23 - "Visibility is scope membership" is false for templates T4 and T5. CONFIRMED.**
Location: line 81, against `D:\projects\tripplanner\pb\pb_hooks\collection_rules.js:37-50`.
T4 list and view is `created_by = @request.auth.id`, so it is creator-only. It governs `memories`
and `sync_log`. T5 is all-null, so it is superuser-only. It governs `sources` and `facts`. Section
3 keeps T1 to T5.
**Recommended change:** Restate I1. Visibility is decided by the row's template, and no template
widens past scope membership.

**R24 - I5 does not define "loudly", so the document cannot decide when a fix counts. CONFIRMED.**
Location: line 85, line 267.
Line 267 condemns the catch-log-`e.next()` pattern in
`D:\projects\tripplanner\pb\pb_hooks\reminders_deliver.pb.js:32-34` and `:45-47`. The C5 fix now in
the tree at `D:\projects\tripplanner\pb\pb_hooks\days_artwork.pb.js:19-23` is the same
catch-log-continue pattern, and its comment declares the gap closed. Without a named failure channel
per context, I5 is not falsifiable, and "fixed" is undecidable.
**Recommended change:** Name the required failure channel for each context: throw, nonzero exit, or
a surfaced message in the interface.

**R25 - The Section 6.3 descriptor cannot express facts assembly, which is the branch it exists to
kill. CONFIRMED.**
Location: lines 420 to 434, against
`D:\projects\tripplanner\pb\pb_hooks\artwork.pb.js:68-71` and `catalog.js:13-16` and `:44-49`.
The forbidden branch is real, and `catalog.js:13-16` forbids it. The branch exists because
occasions need parent-day context. `CAPTION_OF` already grew a shape-specific field,
`occasionFacts`, which is a child join. The descriptor sketch holds axis, roles, policy, and lease.
It holds no field for where facts come from: self, parent, or children. The second subject type
forces either a new descriptor field or the branch back.
**Recommended change:** Add a declarative context specification to the descriptor.

**R26 - Plane 3b has no trigger and no registration table, so a new source type is new code.
CONFIRMED against the document text.**
Location: lines 503, 509 to 511.
Line 503 gives the trigger as a source arrival, where one deck plan re-derives N subjects and no
subject is written. Plane 2 dispatch keys on subject writes. Section 6.3b reuses no descriptor.
Nothing maps a source type to a parser and to the affected subjects. There is no `ENRICH_OF` table.
By the document's own standard that breaks I3. There is also no named trigger for re-aggregation
when `rule_version` changes.
**Recommended change:** Add a registration table for Plane 3b, and name the re-aggregation trigger.

**R27 - A blanket `cascadeDelete` is an accident vector. CONFIRMED as written.**
Location: lines 388 to 390.
The document gives one line and no per-relation table. Cascade on the `trip`, `day`, and `occasion`
relations turns one mis-tapped delete into an unrecoverable chain through occasions and activities.
That is the permanent accident Section 4.1 exists to prevent. The orphan problem the document cites
is real.
**Recommended change:** Decide per relation: cascade, block, or null-and-tolerate. Do not flip a
default.

**R28 - Kernel rejections will vanish into swallowed-error paths. PLAUSIBLE.**
Location: Section 6.1, against `days_artwork.pb.js:22-24` and `reminders_deliver.pb.js:69-71`.
Under Section 6.1, an engine write that the kernel rejects throws inside callers that catch the
error and log it only. I1 gets enforced while I5 breaks at the same site. Section 6.1 never states
this ordering dependency on the I5 repairs. It also never states how the seed scripts pass a kernel
that makes scope immutable including for the superuser, when CLAUDE.md calls superuser access
break-glass for seed.
**Recommended change:** State the ordering dependency. State the seed path through the kernel.

**R29 - First run, the empty store, and `Source::Fixture` are unspecified. CONFIRMED.**
Location: lines 616 to 618, 638, 2436.
The chip mapping covers `Live+Ready`, `Checking`, `LastGood|Offline`, and `Failed`.
`Source::Fixture` maps to nothing, and the rule that a ViewModel never branches on `Source` forbids
a local workaround. Nothing specifies first-run seeding of `LocalStoreRepository`, a mandatory
pre-departure full pull, or an empty-store state. product-spec Section 13.1 requires a dock
pre-download, and pre-download appears once in this document, as "not started", owned by no plane.
`AssetDescriptor.refreshMs` also implies fixed-interval polling with no metered-network policy and
no backoff. Ship satellite makes that expensive.
**Recommended change:** Give Section 6.4 the pre-download, the empty state, and a radio policy.

**R30 - Screening admission rests on state the server never sees. CONFIRMED.**
Location: lines 1497, 1511.
Section 6.8.2 puts `screen_state` in the device `index.json` only, and line 1497 says neither file
syncs. The promotion state machine lives on the server at line 1511. The server therefore cannot
enforce screened-before-pending. Enforcement is one client code path. That is the fail-open shape
I5 forbids elsewhere in the same section.
**Recommended change:** Sync the screening decision, or move the admission check to the server.

**R31 - The concurrency of `snapshot()` is unstated. PLAUSIBLE.**
Location: lines 562, 598.
Line 598 returns `const TripSnapshot&`. Line 562 has `SyncEngine` reconcile into the store in the
background. Section 6.4 holds no threading model. If reconciliation runs off the interface thread,
the reference races or dangles. If it runs on the interface thread, "never on the read path" needs a
definition.
**Recommended change:** State the threading model in one sentence.

**R32 - Several done conditions are judgment, not measurement. CONFIRMED.**
Location: lines 2506, 2518, 2536, 2539, 2544, 2546.
- A4 says the restore procedure has been executed once and verified. It names no artifact. Require a
  dated log file path and the three check outputs.
- Item 2 says no `onRecord*Request` hook performs scope enforcement. No tool can parse "performs
  enforcement". Name the assertion.
- Item 14 requires two real consumers. "Real" is the reviewer's opinion.
- Item 18 says nothing is discarded and no contested field reads as settled. It names no test.
- Item 12 is D3, which another session owns. Item 17 states in its own text that it is not a
  condition of done. Both belong outside Section 11.

**R33 - Done items 19 and 20 still require the layer D10 withdrew. CONFIRMED.**
Location: lines 2548 to 2552, against lines 2583 and 2802.
D10 and change row AX drop asymmetric manifest signing and cut the contract to four layers. Item 19
still says one manifest and signing contract exists. Item 20 still says both integrity models pass,
HMAC-SHA256 and code signing. HMAC-SHA256 is the manifest signature the contract no longer carries.
Step 5.2 at line 2338 correctly tests four layers with no signature case. The withdrawal was not
unwound in Section 11.
**Recommended change:** Rewrite items 19 and 20 against the four-layer model.

**R34 - Two Phase 4 assertions are not falsifiable as stated. CONFIRMED.**
Location: Phase 4 steps 4.1 and 4.3.
Step 4.1 asserts that no code path copies a `memories` row into another scope. Step 4.3 asserts that
no export tool exists in `tools/`. A test enumerates known paths and known filenames. It does not
enumerate all code paths.
**Recommended change:** State the concrete mechanism. Use a hook-level scope-immutability assertion,
plus an allowlist of `tools/` entry points.

### C.4 Low findings

**R35 - "`scopes` holds ... and nothing else" is false. CONFIRMED.**
Location: lines 296 to 297. `scopes` also carries a `trip` relation. See the comment at
`D:\projects\tripplanner\pb\pb_migrations\001_access_spine.js:36`, and the fixture at
`D:\projects\tripplanner\tests\fixtures\reference-trip.js:100-102`. The substantive point stands:
there are no backup destination, credential, or key fields.

**R36 - I2 says "phone"; the client targets Windows and Android. CONFIRMED.**
Location: line 82, against CLAUDE.md. Write "device".

**R37 - Three small contradictions. CONFIRMED.**
- Line 2272 says no two extractions are in flight together. Lines 2257 to 2258 say `comfy-client`
  may run in parallel with any step above.
- Lines 1057 and 1270 cite `RemoteWinsWish` at `sync_engine.h:139`. The real location is
  `D:\projects\xmas\qt\src\sync\sync_engine.h:124`. The function exists; the citation is stale.
- Line 1537 says `published_media` lands in Phase 1. Line 1622 lists it under "does not ship". Say
  that the schema lands unused.

### C.5 What held up under attack

The reviewers verified these and found them correct. They are listed so a later reader does not
re-open them.

- Section 2's method, and the gate number it reports.
- Section 6.2's repairs, and Section 6.7's plane definition.
- The cardinality proof in Section 6.3b.
- Phase A section A.3 on the untrustworthy downs, and Phase A section A.4 on the `012` against
  `1786677406_*` ordering hazard. Both are correct and specific, and both become a step and a done
  condition.
- The revision-plus-three-way-merge detection design in Section 6.9.1. It is right-sized for a
  single-authority topology.
- The measured numbers in Section 6.5, against `D:\projects\tripplanner\tools\verify.ps1`.
- Every Section 6.6 citation into the Health Tracker and Kelby's Christmas: `result.h`,
  `isynclocalstore.h:66-70`, `sqlsynclocalstore.cpp:508-520`, and `syncengine.cpp:51`.
- The forbidden branch at `artwork.pb.js:68-71`, the T1 update rule, the Scope B membership, the
  `verify.ps1` rule audit behavior, the bootstrap superuser authentication, the absence of `scope`
  in the three export, review, and worker tools, the `deliver-notices.mjs` error behavior, the
  `reminders_eval_lib.js` line references, the `idx_artworks_live` partial unique index, the
  autodate coverage, the `FixtureTrip` references, the nested `QEventLoop`, the `prefetchOtherDays`
  loop, the `scope_lib.js` dispatch half, the `after_write_lib.js` twin assertions, and the
  `stableStringify`, `sha256Hex`, and `seasonFromDate` triplication.

### C.6 Traceability of the Critical and High gap rows

The table maps each gap row to the step that closes it and to the done condition that proves it
closed. "Unclosed" means no step closes the row.

| Gap | Step | Done condition | Verdict |
|---|---|---|---|
| C13 Critical | none | none | **Unclosed.** See R4. |
| C17 Critical | none | 11, and no step builds `EXPORT_OF` | **Unclosed.** See R7. |
| C1 Critical | 1.1 | 3 | Step yes. Proof broken. See R14. |
| C16 Critical | Phase A | A1 to A4 | Good. |
| C14 Critical | 0.6 | 1 | Good. |
| C15 Critical | 0.7 | none | Step yes. No proof. |
| C2 | 0.1 | none | Already fixed in the tree. See R8. |
| C3 | 1.2 | 4 | Good. |
| C4 | 0.2 | none | Already fixed in the tree. See R8. |
| C5 | 0.3 | none | Already fixed in the tree. See R8. |
| C12 | 1.4, 1.7 | 8 | Good. |
| C19 | 0.11 | none | Step yes. No proof. |
| C20 | 0.12 | none | Step yes. No proof. |
| C21 | 0.8 | none | Step yes. No proof. |
| C22 | 0.9 | none | Step yes. No proof. |
| C23 | 0.10 | none | Step yes. No proof. |
| C24 | 1.22 | none | **Resolved.** Phrase grep locked. Persist paths stay. |
| C25 | 1.5 | A5 | Good. |
| C26 | Phase A section A.3, accepted, not fixed | none | Acknowledged only. |
| C27 | none, and absent from the Phase 1 wave table | none | **Unclosed.** See R7. |
| C28 | 1.18 | none | **Resolved.** Step 1.18. |
| C29 | none | none | **Unclosed.** |
| C30 | 5.4, discussed, no test row | none | Weak. |
| C37 | out of plan by declaration | none | Kelby action. No date. |
| C38 | 5.2 | 19 and 20 | Proof stale. See R33. |
| S1 | Phase 2 | 9 | Proof broken. See R14. |
| S2 | 3.1 | none | No proof. Phase 3 has no done list. See R5. |
| S3 | 1.21 | none | **Resolved.** `scope_lib.js` deleted. Membership I/O and dispatch are separate files. |
| S13 | Phase 2b | 10 | Good. |
| S14 | 1.19 | none | **Resolved.** Schema landed. `idx_artworks_live` untouched. |
| S15 | 1.6, plus Phase 4 negatives | 11 | The screening implementation has no step. |
| S16 | note at line 2083 only, no step row | 6 | Step missing. See R15. |
| S17 | 0.7 and 0.8 fix behavior, not structure | none | Partly unclosed. |
| S18 | 2b.3 | 9 | Proof broken. See R14. |
| S19 | 2b.2 | 10 | Good. |
| S20, S21 | 3.7 | none | No proof. See R5. |
| S22 | 3.10 | none | No proof. See R5. |
| S23 | 3.8 | none | No proof. See R5. |
| S24 | 5.5 pass 1 | 18 | Proof weak. See R32. |

**Steps that close no gap row:** 0.4, 1.8, 2.3, 3.3, 3.4, 3.9, 4.1, 4.2, 4.3, 5.0, 5.1, 5.2, 5.3,
and 5.6.

**Done conditions that no step produces:** 11, `EXPORT_OF`. 12, D3, external. 17, self-declared not
a condition. 20, the withdrawn layer.

### C.7 What the next session should decide first

These three come before the rest. Each one changes the shape of the plan.

1. **R1.** Cut the plan to the runway. Every other schedule finding follows from this one.
2. **R8.** Refresh Section 5 against the working tree. The gap register drives the plan, and three
   of its rows are already closed.
3. **R6.** Define the client write path. Section 6.9 cannot be assessed until it exists.


APPENDIX D -- KELBY'S NOTES.

**All four notes are resolved as of 2026-08-15.** Each note is kept verbatim, and each carries a
pointer to the section that now holds the work.

| Note | Status | Where it landed |
|---|---|---|
| D.1 Join codes are a mess | **Resolved** | §12 decision D13. §8 table 1.A drops `join_codes` and adds `invites` at T5. §8 steps 1.7 and 1.8 add `POST /api/tp/invite` and `POST /api/tp/register`. The contract carries it at §5 and §7.5. The code proves the device and grants no scope by itself. |
| D.2 It is not always a cruise | **Resolved** | §12 decision D14. §8 Phase G is the work: the `day_kinds` and `place_kinds` packs, the three renames, the six hook libraries stripped of `kind === "port"`, and a road-trip fixture. Gap C43 carries the evidence. |
| D.3 Build the voice capture library now | **Resolved** | §12 decisions D16 and D17. §8 step 5.4 is `media-capture`, covering photo, voice, and video in one library. §8 step 5.5 is `speech`, covering transcription. Both ship for this trip, and Phase 4 adopts both. |
| D.4 Add libraries for the dad2023 dependency | **Resolved, as two libraries** | §8 step 5.7 is `comfy-client` for image generation, already built and now adopted. §8 step 5.6 is `local-ai` for Ollama. One library per protocol, because the two share nothing but a host name. The request carries a media kind, so video and voice generation join as a kind rather than a library. §12 decision D19 rules on the mechanism Kelby asked BLUE to consider and not automatically adopt: **the client never posts a generation request.** The hero and occasion code is not the model; §7 gaps C40, C41, and C44 record why, and §8 steps 2.2, 2.7, and 2.8 repair it. |

**The one note BLUE answered with a "no".** Kelby asked BLUE to consider a client that sends the
server a media kind, a prompt, and an id, and then receives the artifact by id. BLUE considered
it and rejected it. It puts a provider host, a model name, and a prompt on a device that must
work with the radio off, and it opens a second write path past the access kernel. The client asks
for an artifact by key and receives it through the existing manifest path. §12 D19 records the
ruling and its reason.

Spec calls for Join codes:  This is too complicated.  Simpler:  Kelby sends UserX a link to the installable apk/exe, with a username and an invite code.  UserX installs.  The app asks for the user name and invite code on setup first time, which the User punches in.  Done for that device.  If UserX wants to install on another device, they can either generate a new invite code on their first device or get another one from Kelby.  UserX can also invite UserY from UserX's app by generating a username and invite code and sending to UserY with a link to the installer. If you have a better approach, I'm fine with it, but what's in the spec is a mess.

Product spec 6.4.8 These domains seem to suggest that it's always a cruise.  Many trips will not be.  We need something broad or flexible enough to handle any kind of trip -- plane & hotel, road trip, train, etc.  Fix both spec and tdd to account for that.

Create the static voice capture library now; don't revisit at phase 4.

Add an additional one or two static libraries that relate to the fact that we depend on Dad2023 for local AI work in two ways -- image generation through ComfyUI and LLM work through Ollama.  Recommend a way to do that, whether one library or two.  (More AI can be added later, such as video, voice, etc., so leave it open to that.)  consider, but don't automatically adopt, a mechanism where the client sends the server a request that has the type of media requested, and the prompt, and perhaps an ID, and then the client async receives the media with the ID so it can do what it will with it.  TripPlanner does this now with Today Hero images, Today Hero captions, and with Occasion images, but Occasion images doesn't seem to display images successfully right now and has had many problems, while Heros seem to work better but I'm not sure they are doing it as well and efficiently as they should and I'm not sure the code is well written/organized.  So consider, but don't automatically adopt, the approach that the heros and occasions code handles it.  Diet is generating images reasonably well also, but again, I'm not sure it's good code.

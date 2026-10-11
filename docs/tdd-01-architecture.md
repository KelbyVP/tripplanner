# TDD 01 - Architecture consolidation

**Status:** live plan. Waves 1–4 done. Wave 6 (autodate, derivation engine, `tools/` CLI unify)
committed on `recovery/i3-rewire-2026-08-22`, `master` HEAD still `ebf03bb`. Production migrated
to `012_autodate.js` on 2026-08-23 (`docs/autodate-migration-runbook.md`, now EXECUTED); K2b is
closed. Wave 5 (brief 10, day identity) is done — 5 PRs on `brief-10/day-identity`, one PR open
against `master`, not yet merged. Wave 6 screen work has started: brief 11 (occasion diary) is
done — 4 PRs on `brief-11/occasion-diary`, one PR open against `master`, not yet merged. Next is
brief 12, once brief 11 merges.
**HEAD:** `ebf03bb` on `master` (Merge PR #54, docs copy-up after Wave 3–4).
**Author:** BLUE, 2026-08-14. Last amended 2026-08-23, docs cluster `tdd` (recovery pass).
**Governs:** `host/pb_hooks/`, `host/pb_migrations/`, `host/tools/`, `host/tests/`, `kit/`, `client/`, `features/`, `app/` (repo-root `tools/verify.ps1` and `tools/verify-ui.ps1` stay)
**Touches:** `D:\Projects\Diet` (KVP Health Tracker) for the shared libraries in §6.6 only
**Authority:** this file owns the plan and waves. Design-brief PR Plans own remaining screen steps. `access-control-contract.md` owns rules. `product-spec.md` owns product. `CLAUDE.md` owns working agreements.

**Supersedes:** Brief 06 A01 no-network, because Plane 4 gives the client a store and a sync engine. product-spec §17.3 deferral of the 10-library extraction, because §6.6 extracts now. Design brief 06b K2 (client as primary requester), because §6.3 keeps generation on the server.

**Standing client rule until Phase 3 step 3.6:** design brief 06b K1 still forbids a store, an installer, device registration, and full sync on the shipped client. This document designs all four. None of them ship until 3.6 supersedes K1 by name.

---

## 1. Why this document exists

Kelby asked for the target architecture and the plan that takes the code there. The ship sails **2026-09-26**. Every phase in §8 lands before that date (D15). Write absolute dates here, never an interval from today.

---

## 2. Live tree

| Fact | State |
|---|---|
| Branch / HEAD | `master` `ebf03bb` (PR #54). Wave 6 work (below) is committed on `recovery/i3-rewire-2026-08-22`, not yet merged to `master`. |
| Wave 6, committed off `master` | Steps **1.2 autodate** (plus its comparator tail, gap C46), **1.5**, **2.1**, **2.2**, and **2.4** are done and gate-green, committed on `recovery/i3-rewire-2026-08-22`. Server gate: `assertions 1631/1631`, `coverage line 99.75 branch 95.6` — up from the pre-incident baseline of `1621/1621`, `99.66/95.43`. Production **is migrated**, 2026-08-23: `docs/autodate-migration-runbook.md` ran, `:8091` carries `012_autodate.js`, all 33 collections have `created`/`updated`, captions can republish. Backup and rollback point: native PocketBase backup `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes). |
| Incident, 2026-08-22 | A working-tree discard reverted tracked files (`catalog.js`, `after_write_lib.js`, `artwork.pb.js`, and the seven superseded hook twins) to `master` HEAD, losing the just-landed I3 rewiring; untracked files (the `pipeline/` engine, `012_autodate.js`, the `host/tools/asset-*-lib.mjs` trio, `host/tools/lib/row-order.mjs`) survived because a discard cannot touch what git does not track. Recovered on `recovery/i3-rewire-2026-08-22` by re-doing the lost wiring on top of the surviving engine; final assertion count (1629) is higher than the pre-incident count (1621), not merely restored. |
| Wave 1 | **Done.** Phase P steps P.0–P.5 and stage 2: GitHub PRs 16–24. Models under `app/assets/models/` (`yunet`, `sface`, `ocec`, `probe_face.jpg`). Android kit at `app/android/`. |
| Wave 1 | **Done.** Phase A depth 1: `docs/phase-a-depth1-2026-08-20.md`. `data.db` sha256 `a378bb2357aec91322e40287e09a76dbf1127e1713449b05018a505ccba25bb1`. |
| Wave 2 | **Done.** Phase 0 steps 0.1–0.7 and 0.9–0.13: GitHub PRs 34–45. Step 0.8 / C10 already writes generated `run-deliver-notices.ps1` to `%ProgramData%\TripPlanner`, not `tools/`. |
| Wave 3 | **Done.** Phase A depth 2: GitHub PRs 46, 47, 50, 52. Manifest `docs/phase-a-depth2-2026-08-21.md` (superseded by `docs/phase-a-depth3-2026-08-23.md` after the `012` migration — see below). A.5 log `docs/phase-a-depth2-restore-2026-08-21.md`. `host/tools/verify-prod.ps1` exists. |
| Wave 4 | **Done.** Phase 3 steps 3.1–3.4: GitHub PRs 48, 49, 51, 53. `ITripRepository`, async `IAssetTransport`, `AssetChannel`, `TripPlannerNetwork` split. |
| Wave 5 | **Done.** Brief 10, day identity: 5 PRs on `brief-10/day-identity` (off `master` `1c1c01b`, PR #55). `DayIdentityRow`/`DayIdentityProject`/last-good cache; `kDayIdentityDescriptor` + `DayTripRepository`; the descriptor wired into `ArtworkSession` and env (`TP_TRIP_ID`, loopback); `TodayViewModel` identity chrome bound to the repository; artwork/captions keyed from the repository with `ITripRepository` widened (`days()`/`trip()`/`identityDays()`) so `prefetchOtherDays` walks the live calendar. One PR opened against `master` for the branch; not merged. Gates at branch tip: server `assertions 1677/1677 coverage line 99.75 branch 95.56 clones 0`; client `tests 22/22 coverage line 99.07 floor 99`. |
| Wave 6 (screen) | **Done.** Brief 11, occasion diary channel: 4 PRs on `brief-11/occasion-diary` (off `master` `69b54c4`, after brief 10 / PR #56 merged). PR 1: `host/pb_migrations/014_occasion_display_fields.js` (`occasions.eyebrow`/`occasions.detail`), `OccasionMapper` (ship-time format, `Occasion.kind`/`Occasion.end`, derived `critical`, Brief 05 K13 sort). PR 2: `OccasionDescriptor` on `AssetChannel` (no new channel class), wired into `ArtworkSession` and `DayTripRepository`, cache-first/request-second. PR 3: `TodayViewModel::notifyAll()` calls `paintDiary()` ahead of the Brief 10 chrome; no channel setter, `ensureDay()` call, timer, or request added. PR 4: `DayTripRepository` owns the K23 prefetch walk and the K24 60 s refresh, `occasion-list` pipeline-log line; `TodayViewModel` still repaints only on `changed()`. One PR opened against `master` for the branch; not merged. Gates at branch tip: server `migrations 13/13 collections 33/33 ruled assertions 1686/1686 coverage line 99.75 branch 95.54 clones 0`; client `tests 25/25 coverage line 99.02 floor 99`. Two K10 constraints named, not silently resolved: the brief's critical rule (`CRITICAL_KINDS = {"transit"}`) cannot single out the return-to-ship row alone, because `port.transit.ashore` and `port.transit.return` share kind `transit` and `occasions` carries no discriminating column — a live port day paints both red, not one; and `mapOccasionItems`'s pinned signature carries no `all_aboard` parameter, so K10's second leg (start matches the day's all-aboard) is implemented and unit-tested but untested on the live path until Brief 12 adds `days.all_aboard`. |
| Coverage | Gate include list is generated from the tree. Floor stays 99 line / 95 branch. Step 0.11 closed the climb. |
| Not current work | Draft GitHub PRs 25–33 (capture/memories) jumped ahead. |
| Next | **Wave 6 screen work continues:** briefs 12–18, per each brief's PR Plan, once brief 11 merges. Do not start 3.5 / 3.6 (store/sync). |

---

## 3. Verdict

**The declarative layers are good. The imperative layers grew by copying.**

Keep: migrations as the only schema, `RULES` templates T1–T5, `catalog.js` dispatch tables, versioned pack twins.

Live defects the remaining waves close:

1. **Enforcement sits on the wrong hook.** Scope stamping, immutability, and after-write checks run in `*Request` hooks. `app.save()` skips them. Phase 1 moves the kernel to model hooks.
2. **Each new subject type is a new pair of files.** Brief 08 promised a table row. Phase 2 folds the copies into one engine plus descriptors.
3. **The client data layer starts at 3.5.** `ITripRepository` and `AssetChannel` are on master (Wave 4). ViewModels depend on the repository. Store and sync are 3.5 / 3.6 (Wave 9).

---

## 4. The six invariants

| # | Invariant | Source |
|---|---|---|
| **I1** | Every **scoped** row belongs to exactly one scope. The row's rule template decides visibility, and no template widens past scope membership. Enforcement does not depend on the write path. | product-spec §2.3, §14.7 |
| **I2** | The local database on the device is the source of truth. The interface never waits on a network. | product-spec §13.1, app-spec §1.3 |
| **I3** | A new subject type is a table row. A new media type is a table row. A new asset type is one descriptor module against a fixed contract. A new collection is a `define()` row plus a rule template, and that much is code. | catalog.js `ARTWORK_OF` / `CAPTION_OF`, CLAUDE.md, design-brief-08 K5 |
| **I4** | Business rules live in pure functions. I/O lives at the edge. | CLAUDE.md (hooks split pure from wired) |
| **I5** | Anything that can fail fails loudly. No path fails open. | CLAUDE.md, product-spec §2.3 |
| **I6** | No derived artifact crosses a scope boundary. Every export, bundle, album, and backup names exactly one scope. An unclassified collection is never exported. | product-spec §7.7, §14.6 |

I1, I5, and I6 are security invariants.

**I6 reads by flow direction (D20).** A person attribute, such as a face signature, may cross a scope boundary. A scope-derived artifact may not. The face signature is computed only from a person's enrollment photos.

**I1 is a ceiling, not an equality.** T2 narrows write to the author, T3 to an owner, T4 keys list/view on `created_by`, T7 (Phase 1) keys `devices` on `user`. **T5 is the one exception to the first sentence:** a T5 row carries no scope and every T5 rule is null. Plane 3b depends on that. A collection that carries a scope obeys the first sentence without exception.

**I5 names a failure channel per context.** A hook throws. A tool exits nonzero. A client path surfaces a message the traveler can read. Catch-log-`e.next()` never satisfies it.

**I6 covers what I1 does not.** Tools authenticate as `_superusers`, so API rules do not constrain exports. I6 is the missing rule; §6.8.6 is the chokepoint.

**I3 binds the client too.** One hand-written channel class per subject is the same defect as one hook library per subject. Target: one `AssetChannel(descriptor)`.

A client-side permission check is a UI affordance, never a security claim. The server decides. A 403 must surface a visible message, per I5.

### 4.1 Design against accidents, not adversaries (D11)

TripPlanner is a private app for four named people. A control that stops one traveler from seeing another traveler's private data by mistake earns its place. A control that defends against someone who already holds a machine Kelby controls does not.

Calibrating examples: update-signing cut to four layers (D10); I6 kept, because a private scope reaching an album is a permanent accident.

**This principle does not weaken I1, I5, or I6.**

---

## 5. How the current architecture measures against the invariants

Snapshot against master `732c2b0`. Phase 0 closed the fail-open bugs in the four shipped subsystems. Remaining breaks sit in Planes 1, 3, 4, and 8.

| Invariant | State | Remaining |
|---|---|---|
| I1 | Improved | Step 1.1 closed C1/C24: `denorm.pb.js` model hooks stamp and enforce scope on every write, including `app.save()`/`app.delete()`. Steps 1.2's rev/contested tail, 1.3, 1.4 and 1.6-1.20 are **done in the tree** (migration `020`), and `applyCreateRequest` no longer authors the "scope is required" 400 - the model hook does, and it fires for an `app.save()` too. What is left on the `*Request` hooks is the auth-dependent half alone: the `created_by` stamp, the superuser-must-name-an-author rule and the caller-membership refusal. None of the three can move, because `core.RecordEvent` carries no `auth`. Client pack checklist still keys membership while T1 write needs editors. |
| I2 | Not started | Client loads `client/fixtures/escape_day6.json`. ViewModels hold `FixtureTrip*`. Nested `QEventLoop` at `QNetworkArtworkTransport.cpp:42-44`. Autodate is closed **in the tree** — `define()` owns `TIMESTAMPS`, `012_autodate.js` adds and backfills the pair, all 33 collections carry it — but production has not been migrated, so C3 is live on `:8091` until `docs/autodate-migration-runbook.md` is run. |
| I3 | Closed | One engine in `host/pb_hooks/pipeline/`, one wired half in `derive.pb.js` for every subject AND every asset type. Both per-subject artwork libraries, both artwork wrappers, `days_caption_lib.js`, `days_caption.pb.js` and `occasions_caption.pb.js` are deleted; no subject branch left in `artwork.pb.js`. A new subject type is a catalog row; a new asset type is one descriptor, refused at boot by `contract.js` if it promises a field its collection lacks. Phase 2.4 closed the tools/ CLI layer too — `host/tools/asset-lease-lib.mjs`, `host/tools/asset-review-lib.mjs`, `host/tools/asset-export-lib.mjs`, `host/tools/caption-hooks.mjs` share the state machine and plumbing; `host/tests/tools/twin_parity.test.js` is the structural gate. This is a *partial* unify by design — per-asset render/generate bodies, `planExport`/`planCaptionExport`, and the provider directories stay separate (K7, K25/K26). `host/tools/register-caption-worker.ps1` now exists opposite `register-artwork-worker.ps1` (both thin callers into `host/tools/register-asset-worker.ps1`); the S1 tail is closed. Gap C46 (comparator tiebreak) is **closed** — see its row below; the "2 call sites" this row used to cite was itself wrong, corrected there. The asset-level tools/ half of I3, Wave 6 Phase 2.2, is now also **closed**: `reclaimExpired` / `canLease` / `claimableFilter` / `parseParamsJson` / `shouldContinueLoop` are shared from `host/tools/asset-lease-lib.mjs`; `formatSummary` / `parseReviewFlags` / `rejectPayload` / `summarize` are shared from `host/tools/asset-review-lib.mjs`; `nextBundleVersion` is shared from `host/tools/asset-export-lib.mjs`; `leaseExpiry`'s 10-vs-20-minute divergence is an adapter over the shared function, not a second body. `host/tests/tools/twin_parity.test.js` gained a per-pair assertion that each twin imports its shared engine module, so a `DIVERGENT` citation can no longer mask an un-imported copy. The rename blind spot is now closed too: `jscpd` (item 9, wired into `tools/verify.ps1`) catches a copy hidden behind a rename via body similarity, where `twin_parity.test.js`'s export-name intersection check could not see it. |
| I4 | Mixed | Server `*_lib.js` / `*.pb.js` split mostly holds; `reminders_eval` is now split (`reminders_eval_lib.js` + `reminders_eval_io.js`). Client ViewModels still do I/O. |
| I5 | Improved | Phase 0 closed C15, C19–C23, C32–C34. Remaining: C8 (rule audit vs empty only), swallowed paths that Phase 1/2 still own. |
| I6 | Broken | Tools as `_superusers`. Export libraries have no `scope`. One flat client manifest. No `backup_targets`. |

---

## 6. The target architecture

A plane number is an identifier, not a layer.

| Plane | Job | Section |
|---|---|---|
| 1 | Access kernel. Who may see, write, and delete each row. | §6.1 |
| 2 | Dispatch engine. Route a write to its checks, from a table. | §6.2 |
| 7 | Domain rules. Pure business logic over domain values. | §6.7 |
| 3 | Derivation pipeline. Subject row to derived asset, one engine, N descriptors. | §6.3 |
| 3b | Enrichment. Many sources to one folded fact. Shares lease and worker only. | §6.3b |
| 4 | Client data layer. Answer the ViewModel from local state, always. | §6.4 |
| 8 | Media. Capture, screening, consent, promotion, albums, per-scope backup. | §6.8 |
| 5 | Verification. Wraps every plane above. | §6.5 |
| 6 | Shared libraries across the four KVP codebases. | §6.6 |

§6.9 is a mechanism, not a plane. It spans Plane 1 schema, Plane 4 repository, and the adopted `sync` library.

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
   ============================|===========|=====================
   server                      +-----------+
                        |  Access kernel            |   <- Plane 1
                        |  Dispatch engine          |   <- Plane 2
                        |  Domain rules (pure)      |   <- Plane 7
                        |  Derivation | Enrichment  |   <- 3 / 3b
                        |  Migrations (schema)      |
   Plane 8 spans client and server. Plane 5 wraps all. Plane 6 feeds 4 and 8.
```

### 6.1 Plane 1 - the access kernel

**Job:** decide who may see, write, and delete each row.

**Enforcement moves to model-level hooks.** `onRecordCreate`, `onRecordUpdate`, and `onRecordDelete` fire for every write, including `app.save()` and `app.delete()`. Delete is a write (C24).

| File | Contents |
|---|---|
| `host/pb_hooks/scope_lib.js` | Pure. Membership, visibility, stamp, immutability, delete admission. |
| `host/pb_hooks/denorm.pb.js` | Thin. Registers the three model hooks for every scoped collection. |

**Step 1.1 landed.** The two files above are the access plane; the `access/` directory in the original plan was not created, because `scope_lib.js` and `denorm.pb.js` already were those two files and renaming them would have been churn with no reader. `scope_lib.js` split as planned: membership stayed, dispatch moved to Plane 2, and the Brief 01-05 check bodies moved to `after_write_lib.js`.

Only the auth-independent half of the kernel could move. `core.RecordEvent` carries `app`, `context`, `record` and `type` - no `auth`, no `hasSuperuserAuth()`, no `requestInfo()`, no `collection` - so the membership check and the `created_by` stamp stay on the request hook, and a model hook reads its collection through `record.collection()`. The two levels are disjoint rather than layered, so no check runs twice; `host/tests/access/kernel_single_run.test.js` counts invocations to hold that.

Plane 1 owns `collection_rules.js` until Phase 5 moves it to `pb-rules`. Target ~200 lines.

Request hooks keep one job: reject a client-supplied field. `requestBody(e)` does not exist on a model hook.

**Schema this plane requires:** `created`/`updated` on all 33 collections through `define()`. A delete outcome on every `rel()`. Retire `host/pb_migrations/1786677406_updated_artworks.js`. One blanket `cascadeDelete` is the wrong repair (D11). Every parent relation names one of:

- **cascade** — child has no meaning without the parent
- **block** — consent, identity, or unrecomputable observation
- **null-and-tolerate** — child outlives the parent; readers accept a null parent

| Relation | Outcome |
|---|---|
| `devices.user` | block |
| `segments.trip`, `days.trip`, `occasions.day`, `activities.occasion` | cascade |
| `activities.place` | null-and-tolerate |
| `travelers.user` | block |
| `documents.traveler` | null-and-tolerate |
| `med_plans.traveler` | block |
| `expenses.trip`, `expenses.day`, `expenses.payer` | null-and-tolerate |
| `cash_plans.trip` | cascade |
| `items.traveler` | null-and-tolerate |
| `outfits.occasion` | cascade |
| `outfits.traveler`, `outfits.items` | null-and-tolerate |
| `quota_targets.pack` | cascade |
| `memories.day`, `memories.device`, `memories.source_memory` | null-and-tolerate |
| `album_media.album`, `album_media.memory` | cascade |
| `share_proposals.memory`, `share_proposals.target_scope` | block |
| `conflicts.participants` | null-and-tolerate |
| `device_clocks.device` | block |
| `device_clocks.segment` | null-and-tolerate |
| `facts.source` | null-and-tolerate |
| `sync_log.device` | null-and-tolerate |

### 6.2 Plane 2 - the dispatch engine

**Job:** route a write to checks and denormalization, from a table.

This is `catalog.js` plus the AFTER_WRITE engine, which **has moved** out of `scope_lib.js` to `host/pb_hooks/dispatch/after_write.js` (step 1.1, gap S3). A new check registers there and its body goes in `after_write_lib.js`. Validate every table (`ARTWORK_OF`, `CAPTION_OF`, later `ENRICH_OF`, `EXPORT_OF`) through one generic function. Collapse the two 36-line after-write twins into one parameterized function.

### 6.3 Plane 3 - the derivation pipeline

**Job:** turn a subject row into a derived asset, asynchronously, reproducibly.

Artwork, captions, try-on, and drafted journal entries are one machine. Enrichment is not (see §6.3b).

**One engine, N descriptors — built. Enqueue only.**

`host/pb_hooks/pipeline/` holds seven modules and one wired half:

| Module | Owns |
|---|---|
| `contract.js` | `TIMESTAMPS`, `assertDescriptor`, `assertAgainstSchema`, `assertCatalogTable` |
| `descriptors.js` | `ARTWORK_DESCRIPTOR`, `CAPTION_DESCRIPTOR`, `ALL`, `ENQUEUE` |
| `resolve.js` | pure projection, key, dirty, and coercion helpers |
| `load.js` | the only module that reads `app` |
| `context.js` | the trip-wide envelope (Brief 09 K23) |
| `coalesce.js` | pure `decide`, both policies |
| `enqueue.js` | `buildFacts`, `enqueue`, `runAll` |
| `derive.pb.js` | the single wired half, ~40 lines, no subject or asset name in it |

A subject type is a row in `ARTWORK_OF` or `CAPTION_OF`. An asset type is one descriptor. There are no `days_*` / `occasions_*` enqueue files, and `artwork.pb.js` has no `collection === "occasions"` branch.

The four occasions-only pieces that used to justify the second artwork copy became catalog data: `loadDayRow` → `spec.parent` + `load.loadParent` (with a per-relation `onMissing` policy, so the parent read stays fail-open while `loadLiveRows` stays fail-closed, gap C4); `promptLib.getUniqueID` → `resolve.valueOf(row, "id")` applied to every subject; `enrichOccasionFromDay` → `spec.parent.merge` + `load.mergeParent`; `contextFromOccasion` → deleted, `contextFromSubject(row, spec)` reading `spec.context` and `spec.composition`.

Everything Brief 09 needs that Brief 08 does not is a descriptor slot, not a branch: `partitionField` (the trip that narrows a repeating date key, K6), `liveStatuses` / `lastGoodStatuses` (pending only, so a last-good sentence coexists with a refresh, K25), `coalescePolicy` (`restamp-and-supersede` against artwork's `skip-if-live`), `contextShape: "envelope"` with `CAPTION_OF.days.sources`, `snapshotField`, `requiredValues`, `identityFields`, and `CAPTION_OF.days.dirtySignals` (K27). `coalesce.decide` implements both policies and raises on a third, so neither side can silently inherit the other's default.

`contract.assertDescriptor` / `assertAgainstSchema` / `assertCatalogTable` run from `after_write_lib.validateCatalog`, which `denorm.pb.js`'s `onBootstrap` reaches. A descriptor that promises a field its collection lacks is a **boot failure**, not a review miss. That is the autodate class, and it is the reason this design was chosen: the sort key must be provably present in the schema it sorts.

The two other consumers were pulled onto the same code rather than left as a second implementation: `caption.pb.js`'s create-request path uses `resolve.project` and `context.build`, and `host/tools/caption-request-lib.mjs` makes its coalescing decision with `pipeline/coalesce.js` driven by `CAPTION_DESCRIPTOR`.

**Render, review, lease, and publish are not descriptor-driven — they never will be; they are pulled onto shared `host/tools/` modules instead, and step 2.4 did that.** `host/tools/artwork-*.mjs` / `host/tools/caption-*.mjs` are no longer hand-paired copies: the lease/claim/reclaim/token engine and queue skeleton (`host/tools/asset-lease-lib.mjs`), the review CLI parse/summarize/dispatch (`host/tools/asset-review-lib.mjs`), the export `pickPublishSet` / `nextBundleVersion` / atomic manifest write (`host/tools/asset-export-lib.mjs`), and the hook-loading boilerplate (`host/tools/caption-hooks.mjs`, mirroring `host/tools/artwork-hooks.mjs`) each live once; both twins re-export rather than re-implement. `artwork-cli-bootstrap.mjs` was already the shared bootstrap and needed no change. `host/tests/tools/twin_parity.test.js` is the structural gate: it computes, per pair, the intersection of exported names and requires each shared name to be the same function object or to sit in a `DIVERGENT` allowlist that cites its brief clause and cannot silently rot (an entry naming an export no longer shared on both sides fails too). A real bug fell out of doing this: caption's `writeManifest` used a plain `writeFileSync` where artwork used tmp-then-rename, so an interrupted export could leave a truncated manifest; both now route through `writeJsonAtomic`.

Brief 09 K15/K17 forbid merging the worker flag parser and `--override` semantics, so that boundary is deliberate and stayed separate: `parseWorkerFlags` vs `parseCaptionWorkerFlags` differ by *name*, not just body, so the parity gate's export-name intersection cannot see them — a future hand-copy hidden behind a rename would not be caught by this gate. Also deliberately separate, each a `DIVERGENT`-cited or simply distinct file: artwork's single-attempt render + `attachFile` vs caption's `generateLoop` (K25/K26); `planExport` vs `planCaptionExport`; the two provider directories; `artwork_prompt_lib.js` vs `caption_lib.js` (K7). `artwork.pb.js` and `caption.pb.js` also still hand-stamp their own field lists onto a caller-supplied record on the create-request path; that is symmetric and pre-existing, and belongs to 2.3.

`host/tools/register-caption-worker.ps1` now exists opposite `register-artwork-worker.ps1`, both thin callers into the new `host/tools/register-asset-worker.ps1` (env lookup, node discovery, generated runner, trigger, settings, principal, shared once); nothing was registered or run on SERVER-2019, only script files changed. Gap C46 — the pipeline comparators had no deterministic tiebreak — is now closed: `host/tools/lib/row-order.mjs` supplies `byFifo`/`byRecency`, and the fix found the "call sites needing the fix" was six, not two — `pickRequested` and `pickPublishSet` were authored in `asset-lease-lib.mjs` / `asset-export-lib.mjs` but never wired, so the four twins (`artwork-worker-lib.mjs`, `caption-worker-lib.mjs`, `export-artwork-bundle-lib.mjs`, `export-caption-bundle-lib.mjs`) still ran their own unordered copies. All four now call the shared comparator. See the C46 gap row for the full account, including four more untiebroken sorts the sweep found outside the pipeline.

**Try-on (third descriptor)** needs `source_media[]` + `input_sha256`, likeness consent in `validateRequest`, and `TRYON_OF` fields. Machine binding is an adversary control (D11) and is out. **The first three are in the tree** as of step 2.9: `018_likeness_consent.js` adds all four columns and `likeness_lib.js` enforces consent plus provenance from `AFTER_WRITE.artworks`, so the descriptor is the only piece left and it cannot be added without them.

**The client never posts a generation request (D19).** It reads approved bytes for a key it already computed, asynchronously, sha256-gated. `AssetChannel` has one verb: fetch what is approved for this key.

### 6.3b Plane 3b - enrichment

**Job:** fold many source claims into one current fact.

Plane 3's `idx_artworks_live` unique index is exactly the constraint enrichment must not have.

| Axis | Plane 3 | Plane 3b |
|---|---|---|
| Cardinality | one live asset per role | many claims on one key must coexist |
| Trigger | subject write via `AFTER_WRITE` | source arrival; no subject written |
| Output | bytes or text | recomputed aggregate |
| Gate | person reviews | confidence, agreement, age; no person |
| Scope | `artworks` is T1 | `facts` / `sources` are T5 |

Reuses `lease.mjs` and `worker.mjs` only. Stages: `ingest` → `parse` → `extract` → `aggregate` → `serve`. `catalog.js` gains `ENRICH_OF`. Two triggers: a source arrives; `ruleVersion` changes (re-fold stored claims, fetch nothing).

Schema gaps: no `claims`; `facts.source` is `maxSelect: 1`; no `ships`/`decks`/`cabins`. Licensing lives in `license_lib.js` (Plane 7): `mayStore`, `mayRedistribute`, `attributionFor`. Store-time and export-time checks. Same export chokepoint as I6 (§6.8.6).

### 6.4 Plane 4 - the client data layer

**Job:** answer the ViewModel from local state, always.

```
ITripRepository            <- ViewModels depend on this and nothing else
  FixtureRepository        <- today. Look-lock and tests.
  LocalStoreRepository     <- the durable tier. Source of truth per I2. Landed
                              at 3.5 as the store under DayTripRepository's
                              last-good, not as a second repository class; the
                              library is kvp_store's FileRecordStore, not SQLite.
  SyncEngine               <- background. Never on the read path. Library at 5.3,
                              registry and writer's side at 3.6. The push half
                              landed 2026-09-05 (I-2): host/SyncPushChannel
                              drains WriteQueue to POST /api/tp/sync/push. There
                              is still no pull half and no device registration.
IAssetRepository
  AssetChannel(descriptor)
    IAssetTransport        <- async. Signals, not QEventLoop.
TimeDomain / LayoutService / ActionRegistry / PreDownloadPlanner / IPlatformServices
```

Platform target is settled (D6): Windows and Android, one codebase. Form-factor items are architecture: §6.4.4, §6.4.5, §6.4.13, §6.4.14.

Sync authenticates as the device-owner token, never `_superusers`.

#### 6.4.1 `ITripRepository`

`client/ITripRepository.h`. Abstract, no `QObject` base. Sibling `TripRepositorySignals : QObject` carries `changed()`. **On master** (Wave 4 step 3.1). Design brief 17 is the first consumer of writes.

```cpp
enum class Source { Fixture, LastGood, Live };
enum class SyncState { Idle, Checking, Ready, Offline, Failed };
enum class WriteState { Queued, Sent, Settled, Conflicted, Rejected };
struct RepoError  { QString code, subject, detail; };
struct FieldWrite { QString collection, uuid, field; QJsonValue value; qint64 baseRev; };
struct WriteReceipt { QString writeId; WriteState state; RepoError error; };

virtual const TripSnapshot &snapshot() const = 0;
virtual const DayRow *visibleDay() const = 0;
virtual QVector<Occasion> occasions() const = 0;
virtual bool selectDate(QDate) = 0;
virtual bool selectPrevDay() / selectNextDay() / selectLiveDay() = 0;
virtual void refresh() = 0;                      // returns at once
virtual Source source() const = 0;
virtual SyncState state() const = 0;
virtual QDateTime asOf() const = 0;
virtual RepoError lastError() const = 0;
virtual bool isChecklistMember() const = 0;      // brief 17 K25 read
virtual bool canEditChecklist() const = 0;       // brief 17 K25 write
virtual QString enqueue(const FieldWrite &) = 0; // writeId; never blocks
virtual QVector<WriteReceipt> pending() const = 0;
// signals: changed(); writeSettled(writeId); writeConflicted(...)
```

Every read answers from local state. No method returns a future. Writes are queued. The repository is affine to the UI thread; sync hands a finished snapshot across by queued connection. `source()` / `asOf()` / `state()` are the whole chip answer. Fixture launches paint the fixture banner, never the offline glyph.

| Empty-store state | Traveler sees |
|---|---|
| No sync yet | Empty page, `Idle`, invalid `asOf()` |
| Sync in flight | `Checking`, spinner, same empty page |
| Sync failed | `Failed`, warning, `lastError()`, retry |

`refreshMs` is a floor: metered ×4 (unknown = metered), backoff to 30 min, explicit pull always fetches. `lastError()` nonempty iff `Failed`. Never return fixture rows while reporting `Live`. Two gates, not one bool: `isChecklistMember` vs `canEditChecklist`.

#### 6.4.2 `AssetDescriptor` and `AssetChannel`

One class, not `ArtworkChannel` + `CaptionChannel`. One request = one `AssetJob` value. Deletes mutable-mode at `ArtworkChannel.h:78-80`.

```cpp
struct AssetDescriptor {
  QLatin1StringView name, collection;
  bool readOnly, binaryPayload;
  FilterFn filter; KeyFn subjectKey; ProjectFn project;
  CacheRef cache; int refreshMs;
};
```

#### 6.4.3 `TimeDomain`

`kit/TimeDomain.h`. Free functions, no `QObject`, no I/O. `offsetFor` returns `nullopt`, never `0` (C13). Ship time is canonical. Device zone is never a clock.

```cpp
int parseShipHhmm(QStringView);                 // else -1          LANDED
QString formatShip12(int minutes);              // 957 -> "3:57"    LANDED
std::optional<int> offsetFor(const DayRow&);                     // not built
QDateTime shipTime(QDateTime utc, int offsetMin);                 // LANDED
DeviceClock solve(QVector<PhotoStamp>, const Itinerary&);        // not built
```

**Partly landed, Brief 12 PR 3 and Brief 13 PR 2.** The module exists with the **three** functions
marked `LANDED` above and no others. Briefs 12 and 13 both need the first two, and Brief 12's K22
forbids `AshoreWindow` from declaring either, so the module could not wait. `shipTime` landed in
Brief 13 PR 2 **with its caller in the same change** — `features/leave-by/LeaveByEngine.cpp` is the one
site, and it is what turns a UTC instant into the ship's wall clock so rule R1 can compare the
ship's calendar day against the day being painted. It is defined **inside** the
`namespace TimeDomain { }` block: the qualified `QDateTime TimeDomain::shipTime(...)` form would put
a `TimeDomain::` token in `kit/TimeDomain.cpp` and fail the third Guard A list below on a correct
implementation.

The other two are later Plane 4 work and are deliberately **not** declared. A declaration nothing
implements, sitting beside a live duplicate of the same fact, is precisely the shape that let gap
C46 survive its own fix. `offsetFor` has a second reason: it would be a one-line accessor over an
already-`std::optional<int>` `DayRow` field, and it would make `TripPlannerDomain` depend on
`client/` data headers, inverting the layering. `LeaveByEngine` reads `row.shipTimeOffsetMin` directly.

**C13 now holds end to end on the client.** `DayRow::shipTimeOffsetMin` had always been
`std::optional<int>`, but `DayIdentityRow` declared it `int{0}` and the projection assigned one
into the other, so `has_value()` was unconditionally true and an absent offset was
indistinguishable from UTC — C13 defeated in the tree while appearing satisfied. Brief 12 PR 5 made
`DayIdentityRow::shipTimeOffsetMin` a `std::optional<int>`: the projection answers `nullopt` for an
absent, null, or unparseable value, `days/last-good.json` writes JSON `null` rather than dropping
the key, and a duration's absent value keeps its own coercion (`durationMinutesFrom`, answering
`0`) so one function never has to mean both. PR 8 made that last clause true rather than nominal:
`durationMinutesFrom` was written `offsetMinutesFrom(value).value_or(0)`, which is one coercion
wearing two names, and any later tightening of the offset rule would have become a duration rule
silently. Both now read a neutral `numberFrom` — the JSON tolerance is genuinely shared, the
meaning of "absent" is not — and a source-level case in `tst_day_identity_project.cpp` fails if the
duration body names the offset one again. The **server** half of C13 — making
`days.ship_time_offset_min` required, step 1.16 — is untouched and still open.

Two source greps keep the module singular. **Guard A** is an
**equality** between the sorted list of files under the unique homes and Feature folders that name
`TimeDomain::parseShipHhmm` and the three allowed ones (`host/OccasionMapper.cpp`,
`client/ITripRepository.h`, `host/DayTripRepository.cpp`), the same for `formatShip12` and its
**three** (`host/OccasionMapper.cpp`, `features/today` AshoreWindow, `features/leave-by/LeaveByEngine.cpp` —
Brief 13 PR 2 added the last, in the PR that made the call), and the same for `shipTime` and its
one (`features/leave-by/LeaveByEngine.cpp`). Brief 13's five formatted clocks — the numeral, the painted
all-aboard, the subtraction column's two bookends, the ship clock line and the phone clock line —
are all that one call site; `LeaveByViewModel.cpp` stays off every list, which is the point, since
it is the tempting one. **Guard B** sweeps every `.cpp` and `.h` under the unique homes and Feature folders, comments stripped, for the shapes
a clock is built out of — `% 12`, `+ 11`, `.at(2)`, `left(2)`, `mid(3, 2)`, `":"`, `':'`,
`QRegularExpression`, `"AM"`, `"PM"` — and requires each shape's file list to equal a named
allowlist in which every entry but `kit/TimeDomain.cpp` carries a `why` string; an empty `why`
fails, so an uncited exemption cannot be written. A call site of the shared function is reuse; a
second body is the I3 defect one plane down.

Guard B was scoped to two named files when Brief 12 shipped, and that scope was the hole: Guard A
matches the token `TimeDomain::`, which a hand-rolled body does not contain by construction, so a
copy in any third file passed everything. PR 8 widened it and proved it by planting an h12 wrap in
`TodayViewModel.cpp` — both per-file checks and Guard A stayed green; the sweep failed, naming the
file. The widening found one real second parse body, `ArtworkEnsure::startFromTime`, which is
exempt with its reason recorded: it converts a display time to an artwork **subject key**, not to a
clock, so a stricter parse would change keys and orphan cached plates. `pipeline/`'s lesson applies
here too — a rule in prose with nothing structural behind it does not hold.

#### 6.4.4 `LayoutService`

Pure C++. One input `setViewport(widthDp, heightDp)`. Outputs: `sizeClass`, `paneCount`, `navStyle`, `sheetStyle`, `screenMarginDp`. Breakpoints are `LayoutProfile[]` rows. **Layout resolves from window width, never OS.** Delete `Theme.qml:36-37` (`phoneChrome: Qt.platform.os === "android"`). Width decides structure; `IPlatformServices` capability decides features (camera exists, not "is Android").

#### 6.4.5 `ActionRegistry`

Rows `{id, label, defaultSequence, enabledWhen, scopeClass}`. QML `Repeater` gated on `Layout.hasKeyboard`. **Five destinations, table in C++** (today four rows in `Destinations.qml`). `Ctrl+1`–`Ctrl+5` derive from it. Land before briefs 10–18.

#### 6.4.6 `IPlatformServices`

`deviceId`, `registerDevice`, notification permission/request/alarms, mic permission/request, `metered()` (`Unknown` = metered). Windows alarms return `NotSupported` and the page still paints.

#### 6.4.7–6.4.10 ViewModel, TripData, QML, skin

A ViewModel may hold interface pointers, project domain values, own a selection, emit signals. It may not open a file, read env, or name a concrete channel. It may own a wall-clock tick, provided the clock itself is injectable and is read in exactly one place — a tick is presentation timing, not I/O. No shared ViewModel base; `RowModel<T>` + `RoleTraits<T>`.

**Amended by Brief 13 PR 3**, which is the first ViewModel that has to paint a clock: `LeaveByViewModel` shows the ship time and the slack against it, and both move once a second. The timer clause was the only one of the four that a screen with a clock cannot honour, so it is the only one that moved. The reason the amendment is narrow enough to be safe is that a timer was never the hazard — an unreachable clock was. `nowUtc()` and `nowLocal()` are that ViewModel's only wall-clock reads, `setClocksForTest` replaces both, and seam K's structural cases enforce it, so the tick is drivable from a test rather than ambient. Brief 14's K12 staleness rule drives the same seam instead of adding a second one. **The other three clauses are unchanged and still hold**: the walk pack is opened once by `LeaveByWalkPack::shipped()` in Domain and never by the ViewModel, nothing in the ViewModel reads the environment, and no channel type is named in its header. Widening this rule past the tick needs its own amendment.

**Amended again by Brief 13 PR 5**, which is that own amendment, for the file clause and for nothing else. `LeaveByViewModel` holds a `LeaveByCache` by value and writes one file per date, because the last-good leave-by answer has to outlive the process that computed it and the ViewModel is the only object that knows when an answer is worth keeping — it holds the buffer, the mode, the demo lever and the look-lock branch, none of which the repository can see. The narrowing that makes it safe is the same in shape as the tick's: the hazard was never a file, it was a ViewModel choosing its own. This one chooses nothing. The root is injected by `setCacheRoot`, `create()` is the only production caller and passes `AppDataLocation + "/leaveby"`, an empty root does no I/O at all — which is every direct construction in the suite — and the bytes go through `client/JsonFileStore.{h,cpp}`, one atomic write with two callers, rather than a body of the ViewModel's own. **The environment and channel clauses are still untouched**, and the file clause is widened to exactly the three conditions above and no further — the root arrives from outside (`client/LeaveByViewModel.cpp:214-215` is the only production caller, `:239-247` the only setter, and it names the notifier's root too, so a second directory cannot drift from this one), no root means no I/O, and every byte goes through `JsonFileStore`. A ViewModel that picks its own path, or that writes bytes by a second route, is still the defect this rule exists to stop.

The plan for Brief 13 contradicted itself on this point: its decision 11 recorded the PR 3 tick amendment as leaving the file-open clause "honoured unchanged", while its own PR 5 section put `LeaveByCache` inside the ViewModel by value. The tree resolved that by amending the clause rather than by moving the cache out, because the eligibility rules that decide whether an answer may be remembered at all (K4, K21, K29 — fixture rows, a demo shift and a look-locked frame are none of them observations) are ViewModel state and are visible nowhere else. The widening is the amendment above, bounded by those three conditions; it is not a general licence for a ViewModel to hold a store.

`TripData` today holds pre-formatted strings a store cannot produce. Domain `DayRow` keeps raw fields; the ViewModel formats via `TimeDomain`.

QML moves: `JournalGrain` → `GrainProvider`; `Destinations.qml` → C++ `RowModel`; gesture thresholds → `Theme.qml` tokens + `SwipeArbiter`.

Skin: `SkinCatalogue` owns raw tokens; pure `SemanticPalette` maps state → token; `Theme.qml` keeps geometry, motion, alpha; ViewModels return a state word, not `QColor`.

#### 6.4.11 The link boundary

Four targets: `TripPlannerDomain` (Core only), `TripPlannerCore` (no **direct** Network), `TripPlannerNetwork` (`QNetworkAssetTransport` + `AssetSession`), `TripPlannerApp`. Transitive Network via `Qt6::Qml` cannot be asserted. Restate against direct links. Runtime kill switch: `QQmlEngine::setNetworkAccessManagerFactory` blocks every request. Delete nested `QEventLoop` (C7).

#### 6.4.12 Testability

| Surface | How |
|---|---|
| `ITripRepository` | `FakeTripRepository` over every `Source` × `SyncState` |
| `IAssetTransport` | `FakeAssetTransport` delivers by signal |
| `AssetChannel` | One parameterised suite; a descriptor adds a row |
| `TimeDomain`, `LayoutService`, `SemanticPalette` | Pure table tests |
| Link boundary | CMake on direct links + remote QML `Image` reaches `Image.Error` |

#### 6.4.13 The persistent frame

app-spec §4.2: top bar, scope chip, bell, status strip on every screen. Required on the phone. Add before briefs 10–18. Delete per-screen heads.

#### 6.4.14 Device ownership

A device belongs to its user, not whoever registered it. T4 keys `created_by`; `devices.user` is unused. Move `devices` to **T7**: list/view/update/delete = `user = @request.auth.id`; `createRule` = `null`. `POST /api/tp/register` is the only writer.

**Invite flow (D13, D25).** `invites` is T5, unscoped. Fields: `code` (four EFF short words, unique), `user`, `home_scope`, `granted_scopes`, `redeemed`, `created_by`. **Never expires.** Single use stays. `POST /api/tp/invite` is transactional: reject unless caller owns every named scope; then create user, home scope, memberships, invite. The code proves the device and grants no scope by itself. `POST /api/tp/register` checks `redeemed` only, creates `devices`, issues the token. `join_codes` is not built and leaves the plan. Both routes land in Phase 1 (step 1.4 freezes live rules).

#### 6.4.15 Pre-download planner

Pure. `Plan plan(TripSnapshot, manifests, budgetBytes)`. Hard ceiling. Tiers: (1) trip spine, (2) facts/places, (3) captions, (4) artwork. Dropped items reported. Metered fetches tiers 1–2 only unless explicit. Idempotent on matching sha256.

### 6.5 Plane 5 - verification

Server gate: `tools/verify.ps1`. Client gate: `tools/verify-ui.ps1`. Floor 99 line / 95 branch (client: line only; MSVC reports no branch). Include list is generated from `host/pb_hooks/**/*.js` and `host/tools/*.{mjs,cjs}` (step 0.9, done). The hooks glob recurses, so `pipeline/` and `dispatch/` are measured; before step 1.1 it stopped at the top level, and the S3 split would have raised the reported number by measuring 88 fewer lines. `host/tests/tools/coverage_includes.test.js` walks `pb_hooks` recursively and fails if a nested module is outside the include list. `*.pb.js` stay unmeasured (JSVM); target: no `.pb.js` exceeds 40 lines so zero coverage misstates nothing (C9, Phase 2).

Still open in this plane: rule audit compares to `RULES` exactly (C8, step 1.4); migration content/order/idempotency tests; drop tautological `{n}/{n}` counters.

### 6.6 Plane 6 - shared libraries

| Codebase | Path | Kit | Ships |
|---|---|---|---|
| TripPlanner | `D:\projects\tripplanner` | C++20, Qt 6.11, QML | no |
| KVP Health Tracker | `D:\Projects\Diet` | C++20, Qt 6.11, QML | yes |
| Kelby's Christmas | `D:\projects\xmas` | C++20, Qt 6.11, QtWidgets | yes |
| KVP Stock Tracker | `D:\Projects\Stocks\kvp-stock-tracker` | Flutter/Dart | yes |

Dart consumes no C++ library. It consumes `release-channel` (contract) and `packaging` only.

D2: extract all; defer none. Each C++ library lands paired with its TripPlanner adoption. Health Tracker gate must report a coverage number first (D3, gap S9) — not this plan's work.

| Library | Step | TripPlanner role |
|---|---|---|
| `core-kernel` | 5.0 | First C++ pathfinder |
| `store` | 5.1 | First adopter. Local DB. |
| `auth` | 5.2 | Replaces ArtworkSession token |
| `sync` | 5.3 | Offline queue + conflict pass 1 |
| `media-capture` | 5.4 | **Author.** Photo/voice/video, one table |
| `speech` | 5.5 | First adopter. Transcription |
| `local-ai` | 5.6 | Server-side only (D19) |
| `comfy-client` | 5.7 | Already built; vendor-sync |
| `pb-rules` | 5.8 | `define()` applier, caller-supplied templates |
| `release-channel` | 5.9 | Contract first, C++ second |
| `packaging` | 5.10 | Windows installer + Android publish |

**`release-channel` four layers (D10):** (1) HTTPS, refuse `http`; (2) SHA-256 payload hash after download before run (closes C38); (3) OS code signing (Authenticode/MSIX, APK); (4) monotonic version check. Manifest signature withdrawn. Health Tracker HMAC stays that app's own control. Reopen if users leave the family or distribution leaves a host Kelby controls.

Signing identities stay per-application. Stock Tracker is not a `store`/`sync`/`auth` consumer (`SharedPreferences`, one Drive JSON, Google OAuth).

**Screening is a blocking precondition.** No promotion or share ships until screening has an implementation. Capture itself is not blocked. Plane 8 owns it.

**Prerequisites:** toolchains aligned (done 2026-08-14). Health Tracker coverage floor: owned by Grok (D3).

Face runtime (D21) is ONNX Runtime 1.21.0 + YuNet + SFace + OCEC. Phase P shipped the three models and `probe_face.jpg` under `app/assets/models/`. A licence travels with the artifact. Runtime archive is a build input, never a repo file.

### 6.7 Plane 7 - the domain rules

**Job:** pure functions over domain values. No `app`, no clock, no `console`.

| Library | Owns |
|---|---|
| `packing_lib.js` | packing over climate and occasions |
| `cash_planner_lib.js` | cash need per country / port day / person |
| `entry_rules_lib.js` | entry regimes, deadlines, visa prompts |
| `timeline_lib.js` | day and occasion expansion |
| `reminders_lib.js` | watch definitions and notice schedule |
| `quota_lib.js` (new) | attribute quotas, product-spec §7.6 |
| `license_lib.js` (new) | source licensing, product-spec §9.5 |

Vocabulary is twinned packs. One shared pack loader / country normalizer / prompt builder. Quota is this plane, not Plane 3: deterministic, no lease. `quota_targets.target` must become a structured expression (C36) before the engine. Private pack is never a twin (I6). Phase 2b is the consolidation.

### 6.8 Plane 8 - the media plane

**Job:** carry a captured photograph or recording from the device to a consented audience, without crossing a scope boundary.

Two inbound routes: `app_capture` and `imported` (`source_class` field, never a branch; D27). Reference-only Google Photos model is rejected: library scopes withdrawn 2025-03-31; picker URLs last 60 minutes; breaks I2 at sea, I1/I6 on visibility, I5 on dangling refs.

#### 6.8.0 I6 on the device

| Path | Cross |
|---|---|
| Android shared storage / gallery / `MediaStore` | every app and cloud backup read it |
| EXIF / sidecar | origin scope travels with the file |
| Share targets | bytes leave the scope model |

Rules: (1) derived artifacts live in application-private storage, per-scope subdirectory; (2) writer strips metadata via allow-list; (3) a share target is a promotion through §6.8.2. Revocation reaches the device via `media_tombstones` (T1, never expires). Import obeys the same three rules. Manual import takes the row's scope. Library scan lands in the traveler's own scope (D29).

#### 6.8.1–6.8.5 Screening, promotion, share, albums, purge

`IFrameSampler` / `IMediaClassifier` / `MediaScreen` under `client/screen/`. Screening is an idle job after the ledger row exists, never on the capture write path.

Replace boolean `screened` with `screen_state` (`unscreened|screening|screened|held`) on device `index.json` plus a synced `media_screen_state` collection (T4, `EXPORT_OF: never`). Verdicts stay on device. Promotion route reads `media_screen_state`; absent = `unscreened` = refuse.

`published_media` is T1 (Phase 1). T4 `memories` stays default-deny. Approval copies; revocation deletes the copy. `album_media.memory` must cascade. `albums.chapters` holds day keys and layout only — never a memory id or URL. `album_exclusions` evaluated server-side. Purge keeps `clocks[]`; never deletes `published_media`. A scope with no offsite backup gets no purge suggestion for device-only originals (D26).

#### 6.8.6 Export chokepoint (I6)

- `EXPORT_OF: { collection: "shareable" | "scoped-only" | "never" }`. Unlisted = `never`.
- `tools/pipeline/publish.mjs` takes mandatory `--scope`.
- Contract test: every export/backup tool against populated Scope B.

`places` / `facts` / `sources` are `shareable` (licence-checked) so dock pre-download can happen. `shareable` still passes `--scope`; on T5 that filter is vacuous, so licence is the gate.

#### 6.8.7 Per-scope backup

`backup_targets` is **T3, owner-only** (T1 would leak one partner's credential). Fields: `provider` (`google_drive`), `account_id`, `folder_id`, `token_ref`, `encrypt`, `key_ref`. OAuth scope `drive.file` only. Google Photos is never a destination. Exporter authenticates as a scope member, never superuser. Credential store is DPAPI on SERVER-2019, outside `pb_data`. Targets also replicate to an ops file (no secrets in it). Offer Drive at first run; decline is allowed and reported (D26).

#### 6.8.8–6.8.9 Split and build order

Shared `media-capture`: ledger, upload queue, cache, sampler/classifier interfaces, tombstone primitive. TripPlanner-only: scope, ship time, clocks, consent, albums, backup. TripPlanner authors `media-capture`; Health Tracker adopts. Both front ends (phone capture, Windows folder import) belong to Phase 4 (D16).

**First:** capture, unscreened ledger, trash+tombstones, `TimeDomain`, `IPlatformServices`. **Second, gated on screening:** classifiers, promotion, albums, backup. Until then: kernel refuses `memories.scope` change; `memories` stays T4; exporters take `--scope`; no `screen_state`/`screens[]` in serialized payloads.

#### 6.8.10–6.8.11 Source classes and library scan

Import is selective, full resolution (Blurb 10×8 needs ~3000 px). ~200 of 800 shots/traveler ≈ 900 MB; four travelers ≈ 3.6 GB vs 78 TB pool. Scan on every open, worker thread, all steps local (D28, D30). Near-dup hash + sharpness on poster frame for video. Screening after index row, before promotion.

#### 6.8.12 Correlation rule

**A. UTC instant**, stop at first resolve. Never consult device zone.

| Order | Source | Confidence |
|---|---|---|
| 1 | EXIF `DateTimeOriginal` + `OffsetTimeOriginal` | high |
| 2 | `GPSDateStamp` + `GPSTimeStamp` | high |
| 3 | `DATE_TAKEN` | low (mtime-derived offset; `offset_source = mtime_derived`) |
| 4 | File mtime | low |

Exact path is narrow (OffsetTimeOriginal or GPS). Else estimate. Ladder: design brief 15 K39 (R0–R6). R1/R2/R5 stay disabled on Windows until W4 verifies a sleep-proof elapsed counter. Itinerary never sets phone zone; it may corroborate a measured 60-minute jump on a scheduled night (`ESCAPE_SHIP_TIME_OFFSET_MIN`).

**B. Trip day** is the half-open UTC interval `[D 00:00 - offset(D), (D+1) 00:00 - offset(D+1))`. Eastbound sea day is 23 hours. Never add 24 h. Never use one offset at both ends. Missing offset → fail closed. Invariant-day test on estimates: all candidates same day → publish day, blank hour; split → wait. Never interpolate. Last trip day needs `offset(D+1)`; C45 closed the Escape table (`2026-10-13`); C13 (schema `required: false`) stays.

**C. Occasion.** `t_ship = t_utc + offset(D)`. Exactly one window → suggest it. Overlap or gap → none. Never the nearer window. Never write an unconfirmed occasion.

### 6.9 The conflict mechanism

`conflicts` exists on T1 and nothing writes it (S24). product-spec §13.2 forbids last-write-wins.

**Detection.** `rev` on every synced collection, server-incremented. Push envelope: `uuid`, `user_id`, `updated_at`, `deleted`, `device_id`, `base_rev`, `changed`. Merge runs only on `POST /api/tp/sync/push` (model hooks have no request body).

| `base_rev` vs `rev` | server vs `base_json` | Outcome |
|---|---|---|
| equal | — | sequential apply |
| lower | equal | independent apply |
| lower | differs, incoming = server | convergent apply |
| lower | differs, incoming differs | conflict on `f` |
| deleted, equal | — | sequential delete |
| deleted, lower, server changed | — | conflict on `__deleted` |
| not deleted, lower, server deleted | — | conflict on `__deleted` |

A delete never wins over an unseen edit. While contested: server keeps its value; incoming appends to `versions[]`; `contested_fields` gains `f`; writer keeps local value marked contested; `resolved_value` empty until a person decides.

Field-level. `IConflictPolicy` with `RemoteEnvelopeWinsPolicy` (Health Tracker, byte-identical) and `ConflictRecordPolicy` (`Preserve` at natural-key occupant). Registration is a twinned pack. T6 for `conflicts`: current member AND (`participants` OR owner). Membership conjunct is load-bearing (I1 after revoke).

Denormalize `contested_fields` via `AFTER_WRITE`. `notice_log.task` becomes optional. Offline: push never fails; merge; mark contested.

**Pass 1** (step 5.3): rev/base_rev/changed, three-way merge, versions append, conflict row, contested_fields, both policies, side-by-side sheet. A tap is a **proposal**, not a resolution. Agreement of all participants, or owner override, clears contested. **Pass 2:** thread, timer, notification, `mergeSetFields`, `decision_reason`.

**The server half of the proposal rule is built** (defect D-3, 2026-09-04). It shipped as merge-only: `contested_fields` was unioned by `sync_lib.contestedAfter` and nothing subtracted from it, and no path in the tree ever wrote `conflicts.resolution`, so the first conflict on a row flagged it for the life of the trip and a screen painting the flag painted a warning nobody could dismiss. A push now reports `proposed` - the fields it wrote with KNOWLEDGE, which is SEQUENTIAL (its `base_rev` is the server rev) and CONVERGENT (both sides already hold that value), plus `__deleted`, because a writer at the current rev saw the delete contest and declined to delete. INDEPENDENT proposes nothing: its writer never saw the rev that made the row contested. `sync_lib.decideConflictClose` is the one author of what a proposal does to a conflict row - it REPLACES the proposer's earlier version of that field (a person holds one position at a time), and answers settled when every standing version of the field is the value the server now holds, or when a scope owner overrides. An unsigned proposal settles nothing, override included, because `conflicts.resolution` names the person who ended it. The route stamps that name, subtracts the settled fields from `contested_fields`, and closes every open conflict on a row a delete removes - otherwise those rows point at nothing and no later write can ever answer them. Mutation-checked thirteen ways. **The client half is still step 5.3**: nothing in `client/` paints `contested_fields` yet, so no screen shows or clears the mark.

Adopted `sync` is viable. Three library costs: whole-row `applyRemote`; watermark over skipped rows; soft-delete of losing local row (forbidden).

---

## 7. Gap register

C = correctness. S = structure. Identifier, not rank. C39 withdrawn (HMAC as family control).

### Critical (open)

| # | Gap | Risk |
|---|---|---|
| C1 | `app.save()` skips scope enforcement. C24 adds `app.delete()` sites. **Closed in the tree** (step 1.1). `denorm.pb.js` registers `onRecordCreate`/`onRecordUpdate`/`onRecordDelete`; scope derivation, immutability, the `created_by` restore, delete admission and AFTER_WRITE all run there, so `pipeline/enqueue.js` and `reminders_eval_io.js` writes are subject to them. The request hooks keep only what needs a requester. | Security invariant. Phase 1 step 1.1. |
| C16 | Production backup not fully scripted; `serve` applies migrations. Depth 1 copy exists (`docs/phase-a-depth1-2026-08-20.md`). Depth 2 done (`docs/phase-a-depth2-2026-08-21.md`, restore log, `host/tools/verify-prod.ps1`). **The residual is closed in the tree.** `serve` still applies migrations - that is PocketBase's behaviour and no flag turns it off - but a start can no longer be the migration event: `host/tools/serve-guard.mjs` compares the migration files in `pb_migrations` against the `_migrations` rows in `data.db` (read-only, so it reads while the old instance still serves) and both production start paths refuse on any file that has never been applied. `register-and-start.ps1` asserts **before** it kills the listener, so the human never trades a healthy instance for the discovery; `start-pocketbase.ps1` checks inside its loop **before** the serve arguments, so a reboot with copied-but-unapplied migrations never serves, and the loop brings the instance up on its own once `migrate-up.mjs` has run. It refuses, never applies: unattended DDL at whatever hour the box reboots has no backup step and no rollback (C26). Fail-closed on every unanswerable path - no `data.db`, no `_migrations` table, an unreadable database, a missing `serve-guard.mjs`. The local spin-up is deliberately **not** wired to it: `tools/verify.ps1` and `host/tools/run-local.ps1` serve a hermetic scratch dir where every migration is pending by construction. `host/tests/tools/serve_guard.test.js` covers the filesystem, SQLite (including under a live WAL holder), CLI and PowerShell seams, and fails when either start path drops the call or moves it after the stop. **Deploy note: `pb-serve-guard.ps1` and `serve-guard.mjs` must travel to `Z:\Dad\Coding\TripPlanner\pb\` with the two start scripts - the launcher dot-sources the guard.** | Residual after Wave 3. |
| C17a | Tools auth as `_superusers`; export libs have no `scope`. **Closed in the tree** (step 2.6). Every export read is narrowed by `andScope`, `--scope` is mandatory on the four exporting tools, and `host/tools/lib/export-of.mjs` classifies every CLI entry point. Tools still auth as `_superusers` - that is the seed/ops login and stays - but the superuser's reach no longer decides what a bundle carries. | I6. Step 2.6. |

### High (open)

| # | Gap | Close |
|---|---|---|
| C3 | No `created`/`updated` on 32/33 collections. **Closed**, in the tree (`define()` `TIMESTAMPS` + `012_autodate.js` + backfill) and on production (`docs/autodate-migration-runbook.md` ran 2026-08-23). The comparator half — see C46 — is also closed on production now: legacy rows there carry `created`, so they sort deterministically on `id` instead of tying. | 1.2 |
| C40 | Occasion artwork key is record id; client cannot compute offline. **Server half closed in the tree** (step 2.7): the key is `date/start/label`. The CLIENT half is open - `ArtworkEnsure::occasionSubjectKey` still keys on the day's record id, so the two halves are one token apart. They have never agreed; before 2.7 the server used the occasion id and the client a three-part key, which is why the shipped artwork manifest holds no occasion entry. Closing it is a `tools/verify-ui.ps1` change. | 2.7 |
| C41 | Exporter stamps `day.artworkKey` only; validator reads `occ.artworkKey`. **Closed in the tree** (step 2.8). The exporter stamps `days[].occasions[].artworkKey`, and the validator reads them where they live - it had been reading the fixture ROOT's `occasions`, which is empty in `escape_day6.json`. | 2.8 |
| C42 | `conflicts.participants` exists; nothing populates it. **Closed in the tree** (1.9): `AFTER_WRITE.conflicts = assertConflictParticipants` derives it from `versions[].by`, and a row that names no author is refused rather than saved - the T6 rule reads the field, so an empty list hides the row from the people contesting it. | 1.9 |
| C43 | Six hook libraries hard-code cruise vocabulary | **Closed in the tree, Phase G.6.** `day_kind_lib.js` is the one author of what a kind means, over `is_moving` / `has_departure_deadline` / `spends_local_cash` on a `day_kind_flags` row. Ten branches gone from `cash_planner_lib.js`, `timeline_lib.js` and `caption_lib.js`; four tables of cruise words moved into the packs they belong to, which emptied both C43 entries in the vocabulary sweep's allowlist. `host/tests/schema/day_kind_flags.test.js` carries the structural half: an empty allowlist, a rot check, and a sweep that fails on any hook file comparing a day kind against a literal. |
| C46 | **Closed in the tree.** `host/tools/lib/row-order.mjs` holds `byFifo` (`created` asc + `id` asc) and `byRecency` (`created` desc + `id` desc), keyed on `created` and never on `updated \|\| created`. **The "two call sites" this row previously cited was wrong.** Phase 2.4 authored `host/tools/asset-lease-lib.mjs` and `host/tools/asset-export-lib.mjs` but nothing under `tools/` imported them — only tests did — so `host/tools/artwork-worker-lib.mjs`, `host/tools/caption-worker-lib.mjs`, `host/tools/export-artwork-bundle-lib.mjs` and `host/tools/export-caption-bundle-lib.mjs` still held their own copies and production ran those. Fixing only the shared pair would have changed nothing production executes. The real count was six: the two shared functions plus the four twins. All four twins are now thin adapters over the shared engine (`artwork-worker-lib.pickRequested` and `caption-worker-lib.pickRequested` call `asset-lease-lib`'s with their own eligibility filter; `export-artwork-bundle-lib.pickPublishSet` and `export-caption-bundle-lib.pickPublishSet` call `asset-export-lib`'s with their own role default), so there is one comparator per direction now, not six. A repo sweep for `updated \|\| created` and for sorts with no cited tiebreak found four more sites the original entry missed: `host/tools/artwork-request-lib.mjs` picked the highest-`attempt` prior row with `[0]` and no tiebreak (this sort chooses a winner — it seeds `supersedes` and the next `attempt` — and prior rows share an attempt number routinely), and three day sorts ordered rows on `date` alone: `caption_lib.js` seaRun, `timeline_lib.js` buildTripTimeline, `entry_rules_lib.js` resolveRegimeVisits. All four now carry an `id` final tiebreak. `host/tests/schema/comparator_fields.test.js` gained a third assertion — every comparator bound to a collection must read `id`, or carry a cited `totalOrder` exemption saying why a tie is impossible (two exist: `reminders_lib.js` on the pre-write `concern_key` unique index, and `seed-escape-deadlines.mjs` on a projection that drops `id`) — so this defect class is a gate failure now, not a doc row. `tests/caption/export_republish.test.js` and `host/tests/tools/legacy_tiebreak.test.js` are green. | 1.2 tail |
| C12 | `devices` rules key `created_by`; revoke path broken. **Closed in the tree** (1.4, 1.7, 1.8): migration `020` moves `devices` to T7, keyed on `user`, with a null `createRule`, and `POST /api/tp/register` is the one writer. | 1.4, 1.7, 1.8 |
| C24 | Further `app.save`/`app.delete` bypasses. **Closed with C1**: a delete is a write and has its own model hook. The substantive delete outcome table (cascade / block / null-and-tolerate) is still 1.3 and 1.15; 1.1 landed the seam and fail-closed only. | 1.1 |
| C25 | `012_*` sorts before `1786677406_*`. **Closed**, in the tree — the stray is deleted, `012_autodate.js` replaces it, and a test asserts no migration resolves a collection by a generated id or carries an unnumbered filename (A.4) — and on production, where the 2026-08-23 runbook run removed the stray file from `Z:\`. Its `_migrations` row is harmless and stays. | 1.5 |
| C26 | Downs destructive and silent | Phase A: restore, never `migrate down` |
| C27 | No per-scope backup destination. **Closed in the tree** (1.11): `backup_targets` T3, one row per scope by unique index, `token_ref` never the token. The exporter that reads it is unbuilt. | 1.11 |
| C28 | Nothing enforces source licensing. **Closed in the tree** (1.18): `license_lib.js` is the one author of what a licence means, `assertSourceLicense` the one author of the refusal, and an undeclared licence fails closed as `unknown`. The reference route applies the same table on the way out. | 1.18 |
| C29 | Try-on: no likeness consent, no input provenance. **Closed in the tree** (step 2.9), ahead of try-on itself: `018_likeness_consent.js` plus `likeness_lib.js`, registered in AFTER_WRITE so a later descriptor cannot skip it. `018` is not on `:8091`. | 2.9 |
| C30 | Adopted `auth` is password/OAuth; app-spec forbids passwords | 5.2 |
| C37 | Stock Tracker commits OAuth secret | D23, Kelby, not this plan |
| C38 | Christmas updater stores no payload hash | 5.9 |
| S2 | No client repository seam | 3.1 |
| S3 | `scope_lib.js` mixes access and dispatch. **Closed in the tree.** The AFTER_WRITE engine is `host/pb_hooks/dispatch/after_write.js`; the Brief 01-05 check bodies joined 07-09's in `after_write_lib.js`; `scope_lib.js` is Plane 1 only. `host/tests/access/dispatch_split.test.js` fails if either half moves back. | Phase 1 |
| S13 | No plane owned domain libraries | 2b |
| S14 | Enrichment mis-assigned to Plane 3 | 1.19, §6.3b |
| S15 | Media path had no owner and screening had none either. **Owned since 2026-08-31: Brief 19 holds Screening.** Its PRs 1, 3, 4 and 5 are in the tree - `client/screening/` carries `ScreeningService`, `IScreenBackend`, `NullScreenBackend`, the Tier 0 metadata rules and the video sampler, and the verdict persists on the Brief 15 ledger row. What is left is the model itself: PR 2 waits on Kelby (K8, `docs/design-brief-19-screening.md`), and PR 6, which flips `MemoriesViewModel::shareDayEnabled()`, is last by design. Share stays disabled until both land - the designed behaviour, not a defect. The media plane's own remainder was Phase 4 rows 4.6 and 4.7, both closed since (D-21 and TP-10), plus the `published_media` T1 row in Phase 1's migration table. | Brief 19; Plane 8, Phase 4 |
| S18–S24 | **S18, S19 closed** (steps 2b.3, 2b.2): `pack_lib.js` holds the five shared shapes, and occasion templates are a twinned pack whose validator refuses an undeclared day kind. **S20, S21, S23 closed in the tree** (steps 3.7, 3.8): layout resolves from viewport width through `kit/LayoutCatalogue` and the `Viewport` singleton, `Theme.phoneChrome` is deleted, and the destination table is C++ data. **S22 partly closed** (step 3.10): the frame exists, is C++-owned and is mounted; per-screen heads stay, and the scope chip and bell wait on a scope row and an inbox. **S24 closed** (1.9, 1.14). | 2b / 3.7–3.10 / 5.3 |

### Medium / Low (open)

**C6 cascade contract closed in the tree** (1.3): `delete_outcomes.js` names an outcome for every relation and migration `020` applies it; cascades ship disabled, and enabling one needs a cited run of `host/tools/orphan-audit.mjs` (1.15, K4). C7 nested `QEventLoop` (3.2). **C8 rule audit closed in the tree** (1.4): `rule_freeze.test.js` compares the live server to the replayed migrations and the migrations to `RULES[TEMPLATE_OF]`, both total - the gate's own `collections N/N ruled` only ever asked whether a rule was the empty string. **C13 closed in the tree** (1.16), and not as a column flag: a required number rejects 0, which is a legal offset, so the guard is `REQUEST_BODY.days` on create. **C11 T5 read route closed in the tree** (1.17). **S12 per-trip packing state closed in the tree** (1.20). **S24 conflicts unwritten closed in the tree** (1.9, 1.14). **S28 Plane 3b schema closed in the tree** (1.19); the engine is unbuilt. **C9 `*.pb.js` unmeasured is closed in the tree** (2.3): every body is in a lib, `hook_entry_shape.test.js` caps each `.pb.js` at 40 executable lines, and `lifecycle_libs.test.js` drives the moved branches. C35 same-user multi-device (5.3). **C36 quota schema closed in the tree** (2b.7): migration `019` replaces the bare number with `target_expr`, and `quota_lib.js` is the one author of the grammar and of the AFTER_WRITE refusal. **C17b flat client manifest is closed in the tree** (2.6): every manifest records its scope, read leniently. S5, S7, S9–S12, S37 as previously listed. **S6 closed in the tree** (3.11, finished in its review): `kit/SemanticPalette` is the one state-to-colour table, and `verify-ui.ps1` sweeps for the split twice - `one-colour-owner` fails on a derived colour in any shipped `.qml`, and `one-colour-owner cpp` fails on a ternary that picks a raw skin token in any shipped `.cpp`/`.h` outside the palette itself. The first cut had the QML sweep only, which is why `TodayViewModel` kept two of its three diary colours after the step said they had moved. **S25, S26, S27, S34 and S35 are closed in the tree** (steps 2b.1, 2b.4, 2b.6, 2b.5 and the rule-export sweep). **S29, S31 and S32 are closed in the tree** (3.9, 3.7, 3.12): the shortcut set is a table gated on `Platform.hasKeyboard`, `dp()` and `sp()` are on `Viewport` with the 200% clamp, and the gate runs a width-class matrix at all three classes. S28, S30, S33 as previously listed. C31 Low, D12: no work.

### Resolved

| # | Closed by |
|---|---|
| C2, C4, C5, C18, C45, S8 | Pre-Phase-0 tree / D1 / D6 |
| C10, C14, C15, C19, C20, C21, C22, C23, C32, C33, C34, S4, S16, S17 | Phase 0 (wave 2) |
| S30 Android half | Phase P (wave 1). Windows packaging remains step 5.10. |
| C44 | Steps 2.1 and 2.2, in the working tree. `days_artwork_lib.js`, `occasions_artwork_lib.js`, `days_caption_lib.js` and the four `.pb.js` wrappers are deleted; a second subject type is a catalog row and a second asset type is a descriptor. Three structural guards in `host/tests/artwork/days_request.test.js` keep it that way. |
| S1 | Step 2.4, in the working tree. The `tools/` CLI layer (worker lease engine, review CLI, export bundle helpers, hook-loading boilerplate) is no longer hand-paired: `host/tools/asset-lease-lib.mjs`, `host/tools/asset-review-lib.mjs`, `host/tools/asset-export-lib.mjs`, `host/tools/caption-hooks.mjs` hold each shared shape once, and both twins re-export. `host/tests/tools/twin_parity.test.js` keeps it that way structurally. Partial by design — per-asset bodies, `planExport`/`planCaptionExport`, and the provider directories stay separate (K7, K25/K26); see §6.3. |

---

## 8. The plan

Every phase is test-first. Measured in waves, verification cycles, owner decisions, and rework risk — never person-days (D24).

**Order of work**

1. Phase A depth 1. **Done.** Phase P beside it. **Done.**
2. Phase 0. **Done.**
3. Phase A depth 2 (A.5, A.6). **Done.** Gated Phase 1 and the later schema phases.
4. Phase 3 steps 3.1–3.4. **Done.**
5. **Next:** design brief 10.
6. Phases 1, 2, and 2b (2 and 2b beside 1).
7. Phase G.
8. Phase 5 steps 5.0–5.5 (5.1 and 5.3 gate 3.5/3.6). 5.4 and 5.5 are extractions of what Brief 15 already built on the interim seams named in Phase 4, not preconditions of it.
9. Phase 3 steps 3.5–3.12. Phase 4 ran ahead of this wave: 4.1–4.7 are in the tree, 4.7 closed by TP-10 on the pull route TP-4 left in place.
10. Phase 5 steps 5.6–5.10.
11. Briefs 11–18. Wave 11 executes each brief's PR plan verbatim. Brief 15: PR 0–10 (PR 0 restates Phase P, adds nothing). Brief 18: PR 1–7.

| Wave | Runs | Status |
|---|---|---|
| 1 | Phase A depth 1; Phase P | **Done** |
| 2 | Phase 0 | **Done** |
| 3 | Phase A depth 2 | **Done** |
| 4 | Phase 3 steps 3.1–3.4 | **Done** |
| 5 | Design brief 10 | **Next** |
| 6 | Phase 1; Phase 2; Phase 2b | Steps 1.2 (autodate half + C46 comparator tail), 1.5, 2.1, 2.2, and 2.4 committed on `recovery/i3-rewire-2026-08-22`, not yet merged to `master` |
| 7 | Phase G | |
| 8 | Phase 5 steps 5.0–5.5 | |
| 9 | Phase 3 steps 3.5–3.12; Phase 4 | Phase 4 steps 4.1, 4.2, 4.3, 4.4, 4.5, 4.6 and 4.7 **Done** ahead of this wave (Brief 15, Brief 13 for 4.5, defect D-21 for 4.6; 4.7 by TP-10). Phase 3 not started. |
| 10 | Phase 5 steps 5.6–5.10 | |
| 11 | Design briefs 11–18 | |

Steps 5.7 and 5.8 (JS, no deps) may join any wave.

| Cycle | Command | Note |
|---|---|---|
| Server gate | `tools\verify.ps1` | Include list generated. Floor 99/95. |
| Client gate | `tools\verify-ui.ps1` | Line coverage only on MSVC. |
| Android stage 1 | `app\tools\build-android.ps1` no device | Phase P wrote it. |
| Android stage 2 | same, phone attached (PP1) | Gates brief 15 PR 6 only. |

| # | Where | Ruling | Waits |
|---|---|---|---|
| K1 | A depth 1 | Stop TP service, dated copy | **Done** |
| K2 | A depth 2 | Restore rehearsal, accept A.5 | **Done** |
| K2b | `012` on production | Run `docs/autodate-migration-runbook.md` | **Done**, 2026-08-23. Backup `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes); safety check passed; manifest re-baselined to `docs/phase-a-depth3-2026-08-23.md`. |
| K3 | 1.1–1.3 | Quiet window | Migration wave |
| K4 | 1.15 | Enable cascade per relation | Delete path |
| K5 | 2.2 | Occasions slice vs Phase 2 first (D4) | **Moot.** Phase 2 landed first; occasions is catalog data. |
| K6 | G | Second quiet window or ride `012` | G.3–G.5 |
| K7 | 5 entry | Health Tracker coverage number (D3) | Phase 5, then 3.5/3.6, Phase 4 |
| K8 | 5 each | Approve live-app extraction | That library |
| K9 | 5.5 | Speech model: package vs download | Decoder, 4.4 |
| K10 | Before departure | Server freeze date | Server phases after that date |

PP1: Kelby attaches `arm64-v8a` API 33+ phone, `TP_ANDROID_SERIAL`. Gates Phase P stage 2 (done) and brief 15 PR 6. Waves 3–10 do not wait.

Rework-expensive steps: 1.2 timestamps; 1.A.1 synced set; 1.3/1.15 cascade; 2.7 artwork key; 3.1 `ITripRepository`; 3.7–3.10 form factor; G.3–G.5 renames; 5.0 `core-kernel`; 5.3 `sync`. Phase P already bought the Android early warning.

### Phase A - production safety (waves 1 and 3)

`serve --dir=...\pb_data` applies pending migrations. Deploying a hook and restarting **is** the migration event.

**A.1 Backup.** Stop TripPlanner only. Copy `Z:\Dad\Coding\TripPlanner\pb\pb_data\` to a dated folder. Record `data.db` sha256. Leave Health Tracker (`:8090`) running.

- **Depth 1 (done):** hook tree + `data.db` copy. Recorded in `docs/phase-a-depth1-2026-08-20.md`.
- **Depth 2 (wave 3, K2):** full `pb_data` + content manifest (per collection: row count + sha256 of ids sorted). Written to `docs/` as a dated file: `docs/phase-a-depth2-2026-08-21.md`.
- **Depth 3 (K2b, `012` on production, done 2026-08-23):** the pre-migration backup used PocketBase's
  native backup endpoint, not a stop-and-copy — `pre-012-autodate-2026-08-23.zip`
  (223,187,457 bytes), no downtime. The content manifest was re-baselined after the migration to
  `docs/phase-a-depth3-2026-08-23.md`, which supersedes depth 2 as the manifest `verify-prod.ps1`
  asserts against; depth 2 stays under `docs/` for its historical measurements.

A.5 and A.6 belong to depth 2 and depth 3. They gate Phase 1, not Phase 0.

| Phase | Revert |
|---|---|
| 0 | Redeploy previous hooks. Fully reversible. **Done.** |
| 1.1 model hooks | Reversible in code, not in data |
| 1.2 autodate | Irreversible in substance |
| 1.3 cascade | Reversible before any delete |
| 2 / 3 / 4 / 5 | Git / build / library pin |

**A.3** Downs are development-only. Production rollback is `pb_data` restore, never `migrate down`.

**A.4** `012_*` sorts before `1786677406_*`. Retire that file in the same change as `012`. Gate: no migration filename sorts after a numbered one; no migration resolves a collection by generated id. **Both assertions are built** and run from `host/tests/access/collection_rules.test.js`; the alias list they allow is now empty, so a new generated-id migration throws. The retired file's generated id was deterministic, not machine-local — a fresh empty-dir `migrate up` reproduced it.

**A.5 Restore checks:** row count per collection; id hash per collection; `check-foundation.ps1` healthy on `:8091` and `:8090` still answers. Phase 1 adds field-by-field compare of one row per collection.

**A.6** Rehearse on a restored copy. `host/tools/verify-prod.ps1` exists: superuser, read-only, live rules vs `RULES`, autodate after 1.2, row counts vs manifest, `006` unique index. Canary write after Phase 1 only.

Quiet window needed for 1.1, 1.2, 1.3. Define: no traveler at sea or in transit; delivery task disabled; reminder-eval 06:15 UTC and delivery 06:30 UTC outside it.

**Exit depth 2:** dated full `pb_data` copy, content manifest, `verify-prod.ps1` green against production, restore executed once with A.5 log under `docs/`.

### Phase 0 - stop the bleeding (wave 2) — **DONE**

Correctness only. Closed C10, C14, C15, C19–C23, C32–C34, S4, S16, S17. C1 remains (needs the kernel). Coverage include list is generated; floor unchanged. Generated `run-deliver-notices.ps1` lives in `%ProgramData%\TripPlanner`.

### Phase P - Android package proof (wave 1) — **DONE**

Authority for the Android package. Brief 15 PR 0 points here and adds nothing.

| Setting | Value |
|---|---|
| Package | `com.kelbyvp.tripplanner` |
| Min / target SDK | 33 / 35 (`QT_ANDROID_*` in CMake; no `<uses-sdk>` in the manifest) |
| ABI | `arm64-v8a` only |
| ORT | `TP_ONNXRUNTIME_VERSION` = `1.21.0`. Gradle property `tpOnnxRuntimeVersion`. Zip not in tree. |

Permissions (all declared now): `CAMERA`, `RECORD_AUDIO`, `READ_MEDIA_IMAGES`, `READ_MEDIA_VIDEO`, `READ_MEDIA_VISUAL_USER_SELECTED`, `INTERNET`, `POST_NOTIFICATIONS`, `ACCESS_NETWORK_STATE`. No location, no `READ/WRITE_EXTERNAL_STORAGE`.

Models shipped: `app/assets/models/{yunet,sface,ocec}.onnx`, `probe_face.jpg`, four `LICENSE-*`. YuNet MIT (artifact file, not zoo repo). SFace Apache 2.0. OCEC MIT (`ocec_p.onnx` only). Phase P ships; brief 15 PR 6 consumes YuNet/SFace, PR 9 consumes OCEC.

Stage 1 (wave-1 exit, no device) and stage 2 (phone, gates brief 15 PR 6) both printed. Phase P exits on `build-android.ps1` pass lines, not the two gates. P.5 named the device-only probe in `verify-ui.ps1` file by file.

### Phase 1 - access kernel, migration `012` (wave 6)

One migration wave. Brief 12 renumbers off `012`.

| Change | Applies | Gap |
|---|---|---|
| `created`/`updated` via `define()` — **done in the tree, ahead of this wave**, as `012_autodate.js`. **Applied to production 2026-08-23** via `docs/autodate-migration-runbook.md`. | all 33 | C3 |
| `rel()` delete outcome, deletes disabled | every parent + `album_media.memory` | C6 |

**The wave landed as `020_phase1_schema.js`, in the tree on 2026-09-03, not as `012`.**
Brief 12 took `013` and the numbers ran on; `012` is the autodate repair alone. Every row
of the table above is in `020` except the two already noted as done ahead of the wave
(autodate, and the retired machine-named migration). `020` is **tree-only**: applying it
to `:8091` is the K-4-class ops step and is Kelby's.
| `rev`, `contested_fields` | synced set (§1.A.1) | §6.9 |
| `invites` T5 | new | D13, D25 |
| `devices` → T7 on `user` | `devices` | C12 |
| `published_media` T1 | new | S15 |
| `backup_targets` **T3** | new | C27, D26 |
| `album_exclusions` T1 | new | §6.8.4 |
| `conflicts` → T6 | `conflicts` | S24 |
| `notice_log.task` optional + `conflict`, `subject_ref` | `notice_log` | §6.9.6 |
| `ship_time_offset_min` required | `days` | C13 |
| Licensing fields | `sources` | C28 |
| `claims`, `ships`, `decks`, `cabins` T5; `facts.source` multi | new | S28 |
| `likeness_consent`; `source_media`, `input_sha256` | travelers, artworks | C29 |
| Structured `quota_targets.target` | `quota_targets` | C36 |
| `items.state` → `packing_plans` | items, packing_plans | S12 |
| Retire `1786677406_updated_artworks.js` — **done in the tree** | artworks | C25 |

`join_codes` is not in this wave. `conflicts.participants` needs a hook (1.9), not a column.

**Synced set:** every `define()` collection with a `scope` relation. Exclude T5 (`places`, `facts`, `sources`, `invites`, `claims`, `ships`, `decks`, `cabins`), `users`, `scopes`. `created`/`updated` still land on all 33.

| Step | Then |
|---|---|
| 1.1 | Model hooks. C1, C24. **Done in the tree.** `denorm.pb.js` registers `onRecordCreate`/`onRecordUpdate`/`onRecordDelete`; the auth-independent kernel (scope derivation, immutability, the `created_by` restore, delete admission, AFTER_WRITE) runs there, so `app.save()`/`app.delete()` no longer bypass it. Gap S3 landed in the same change: the AFTER_WRITE engine moved to `host/pb_hooks/dispatch/after_write.js`. The rest of Phase 1 (1.2 rev/contested tail, 1.3 cascade, 1.4 rule freeze, 1.6-1.20) is untouched. |
| 1.2 | Autodate + rev/contested. Migration `012`. **Autodate half done, in the tree and on production** (`012_autodate.js`, `define()` `TIMESTAMPS`, `scopes` in `001`, backfill sentinel, fixtures pinned to the derived schema by `host/tests/schema/row_shape.js`; applied to `:8091` 2026-08-23 per `docs/autodate-migration-runbook.md`, now EXECUTED). **Comparator tail (C46) done, in the tree and on production too** — `host/tools/lib/row-order.mjs` plus six call-site swaps, not two (see the C46 gap row). `rev` / `contested_fields` untouched. |
| 1.3 | `cascadeDelete` on `rel()`, deletes disabled. **Done in the tree.** `host/pb_hooks/delete_outcomes.js` names the outcome of every relation in the schema - cascade, block or null - each with its own reason, and migration `020` applies it, so the table is the author of `required` and `cascadeDelete` on every relation from here on. The 6.1 table above covers 30 relations; the schema has 59, and the other 29 (the scope spine, Briefs 07-14, and the collections 1.6-1.20 add) carried whatever flag a migration happened to write. Cascades ship **disabled**: a cascade relation is `required` too, so a parent delete fails closed rather than removing rows nobody named. `host/tests/schema/delete_outcomes.test.js` derives the relation set by replaying the migrations and holds the table total in both directions. |
| 1.4 | Live rules = `RULES`. `devices` T7. C8, C12. **Done in the tree.** `collection_rules.js` gains T6, T7 and `TEMPLATE_OF`, the one home for what template a collection carries AFTER every migration - it cannot be read off the `define()` calls, because `devices` is created T4 in 002 and moved to T7 in 020 and a regex over the creates reports the birth. `host/tests/access/rule_freeze.test.js` holds two links, both total: live server == what the migrations write (replayed), and migrations == `RULES[TEMPLATE_OF]`. `host/tools/verify-prod.mjs` read the creates too, so the production probe would have held `:8091` to the rules each collection was born with. |
| 1.5 | Retire machine-named migration. C25. **Done in the tree**, in the same change as `012` (A.4). |
| 1.6 | `published_media` T1. **Done in the tree** (migration `020`). `memories` stays T4 and stays default-deny. |
| 1.7 | `POST /api/tp/invite`. No `expires`. **Done in the tree.** `invites` T5 unscoped, `routes.pb.js` -> `routes_lib.postInvite`, decision in `invite_lib.decideInvite`. Transactional as 6.4.14 asks: the ownership check runs over every named scope BEFORE anything is created. The wordlist is `invite_words.js` and is **not** the EFF short list - that file is not in the tree and this machine has no route to fetch it, so 128 short words are written out and named as a substitute; `mintCode` takes the list as an argument, so swapping in the EFF file changes nothing else. |
| 1.8 | `POST /api/tp/register`. **Done in the tree.** Unauthenticated by design - the device holds no token, which is the whole reason T7's `createRule` is null. Checks `redeemed` and nothing else, and changes no scope membership (contract 7.5). |
| 1.9 | Hook fills `conflicts.participants`. C42. **Done in the tree.** `AFTER_WRITE.conflicts = assertConflictParticipants`, over `sync_lib.decideConflictRow`. A row whose `versions` names no author is refused rather than saved: the T6 rule reads `participants`, so an empty list hides the row from the very people contesting it. |
| 1.10 | T6; optional `notice_log.task`. **Done in the tree** (migration `020`), with `notice_log.conflict` and `notice_log.subject_ref` beside it (6.9.6). |
| 1.11 | `backup_targets` T3. C27. **Done in the tree** (migration `020`). One row per scope, held by a unique index; `token_ref` is a reference to the stored OAuth token and never the token. |
| 1.12 | `album_exclusions`. **Done in the tree** (migration `020`), T3: an exclusion decides what leaves a scope, and a wrong one is a permanent accident. |
| 1.13 | Contract §5 inventory = `RULES`. **Done in the tree.** The contract's §11 is deleted and its rows moved into §5, which is what §11 always said would happen on the day the migration ran. `host/tests/access/collection_rules.test.js` compares §5 to `TEMPLATE_OF` in both directions, and separately holds `TEMPLATE_OF` total against the collections the migrations create. |
| 1.14 | `POST /api/tp/sync/push`. **Done in the tree.** `sync_lib` holds the §6.9 outcome table as `decideField` / `decideRow`; the route applies it, writes one `conflicts` row per contested field and never sets `participants` itself. A delete never wins over an unseen edit, in both directions. The client half of §6.9 pass 1 is still step 5.3. |
| 1.15 | Orphan audit; enable deletes per relation. K4. **Audit done in the tree**, `host/tools/orphan-audit.mjs`: read-only, counts per relation the rows whose parent id resolves to nothing, and prints `ORPHAN_AUDIT_CLEAN` or names the relations that dangle. **Enabling a cascade is still K4** and is Kelby's: it is `enabled: true` plus an `enabledBy` citing a run of this tool, and the gate refuses the first without the second. |
| 1.16 | `ship_time_offset_min` required. C13. **Done in the tree, and NOT as a column flag.** PocketBase's `required` on a number rejects the zero value, so a required column would refuse offset 0 - a legal UTC day - while an absent offset is still stored as 0, because the column is NOT NULL with a zero default. The column therefore cannot tell "no offset" from "offset zero", and requiring it there forbids the one value it can express. The request body is the last place absence is visible, so the guard is `REQUEST_BODY.days = decideDayBody` on **create** only; `020` asserts the column is still optional so nobody later "fixes" it. |
| 1.17 | Contract §7.2 T5 read route. C11. **Done in the tree.** `GET /api/tp/reference` takes the subject from the caller's scope: it reads the named row, checks membership of ITS scope, and only then answers with the facts whose `subject_ref` matches. Licence applied on the way out - a fact whose source may not be stored is dropped, and one that may be redistributed carries its attribution line. |
| 1.18 | Licensing fields + `AFTER_WRITE`. C28. **Done in the tree.** `sources` gains `license`, `license_url`, `attribution`, `retrieved_on`, all optional at the column so `assertSourceLicense` is the single author of the refusal. `license_lib.js` is the single author of what a licence MEANS - `mayStore`, `mayRedistribute`, `attributionFor` - and fails closed: an undeclared licence reads as `unknown`, which stores nothing and redistributes nothing. |
| 1.19 | Plane 3b schema. S28. **Done in the tree** (migration `020`): `claims`, `ships`, `decks`, `cabins`, all T5, and `facts.source` becomes multi - a `maxSelect: 1` there was exactly the constraint §6.3b says enrichment must not have. The engine itself is unbuilt; the schema landed in this wave because the phase is one migration window. |
| 1.20 | Per-trip packing state. S12. **Done in the tree.** `items.state` said one thing for every trip - an item packed for the Escape read as packed for the next one - so migration `020` drops it and `packing_plans.item_states` carries the answer at the grain that owns it, `(trip, scope, traveler)`. The four values live in `pack_lib.js` and NOT in the vocabulary pack: a pack entry is twinned against a select column, and there is no select column any more. `assertPackingItemStates` is the vocabulary's author now that json refuses nothing. |

Then split `scope_lib.js`. Delete hand-stamps. **Exit:** no `*Request` hook enforces scope; contract and `RULES` agree.

**Where the exit stands after this wave.** The second half holds: contract §5,
`TEMPLATE_OF`, the migrations and the live server are compared to each other on every
run. The first half holds for everything that CAN move. `applyCreateRequest` stopped
authoring the "scope is required" 400 - the model hook throws it, and that one fires for
an `app.save()` too, so the request copy was a second author of one refusal and was scope
enforcement in the place this phase exits by not doing it. What the request half keeps is
the `created_by` stamp, the superuser-must-name-an-author rule and the caller-membership
refusal, and none of the three can move: `core.RecordEvent` carries no `auth`. That is a
statement about PocketBase's event surface, not a deferral.

### Phase 2 - derivation pipeline (wave 6)

D4: occasions artwork slice vs this phase — whichever lands first, the other rebases (K5). **Settled: this phase landed first.** The occasions slice is now catalog rows in `ARTWORK_OF`, so there is nothing left to rebase.

| Step | Then |
|---|---|
| 2.1 | One engine, two descriptors. **Done in the tree.** `host/pb_hooks/pipeline/` + `derive.pb.js`; both descriptors validated at boot. |
| 2.2 | Delete `days_*` / `occasions_*` enqueue libs. S1, C44. **Done in the tree.** All seven files gone, artwork and caption enqueue both on the engine, `host/tools/caption-request-lib.mjs` and `caption.pb.js` pulled onto the same projection, context, and coalesce code. |
| 2.3 | Lifecycle out of `.pb.js`. C9. **Done in the tree.** Every body moved to a lib and every `.pb.js` is registration only: `artwork_lifecycle_lib.js`, `caption_lifecycle_lib.js` (the create-request hand-stamp included), `dispatch/kernel.js`, `scope_lib.js`'s four request-half bodies, `reminders_util.js`'s two, and `pipeline/enqueue.js`'s `runFromHook` (held once, not three times). `asset_lifecycle_lib.js` holds the status ladder, provenance gate and post-approval freeze both asset types run over their own field list - the jscpd gate found that duplication the moment the two bodies sat side by side. `host/tests/schema/hook_entry_shape.test.js` caps every `.pb.js` at 40 executable lines. `host/tests/access/lifecycle_libs.test.js` drives the moved branches: moving code into a lib measures nothing until a Node test loads it, because an include-listed file nothing requires is absent from the coverage report rather than reported as zero. |
| 2.4 | The `tools/` CLI layer. S1. **Done in the tree.** `host/tools/asset-lease-lib.mjs`, `host/tools/asset-review-lib.mjs`, `host/tools/asset-export-lib.mjs`, `host/tools/caption-hooks.mjs` — worker, review, and export CLIs re-export from these instead of each holding a copy. `host/tests/tools/twin_parity.test.js` is the structural gate; the asset-level tools/ half of I3, Wave 6 Phase 2.2, is now closed — `reclaimExpired`, `canLease`, `claimableFilter`, `parseParamsJson`, `shouldContinueLoop`, `formatSummary`, `parseReviewFlags`, `rejectPayload`, `summarize`, and `nextBundleVersion` are all shared, and `leaseExpiry`'s divergence is an adapter, not a copy. The gate also now asserts each twin imports its shared engine module. K15/K17 keep the flag parser and `--override` semantics separate. C46 (comparator tiebreak) is now closed (see its gap row); `register-caption-worker.ps1` now exists (S1 tail closed), and `jscpd` (item 9) is wired into the gate, closing the rename blind spot the export-name intersection check could not see. |
| 2.5 | One bootstrap; no baked host. S5. **Done in the tree.** `host/tools/lib/pb-connect.mjs` holds the only `new PocketBase(...)` and the only `authWithPassword(...)` under `host/tools/`, and it has no URL default: six tools opened with `process.env.TP_URL \|\| "http://100.102.12.105:8091"`, so running any of them with the variable unset wrote to production. All six write. `host/tests/tools/pb_bootstrap.test.js` sweeps for a second copy and for the host literal, with a cited allowlist and a rot check. |
| 2.6 | `EXPORT_OF`, mandatory `--scope`. C17a/b. **Done in the tree.** `host/tools/lib/export-of.mjs` classifies every CLI entry point as `required` / `pipeline` / `never` with a reason; `host/tests/tools/export_of.test.js` keeps the table total in both directions, asserts each `required` tool calls `requireScope`, and sweeps the export libs for a `getFullList` whose filter never mentions scope. The gate found a fourth exporter: `artwork-worker.mjs` runs `artwork-auto-export` after each pass, so it is `required` too. Every manifest now records the scope it came from (C17b); read leniently, because a manifest written before this carries no key. |
| 2.7 | Content-derived occasion key. C40. **Done in the tree.** `ARTWORK_OF.occasions.subjectKey` is `["date", "start", "label"]`. Both validators - `validateArtworkOf` and `pipeline/contract.js` - now model the merged row as collection fields UNION parent-merged fields UNION `id`, and accept a merged name only when the parent collection really holds it. Two accepted costs, named: a rename moves the key (so the old plate is orphaned rather than superseded), and two rows identical in date, start and label share one plate (which the seed's own `dayId\|kind\|start` key cannot produce). The CLIENT half is still open: `ArtworkEnsure::occasionSubjectKey` keys on the day's record id, so the two remain one token apart. **Review fix, same branch:** putting a parent-merged field in a subject key broke the engine's own key twice over. `resolve.project` lifts only `spec.project` off the subject's own record, so the row was STAMPED `occasions:<date>/<start>/<label>` from the merged facts and LOOKED UP under `occasions:/<start>/<label>` - `loadLiveRows` searched a key nothing is stored under, `coalesce.decide` never saw the live row, and `skip-if-live` suppressed nothing for occasions. `pipeline/enqueue.js` `keyedRow` merges the missing KEY fields before the key is built, and `enqueue_engine.test.js` asserts per subject that the stamped key and the looked-up key are one string. And because `parent.onMissing` is `open`, a dangling `occasions.day` produced a key with an empty date segment, so two events at the same clock with the same label on two different days were ONE key; `hasParentKeyValues` refuses to enqueue on a key a parent cannot complete. `ARTWORK_OF.occasions` is the only catalog row with a parent-merged key field, and a spec with `parent: null` reaches neither guard. |
| 2.8 | Stamp occasion keys. C41. **Done in the tree.** `occasionKeyMap` builds `date\|slug(label)` -> bundle key through `promptLib.subjectKey` and the live catalog row - one derivation, not a second copy - and `stampFixtureArtworkKeys` writes `days[].occasions[].artworkKey`. An ambiguous date+name is dropped rather than resolved. `loadFixtureKeys` also read the wrong place: it walked the fixture ROOT's `occasions`, and every occasion in `escape_day6.json` is nested under a day, so it had never seen one. |
| 2.9 | Likeness + input provenance. C29. **Done in the tree.** Migration `018_likeness_consent.js` adds `travelers.likeness_consent` / `likeness_consent_on` and `artworks.source_media` / `input_sha256`, all optional so `likeness_lib.js` is the single author of the 400. `usesLikeness` triggers on a `travelers` subject OR any `source_media`, so a request cannot escape by pointing its subject elsewhere; absent consent reads as refusal. AFTER_WRITE takes a LIST per collection now, because `artworks` needs two rules and the second must be visible in the table rather than folded inside the first. Try-on itself is unbuilt; the check landed first so a later descriptor cannot skip it. `018` is tree-only. |

### Phase 2b - domain rules (wave 6)

| Step | Then |
|---|---|
| 2b.1 | Twin five enumerations. S25. **Done in the tree.** `kit/data/vocabulary/packs/2026.09.1.json` + `vocabulary_pack.js` + `sync-vocabulary.mjs`. `host/tests/schema/vocabulary_twin.test.js` is the twin gate the gap says was missing: it DERIVES each select column's values by replaying every migration UP step and compares them to the pack, total in both directions. A second sweep in the same file refuses a third copy in any hook file, matching on VALUES inside a six-line window and counting only non-comparison occurrences - a copy of a list is contiguous, a use of one value is not. Five files are allowlisted with reasons; two of them are partial tables keyed on the vocabulary whose cruise words are C43, which Phase G owns. |
| 2b.2 | Timeline pack. S19. **Done in the tree.** `kit/data/timeline/packs/2026.09.1.json` + `timeline_pack.js` + `sync-timeline.mjs`. The 140-line if-chain is a lookup. `drive` and `rest` carry templates, and the validator refuses a pack that leaves any day kind of the vocabulary pack undeclared, an empty list with no cited `empty_reason`, a kind/exposure/activity_level the vocabulary does not declare, or two templates that collide on `occasionDraftKey`'s natural key. Which day kinds take an evening night is pack data, so the `=== "sea"` branch is gone. |
| 2b.3 | Shared cash/entry shape. S18. **Done in the tree.** `host/pb_hooks/pack_lib.js` holds `requirePack` (both callers keep their own error NAME), `lookupFolded` (the map + case-fold index + two-pass lookup), `truncate` (both shapes: hard cut and ellipsis), `cmpDate` (one function object, asserted by identity), and `makeNotice` (nine literals across four libraries; requires `concern_key`/`title`/`module`, defaults the two day counts `noticeToTaskFields` reads). The pack-iteration loop is deliberately NOT shared: cash allocates denominations against a country table and entry emits checks against a regime's rules. |
| 2b.4 | One notice-to-task map. S26. **Done in the tree.** `applyNoticeToRecord` applies `reminders_lib.noticeToTaskFields` and names no field of its own; a structural test fails if it ever does. They had already drifted - the hook wrote `source` as `undefined` where the seed map omitted the key. |
| 2b.5 | Regime / passport / source packs. S34. **Done in the tree.** `COUNTRY_TO_REGIME` is derived from `regimes[].match_countries`, which closed a latent defect: `normalizeCountry` read a static map whatever pack it was handed, and `resolveRegimeVisits` carried a second case-folding loop as a fallback for exactly that. The pack declares `deadline_modes`, `check_kinds`, `passport_check_kinds`, `emit_conditions` and `non_regime_countries`; the code holds one resolver per mode and one predicate per condition, and `sync-entry-pack.mjs` holds both directions. Entry pack is `2026.09.1`. Task-source policy is `kit/data/task_policy/packs/2026.09.1.json` + `task_policy_lib.js`: four namespaces with match mode, flags and a stated reason, replacing `":cash_order"`, `"watch:"` and `"entry:"` in three files. |
| 2b.6 | Packing attributes to data. S27. **Done in the tree.** `kit/data/packing_attributes/packs/2026.09.1.json` + `packing_attributes_pack.js` + `sync-packing-attributes.mjs`. The two magic returns (dress-code fallback 2, item fallback 1) went with the tables. |
| 2b.7 | Structured quota target. C36. **Done in the tree.** Migration `019_quota_target.js` adds `target_expr`, backfills each number as the expression that yields it, and REMOVES `target` - keeping both would leave two authors of one value. `host/pb_hooks/quota_lib.js` is the one author of what a legal expression is and of what one evaluates to; variables are `quota_variables` in the packing attribute pack, an undeclared name is refused, an omitted one is 0, the result is ceiled and floored at 0. `assertQuotaTarget` joins AFTER_WRITE, and `target_expr` stays optional at the column so there is one refusal with one message. `019` is tree-only. |

`passportMeetsRule` and `assertParentScope`: call or delete (S35). **Done in the tree.**
`assertParentScope` is deleted - a pure copy of `after_write_lib.assertChildParentScopeEqual`,
which IS wired through `AFTER_WRITE.occasions` and `AFTER_WRITE.activities`, so its existence
read as a second enforcement point that did not exist. `passportMeetsRule` stays, uncalled,
because design brief 03 locks it that way, and that is now a cited allowlist entry rather than a
fact of the tree: `host/tests/schema/rule_exports_called.test.js` sweeps every `*_lib.js` export
whose NAME promises enforcement (`assert*`, `require*`, `*MeetsRule` - not `validate*`, which
returns a verdict a caller may act on) and fails on any that production never reaches, with a rot
check in both directions.

### Phase G - trip generalization (wave 7)

D14: a new trip kind is a pack row. After 2b. **All seven steps done in the tree.** The schema half (G.3-G.5, migration `021`) is tree-only and rides `020`'s production window per K6.

| Step | Then |
|---|---|
| G.1–G.2 | `day_kinds` / `place_kinds` twins. **Done in the tree.** The vocabulary pack carries `trip_kinds`, `place_kinds` and `segment_kinds` beside `day_kinds`, each held to its select column in both directions by `vocabulary_twin.test.js`; `day_kind_flags` gives every kind a label and the three flags of product-spec 3.1, and `trip_kind_defaults` says which day kind fills a gap in a trip's calendar. `sync-vocabulary.mjs` refuses a partial map in either direction. |
| G.3–G.5 | `ship_time`→`segment_time`, `port_name`→`place_name`, `trips.ship`→`segments.vehicle_name`. **Done in the tree, migration `021_trip_generalization.js`, not applied to `:8091`.** Six columns: `days.segment_time_offset_min`, `published_media.segment_time`, `memories.segment_time`, `days.place_name`, `walks.place_name`, and `segments.vehicle_name`. `memories.ship_time` was missed by the hand census behind the first cut, while the client had already moved to `segment_time`, so a memory's stamp read empty on every server; `host/tests/schema/schema_vocabulary.test.js` now sweeps the replayed schema for a retired name, so the next one cannot be missed the same way. G.5 is a MOVE - `trips.ship` put the vehicle on the trip, so a trip with a sailing and a flight could name only one of them; each trip's value is carried onto its segments before the column is dropped, because keeping both would leave two authors of one fact. A rename carries its data, so no sentinel backfill; and a rename moves no rule string and no `ids_sha256`, so `verify-prod.ps1` cannot prove it landed - read the field names off a live capture, the way the `012` run did. It rides `020`'s window (K6) and its production application is blocked with it. The client half moved with it, at the wire seam only: `DayIdentityProject`, both caches, `AssetChannel`'s day filter and the descriptor field lists. G.5's client half landed separately on 2026-09-05 (K-12), because a MOVE is not a rename: `DayIdentityTrip::ship` is gone, `DayIdentityRow::vehicleName` replaced it, and `DayIdentityProject::vehicleNameFor` resolves it from the segment whose start..end span the day - one author, on the live path and the last-good path alike, with the `segments` ROWS on the cache file rather than the derived answer. Review round 1 (2026-09-05) added the missing server half: nothing under `host/tools/` had ever created a `segments` row, so `021`'s MOVE had no target and the vehicle name would have been dropped rather than moved; `host/tools/seed-escape-timeline.mjs` now upserts the trip's sailing leg (`ESCAPE_SEGMENT_DRAFTS`, key `kind|start`, reconciled in the seed report). QML-facing display properties (`portTitle`, `TodayViewModel::portName`) are deliberately untouched - they are not columns, and renaming them would force a look-lock re-capture for no gate. |
| G.6 | Delete `kind === "port"` branches. C43. **Done in the tree.** Ten sites: `cash_planner_lib.js` twice (`kind !== "port" && kind !== "disembark"` -> `spendsLocalCash`, so a road trip now gets the cash plan it silently had none of), `timeline_lib.js` twice (the country requirement -> `staysAtAPlace`, and `expandCalendar`'s literal `kind: "sea"` gap fill -> the trip kind's declared gap day kind), and `caption_lib.js` six times (`seaRun` -> `passageRun` over `is_moving`, `sea_name` -> `passage_name`, the four-name slot list -> a voice-pack slot per day kind, `placeLine`'s `at sea` and the swell phrases -> pack rows). The Escape behavior is unchanged and the test asserts that explicitly, value for value. |
| G.7 | Road-trip fixture in the gate. **Done in the tree.** `host/tests/fixtures/roadtrip-trip-data.js` plus `host/tests/roadtrip/pipeline.test.js`: six days, two countries, no port, no sea, no ship, driven through the same timeline / cash / caption / artwork chain as the Escape calendar, with every field and enumeration value held against the replayed migrations by `row_shape.js`. The live half seeds it into the gate's PocketBase under its own stamped scope and proves the wired hooks admit a `road` trip, `drive` and `rest` days, a car segment and two places that are not ports. |

Renames ride Phase 1's window when they touch a column (K6).

### Phase 3 - client data layer (waves 4 and 9)

| Step | Then |
|---|---|
| 3.1 | **Done.** `ITripRepository` + `FixtureRepository`. S2. Brief 17 first write consumer. |
| 3.2 | **Done.** Async `IAssetTransport`. Delete `QEventLoop`. C7 |
| 3.3 | **Done.** Merge channels into `AssetChannel` |
| 3.4 | **Done.** Split `TripPlannerNetwork` |
| 3.5 | Adopt `store` (needs 5.1). **Done in the tree.** The two last-good stores that named this step in their own headers are on `kvp_store`: `client/store/DeviceSchema` declares every collection this device keeps - the Brief 15 capture ledger by delegation to `CaptureSchema`, the trip calendar, the leave-by answers, and (step 3.6) the queue's three - and `client/store/DeviceStore` owns the provider and the `FileRecordStore` together, because the store holds the provider BY REFERENCE and a caller that built the two itself could get that lifetime wrong once. `DayIdentityCache` and `LeaveByCache` keep their public shape, so no ViewModel and no QML moved. The calendar is **one record**, not one per day: `FileRecordStore` has no batch, so seventeen rows written one at a time could be interrupted and leave a calendar made of two trips, and the atomic unit has to be the thing that must not be half replaced. Leave-by keeps one record per date where it kept one file per date - the per-date grain is what stops a sea day inheriting Halifax's answer (K14), and that did not change. **Three things changed, all toward fail-closed, each with a case:** an empty root used to resolve to the working directory for `DayIdentityCache`, which wrote `last-good.json` beside wherever the app started and read it back from wherever the next run started - it now holds nothing; a collection file that cannot be read is no longer overwritten, so a corrupt store blocks a write instead of silently replacing rows it never managed to read; and the store refuses a field nothing declares, which is the check neither hand-rolled layout had. That third one is the autodate class, one layer down. **Four stores moved, not two.** Brief 13 K4 named three ad-hoc stores (`days/last-good.json`, `leaveby/{date}.json`, `occasions/last-good.json`) and said naming them would stop a fourth; there already was a fourth, the caption last-good in `host/AssetDescriptor.cpp`, which nobody had named. All four are records in the shared store now (`trip_calendar`, `leave_by_answers`, `occasion_days`, `caption_last_good`), and the two nobody had fixed - the diary and the caption cache - were still opening their destination with `QIODevice::Truncate`, which is exactly the Brief 13 F2 defect that had been fixed twice elsewhere and left standing here. Each carries a case that a blocked commit leaves the previous answer whole, and each of those cases was red before the change. **Not done here:** a `LocalStoreRepository` as a separate class. The local-first repository already exists (`DayTripRepository`, live -> last-good -> fixture), and a second one would be two authorities on the same ladder; what 3.5 owed was the durable tier, and that is what moved. Brief 06b K1 still stands: nothing here reaches a server, registers a device or installs anything, and the two files that moved were already on the device by their own briefs (Brief 10 K26, Brief 13 K4). |
| 3.6 | Adopt `sync` (needs 5.3). Supersedes brief 06b K1 by name. **Partly done in the tree. The set, the projection, the queue, the PUSH half and the PULL ROUTE have landed; the pulled rows are held and not applied, and that is what the rest of K1 turns on.** What landed first was the half 5.3 named as its own leftover - which collections sync and their natural keys - as a **twinned pack**: `kit/data/sync_collections/packs/2026.09.1.json`, `host/pb_hooks/synced_collections_pack.js`, `host/tools/sync-synced-collections.mjs`, gated in `tools/verify.ps1` beside the other twins. The set is never listed twice: `host/tests/schema/synced_collections_twin.test.js` **derives** it by replaying every migration (`derive_fields.js`) exactly as 020 discovers it - every base collection with a `scope` - and holds the pack to it in both directions, so a collection that gains a scope fails the gate until somebody says whether a device may push it. The pack's rule is that a natural key must be something the SERVER already asserts: a **full** unique index (`push_tokens.token`, `backup_targets.scope`) or a documented grain check in the tool that maintains the collection (`packing_plans`, whose `PACKING_PLAN_DUP` refusal in `host/tools/escape-packing.mjs` is trip+traveler). A **partial** unique index is refused as a natural key by name - `idx_tasks_concern`, `idx_artworks_live`, `idx_captions_pending`, `idx_walks_pending` identify only the rows their predicate admits, and a registry has no per-row predicate. The other thirty collections are `not_yet` with one reason each, and `checkins` is the one worth reading: both its indexes are non-unique and Brief 14 K11 has a traveler share repeatedly through a day, so two check-ins are two facts, never one row to merge. **Then the writer's side, which the first pass left out.** `client/sync/WriteProject` is the one place a wire row becomes a write: it reads `rev` off the row and hands back a `FieldWrite` carrying the value the field was changed FROM as well as to. Both were missing, and both were fail-OPEN - `FieldWrite::baseRev` was a `qint64` defaulting to **0**, and `sync_lib.decideField` reads `base_rev == server_rev` as SEQUENTIAL and applies the write, so a writer that had never read a rev would have won a merge against any row still at rev 0. It is a `std::optional<int>` now, absent rather than zero, and **zero stays a real rev** because 020 creates the column as an optional number a never-merged row genuinely carries. `client/sync/WriteQueue` is what answers `ITripRepository::enqueue`/`pending`, over `DeviceStore` and the pack's registry: it refuses an undeclared collection, an empty row id or field, a write with no base rev, a queue with no device id, and a store that would not take the write; it MERGES a second field into the envelope already waiting for that row, because `OfflineQueue::enqueue` replaces rather than joins and a caller changing two fields in a row would otherwise drop the first in silence; it keeps each field's base at what the SERVER last showed the writer, so two local edits are one edit to merge; **it joins only at the SAME rev, and never over a held envelope** - one envelope carries one `base_rev` for every field in it and `decideField` applies all of them without reading a base once that rev matches the server's, so a field joining at another rev would ride a revision its own writer never saw (the fail-open `baseRev` was made optional to close, one path along), and a held envelope shares its store key with a new one, so writing over it drops both the write the server refused and the reason it gave; the moment it stamps on an envelope reaches the other side as 6.9's `versions[].at` and comes from `DayTripRepository::setNowForTest`'s one redirectable clock, the shape `AssetChannel` already uses, because a stamp nothing can pin is a stamp no case can assert; and `pending()` reports a collection it cannot READ as a `Rejected` receipt coded `queue unreadable` rather than as an empty list, because "nothing is waiting" is the one thing a broken store has not said. `settle()` applies the server's answer, which is the rest of 6.9 pass 1 on this side, and it returns a `SettleResult` rather than a bool (defect D-13, 2026-09-04): one `false` was carrying two facts a caller has to answer differently - `NotSynced` is a mistake in the caller's own source that no retry can ever make land and asks no store, `StoreFailed` leaves the answer unapplied on a collection that is fine and carries the store's own sentence for the caller to retry or report, and collapsed together a caller must guess between retrying forever and dropping an answer it should have kept. `DayTripRepository::setWriteQueue` installs it and the two stubs delegate; a build with no queue keeps Brief 10 K3's read-only answer, which was never a property of the channel but the absence of anywhere to put a write. Mutation-checked nine ways (drop the no-rev refusal, drop the envelope merge, let the second write's base win, let an unreadable store answer empty, stop the repository delegating, read an absent rev as 0, drop the rev-join refusal, drop the held-envelope refusal, ignore the injected clock - all nine go red). **The push half landed 2026-09-05 (I-2).** `host/SyncPushChannel` is the thing that carries an envelope to a server: it drains every collection `WriteQueue::collections()` declares to `POST /api/tp/sync/push`, one request per collection, and applies the answer through `settle()`. It lives in `host/` because that is the one home allowed to touch the network, and it knows no descriptor - the envelope on disk carries the base and the rev its writer saw, which is the whole of what makes the server's answer a merge. `ArtworkSession::configureFromEnvironment` builds the store, the queue and the channel, so `canEditChecklist()` is finally true in the built app and a Pack tap reaches `:8091`. Nothing is dropped on any path: a send that never left, a non-200, a 200 whose body names no row, and a row the server refused all leave the write queued or held with its reason, and the reason is kept PER COLLECTION (review round 1, 2026-09-05) because a flush drains every collection the registry declares and one string let the last reply speak for the whole flush - a sibling's clean answer buried a packing send that never landed (mutation-checked eight ways - no queue installed, no push installed, no in-flight guard, settling a failed status, no re-list after a settle, reporting a refused settle to nobody, the transport naming its own collection, and one error string for the whole flush). **It authenticates as the writing channel's own user token, NOT as a device-owner token.** 6.4 named the device-owner token, and `POST /api/tp/register` (step 1.8) is still asked by no client; the decision (I-2, 2026-09-05) is that a user token is the RIGHT bearer for this write rather than a stand-in for a missing one - `postSyncPush` gates every row on its collection's own rule template read out of `RULES`, and access-control-contract 7.6 ruling 1 puts authorship, not the device, in charge of who may edit a T2 or T4 row. A Pack tap is Kelby's write, made under Brief 17 K4's packing identity, and the bearer is asked for at send time so a re-auth cannot leave a stale copy behind. Device registration is what a *pull* side and a per-device ledger will need, and it is not smuggled in here. **What is still NOT done:** the PULL ROUTE and the client's route pull landed (TP-4, 2026-09-22): `GET /api/tp/sync/pull` carries the twinned synced set - every collection the pack declares, each row gated on its own template's list rule read out of `RULES` (`sync_lib.pullConjuncts`, the read-side twin of `pushConjuncts`) - and `host/SyncPullChannel` sends it beside the pack fetch it always delegated to, keeping the answer per collection (`pulledRows`) fail-closed: a non-200, and a 200 whose body names no collection or a collection without a rows list, are refusals, never an empty sync. What is still open on this side: the pulled rows are HELD, not applied - no store takes them back, so 6.9 pass 2 on the device is unexercised, and that is the application half 4.7's serializer lands on - and device registration is still asked by no client. Migration `020`, which creates `rev` at all, is tree-only, so the round trip is proven against a replayed schema (`host/tests/access/routes_live.test.js`) and not against `:8091`, which is a K-4-class ops step that is Kelby's. **Brief 06b K1 is therefore superseded only in part**: one screen's writes now leave the device, and there is still no device registration and no full sync. Step 4.7's serializer allow-list has landed (TP-10, 2026-10-11); the pulled rows themselves are still held, not applied. **The one client writer that exists, Brief 17's Pack, is on this queue as of 2026-09-04 (defect D-1).** It PATCHed `items.state`, the column `020` step 1.20 deletes, so every tap would have failed the day `020` reached `:8091`. The read moved to `packing_plans.item_states` on the plan row the pack already fetches (the `items` GET is gone with the column it read), and the write is one `FieldWrite` on `packing_plans`/`item_states` carrying the whole new map, its base and its rev. `AssetChannel::setPacked` and `m_packPending` - a hand-rolled optimistic list with its own revert, which is exactly what `OfflineQueue` replaces - are deleted; the channel now only DECIDES (`packTapStates`, K9's rules over the states on screen) and `DayTripRepository` owns the write. What the pending list used to do for the screen, `WriteQueue::pendingValue` does properly: the painted states are the server's answer with this device's waiting envelope laid over them, so a refetch or a restart cannot un-tick a row whose write is still queued. `canEditChecklist()` now also requires a queue, so a build with nowhere to put a write paints Pack read-only rather than taking taps that reach nothing. Mutation-checked six ways (empty the plan-derived states, drop the worn/to_buy guard, skip the queue overlay, drop the queue requirement from canEdit, queue nothing on a tap, answer Null where nothing is waiting - all six go red). |
| 3.7 | `LayoutService`, dp, text scale. S20, S21, S31. **Done in the tree.** `kit/LayoutCatalogue` holds the three app-spec 3.1 rows; `client/LayoutService` is the QML singleton, and it is named **`Viewport`**, not `Layout` - QtQuick.Layouts already owns `Layout` as an attached type, and a singleton of that name silently shadowed every `Layout.fillWidth` in the tree on the first build of this step. `Theme.phoneChrome` is deleted. Its three callers wanted three different questions: the shell's chrome is `Viewport.compact`, the capture bar is `Platform.hasCamera`, and a maximized window is `Platform.ownsWholeScreen`. `dp()` and `sp()` are on `Viewport`, and the text scale is clamped to the 200% ceiling by the catalogue. **Cost, named:** a 480 px desktop preview window is Compact now, so it paints full-bleed instead of the centred phone card - which is exactly the S20 defect ("a 500 px Windows window gets non-phone") - and the look-lock PNGs under `client/docs/look-lock/` are stale until re-captured. No gate reads those PNGs; `tst_look_lock_plates` compares fixture data, not pixels. |
| 3.8 | Five destinations in C++. S23. **Done in the tree.** `kit/DestinationCatalogue` holds two tables: `destinations()`, the five app-spec 4.1 rows in Ctrl+1..Ctrl+5 order, and `tabs()`, the four nav rows this build paints, each naming the destination it files under. `app/qml/Destinations.qml` is deleted; the QML singleton `Destinations` is `client/DestinationModel`, a projection. **Renaming the shipped bar to the five app-spec words is a product decision and was not taken here**: Briefs 16 and 17 named the Ports and Pack tabs in their own K tables, and Money has no screen at all. The mapping is data, so `nav.money` is a listed, disabled Ctrl+4 today and becomes live the day a tab files under Money. |
| 3.9 | `ActionRegistry`. S29. **Done in the tree.** `kit/ActionCatalogue` declares nine actions and DERIVES the navigation rows from the destination table, so a sixth destination brings its own Ctrl+6. `client/ActionRegistry` is the QML singleton `Actions`; `AppFrame` builds one `Shortcut` per **enabled** action through an `Instantiator` and `main.qml` owns no chord. The keyboard gate reads `Platform.hasKeyboard`, not `Layout.hasKeyboard` as 6.4.5 words it, because 6.4.4 of this same document draws the line the other way - width decides structure, a capability decides features - and naming it twice would give one fact two owners. |
| 3.10 | Persistent frame. S22. **Partly done in the tree.** `kit/FrameChrome` composes app-spec 4.2's four parts, pure; `client/FrameViewModel` is the QML singleton **`Chrome`** (not `Frame`: QtQuick.Controls exports that name); `app/qml/components/PersistentFrame.qml` draws the top bar and the status strip, and `AppFrame` mounts it once above the page stack. It paints nothing it was not given: the trip line comes from the repository, the status strip from the one `SyncChip` body, and **the scope chip and the bell stay absent** - no scope row and no inbox reach the client until steps 3.5 / 5.1, and a placeholder chip would state a privacy boundary that does not exist. **Not done:** 6.4.13's "delete per-screen heads". Each screen's head belongs to the brief that drew it and to its look-lock plates; removing one is that brief's step. **Fixed in review:** the frame composed its own ink and ground in QML from two raw tokens, and on the dark leave-by ground its status strip painted `penRed` on `navy` - 1.00:1 in Plain (black on black) and never above 2.4:1 in any skin, so an out-of-sync warning was unreadable exactly where it was drawn. `frameInk` / `frameGround` / `frameStatusInk` are palette states now, exposed as `Skin.frame*` properties so the binding still repaints on Ctrl+T, and `tst_semantic_palette` measures every frame ink against the ground it sits on in every skin at the 4.5:1 body floor. |
| 3.11 | Skin collapse. S6. **Done in the tree.** `kit/SemanticPalette` is the one state-to-colour table. The five other owners are gone: `SkinController::tabInk`, `LeaveByViewModel`'s ladder, `LeaveByViewModel`'s group dot, `TodayViewModel`'s critical row, and Theme.qml's two derived alphas, which are palette rows reachable as `Skin.marginRule` and `Skin.scrim`. `Theme.qml` resolves no colour at all now. `tools/verify-ui.ps1` gained a `one-colour-owner` sweep that fails on `Qt.rgba` / `Qt.darker` / `Qt.lighter` / `Qt.tint` in any shipped screen, so the split cannot come back as prose. **Finished in review:** that sweep read `.qml` only, so the diary's `nameColor` and `meridiemColor` were still resolved by a ternary over two raw tokens in `TodayViewModel` while the step reported the critical row moved. Both are palette states now, and `one-colour-owner cpp` sweeps `client/`, `features/`, `kit/`, `app/` and `host/` for that shape with `kit/SemanticPalette.cpp` as the one cited exemption. The frame's own inks moved with them - see 3.10. |
| 3.12 | Width-class matrix in `verify-ui.ps1`. S32. **Done in the tree.** `app/tests/qml-matrix/tst_width_matrix.qml` drives the shell at all three classes and at 200% text scale, asserting the table's answers and that nothing overflows the frame; it is its own ctest (`tst_qml_width_matrix`). `client/tools/width_class_check.ps1` is the gate step: it self-tests its rejection cases, cross-checks the matrix tags against `kit/LayoutCatalogue.cpp` in both directions so a class cannot leave the matrix quietly, refuses a matrix that is not a registered test, and prints `PASS width-class-matrix compact medium expanded`. |

### Phase 4 - capture (wave 9)

Brief 15 (PRs 1-10 plus the `36b0bb76` review-fix stack) built this phase ahead of libraries
5.4 and 5.5, on three sanctioned interim seams: `CaptureIndex` for the store,
`client/capture/CaptureSources.h` for the sensor seam, and `client/speech/SpeechController.cpp`
for the recognizer. 5.4 and 5.5 are extractions of what is already here, not preconditions of
it. Nothing in this phase waits on 3.5/3.6 any more; 4.7 closed once the pull
route existed.

`host/tests/docs/phase4_capture.test.js` holds this table to the tree: a Done row must cite a
path that exists, an open row must be named in that test's `OPEN` table with the reason it is
still open plus either a probe that fires the moment the tree gains what the row promises or a
step id, itself checked as not-Done, that must land first.

| Step | Then |
|---|---|
| 4.1 | **Done.** Brief 15 PR 3. The sensor seam is `MediaSource` in `client/capture/CaptureSources.h`; `client/capture/QtMediaSource.cpp` implements it on the app target and `client/capture/CaptureSession.cpp` holds the voice path. This row named it `IMediaCapture`; the tree calls it `MediaSource`. |
| 4.2 | **Done.** Brief 15 PR 4. Stills in `client/capture/CaptureSession.cpp`, which stamps `screen_state = unscreened` on every row it writes, as does `client/capture/MediaImport.cpp`. `canPromote` in `client/capture/CaptureIndex.cpp` admits `screened` and nothing else. |
| 4.3 | **Done.** Brief 15 PR 5. Video is a value of the one `MediaKind` enum in `client/capture/CaptureSources.h` and a `kind` field on the ledger row in `client/capture/CaptureIndex.h`. There is no video class (D16). |
| 4.4 | **Done.** Brief 15 PR 7. `client/speech/` holds `ISpeechController.h`, `SpeechController.cpp` and `NullSpeechBackend.cpp`. The file, the row and the clock stamp are written before the recognizer starts, and `setTranscript` only annotates a row that already exists, so a failed transcription loses no audio (D17). |
| 4.5 | **Done, by Brief 13, not Brief 15.** `client/LeaveByNotifier.cpp` raises Brief 13 K26's four locked alarm bodies against ship time - three "Start back" bodies, at 120, 30 and 0 minutes of slack, and one "Behind." body the first minute slack is below zero. `sync()` cancels everything standing and answers `not-scheduled` when `inputs.shipTimeOffsetMin` is empty, so a missing offset blocks the alert instead of firing it on the device clock. |
| 4.6 | **Done.** Radio-off is enforced: the no-network sweep in `tools/verify-ui.ps1` covers `client/capture`. The fixture half is `client/fixtures/roadtrip_west.json` beside `client/fixtures/escape_day6.json`, and the criterion is the vocabulary pack rather than a count: `client/tests/tst_fixture_shapes.cpp` holds the fixture set total against `day_kinds` in `kit/data/vocabulary/packs/2026.09.1.json` in both directions, so a declared day kind no fixture carries and a fixture day kind the pack does not declare each fail. Its first red run found a live defect: `client/HeroResolve.cpp` ends the hero ladder in a plate named for the day kind, Phase G added `drive` and `rest` and neither had one, so every day of a road trip resolved `HeroTier::Empty` and painted bare ground. `client/assets/placeholders/plate_drive.webp` and `client/assets/placeholders/plate_rest.webp` close it, and `tools/verify-ui.ps1` derives the plate list from the pack instead of the four names it had typed by hand. |
| 4.7 | **Done.** TP-10 (2026-10-11). The outbound serializer is `captureWireJson` in `client/capture/CaptureIndex.cpp`: it emits exactly `captureWireAllowList()` (declared in `client/capture/CaptureIndex.h`) and nothing else, and `captureWireField` refuses any name the allow-list does not carry - fail closed, never a pass-through - so `screen`, `screen_state`, `screened` and a `screens[]` array cannot reach the wire in any shape. The screening verdict stays a device fact (Brief 19 K10) in both directions: `ingestRemote` in the same file drops the trio on the way in. The pull route this step waited on landed first (TP-4, `GET /api/tp/sync/pull` in `host/SyncPullChannel.cpp`), so the old wait on 3.6 is gone; the pulled rows themselves are still held, not applied (step 3.6). Gated by the wire cases in `client/tests/tst_capture_index.cpp`. |

Guards: G1 kernel refuses `memories.scope` change — **met**, `denorm.pb.js` enforces scope
immutability on the model hook for every collection with a `scope` field, superuser included;
G2 `memories` is T4 — **met**, `002_collections.js` defines it as T4; G3 every `tools/` entry in
an allowlist, `--scope` where class ≠ `never` — **open**, that is step 2.6 (C17a/C17b).

### Phase 5 - shared libraries (waves 8 and 10)

Rules: nothing lands alone; every shipping consumer's gate green (K7, K8); one C++ library at a time (5.7/5.8 exempt).

| Step | Library | Why here |
|---|---|---|
| 5.0 | `core-kernel` | **Done in the tree, all three gates green.** `D:\Projects\kvp-shared\core-kernel` is the library (`kvp_core_kernel`, Qt Core only, `include/kvp/core/result.h` + `deviceid.h` + `src/deviceid.cpp`, its own two ctest targets). `models.h` stayed in Diet, as this row always said it would. Diet keeps `src/core/result.h` and `src/core/deviceid.h` as **shims** - `diet::Result` IS `kvp::Result`, pinned by `static_assert` in `tests/core/tst_core_kernel_shim.cpp` - so its ~145 including files did not move; the sibling checkout is resolved once for every preset now, Android included, because `kvp_core` links the shared half on the phone too. TripPlanner **vendors** rather than adding the sibling to its build, because `.github/workflows/ci.yml` is a bare `actions/checkout@v4` and the product gate has to stay green from a bare clone: `kit/vendor/core-kernel/`, built as `TripPlannerCoreKernel`, gated by `host/tools/sync-core-kernel.mjs`. That tool and `sync-comfy-client.mjs` are both adapters over the new `host/tools/lib/vendor-sync.mjs`, so the second vendored library made the first one smaller instead of copying it. **Two root-cause fixes rode the extraction.** The device id is written tmp-then-rename now; the truncate-then-write it replaced could leave a zero-byte `device_id` after a crash, and a zero-byte file mints a NEW id on the next start - two devices where there is one, and the `sync` tie-break resolves on device id. And TripPlanner's production `deviceId()` was `stubPlatformServices()`, a **compile-time constant UUID**, so every install stamped the same id on every capture row, clock anchor and check-in; `platformServices()` is the production identity now (`CaptureController::wireProduction`) and the stub stays for tests. Gates: kvp-shared `ctest 2/2`; Diet `VERIFY PASS tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`; TripPlanner server `PASS migrations 20/20 collections 43/43 ruled assertions 2956/2956 coverage line 99.54 branch 95.19 clones 0`; TripPlanner client `PASS verify-ui tests 96/96 coverage line 99.2 floor 99`. |
| 5.1 | `store` | **Done in the tree, all three gates green.** `D:\Projects\kvp-shared\store` is the library (`kvp_store`, Qt Core, links `kvp_core_kernel`): `IKeyValueStore` and `IWriteBatch`/`ScopedBatch` came straight out of Diet - they named no domain even there, which is why they could move - plus `schema.h`/`schema.cpp` (the injected `SchemaProvider`, `validateSchema`, `validateRecord`) and `recordstore.h`/`.cpp` (`IRecordStore`, `FileRecordStore`), with two ctest targets. **The previous run's blocker did not hold**: it read "≥2 build targets" as needing Diet's live SQLite layer re-seated on the library, but the step's own exit is `index.json` → store import green, and the two generic seams above are the same "peel the generic half, leave the domain, shim in place" shape 5.0 established. Diet keeps `src/core/ikeyvaluestore.h` and `src/core/writebatch.h` as **shims** pinned by `static_assert`, and not one SQLite repository moved. **Cost, named:** a type alias cannot coexist with a forward declaration of the same name in the same namespace, so six Diet viewmodel headers that wrote `class IKeyValueStore;` take the shim include instead; the alternative - a `diet::` class deriving from the shared one - is two types that look alike, which is the drift the shim exists to stop. TripPlanner **vendors** as in 5.0, and the second C++ library made the vendor tooling a table: `LIBRARIES` in `host/tools/lib/vendor-sync.mjs` is one row per library, `host/tools/sync-vendored.mjs` is the single entry point, and `sync-core-kernel.mjs` is deleted rather than copied into a `sync-store.mjs` that would have been forty near-identical lines. `core-kernel` gained `atomicfile` on the way, because `FileRecordStore` needs a tmp-then-rename and the dependency direction puts the one body in the lower library; `client/JsonFileStore.cpp` is now the JSON half over it, so the TripPlanner build holds one atomic write instead of two. The read half is new and closes the write half's defect from the other side: a process killed between remove and rename leaves a complete scratch file and no destination, and `ReadFileWithScratchFallback` adopts it (mutation-checked - dropping it fails `tst_core_kernel_deviceid`). The adoption is `client/store/CaptureSchema.{h,cpp}` (the two Brief 15 ledger collections, `screen` declared because this store is on the device - the wire allow-list is step 4.7) and `client/store/CaptureIndexImport.{h,cpp}`, which is all-or-nothing (mutation-checked - writing rows as they are collected fails `nothingIsWrittenWhenARowIsRefused`) and refuses a `tombstones` or `conflicts` row **by name** rather than dropping it, because step 5.3 owns those and a silently dropped row is how a ledger loses a delete. Gates: kvp-shared `ctest 19/19`; Diet `VERIFY PASS tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`; TripPlanner server `PASS migrations 20/20 collections 43/43 ruled assertions 2988/2988 coverage line 99.48 branch 95.15 clones 0`; TripPlanner client `PASS verify-ui tests 97/97 coverage line 99.17 floor 99`. Step 3.5 (adopt `store`) landed the rest: the two last-good stores are on this library now, behind `client/store/DeviceStore`. |
| 5.2 | `auth` | **Done in the tree, all three gates green.** `D:\Projects\kvp-shared\auth` is the library (`kvp_auth`, Qt Core, links `kvp_core_kernel` and `kvp_store`): `secretstore.h` (`ISecretStore`, `NullSecretStore`, `KeyValueSecretStore` over step 5.1's `IKeyValueStore`), `session.h` (`AuthMethod`, `AuthIdentity`, `TokenExpirySeconds`, `AuthSession`), `oauth2.h` (`SseFrame`, `ParseSseFrames`, `BuildProviderAuthUrl`), three ctest targets. **C30 is answered by what the library does NOT hold:** nothing here signs anybody in. The session takes a token an application flow already obtained, records how, and refuses a method the application did not permit - an empty allowed list accepts nothing, which is fail-closed rather than a wildcard. The password/OAuth FLOWS stay in Diet, so nothing carries a password into an app whose spec has none. **D12's `ISecretStore` is the seam, and the omitted case fails closed:** `NullSecretStore` keeps nothing and says so, because a store that accepts a write and drops it makes a token silently unrecoverable after a restart with no error to point at. The `oauth2` half moved out of Diet's `src/sync/`, which is this row's own "why here": OAuth was travelling with the sync layer. Diet keeps `src/sync/oauth2util.h` as a **shim** (function-pointer identity asserted, not just type identity), and six of its viewmodel headers were already fixed in 5.1 for the alias/forward-declaration collision. **The root-cause fix riding this one:** `AssetChannel::authenticateThen` short-circuited on `if (!m_token.isEmpty())`, so a token was re-used for the life of the process - and the only line that clears it sits inside the callback that guard skips. Auth tokens expire and this voyage runs 2026-09-26 to 2026-10-12, so a token minted on embarkation day made every artwork, caption, packing and memories call 401 from the day it died, indistinguishable on the client from a server that had gone away. The channel holds a `kvp::auth::AuthSession` now and re-authenticates when it stops answering yes (mutation-checked - restoring the empty-string guard fails `anExpiredTokenIsReAuthenticatedRatherThanResentForever`), with one injectable clock (`setNowForTest`) read in one place. An opaque non-JWT token is still accepted and never expires, because the session cannot invent an expiry it was not told. **Defect D-15, fixed 2026-09-05:** the session answered `authenticated` yes right up to the instant of expiry, so a request issued a second before it arrived after it and 401'd - the next job re-authenticated, so it self-healed within one job while losing that job's work. `AuthSession` takes a refresh margin now (`kDefaultRefreshMarginSeconds` = 60, second constructor argument, negative clamped to zero), `adopt` refuses a token already inside it rather than leaving a session that reports success and answers `authenticated` false, and `expiresAt()` still reports the token's own `exp` because the margin is policy and `exp` is a fact about the token. Mutation-checked in both repositories: reverting `authenticated` to `now < exp` fails `aTokenIsGivenUpBeforeItsExpiryNotAtIt` in kvp-shared and `aTokenIsReplacedBeforeItDiesNotAsItDies` here. `kit/vendor/` is skipped by `verify-ui.ps1`'s no-network WORD sweep with its reason - the drift gate forbids editing a vendored comment to satisfy a grep, and `tp_forbid_network` still covers all three vendored targets structurally. Gates: kvp-shared `ctest 22/22`; Diet `VERIFY PASS tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`; TripPlanner server `PASS migrations 20/20 collections 43/43 ruled assertions 2989/2989 coverage line 99.48 branch 95.14 clones 0`; TripPlanner client `PASS verify-ui tests 98/98 coverage line 99.17 floor 99`. |
| 5.3 | `sync` | **Library done in the tree, all three gates green. Step 3.6 took the set as a twinned pack and left the writer's side unwired** - this row lands the library and its wiring, and 3.6 says what still blocks the adoption. `D:\Projects\kvp-shared\sync` is the library (`kvp_sync`, Qt Core, links `kvp_core_kernel` and `kvp_store`; the target name is a cache variable because Diet already owns a `kvp_sync` and two targets of one name is a configure error): `conflictpolicy.h` (`RemoteEnvelopeWins`, `IConflictPolicy`, and §6.9's two implementations by name - `RemoteEnvelopeWinsPolicy` and `ConflictRecordPolicy`), `registry.h` (the **collection registry**: which collections sync, natural key, tombstones, policy), `queue.h` (the **offline queue**, the push envelope, **tombstones**, and **conflict pass 1** on the writer's side), two ctest targets. **It knows no transport**: an envelope is built, persisted and handed to whatever reaches a server, and the answer is applied back - which is what lets the whole of pass 1 be tested without a socket. The envelope carries `base` as well as `value` per field, because a client that sends only the new value cannot be merged, only applied over the top. `applyResult` is fail-closed: a merged outcome drops the envelope, a conflict drops it and leaves the contested marks (§6.9's "the writer keeps its local value marked contested"), and **missing, forbidden or a word a newer server invented is HELD with its reason** rather than dropped, because dropping loses the write with nothing to point at (mutation-checked). `twoWritersAgainstOneRowKeepBothSides` is the Phase 5 definition of done's two-writer test. Diet keeps `src/sync/remoteenvelopewins.h` as a **shim** (pointer identity asserted), so Health Tracker resolves exactly as it did while TripPlanner takes the policy that never picks a winner. TripPlanner vendors it as `TripPlannerSync`, and the seam that matters is gated: `host/tests/tools/sync_envelope_twin.test.js` **derives** the envelope keys the hooks actually read (`env.<key>` / `envelope.<key>`, comments stripped) and compares them to `EnvelopeKeys()` in the vendored copy, total both ways, plus the merged-outcome vocabulary and the response fields - mutation-checked by renaming `base_rev` on the client, which fails two of its six cases. `client/tests/tst_sync_queue_wiring.cpp` proves the queue composes with the Brief 15 schema with no name colliding and that an envelope survives the process. **Deliberately not done here:** which TripPlanner collections sync and their natural keys. Migration `020_phase1_schema.js` calls that set "every `define()` collection with a scope relation" and **discovers** it; hand-listing it on the client would make a second author of it, so step 3.6 adopts `sync` with that set as a twinned pack, which it now has (`kit/data/sync_collections/packs/`). Gates: kvp-shared `ctest 24/24`; Diet `VERIFY PASS tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`; TripPlanner server `PASS migrations 20/20 collections 43/43 ruled assertions 2996/2996 coverage line 99.48 branch 95.14 clones 0`; TripPlanner client `PASS verify-ui tests 99/99 coverage line 99.17 floor 99`. |
| 5.4 | `media-capture` | Blocks 4.1–4.3. TripPlanner authors. Ledger row per pending upload. |
| 5.5 | `speech` | Blocks 4.4. K9 delivery ruling. |
| 5.6 | `local-ai` | Ollama adapter inside job kernel. Client never posts (D19). |
| 5.7 | `comfy-client` | Vendor-sync vs `kvp-shared`. S7, S37. |
| 5.8 | `pb-rules` | Caller-supplied template table. S10. |
| 5.9 | `release-channel` | Four-layer contract. Dual-shape parser. C38. |
| 5.10 | `packaging` | After 5.9. Closes S30 Windows half. |

Dependency: `core-kernel` → `auth` + `store` → `sync` → `media-capture` → `speech`. `release-channel` → `packaging`. `local-ai` / `comfy-client` / `pb-rules` independent.

---

## 9. Capture, and what the architecture must support

product-spec §17.3:

| Priority | Capability | State |
|---|---|---|
| 1–3 | Documents, cash, trip/day/occasion | shipped |
| 4 | Packing recommender | in tree |
| 5 | Offline pre-download | not started (2.6 + 3.5) |
| 6 | Port plans / excursions | not started (Phase G + briefs) |

Must work at sea: voice, photo with DeviceClock, return-to-ship, offline consecutive sea days. Phase 4 steps 4.1, 4.2, 4.5, 4.6 — all four are in the tree (Brief 15 PRs 3 and 4, Brief 13's `LeaveByNotifier`, and defect D-21 for 4.6's fixture half). D17 adds transcription, shipped as `client/speech/` in Brief 15 PR 7. `CaptureIndex` is a sanctioned interim store. Capture did not wait for 3.5/3.6. `index.json` → `store` import is an exit of 5.1.

---

## 10. Risks

| Risk | Mitigation |
|---|---|
| Model hooks fire in migrations and seeds | 1.1 covers every collection before hand-stamps die |
| Pipeline merge during a live render | Re-point suites before deleting old files |
| Stop mid-plan leaves the client mid-seam | Coherent stops: after Phase 0 (**passed**), after 1.15 green |
| Wrong cascade | Per-relation table; orphan audit; K4 |
| `1786677406_*` vs `012` | Retired in the same change (1.5). **Closed**, in the tree and on production — the 2026-08-23 runbook run removed the file from `Z:\`. |
| Extraction breaks Health Tracker | D3 floor; that app's gate green first |
| goja parse error disables a whole hook file | `comfy-client` pure; require inside handler bodies |
| `pb-rules` silent exposure | Impersonation smoke; no renumber below applied |
| `release-channel` downgrade | Conformance suite; `versionCode` stays per-app |
| Hook deploy is a migration | Phase A. Depth 2 and depth 3 done. The 2026-08-23 hook deploy carried `012_autodate.js`; the restart **was** the autodate migration event, as the runbook said it would be. |
| 1.2 irreversible | Rehearse on a copy; rollback is `pb_data` restore |
| Defect mid-Atlantic, no link | Local store after 3.5; freeze server before sailing; last-good `pb_data` on a laptop that sails |
| SERVER-2019 SPOF | Depth-2 copy off-box; write restore so a second person can run it |
| Brief 10–18 vs phone-only assumption | D6; steps 3.7, 3.8, 3.10, 1.4 |

---

## 11. Definition of done

**Phase A depth 1:** dated `data.db` copy + sha256 in `docs/`. **Done.**

**Phase A depth 2 (gates Phase 1):** A1 full `pb_data`; A2 content manifest; A3 `verify-prod.ps1` exists, read-only, nonzero on mismatch; A4 restore log under `docs/` with the three A.5 outputs and operator name; A5 migration-filename / generated-id assertions (asserted at Phase 1 exit for autodate). **Done.** The A5 assertions exist as tests and are green in the tree; the autodate migration itself ran against production on 2026-08-23 (`docs/autodate-migration-runbook.md`, now EXECUTED), backed up first as `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes, native PocketBase backup — that backup, not `migrate down`, is the rollback point). The content manifest was re-baselined to `docs/phase-a-depth3-2026-08-23.md`, which supersedes the depth-2 manifest `docs/phase-a-depth2-2026-08-21.md`.

**Phase P:** P1–P7. **Done** (stage 2 included). Windows packaging remains 5.10.

**Phases 0–2b and G**

1. `verify.ps1` passes; include list generated from the tree; floor 99/95; no file below floor. **Phase 0 done** (step 0.11 closed the climb).
2. No `onRecord*Request` in the same file as `set("scope"` or `assertScopeImmutable`, except the kernel.
3. Grep `app.save(` / `app.delete(` over hooks and tools returns only the kernel path.
4. All 33 collections have `created`/`updated`. **Met, in the tree and on production** — a test replays the migrations and asserts both fields on all 33, and a second asserts `012_autodate.js`'s explicit collection list equals that replayed set minus the built-in `users`, so a name missing from the list fails the gate instead of silently keeping the defect; production carries the same 33/33 as of the 2026-08-23 migration run. Synced set has `rev`/`contested_fields`; nothing else does — **not started**.
5. New artwork/caption subject = one table row, zero new files. **Met**, and enforced: three guards in `host/tests/artwork/days_request.test.js` (no per-subject enqueue library on either side; exactly one `.pb.js` registers after-success derivation; no hook or tool requires a `*_artwork_lib` / `*_caption_lib`), plus `contract.assertCatalogTable` refusing a row that omits a required slot at boot.
6. No `.pb.js` > 40 lines. No `_lib.js` calls `app`, clock, or `console`.
7. No source file contains `100.102.12.105`.
8. Rule audit vs `RULES` exactly. `devices` T7. `conflicts` T6.
9. `jscpd --min-lines 20 --threshold 0` from the gate. **Wired.** `tools/verify.ps1` runs it over `host/pb_hooks` and `host/tools` after the pack twins, fails closed on a nonzero exit, on an unparseable clone count, and on a missing binary, and prints `clones N` on the PASS line. `jscpd` is a pinned devDependency (`5.0.16`), so the step is reproducible and the gate installs it if `node_modules/.bin/jscpd.cmd` is absent. One ignore, with its reason in the script: generated pack twins (`**/pb_hooks/*_pack.js`, already gated by `Assert-PackTwin`). The vendored copy is `kit/vendor/comfy-client.cjs`, outside jscpd's scan. `client/` stays with `tools/verify-ui.ps1`; `host/tests/` is out of scope because the artwork and caption suites are deliberately parallel. `host/tests/tools/duplication_gate.test.js` holds the step in place: the flags, the scope, both fail-closed paths, the PASS-line report, and a check that every ignore glob still matches a file on disk. First honest run found 9 clones; all 9 were fixed rather than excluded (see item 5).
10. Every Plane 7 enumeration/table is a twinned pack.
11. Every export tool takes `--scope` and consults `EXPORT_OF`. Unlisted = `never`.
12. `day_kinds` / `place_kinds` twins. Suite green on road-trip and cruise fixtures. No `kind === "port"` branch. **Met.** Both twins are in `vocabulary_pack.js` and gated against their columns in both directions; `host/tests/roadtrip/pipeline.test.js` runs beside the Escape fixture in the same gate; and the no-branch half is a structural sweep with an empty allowlist rather than a claim (`host/tests/schema/day_kind_flags.test.js`).
13. Contract §5 inventory = `RULES`, same template letter; gate asserts it.

**Phase 3:** ViewModel tests vs fake `ITripRepository`; no `FixtureTrip` outside the repo impl; no `QEventLoop` under `client/`; Core/Domain declare no direct `Qt6::Network`; read with network disabled across every fixture in `client/fixtures/`, a set held total against the vocabulary pack's `day_kinds`; offline write replays via `POST /api/tp/sync/push`; `LayoutService` three width classes; `Theme.qml` names no OS; five destinations in C++; persistent frame on every screen.

**Phase 4:** P4.1–P4.7 as previously. **Met:** one ledger path per medium (one `MediaKind` enum, one `kind` field, no per-medium class); transcript never replaces audio (the file, row and clock stamp are written before the recognizer starts); return-to-ship vs fixed clock (`LeaveByNotifier` converts through the ship offset and refuses to schedule without one); radio-off capture (`verify-ui.ps1`'s no-network sweep covers `client/capture`); the serializer allow-list (step 4.7, `captureWireJson` in `client/capture/CaptureIndex.cpp`); G1 and G2. **Open:** G3 (step 2.6). The fixture set closed with step 4.6. The §8 table is the live record and `host/tests/docs/phase4_capture.test.js` gates it.

**Phase 5:** D3 coverage number on Diet (external). TripPlanner C++20/Qt 6.11 (**done**). Each library named by ≥2 build targets. No ComfyUI protocol outside `comfy-client`. `core-kernel` generic; `models.h` stays in Diet. `ISecretStore` fail-closed null or omitted (D12). `sync` ships pass 1 with a two-writer test. One four-layer manifest contract; both manifest shapes parse. `packaging` publishes both apps.

---

## 12. Decisions

Nothing is open. A later question becomes a numbered decision with an owner and a date, or a phase step.

### Kelby, 2026-08-14

| # | Decision |
|---|---|
| D1 | Client C++20 / Qt 6.11. **Done.** |
| D2 | Transition all shared libraries. Defer none. |
| D3 | Grok session adds coverage floor to Health Tracker gate. Gates Phase 5. Not this plan. |
| D4 | Grok session owns occasions artwork slice. Whichever lands first, the other rebases (K5). |
| D5 | Schedule risk vs 2026-09-26 is Kelby's. |

### BLUE, 2026-08-15

| # | Decision |
|---|---|
| D8, D9 | **Withdrawn.** Superseded by D10. |
| D10 | `release-channel` keeps four layers. Drops asymmetric manifest signing. |

### Kelby, 2026-08-15 (and 2026-08-16 pins)

| # | Decision |
|---|---|
| D6 | Windows and Android, one Qt/QML codebase. No iOS. Layout from width; five destinations in C++; persistent frame; `devices` on `user`. |
| D11 | Design against accidents, not adversaries. I1, I5, I6 unchanged. |
| D12 | C31 (cleartext token off Windows) does not warrant work. `ISecretStore` is a cheap improvement. |
| D13 | Invite code + username. No `join_codes`. Code proves the device; grants no scope. |
| D14 | Any trip kind. New kind = pack row. Phase G. |
| D15 | Build sequencing is all now. Nothing defers past the sailing. |
| D16 | One `media-capture` for photo, voice, video. Medium is a table row. |
| D17 | Voice transcription is built. Recording is the memory. Reverses brief 15 K11. |
| D18 | Person search ships. Face signature on `users`. Matches stay in one scope. |
| D19 | Client never posts a generation request. |
| D20 | Person enrolled once, globally. I6 by flow direction. |
| D21 | ONNX Runtime + YuNet + SFace. Three models ship (OCEC too). Pin **1.21.0**. |
| D22 | `packaging` joins Phase 5 after `release-channel`. |
| D23 | Stock Tracker OAuth secret is Kelby's handoff, not this register. |
| D24 | Plan measured in waves, cycles, owner decisions, rework risk. Never person-days. |
| D25 | Invite code never expires. Single use stays. |
| D26 | Every backup to the traveler's own Google Drive. Offer at first run. Kelby's OneDrive superseded. No paid plan required; space report gates nothing. No purge suggestion without offsite copy. |
| D27 | Two media source classes: `app_capture`, `imported`. No Google-original reference. |
| D28 | Scan device library on every open. Suggest one frame per near-identical group. |
| D29 | Imported item is private by default (traveler's own scope). |
| D30 | Video in scope from the first version. |

**Ownership.** A, P, 1, G, 3, 4, 5 → Opus. 0 (except 0.10/0.11, done), 2, 2b → Sonnet with a pinned brief. Health Tracker does **not** adopt Plane 3's pipeline this trip; file the defect there. Both media front ends belong to Phase 4.

D7 retired: packaging in (D22); Stock Tracker secret is a handoff (D23); signing key moot (D10).

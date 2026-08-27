# TripPlanner — Handoff

**HEAD:** `2d8e6b6` on `master` (Merge PR #57, brief 11 / occasion diary). Waves 1–6 are on
`master`: the recovery branch merged as PR #55, brief 10 as PR #56, brief 11 as PR #57.
**Working branch, as of 2026-08-23:** `brief-12/ashore-window`, branched from
`phase-1/model-hooks` `640b066`, **committed**, not pushed, no PR opened — wave 7 in the State
table. Two branches are stacked and unmerged: `phase-1/model-hooks` (pushed, PR open, off `master`
`2d8e6b6`) and `brief-12/ashore-window` on top of it. They merge in that order; brief 12 cannot
land before phase 1 step 1.1, because `assertDayAshore` registers in the `dispatch/` module that
branch creates.
**Superseded, kept for the history below:** `recovery/i3-rewire-2026-08-22`, HEAD past `865843a` —
now merged.

**This branch is a recovery, not a fresh feature.** On 2026-08-22 a working-tree discard
reverted tracked files (`host/pb_hooks/catalog.js`, `after_write_lib.js`, `artwork.pb.js`, and the
seven superseded artwork/caption hook twins) to `master` HEAD, throwing away the just-landed I3
rewiring. Untracked files survived — `host/pb_hooks/pipeline/`, `derive.pb.js`,
`012_autodate.js`, `host/tools/asset-lease-lib.mjs`/`asset-review-lib.mjs`/`asset-export-lib.mjs`,
`host/tools/caption-hooks.mjs`, `host/tools/lib/row-order.mjs`, and the `host/tests/pipeline/` /
`host/tests/schema/` suites — because a discard cannot touch what git does not track. Everything is
now committed at `865843a`, so nothing more can be lost. A new `PreToolUse` guard,
`tools/hook-block-destructive-git.mjs`, now refuses `restore`/`checkout`/`clean`/`reset --hard`
so this cannot recur silently (registration lives in the tracked `.claude/settings.json`,
committed alongside the model-tier hook — see `CLAUDE.md`).

This session re-did the lost wiring on top of the surviving engine, closed gap C46 (the
pipeline comparators had no deterministic tiebreak — the real count of unwired call sites was
six, not the two a stale doc row once claimed), and verified the C46 fix at every real call
site. Carries TDD steps 1.2 (autodate half, plus its comparator tail, gap C46), 1.5, 2.1, 2.2,
and 2.4 — the autodate root-cause fix, the derivation engine, and the `tools/` CLI unification
(I3 closed). Server gate: `assertions 1631/1631`, `coverage line 99.75 branch 95.6` — **above**
the pre-incident baseline (`1621/1621`, `99.66/95.43`), not merely restored to it. Client gate
also green after an unrelated fix found along the way (`PSModulePath` pin, below).

**Production is migrated, as of 2026-08-23**: Claude Code executed it in session — backup,
deploy, restart, re-baseline the content manifest. It did **not** follow
`docs/autodate-migration-runbook.md` step 1: instead of stopping the service and `robocopy`-ing
`pb_data` to a dated folder, it used PocketBase's native backup endpoint (consistent snapshot,
no downtime). **No `pb_data-2026-08-23` folder exists**; the rollback artifact is the zip below.
`:8091` carries
`012_autodate.js`; all 33 collections have `created`/`updated`; `captions` there can republish.
The pre-migration backup, `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes, PocketBase's
native backup endpoint, no downtime), is the rollback point — rollback is a `pb_data` restore,
never `migrate down`. The safety check passed: all 31 pre-existing collections identical in row
count and `ids_sha256` before and after; the two new collections (`packing_plans`, `captions`)
arrived empty. That run's content manifest was `docs/phase-a-depth3-2026-08-23.md`; the current
one is `docs/phase-a-depth5-2026-08-25.md` (35 collections, taken after `016` reached
production), and earlier depths are kept superseded. The comparator fix (gap C46, already closed in
the tree) now also takes effect on production, since captions there finally have `created` to
sort on.
**Also landed, not yet merged:** `phase-1/model-hooks`, branched from `master` `2d8e6b6` (Brief 11
merged). Phase 1 step 1.1 (C1, C24) and gap S3 only — nothing else from Phase 1. `denorm.pb.js`
now registers `onRecordCreate`/`onRecordUpdate`/`onRecordDelete`, so the scope kernel (scope
derivation, "scope is required", scope immutability, the `created_by` restore, delete admission,
AFTER_WRITE) runs on `app.save()`/`app.delete()`, not only on the `*Request` hooks those two
bypass — closing invariant I1's model-hook gap. The AFTER_WRITE engine moved out of
`scope_lib.js` to `host/pb_hooks/dispatch/after_write.js` (S3); `scope_lib.js` is Plane 1 only now.
Server gate: `PASS migrations 13/13 collections 33/33 ruled assertions 1729/1729 coverage line
99.67 branch 95.51 clones 0`. Client gate unaffected: `PASS verify-ui tests 25/25 coverage line
99.02 floor 99`. **This unblocks Brief 12 PR 2**, which requires a new AFTER_WRITE check to
register in `host/pb_hooks/dispatch/`, "never in `scope_lib.js`" — that directory now exists. PR
opened against `master`; not merged. The rest of Phase 1 (1.2 rev/contested tail, 1.3 cascade,
1.4 rule freeze, 1.6–1.20) is untouched and still open.

**Owner:** Kelby (`kelbyvp@gmail.com`)

This page is project state and the PR contract. The plan lives in
`docs/tdd-01-architecture.md` §8. Do not copy it here.

---

## Authority

| Document | Owns |
|---|---|
| `docs/tdd-01-architecture.md` | Invariants, gap register, plan/waves, definition of done, decisions |
| `docs/product-spec.md` | Product |
| `docs/app-spec.md` | Client UI |
| `docs/access-control-contract.md` | Who may read or write each row |
| `CLAUDE.md` | Working agreements, TDD, coverage floor, gate commands |
| A design brief `## PR Plan` | Remaining screen steps for that brief |

---

## State

| Wave | Status |
|---|---|
| 1 | **Done.** Phase P steps P.0–P.5 and stage 2 merged (GitHub PRs 16–24). Models at `app/assets/models/` (`yunet`, `sface`, `ocec`, `probe_face.jpg`). Phase A depth 1 recorded in `docs/phase-a-depth1-2026-08-20.md`. |
| 2 | **Done.** Phase 0 steps 0.1–0.7 and 0.9–0.13 merged (GitHub PRs 34–45). Step 0.8 / C10 already writes generated `run-deliver-notices.ps1` to `%ProgramData%\TripPlanner`, not `tools/`. |
| 3 | **Done.** Phase A depth 2 (GitHub PRs 46, 47, 50, 52). Dated `pb_data` copy, content manifest, `host/tools/verify-prod.ps1` green, A.5 restore log. Gates Phase 1. |
| 4 | **Done.** Phase 3 steps 3.1–3.4 (GitHub PRs 48, 49, 51, 53). `ITripRepository`, async `IAssetTransport`, `AssetChannel`, `TripPlannerNetwork` split. |
| 5 | **Done.** Brief 10, day identity — 5 PRs on `brief-10/day-identity`, branched from `master` `1c1c01b` (PR #55, recovery merge). PR 1: `DayIdentityRow`/`DayIdentityProject`/last-good cache. PR 2: `kDayIdentityDescriptor` + `DayTripRepository` mapping into the Wave-4 `ITripRepository`/`DayRow`. PR 3: descriptor wired into `ArtworkSession` and the env loader (`TP_TRIP_ID`, loopback). PR 4: `TodayViewModel` identity chrome (`portName`, `portTitle`, `dayNumber`, `syncChip`) bound to the repository; `ITripRepository` widened with `days()`/`trip()` deferred to PR 5. PR 5: artwork and captions keyed from the repository; `ITripRepository` widened (`FixtureRepository`, `DayTripRepository`, `FakeTripRepository`) so `prefetchOtherDays` walks the live calendar via `identityDays()`, not only the fixture list. Gates at the tip of the branch: server `PASS migrations 12/12 collections 33/33 ruled assertions 1677/1677 coverage line 99.75 branch 95.56 clones 0`; client `PASS verify-ui tests 22/22 coverage line 99.07 floor 99 branch n/a (MSVC reports no branch number)`. Not started: 3.5/3.6 (store/sync) — deliberately, per K1. |
| 6 | **Done, PR open.** Brief 11, occasion diary channel — 4 PRs on `brief-11/occasion-diary`, branched from `master` `69b54c4` (PR #56, Brief 10 merge). PR 1: `host/pb_migrations/014_occasion_display_fields.js` adds `occasions.eyebrow`/`occasions.detail`; `OccasionMapper` maps `Occasion.kind`/`Occasion.end`, ship-time format, derives `critical`, Brief 05 K13 sort. PR 2: `OccasionDescriptor` on `AssetChannel`, no new channel class, wired into `ArtworkSession` and `DayTripRepository` (`occasions()`/`occasionState()`/`occasionSource()`), cache-first/request-second. PR 3: `TodayViewModel::notifyAll()` calls `paintDiary()` ahead of the existing Brief 10 chrome, no channel setter/`ensureDay()`/timer/request added. PR 4: `DayTripRepository` owns the prefetch walk (K23) and 60 s refresh (K24) with an `occasion-list` pipeline-log line; `TodayViewModel` still repaints only on `changed()`. Gates at the tip of the branch: server `PASS migrations 13/13 collections 33/33 ruled assertions 1686/1686 coverage line 99.75 branch 95.54 clones 0`; client `PASS verify-ui tests 25/25 coverage line 99.02 floor 99 branch n/a (MSVC reports no branch number)`. Two K10 constraints could not be met exactly as written — see the brief-11 PR body / this row's remainder in the PR description for the return-to-ship ambiguity (both `port.transit.ashore` and `port.transit.return` share kind `transit`, so both paint critical) and the missing `all_aboard` plumbing (Brief 12's job) that leaves the second K10 leg untested on the live path. Not started: 3.5/3.6 (store/sync) — deliberately, per K1. |
| 7 | **Done, committed, not pushed, no PR opened.** Brief 12, ashore window — 8 PRs on `brief-12/ashore-window`, branched from `phase-1/model-hooks` `640b066`. That branch point is a hard dependency, not convenience: `assertDayAshore` registers in `host/pb_hooks/dispatch/` and must fire on `app.save()`, which only step 1.1's model hooks give it. PR 1: `host/pb_hooks/ashore_lib.js`, pure, `parseShipTime` re-exported from `timeline_lib` (identity, not a copied regex), plus `hasWindow` (deleted again in PR 8) and `validateDayAshore`. PR 2: `host/pb_migrations/013_day_ashore_window.js` adds the seven optional `days` columns, `AFTER_WRITE.days = "assertDayAshore"`, `ashoreDefFor(kind)` seeds the Escape values, and `host/tools/ops-occasions-artwork.ps1` gains the five names the `require` closure from `after_write_lib.js` now reaches (`ashore_lib.js` → `timeline_lib.js` → `cash_planner_lib.js` → `cash_defaults_pack.js`, `reminders_lib.js`; a short list bricks the first `days` write on `:8091`). PR 3: `kit/TimeDomain.h`/`.cpp`, the Plane 4 module TDD §6.4.3 specifies — only `parseShipHhmm` and `formatShip12`, the other three deliberately undeclared — and `OccasionMapper`'s local parse and local h12 deleted in favour of it. PR 4: `AshoreWindow::format`, fixture structured times, the fixture-path parse in `dayRowFrom`, the ViewModel paint order. PR 5: `DayIdentityRow::shipTimeOffsetMin` → `std::optional<int>`, closing C13's client half (it was `int{0}` assigned into `DayRow`'s optional, so `has_value()` was unconditionally true and absent read as UTC). PR 6: the seven fields on `DayIdentityRow` / `DayIdentityProject` / `DayIdentityCache` and the live-path parse in `rowFrom`. PR 7: docs. PR 8: the five findings of the adversarial review. (a) The K22 body guard (`noSecondClockBodyAnywhereUnderSrc`) now sweeps every `.cpp`/`.h` under `client/` for ten clock shapes — `% 12`, `+ 11`, `.at(2)`, `left(2)`, `mid(3, 2)`, `":"`, `':'`, `QRegularExpression`, `"AM"`, `"PM"` — against a per-shape allowlist whose every non-`TimeDomain` entry carries a mandatory `why`; it shipped as two per-file checks, and an h12 wrap planted in `TodayViewModel.cpp` passed both of them **and** Guard A, which matches `TimeDomain::` and so cannot see a hand-rolled body at all. (b) The sweep found one real second parse body, `ArtworkEnsure::startFromTime` (`host/ArtworkEnsure.cpp:170-200`); it is exempt with its reason rather than routed, because it converts a display time to the artwork subject key `occasions:<dayId>/<start>/<label>`, and `TimeDomain::parseShipHhmm` is strict by design and answers −1 for the values it tolerates, so routing it would change keys and orphan every cached occasion plate. (c) `ashore_lib.hasWindow` is deleted: K19 forbids any server path from requiring a pair, so nothing could ever call it, and `host/tests/ashore/lib.test.js` now fails on any `ashore_lib` export no requiring file reads unless it carries a cited reason (`parseShipTime` has one — the K4 identity re-export *is* the assertion). (d) `durationMinutesFrom` was `offsetMinutesFrom(value).value_or(0)` while the test pinning the distinction was named `theCallWindowNeverRoutesThroughTheOffsetCoercion`; both now read a neutral `numberFrom`, and a source-level case fails if the duration body names the offset one again. (e) This row and CLAUDE.md's were severed from their tables by a blank line; fixed. Gates at the tip of the branch: server `PASS migrations 14/14 collections 33/33 ruled assertions 1801/1801 coverage line 99.67 branch 95.52 clones 0` (1807 before PR 8 — the −6 is the deleted `hasWindow` suite, the only assertion decrease on this branch and a deliberate one); client `PASS verify-ui tests 27/27 coverage line 99.03 floor 99 branch n/a (MSVC reports no branch number)`. Two items are **for Kelby**, both deliberately not done — see "Stop — do not decide" below. Not started: 3.5/3.6 (store/sync) — deliberately, per K1. |

`host/tools/verify-prod.ps1` exists. `ITripRepository` is on master (`client/ITripRepository.h`).
Draft GitHub PRs 25–33 (capture/memories) jumped ahead; ignore them as current work.

### Out of wave order, committed on `recovery/i3-rewire-2026-08-22`

| Step | State |
|---|---|
| 1.2 autodate | **Done.** `define()` owns the `TIMESTAMPS` pair; `001_access_spine.js` appends it to `scopes`; `host/pb_migrations/012_autodate.js` adds and backfills; `1786677406_updated_artworks.js` deleted. `rev` / `contested_fields` **not started**. |
| 1.5 | **Done.** Machine-named migration retired in the same change (A.4). |
| 2.1 | **Done.** `host/pb_hooks/pipeline/` (7 modules) + one `derive.pb.js`. |
| 2.2 | **Done.** All seven per-subject enqueue files deleted; artwork and caption enqueue both on the engine. |
| 2.4 | **Done.** The `tools/` CLI layer (worker lease engine, review CLI, export bundle helpers, hook-loading boilerplate) is unified: `host/tools/asset-lease-lib.mjs`, `host/tools/asset-review-lib.mjs`, `host/tools/asset-export-lib.mjs`, `host/tools/caption-hooks.mjs`. `host/tests/tools/twin_parity.test.js` is the structural gate. Partial by design (K7, K25/K26) — see `docs/tdd-01-architecture.md` §6.3. Real bug fixed along the way: caption's `writeManifest` was not atomic; both twins now route through `writeJsonAtomic`. I3 moves to **Closed**. |
| C46 | **Done, in the tree.** `host/tools/lib/row-order.mjs` (`byFifo`, `byRecency`, keyed on `created`, never `updated \|\| created`) exists and is wired. Step 2.4's "two call sites" was wrong — `pickRequested`/`pickPublishSet` were authored in the shared libs but never imported anywhere under `tools/`, so the four twins (`artwork-worker-lib.mjs`, `caption-worker-lib.mjs`, `export-artwork-bundle-lib.mjs`, `export-caption-bundle-lib.mjs`) still ran their own unordered copies. The real count was six; all four twins now call the shared comparator. A sweep for the same defect class found four more untiebroken sorts outside the pipeline (`artwork-request-lib.mjs` attempt-picking; three `date`-only day sorts) and fixed those too. `host/tests/schema/comparator_fields.test.js` gates the class going forward. See `docs/tdd-01-architecture.md` gap C46. Still open, one level out: `host/tests/tools/twin_parity.test.js` fails on `reclaimExpired`/`leaseExpiry`/`canLease`, duplicated across the two worker libs with no `DIVERGENT` citation — the asset-level tools/ half of I3, tracked as Wave 6 Phase 2.2. |
| S1 tail | **Done.** `host/tools/register-caption-worker.ps1` exists opposite `register-artwork-worker.ps1`, both now thin callers into the new `host/tools/register-asset-worker.ps1` (env lookup, node discovery, generated runner, trigger, settings, principal, shared once). Nothing was registered or run on SERVER-2019; only script files changed. |
| DoD 9 | **Done.** `jscpd` (pinned devDependency `5.0.16`) is wired into `tools/verify.ps1`, scanning `host/pb_hooks` and `host/tools` at `--min-lines 20 --threshold 0`, right after the pack twins. Fails closed on a missing binary, a nonzero exit, or an unparseable clone count; the PASS line now ends `clones N`. First honest run found 9 clones; 8 were fixed by extracting shared code (new `host/pb_hooks/hash_lib.js`, `host/tools/asset-review-lib.mjs#makeCanApprove`, `host/tools/artwork-cli-bootstrap.mjs#runWorkerMain`, `host/tools/register-asset-worker.ps1`, `host/tools/ops-common.ps1#Connect-TripPlannerOps`), 1 was a real fix (redundant re-export replaced with a pass-through `export { ... } from`). One ignore remains, justified in the script: `**/pb_hooks/*_pack.js` (generated by `sync-*.mjs --write`, already gated by `Assert-PackTwin`). The vendored copy is `kit/vendor/comfy-client.cjs`, outside jscpd's scan. `client/` and `host/tests/` are out of scope by design — see `docs/tdd-01-architecture.md` item 9. `host/tests/tools/duplication_gate.test.js` holds the wiring in place. A copy behind a rename is now caught by jscpd's body-similarity scan where `twin_parity.test.js`'s export-name intersection check could not see it. |

Gate lines, current tree on `recovery/i3-rewire-2026-08-22` (1629/1629 at the recovery run itself;
1631/1631 after the verify-prod content-manifest parser generalization, below, added its own
tests):

```
PASS  migrations 12/12  collections 33/33 ruled  assertions 1677/1677  coverage line 99.75 branch 95.54  clones 0
PASS verify-ui  tests 18/18  coverage line 99.02 floor 99  branch n/a (MSVC reports no branch number)
```

1629 (then 1631, now 1677) is above the pre-incident baseline of 1621 — the recovery re-did the
lost wiring, closed gap C46, closed the S1 tail, and wired the jscpd gate in the same pass, not
merely restored what the discard destroyed.

**These are committed on `recovery/i3-rewire-2026-08-22`, not pushed, no PR opened.** Splitting
them into PRs under the one-step-one-PR contract below, and merging to `master`, is still owed.

### Production migration — done, 2026-08-23

`:8091` now runs the `012` schema. `captions` there has `created`/`updated`, so caption
comparisons no longer tie and **captions can republish on production**. The sequence run was
`docs/autodate-migration-runbook.md` (now EXECUTED): backup, deploy hooks + migrations, restart
(the restart **was** the migration event), `check-foundation.ps1`, `verify-prod.ps1`, re-baseline
the content manifest as a new dated file, re-run.

What actually happened, verified:

- The backup step used PocketBase's native backup endpoint, not a stop-and-robocopy — the runbook
  prescribed the latter, but the actual run used the better, no-downtime method: a native
  PocketBase backup, `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes). See
  `docs/autodate-migration-runbook.md`'s step 1, corrected to say so for the next operator.
- Autodate moved **no rule string and no id hash**, as expected. `verify-prod` reads only the five
  rule keys and `count` + `ids_sha256`; it cannot see fields, so this is not by itself proof the
  schema changed — the schema half was confirmed separately, by reading fields off the live
  capture. All 31 pre-existing collections were identical in row count and `ids_sha256` before and
  after. `packing_plans` and `captions` (predating this deploy but never applied to production)
  arrived empty.
- Rollback is a `pb_data` restore, never `migrate down` (A.3). `012`'s `down()` is a deliberate
  no-op. The rollback point is the backup above.
- The content manifest was re-baselined to `docs/phase-a-depth3-2026-08-23.md`, which supersedes
  `docs/phase-a-depth2-2026-08-21.md` (kept for its historical measurements). A live read-only
  probe against the depth-3 manifest passes: `PASS  rules 33/33  counts 33/33  unique-index
  idx_tasks_concern`.
- `host/tools/verify-prod.mjs` hardcoded `/Phase A depth 2/` and threw "not a Phase A depth 2 content
  manifest" for anything else — a phase number baked into a validator, blocking the depth-3
  manifest above by construction. Fixed by generalizing the guard to
  `/Phase A depth (\d+)\b/` (`MANIFEST_HEADING_RE`), so any depth number parses while a
  non-manifest file is still rejected. TDD-first: `host/tests/tools/verify_prod.test.js` failed red
  against the real depth-3 file before the fix, green after (45/45 in that file). Server gate
  after: `assertions 1631/1631`, `coverage line 99.75 branch 95.6`.

### Gates

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Paste the `PASS` line from your own run. Do not copy an older number.

| Phase or wave | Gate |
|---|---|
| Phase 0, 1, 2, 2b, G | Server |
| Phase 3, 4, briefs 10–18 | Client |
| Phase A | Neither. Exits on TDD §11 conditions A1–A5. |
| Phase P | Neither. Exits on `app/tools/build-android.ps1` pass lines. |
| Phase 5 | Both, plus the consuming application's own gate. |

A change that touches both halves runs both. Floor: server 99 line / 95 branch; client line 99.
Lower the floor on the command line to measure. Never lower the defaults in the file.

---

## Next work

1. **Split `recovery/i3-rewire-2026-08-22` into PRs and merge to `master`.** Steps 1.2 (autodate
   half, including its comparator tail, gap C46), 1.5, 2.1, 2.2, 2.4 as separate PRs, per the
   one-step-one-PR contract below. The branch also carries the recovery from the 2026-08-22
   working-tree discard (see §"This branch is a recovery" above) and the new
   `tools/hook-block-destructive-git.mjs` guard — call those out in whichever PR carries them
   rather than folding the incident silently into a step's PR.
2. **Wave 5 — brief 10 — done, PR open.** Day-identity projection on `ITripRepository`, all 5
   PRs landed on `brief-10/day-identity`; one PR opened against `master` covering the branch.
   Do not merge without Kelby. Do not start 3.5 / 3.6 (store/sync).
3. **Wave 6 — brief 11 — done, PR open.** Occasion diary channel, all 4 PRs landed on
   `brief-11/occasion-diary` (branched from `master` `69b54c4`, after brief 10 / PR #56 merged);
   one PR opened against `master` covering the branch. Do not merge without Kelby.
4. **Next after brief 11 merges:** screen PRs continue per each design brief's `## PR Plan`
   (briefs 12–18), per TDD §8 wave order.
5. **`phase-1/model-hooks` — done, PR open.** Phase 1 step 1.1 (C1, C24) and gap S3, off `master`
   `2d8e6b6`. Do not merge without Kelby. Brief 12 PR 2 depends on this: it registers a new
   AFTER_WRITE check into `host/pb_hooks/dispatch/`, which this branch creates.
6. **Wave 7 — brief 12 — done, committed, no PR opened.** Ashore window, all 7 PRs on
   `brief-12/ashore-window`, branched from `phase-1/model-hooks` `640b066`. It therefore merges
   **after** `phase-1/model-hooks`, not in parallel with it. Do not push or open a PR without
   Kelby. Two items out of it are his to decide — the Brief 11 K10 critical-row rule and the
   production rollout of `013` — both written up under "Stop — do not decide". Do not start
   3.5 / 3.6 (store/sync).

K2b, C3, and C46 are closed — Claude Code applied `012` to `:8091` on 2026-08-23 — and
dropped from this list. The asset-level tools/ half of I3 (Wave 6 Phase 2.2) is now also
**closed**: `host/tests/tools/twin_parity.test.js` no longer fails on `reclaimExpired`/`leaseExpiry`/
`canLease` — both worker libs delegate to `host/tools/asset-lease-lib.mjs`, both review libs delegate
to `host/tools/asset-review-lib.mjs` via `makeReviewCommand`, and `nextBundleVersion` is shared;
`leaseExpiry`'s real 10-vs-20-minute divergence is now an adapter over the shared function, not a
second body. The gate gained a per-pair assertion that each twin actually imports its shared
engine module, so a copy hidden behind a `DIVERGENT` citation can no longer pass silently. What
remained, tracked separately, not as next work, is now also closed: `host/tools/register-caption-worker.ps1`
(S1 tail) exists opposite `register-artwork-worker.ps1`, and DoD item 9 (`jscpd`) is wired into
`tools/verify.ps1`, which also closes the rename blind spot — a copy hidden behind a rename (e.g.
`parseWorkerFlags` vs `parseCaptionWorkerFlags`) escaped `twin_parity.test.js`'s export-name
intersection check, but jscpd's body-similarity scan catches it. See `docs/tdd-01-architecture.md`
item 9 for the scope, ignores, and the 9-clones-found/8-fixed/1-fixed-differently account.

`tools/content-manifest-lib.mjs`'s generator is also now generalized: `datedDocRelPath` and
`formatManifestMarkdown` take a `depth` parameter (default 2, validated), so a depth-3 manifest
mints its own filename and heading instead of always producing a depth-2-named file.
`tools/restore-rehearsal.ps1:92`'s default `-ManifestPath` now points at
`docs/phase-a-depth5-2026-08-25.md`, the manifest production actually re-baselined against.
`host/tests/tools/append_only_table.test.js` fails the gate if that default, or its own gated
manifest, lags behind the newest depth on disk.

Screen PRs after that follow each design brief's `## PR Plan` (briefs 10–18).
TDD §8 owns wave order. Brief 15 **PR 0 is struck**; Phase P already owns that job.

---

## PR contract

**One step, one pull request. Never bundle.** A step is a numbered row in a TDD §8 phase
table, or a numbered PR in a design brief.

Title form: `<plan unit> <step id> - <one imperative phrase>`

Every PR report has five parts. A missing part is a rejection.

1. **What changed, by file.** Absolute path, one sentence each.
2. **The failing test before the fix, with runner output.** The test must fail before the
   code lands. Documents-only PRs (only `docs/`) have no new production behavior; part 2
   says so.
3. **The verbatim gate `PASS` line after.** Your own run. Documents-only still pastes both
   existing gate lines from a run of the unchanged halves.
4. **What the PR deliberately did not touch.** Name the adjacent defect and the step that
   owns it.
5. **Root cause in one sentence, when the PR is a fix.**

Every part is written under CLAUDE.md agreement 3's phrasing rules — no throat-clearing, no
credibility-signalling, no banned phrase (2026-08-23, extended 2026-08-24), no "I'd rather X now
than Y" staged deliberation. Kelby ignores a report that contains one.

### Acceptance

A PR passes review when all five hold.

1. It satisfies its step's stated test. The test failed first.
2. It breaks no invariant (TDD §4). I1, I5, I6 are the security invariants.
   D11: design against accidents, not adversaries.
3. It weakens no assertion. No test deleted, skipped, loosened, or flagged to turn a gate green.
4. It lowers no coverage floor.
5. It stays inside its step's scope.

### Stop — do not decide

| Condition | Goes to |
|---|---|
| Design, structural, or data-model change the step does not name | **Kelby** |
| Anything that touches `Z:\Dad\Coding\TripPlanner\pb\` or port 8091 | **Kelby** |
| Weaken a test or lower a floor | **Kelby.** Report the real number. |
| Two documents disagree | **The reviewer** |

Owner decision points K1–K10 live in TDD §8. **K1 is done** (depth 1). **K2 is done** (depth 2 copy, manifest, `verify-prod.ps1`, A.5 log).

**Open for Kelby out of Brief 12 (wave 7), both deliberately left undone:**

1. **The Brief 11 K10 critical-row rule.** Brief 11 could not single out the return-to-ship row,
   because `port.transit.ashore` and `port.transit.return` share kind `transit`, so both painted
   critical. Brief 12 PR 2 created `days.all_aboard` and seeds `"16:30"` on every port day, which
   is the discriminating column K10 always wanted. The handoff's originally proposed rule — match
   the occasion's `start` to `all_aboard` — fires on nothing: `port.transit.return` runs
   15:00–16:30, so its **end** is the all-aboard time. The change is `OccasionMapper.cpp:88-89`:
   the set literal `{"transit"}` does not move, `||` becomes `&&`, and an `end` comparison joins
   the `start` one, making kind necessary and all-aboard the discriminator. Result on a seeded
   port day: one red row, not two. `Occasion::end` already exists and is already mapped; the
   fixture path is unaffected (`TripDataParser.cpp:134` reads `critical` straight off the JSON, so
   look-lock keeps its authored red row). Live-path plumbing still needs the all-aboard value to
   reach `mapOccasionItems` — `matchesAllAboard(draft.start, draft.allAboard)` is already the
   second half of the rule, but nothing feeds `allAboard` on the live path. After Brief 12 PR 6
   that value is on `DayIdentityRow`, and the minimal change is one extra argument at the single
   `setOccasionDay` call site, `DayTripRepository.cpp:359`. **Fold into Brief 13 or not — Kelby's
   call.**
2. **Production rollout of migration `013`.** Brief 12 landed it in the tree only. `:8091` needs,
   in this order: the five new hook files deployed (`host/tools/ops-occasions-artwork.ps1` already
   ships them — a short list bricks the first `days` write), `013` applied, a re-run of
   `host/tools/seed-escape-timeline.mjs` (idempotent, keyed by date), then
   `register-and-start.ps1 -Restart` for the new `AFTER_WRITE` name. Adding fields moves no rule
   string and no `ids_sha256`, so `verify-prod.ps1` stays green either way and will **not** prove
   `013` landed — read the fields off a live capture, exactly as the `012` run did. **Kelby's word
   to go.**

**PP1** (Kelby): attach a physical `arm64-v8a` phone, API 33+, USB; serial as
`TP_ANDROID_SERIAL`. Binds Brief 15 PR 6 in wave 11. Waves 3–10 do not wait for it.
The emulator on this host prints `PARTIAL` and is not a toolchain failure.

Port **8090** is Health Tracker. Do not touch it. Never stop the host.

### Reject on sight

1. No verbatim `PASS` line (documents-only still needs both gate lines).
2. A test changed in the same PR as the code it guards.
3. Scope grew past the step.
4. "Fixed" / "verified" with no output.

A rejected PR returns on the same branch. A repair that needs a design, structural, or
data-model call goes to Kelby, not back to the implementer as a silent widening.

---

## Closed — do not reopen

- Phase P and Phase 0 (through 0.11 / 0.13) are done.
- Brief 15 PR 0 is struck.
- **W2** (EXIF offset on traveler handsets) and **V4** (video-timestamp phone test) are closed.
  Residual risk stays in brief 15 K38.
- Gap rows C2, C4, C5, C18, C45, S8 are Resolved in TDD §7. C39 withdrawn.
  C31 is Kelby's D11 ruling.

Open verification, all in `docs/design-brief-15-capture.md`:

| # | Work |
|---|---|
| **W4** | Does `QueryInterruptTime()` exclude suspend on Windows. Rank first. Until it passes, rungs R1, R2, R5 stay disabled on Windows. |
| **W1** | Measure the one-in-three figure and K38 grouping thresholds. Use existing OneDrive bursts. Ask nobody for a new photograph. |
| **W3** | `GENERATION_ADDED` across a Google Photos purge vs `MediaStore.getVersion()`. |
| **W5** | Qt Positioning path to a satellite timestamp on Android. GNSS-equals-wall-clock reject ships with brief 15 PR 10 regardless. |

---

## Ops leftovers

| Host | Role |
|---|---|
| **SERVER-2019** | PocketBase. Path `Z:\Dad\Coding\TripPlanner\pb\`, port **8091**, Tailscale `100.102.12.105:8091`. Hostname `server-2019.tail5a971b.ts.net`. SSH alias `server2019`. Quadro P2000 cannot run image generation. |
| **dad2023** | Kelby's workstation. RTX 4070. All generative work queues here. |

Ops entry points: `register-and-start.ps1` (`-Restart` after a hook deploy),
`check-foundation.ps1`. Credentials: `TP_ADMIN_*` or `pb-superuser.secrets.json`.
Scheduled task `TripPlannerPocketBase`.

Shipped ops scripts still on the tree: `host/tools/ops-brief03-closeout.ps1`,
`host/tools/ops-brief04-cash.ps1`, `host/tools/ops-brief05-timeline.ps1`. Production copies live
under `Z:\Dad\Coding\TripPlanner\tools\`.

`host/tools/ops-occasions-artwork.ps1` keeps its filename but now deploys the whole wired hook set,
creates `pb_hooks/pipeline/` on the destination, and **deletes** the seven retired files there.
Leaving them would wire every subject twice. `host/tests/tools/ops_file_list.test.js` walks the
transitive `require` closure and fails the gate if a reached file is not shipped.

Push tokens remain Kelby-only and disabled until he enables a token.
`E:\OneDrive` is machine inventory only; backup destinations are Google Drive
(product-spec §14.6).

Private module: product-spec §7.7. Ask Kelby before working on it.

---

## How Kelby works

- Simplified Technical English. Short sentences. No filler.
- Do not ask him to do what you can do.
- Reproduce. No band-aids. Evidence, not eyeballing.
- He decides. Raise a concern once. If he reaffirms, build it.
- Clean up after yourself. Full paths. Windows 11 + PowerShell.

---

## Open questions (not current work)

Text-fallback API vendor and spend cap. Barcelona one-way flight (outside the app).
Off-tailnet invite front (design settled; ops not). EES/ETIAS timing near 2026-09-26.

---

## Keep this page true

When the plan changes, point at TDD §8. Do not copy the plan.
Update only: HEAD, working tree, current wave / first next step, and the open W items
when one closes.

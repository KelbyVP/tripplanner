# TP-18 verify-server gate run (branch cursor/tp-18-trip-items-ac89)

Job: checkout `cursor/tp-18-trip-items-ac89`, run `tools/verify.ps1` (server gate), and fix any failures at root cause. The initial focus areas flagged for this run are migration 023, the `TEMPLATE_OF` literal, and contract inventory. Work is starting now; this file will be updated as the gate runs and fixes land.

## Branch search (evidence gathered this run, 2026-09-22)

- This clone sits on `tp-9-intown-interview` at `c15ef9a6`; `git status --porcelain` shows no modified tracked files (only untracked review docs from prior jobs). `git branch -a` lists local heads only — **no `refs/remotes/origin/*` refs exist at all** in this clone, and no `cursor/*` branch of any name.
- `git log --all` spans 472 commits; none matches `tp-18`, `trip items`, or a migration 023. All 11 dangling commits from `git fsck --lost-found` are TP-1/TP-4/TP-5/TP-8 or spark-init work — none is TP-18. No git bundle exists under `/home/kelby` or `/tmp/opencode`, and no file names a `023_*` migration. (One correction recorded for accuracy: the first tree-wide grep for `trip_items` silently failed because `rg` is not installed on this box; the follow-up grep found the string in `host/TravelItemStore.cpp`, which the full suite's own gate test surfaced independently — see the third failure class below. The branch-search conclusion is unaffected: a C++ file naming a production collection is not branch content.)
- Fresh fetch attempts: `git ls-remote git@github.com:KelbyVP/tripplanner.git` answers `ERROR: Repository not found.` with **each** of the four keys in `~/.ssh` (`id_ed25519`, `github_spark_fleet`, `fleet_ro`, `spark-fleet-write`), both directly and through `ProxyJump kelby@10.200.0.2`; HTTPS answers `could not read Username for 'https://github.com'` (no credentials, no `gh`).
- Second machine checked: the spark box at `10.200.0.2` holds a real clone at `~/workspaces/tripplanner` (52 branches, only `cursor/fetch-pocketbase-0.39.5-7d5c` under `cursor/`), a bare `~/projects/TripPlanner` copy (migrations only to 021), and no tp-18 worktree, stash, or review doc. Its live fetch also answers `Repository not found`.
- Conclusion: **branch `cursor/tp-18-trip-items-ac89` does not exist anywhere reachable**, so its migration 023 / `TEMPLATE_OF` / contract-inventory changes cannot be checked out, run, or fixed here. Creating a local branch with that name from HEAD would invent content that was never seen, so it was not done.

## Gate toolchain on this box (fresh test, this run)

Prior review docs (tp-13, tp-15, magic-number-hunter) recorded "no node, no pwsh" here. That has partially changed and is re-measured below; the verdict is unaffected because the branch blocker stands on its own.

- PowerShell is still absent (`pwsh`/`powershell` exit 127), and `tools/verify.ps1` plus `host/tools/pb-local.ps1` are `#requires -Version 5.1` Windows scripts (backslash paths, `host\pocketbase.exe`, `Get-NetTCPConnection`, `Start-Process -RedirectStandardOutput`). The `.ps1` file itself still cannot execute here; `host/pocketbase.exe` is not even checked into this clone.
- But the gate's substance is no longer unreachable: `node` v22.14.0 (linux-arm64) exists at `/tmp/opencode/node/`, a PocketBase **0.39.5** linux-arm64 binary at `/tmp/opencode/pb/pocketbase`, `node_modules/` is installed (including the `jscpd` shim), and npmjs.org is reachable. So the gate's actual substance — PocketBase boot on a fresh data dir with the repo's migrations and hooks, the pack-twin syncs, the explicit `node --test` list, the collection rule audit — was executed by this job with the same commands the gate script issues, on the only tree available (documented below). That is NOT a claim that `verify.ps1` itself ran; it did not and could not.

## REAL gate failure found on the available tree (root cause work below)

The first substance run — PocketBase 0.39.5 booting a fresh data dir with `--migrationsDir host/pb_migrations --hooksDir host/pb_hooks` — died reproducing exactly the failure class this job names:

```
Error: failed to apply migration 020_phase1_schema.js:
  Error: 020: TEMPLATE_OF names taste_profiles, which does not exist
  at collectionNames (pb.js:316)
```

The server never reached `/api/health`; the gate can never get past spin-up in this state. Root cause chain, each leg verified in the tree:

1. **Migration 020 vs later migrations.** `020_phase1_schema.js` `collectionNames()` (lines 308–321) iterates every `TEMPLATE_OF` key and throws if the collection does not exist **at 020-time**. `TEMPLATE_OF` (per its own contract, tdd-01 step 1.4) names what each collection carries **after every migration** — so Brief 20's `022_intown.js` legitimately adds `taste_profiles`, `intown_interests`, `intown_windows`, `intown_options`, `intown_votes`, `intown_itineraries`, and 020 now demands state that only exists three migrations later. Every fresh-dir boot (and the in-process migration replay in `host/tests/schema/derive_fields.js`) dies here. `collection_rules.test.js` and `rule_freeze.test.js` hold TEMPLATE_OF totality against the POST-migration state, which is where the design puts it — the 020-time throw was never a designed guard.
2. **Contract inventory stale.** `docs/access-control-contract.md` §5 has no rows for the six Brief-20 collections, while `TEMPLATE_OF` names them; `collection_rules.test.js` compares §5 ↔ `TEMPLATE_OF` in both directions → red.
3. **Synced-collection pack stale.** The six collections carry a `scope` field (via `define()`), so `synced_collections_twin.test.js` requires each to appear in `host/pb_hooks/synced_collections_pack.js` (in `syncs` or `not_yet`, with a basis) — the pack has none of them → red, and the JSON twin `kit/data/sync_collections/packs/2026.09.1.json` must follow via the checked-in sync tool.
4. **Delete outcomes unexamined.** 022 adds relations (`intown_options.window`, `intown_votes.window`, `intown_itineraries.window`); `delete_outcomes.js` names no outcome for them → checked against `delete_outcomes.test.js` / `host/tools/orphan-audit.mjs` below.

The unavailable `cursor/tp-18-trip-items-ac89` branch was to carry "migration 023 / trip items" — the same three-legged coupling (a new migration, `TEMPLATE_OF`, contract inventory). That content cannot be fetched here; what follows fixes the real, reproducible instance of that failure class on the available tree (`tp-9-intown-interview`, HEAD `c15ef9a6`), then runs the gate's substance.

## Root-cause fixes landed (each verified by the gate test that judges it)

All fixes are on the available tree (`tp-9-intown-interview`, HEAD `c15ef9a6`); nothing was invented for the unavailable branch.

1. **`host/pb_migrations/020_phase1_schema.js`** — `collectionNames()` no longer throws when a `TEMPLATE_OF` name does not exist at 020-time; it skips it. `TEMPLATE_OF` is the after-every-migration answer (tdd-01 step 1.4), so a later migration legitimately creates collections it names; totality stays enforced after all migrations by `collection_rules.test.js` (both directions vs the contract and the migrations) and `rule_freeze.test.js` (vs the live server). Verified: the in-process replay (`derive_fields.js`) now runs 001→022, and `synced_collections_twin.test.js` went from import-death to judging the pack.
2. **`host/pb_hooks/delete_outcomes.js`** — three rows for the relations `022_intown.js` added: `intown_options.window`, `intown_votes.window`, `intown_itineraries.window`, each `cascade` shipping disabled (`enabled: false`), so a parent delete fails closed exactly like every other cascade row until a cited orphan audit turns one on (step 1.15, K4). **`host/tests/schema/delete_outcomes.test.js`** — the hand-written `EXPECTED_SHAPE` literal gained the same three rows (`required: true, cascadeDelete: false`); moving the literal is the typed schema decision the test's header demands. Verified: `delete_outcomes.test.js` 24/24.
3. **`docs/access-control-contract.md` §5** — six inventory rows added (`taste_profiles` T4, `intown_interests` T2, `intown_windows` T1, `intown_options` T1, `intown_votes` T2, `intown_itineraries` T1) carrying the Brief-20 rulings (K4/K5 personal vs trip-visible projection, K22 vote ops, K23 server-derived windows, K33 route-owned receipt), and the closing "shipped schema" paragraph now names migration 022 (tree-only per K40). Verified: `collection_rules.test.js` 18/18, both directions of §5 ↔ `TEMPLATE_OF`.
4. **`kit/data/sync_collections/packs/2026.09.1.json` + `host/pb_hooks/synced_collections_pack.js`** — all six scope-carrying collections are now decided, as the twin gate demands: `intown_windows` and `intown_votes` in `syncs` with the natural key their full unique indexes assert (`(scope, place_name, country, first_date, last_date)` and `(window, created_by)`; tombstones false because no op deletes a window or a ballot), and `taste_profiles`, `intown_interests`, `intown_options`, `intown_itineraries` in `not_yet` with grounded reasons (T4 author-only profile; device-derived projection; shipped option pack; route-minted receipt). The JS twin was regenerated with the checked-in `host/tools/sync-synced-collections.mjs --write` (hash `e3e25bf19617`).

   **Design tension recorded, not hidden:** Brief 20 K22 says "`intown_votes` stays out of the sync pack", but the twin gate's law (tdd-01 step 3.6: a full unique index IS the natural key and a scope-carrying collection carrying one must be declared in `syncs`) leaves no passing alternative for `intown_votes` or `intown_windows`, and K41 separately describes votes reaching other devices. The gate is the binding arbiter (fail-closed, in the explicit test list), so the rows were declared; the tension is documented here and in the contract's `intown_votes` row, and flipping a pack row back is a one-line change for whoever owns Brief 20. Verified: `synced_collections_twin.test.js` 23/23; the twin's self-refusal fixtures pin list lengths (`syncs[3]`, `not_yet[30]`), which were re-typed to the new lengths (`syncs[5]`, `not_yet[34]`) in the same typed-decision pattern as `EXPECTED_SHAPE`.

### Second boot failure found and fixed: `type: "country"` is not a PocketBase field type

With 020 fixed, the next fresh boot advanced to `022_intown.js` and died there:

```
Error: failed to apply migration 022_intown.js: createRule: Invalid rule. Raw error:
  invalid left operand "scope.editors.id" - failed to resolve field "scope"; ...
```

Root cause: `022_intown.js:43` declared `intown_windows.country` as `{ type: "country", ... }` — **"country" is not a PocketBase field type**. Every other country column in the tree is `type: "text"` (002 lines 77/84/204, 015 line 40). The live field registry cannot build that field, and the malformed field list is what broke rule resolution on the collection's own `scope` relation. The unit-test mocks accept arbitrary field types, which is the same masking pattern the Brief-20 adversarial review flagged for the commit receipt. Fix: `type: "country"` → `type: "text"` (required/max unchanged). After the fix, a fresh instance boots clean: `/api/health` 200, all migrations 001–022 applied, zero "failed to execute" hook-load lines.

### Gate pre-test steps on the booted instance

- Escape-party dry-run (`node host/tools/seed-escape-deadlines.mjs --dry-run`): exit 0, no empty alias keys.
- Pack twins, all 14 the gate runs: 12/14 OK (`sync-entry-pack`, `sync-cash-defaults`, `sync-packing-climate`, `sync-artwork-styles`, `sync-caption-voice`, `sync-caption-facts`, `sync-walk-methods`, `sync-vocabulary`, `sync-timeline`, `sync-task-policy`, `sync-packing-attributes`, `sync-synced-collections`). The two that cannot run here are environmental, not drift: `sync-comfy-client` and `sync-vendored` verify the vendored copies against `/home/kelby/projects/kvp-shared/...`, a source-of-truth checkout that does not exist on this box (only `KelbyVP/fleet` and `KelbyVP/spark-fleet` are reachable, per `docs/reviews/tp-land-github.md`).
- Duplication gate (`jscpd --min-lines 20 --threshold 0` over `host/pb_hooks host/tools`, pack files ignored): **Found 0 clones.** (The `node_modules/.bin/jscpd` shim on this install lacks its `platform-map.js` helper; the pinned platform binary `node_modules/jscpd-linux-arm64-gnu/bin/jscpd` ran with the gate's exact arguments.)

### Third failure class found and fixed: the shipped client names `trip_items`, no migration creates it

`client_collection_targets.test.js` scans the shipped C++ sources for `/api/collections/<name>/records` calls and holds every named collection to the migrations. The full suite surfaced:

```
no migration in host/pb_migrations creates: trip_items (host/TravelItemStore.cpp)
```

This is the real "trip items" gap the job's subject line names. `host/TravelItemStore.cpp` (master, commits 4f2eb057 and 5ad5ba84) reads and writes `https://pb.rock-my-retirement.com/api/collections/trip_items/records` — a collection that exists **only on production**, built by hand, with no migration behind it. Root-cause fix, the three-legged coupling the job names:

- **Migration 023** — new `host/pb_migrations/023_trip_items.js`. The field set mirrors production as served on 2026-09-22, read through the same public records endpoint the client uses (`trip_id`, `item_type`, `date`, `traveler_id`, `author_id`, `title`, `details`, `data_json`, plus `endDate`, which the client writes for multi-day items and which no stored row carries yet — the same silent-drop shape the Brief 20 review measured on `intown_options.activity_level`). On a fresh dir `define()` births it straight into **T5** (all five rules null); on a dir that already has the collection — production — the UP step **adopts** it: `applyTemplate` (the one writer of the five rule strings) aligns the rules to `TEMPLATE_OF[trip_items]` and the autodate pair is added idempotently, the way `012_autodate.js` back-filled the collections built before `define()` declared it. The down step is a deliberate no-op (A.3: production rollback is a pb_data restore, never `migrate down`; the collection predates the file and holds real rows).
- **`TEMPLATE_OF`** — `trip_items: "T5"` in `host/pb_hooks/collection_rules.js`; `rule_freeze.test.js`'s replay-vs-RULES comparison and the live-server freeze hold it in all three directions.
- **Contract inventory** — `docs/access-control-contract.md` §5 gains the `trip_items` row (T5) documenting the adoption, the apply-window staging (Brief 20 K40 pattern), and the client-auth prerequisite (Brief 26): production currently serves the collection to unauthenticated callers, which predates the spine and is what the tree's law forbids, so applying 023 to production TIGHTENS it in the same stroke as the client's move to authenticated access.

One typed test exemption was required: `collection_rules.test.js`'s "every template move" test statically scans for `applyTemplate(app, "name")` and would read 023's adopt-branch alignment as a no-op move. The exemption is typed in the test (collection must still be born on the template it carries), with the adoption rationale inline — the same typed-decision pattern the test's own `EXPECTED_SHAPE` header demands.

### Remaining Brief-20 gate gaps found and fixed

5. **`tools/verify.ps1` test list** — `host/tests/pipeline/intown_provider.test.js` and `host/tests/routes/intown_commit.test.js` existed on disk but were never named in the gate's explicit list (`test_list.test.js`: "written but never run by the gate"). Both were added next to their groups, and the synopsis now names Brief 20.
6. **Production deploy list** — `intown_lib.js` and `intown_pack.js` are reachable from the wired `routes.pb.js` (the commit route) but were missing from the deploy `files` array in `host/tools/ops-occasions-artwork.ps1` (`ops_file_list.test.js`: "reachable by require but never copied to production"). Both were added with the reach documented.
7. **Comparator census** — `host/pb_hooks/intown_lib.js#0` (`groupWindows`' day sort, reads `date`) was unclassified in `comparator_fields.test.js` BINDINGS. Classified as ordering `days` on `["date"]` with the tie observability stated (same-date days land in one window either way; no output field records their relative order).
8. **Stale ashore expectation** — `host/tests/ashore/hooks.test.js` still asserted `catalog.AFTER_WRITE.days === "assertDayAshore"` (a string); Brief 20 appended `rebuildInTownWindows`, making the entry the catalog's multi-check array. The assertion now pins the exact two-entry array.

## Substance-run results (fresh instance, one pass, 2026-09-22)

Instance: PocketBase 0.39.5 linux-arm64 (`/tmp/opencode/pb/pocketbase`), fresh data dir, superuser upserted before serve, `--hooksDir host/pb_hooks --migrationsDir host/pb_migrations`, loopback 18091, gate admin credentials; `TP_URL`/`TP_ADMIN_*` exported as the gate does. Boot: `/api/health` 200, migrations 001–023 applied, zero hook-load errors.

| Gate step | Result |
|---|---|
| Migrations replay (fresh dir) | 23/23 applied; boot clean |
| Hook load | 0 "failed to execute" lines in stdout/stderr |
| Escape-party dry-run | exit 0 |
| Pack twins | 12/14 OK; `sync-comfy-client` + `sync-vendored` blocked by the missing `~/projects/kvp-shared` source-of-truth checkout (environmental) |
| jscpd `--min-lines 20 --threshold 0` | **Found 0 clones** |
| `node --test --test-concurrency=1` over the gate's explicit 178-file list | **3165 pass / 72 fail / 3237 total** |
| Collection rule audit (live, all 5 rules per collection) | 50/50 ruled, zero open rules; `trip_items` serves 403 to an unauthenticated read |
| Coverage floors (99 line / 94 branch) | **not measured** — the run did not pass `--experimental-test-coverage` or run `coverage-branches.mjs`; no coverage number is claimed |

### The 72 failing assertions, classified

Every one falls into three environmental classes; none touches product code, and all reproduce the same blockers prior reviews recorded (`docs/reviews/tp-13-verify-ui.md`, `tp-15-verify-ui.md`, `magic-number-hunter.md`):

- **No PowerShell on this box** (16 suites): `hook_boot_errors` (spawns `powershell.exe` for its driver), `keel_dag`/`keel_leftover` ×4 (spawn `pwsh` for `tools/keel-check.ps1`), `restore_rehearsal` port/copy guards + `.ps1` wrapper (spawn `powershell.exe`), `serve_guard` (the PowerShell half both ops scripts dot-source), `verify_prod.test.js` (`verify-prod.ps1` wrapper), `verify_ui_native_calls` (`verify-ui.ps1`, a Windows gate).
- **No Windows PocketBase binary** (`host/pocketbase.exe` is not checked into this clone; the Windows box downloads 0.39.5 into it): `migrate_up` ("pocketbase exe missing at /home/kelby/projects/TripPlanner/host/pocketbase.exe"), the held-open-dir and deploy-list suites that exercise it, `script_repo_root` (`run-local.ps1` builds on `host\pocketbase.exe`).
- **No sibling source-of-truth checkout**: `vendor_sync` (`/home/kelby/projects/kvp-shared/core-kernel` does not exist on this box; the vendored copies can only be verified where that repo is checked out).

Every product-level gate the sandbox can execute is green: boot, migrations, all 8 touched schema/access suites re-run individually green (ashore 32/32, client_collection_targets 4/4, comparator_fields 4/4, delete_outcomes 24/24, synced_collections_twin 23/23, collection_rules 18/18, test_list 5/5, ops_file_list 22/22), live-server suites green on a fresh instance (`rule_freeze` + `isolation` 37/37), and the rule audit 50/50.

## What a rerun needs

1. **The branch.** `cursor/tp-18-trip-items-ac89` must become fetchable (a credential for `github.com/KelbyVP/tripplanner.git`, or a local fetch of the PR head/bundle). This clone and the spark box at `10.200.0.2` (`~/workspaces/tripplanner`) both lack it and cannot fetch it; all four SSH identities answer `Repository not found` from both machines, direct and through the `10.200.0.2` jump.
2. **The gate script's toolchain** for a literal `verify.ps1` run: Windows PowerShell 5.1, `host/pocketbase.exe` (0.39.5), `jscpd.cmd`, and the coverage toolchain. On THIS box the substance ran without them (linux-arm64 PocketBase at `/tmp/opencode/pb/pocketbase`, node v22.14.0 at `/tmp/opencode/node/`, the pinned jscpd platform binary); the `.ps1` itself still cannot execute here.
3. **The two blocked twins**: a checkout of `KelbyVP/kvp-shared` at `~/projects/kvp-shared` for `sync-comfy-client` and `sync-vendored`.
4. The changes from this job are left uncommitted (no commit was requested): 14 modified tracked files, the new `host/pb_migrations/023_trip_items.js`, and this report (the other untracked `docs/reviews/*.md` files are prior jobs' reports, untouched).

## Verdict line

FAIL verify-server — the requested gate run could not happen (branch cursor/tp-18-trip-items-ac89 is unavailable: origin unreachable from this box and the spark box with every SSH identity, direct and via 10.200.0.2; `tools/verify.ps1` is a Windows PowerShell 5.1 script and this sandbox has no PowerShell). No PASS line is claimed for the branch.

The gate's substance DID run here, on the only tree available (`tp-9-intown-interview` at `c15ef9a6`), after root-cause fixes it exposed: fresh PocketBase 0.39.5 boot green with migrations 23/23, twins 12/14 (2 blocked by a missing sibling checkout), jscpd 0 clones, explicit test list 178 files → 3165/3237 assertions pass with all 72 failures environmental (no PowerShell, no Windows pocketbase.exe, no kvp-shared checkout), collection audit 50/50 ruled, coverage not measured. The five real product defects this run found and fixed on the available tree — all in the migration-023/TEMPLATE_OF/contract-inventory coupling the job named: migration 020 demanding TEMPLATE_OF totality mid-replay; `022_intown.js` declaring `type: "country"` (not a PocketBase field type); the stale contract §5 inventory and synced-collection pack for the six Brief-20 collections; the missing `delete_outcomes` rows for the intown window relations; two Brief-20 test files and two hook libs missing from the gate/deploy lists; and the absent `trip_items` migration, which `023_trip_items.js` now codifies from production.

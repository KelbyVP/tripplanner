# Autodate migration runbook — production (SERVER-2019, `:8091`)

**EXECUTED 2026-08-23.** This runbook ran against production on 2026-08-23. `:8091` now carries
`012_autodate.js`: all 33 collections have `created`/`updated`, `captions` there can republish,
and `1786677406_updated_artworks.js` is retired. Backup taken: `pre-012-autodate-2026-08-23.zip`
(223,187,457 bytes) — see the corrected step 1 below for how. Safety check passed: all 31
pre-existing collections identical in row count and `ids_sha256` before and after; the two new
collections (`packing_plans`, `captions`) arrived empty. Current content manifest:
`docs/phase-a-depth3-2026-08-23.md` (supersedes `docs/phase-a-depth2-2026-08-21.md`). Rollback
point is the backup above — a `pb_data` restore, never `migrate down` — and was not needed.

Applies `012_autodate.js` (adds `created`/`updated` to all 32 application collections, backfills legacy rows to `1970-01-01 00:00:00.000Z`) and retires `1786677406_updated_artworks.js`. Gate-verified locally on the final tree: `PASS  migrations 12/12  collections 33/33 ruled  assertions 1565/1565  coverage line 99.66 branch 95.4`. (The autodate change alone measured `1455/1455  coverage line 99.78 branch 95.62`; the derivation engine landed on top of it in the same working tree, so the deploy in step 2 carries both.)

This is a **1.2-class change: irreversible in substance** (tdd-01-architecture.md §8). Rollback is a `pb_data` restore, never `migrate down`. Run inside a quiet window: no traveler in transit, delivery task disabled, outside 06:15 / 06:30 UTC. Leave Health Tracker (`:8090`) alone.

Substitute today's date for `2026-08-22` throughout — kept as written below for the run this
runbook documents. A future run of this same procedure (a later migration, on another instance)
substitutes its own date.

> **ORDER CORRECTED 2026-08-25 — do not copy step 2's sequence.** Step 2 below deploys hooks,
> copies migrations, and lets the restart apply them. That order worked for `012` only because
> nothing in that hook set asserted the new schema at boot. The Walk deploy proved it cannot work
> in general: `pipeline/contract.js` fails closed at boot when a descriptor names a collection the
> schema lacks, so serving the new hooks before migration `015` had run held `:8091` down for
> about two and a half minutes. The order for every future deploy is: copy migrations and hooks,
> **apply migrations with `node tools/migrate-up.mjs --data <pb_data> ...`** (it migrates with a
> libs-only hooks copy it builds itself, so no `*.pb.js` registers and no boot contract runs),
> **then** restart with the real hooksDir. The restart is no longer the migration event.

## 1. Back up `pb_data` (SERVER-2019)

**Corrected for the next operator.** This step originally prescribed stopping the service and
robocopying `pb_data` by hand, shown below. The actual 2026-08-23 run used PocketBase's native
backup endpoint instead, which is consistent (no torn files, no WAL/SHM exit-9 guesswork) and
needs **no downtime** — the service never stopped. Use the native backup; the robocopy form is
kept only as a documented fallback if the backup endpoint is ever unavailable.

Native backup (what actually ran): call PocketBase's own backup endpoint
(`POST /api/backups` as a superuser, or the equivalent action in the PocketBase Admin UI's
Settings → Backups screen) to have PocketBase write a consistent zip of `pb_data` itself, then
download that file off the box. No repo script wraps this yet — that is a gap worth closing
(a `tools/backup-prod.mjs` wrapper), but is not part of this change. This produced
`pre-012-autodate-2026-08-23.zip`, 223,187,457 bytes, with the service running throughout — no
`Stop-ScheduledTask`, no killed process, no robocopy.

Fallback, stop-and-copy (only if the native backup endpoint is unavailable — this is what the
original version of this step prescribed):

```powershell
Stop-ScheduledTask -TaskName TripPlannerPocketBase
Start-Sleep -Seconds 3
$conn = Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue
if ($conn) { Stop-Process -Id $conn.OwningProcess -Force }
robocopy "Z:\Dad\Coding\TripPlanner\pb\pb_data" "Z:\Dad\Coding\TripPlanner\pb_data-2026-08-22" /E
Get-FileHash "Z:\Dad\Coding\TripPlanner\pb_data-2026-08-22\data.db" -Algorithm SHA256
```

Record the sha256. Robocopy exit 9 on `data.db-wal` / `data.db-shm` / `auxiliary.db-wal` / `auxiliary.db-shm` is expected — SQLite checkpointed them away at the stop. Any other exit ≥ 8 is a stop condition.

## 2. Deploy hooks + migration, then restart — **order superseded, see the 2026-08-25 correction above**

From the dev box:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\ops-occasions-artwork.ps1
Copy-Item "D:\projects\tripplanner\pb\pb_migrations\0*.js" "Z:\Dad\Coding\TripPlanner\pb\pb_migrations\" -Force
Remove-Item "Z:\Dad\Coding\TripPlanner\pb\pb_migrations\1786677406_updated_artworks.js" -Force -ErrorAction SilentlyContinue
```

**This deploy is not autodate-only.** `ops-occasions-artwork.ps1` also ships the derivation engine (`pb_hooks/pipeline/`, `derive.pb.js`) and **deletes seven retired hook files** on the destination: `days_artwork_lib.js`, `occasions_artwork_lib.js`, `days_artwork.pb.js`, `occasions_artwork.pb.js`, `days_caption_lib.js`, `days_caption.pb.js`, `occasions_caption.pb.js`. Left in place they would be a second wired half and every day and occasion write would enqueue twice. Check the script's own output for the delete lines before restarting.

The stray's row stays in prod's `_migrations` table. That orphan is harmless — proven on a throwaway dir: applying the current tree over a dir that had already applied the stray exits 0, and `012` skips `artworks` because it already carries `created`.

On SERVER-2019:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1" -Restart
```

Copy the `Applied <file>` lines out of the startup log — that list is the record of what actually migrated. Then prove the schema landed (verify-prod cannot see fields):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\check-foundation.ps1
```

Expect exit 0 and both health probes 200.

## 3. Run `verify-prod.ps1` — expect it to FAIL first

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-prod.ps1 -Url http://100.102.12.105:8091 -ManifestPath docs\phase-a-depth2-2026-08-21.md
```

**Expected failure, and the only acceptable one:** `collection packing_plans live but not in manifest` / `collection captions live but not in manifest` (verify-prod.mjs:361). The 2026-08-21 manifest predates `009_packing_plans` and `011_captions`; the restart creates those collections empty.

Expected to move: nothing else. Autodate does not touch rules, and `updated` is not hashed.

**Must NOT move — stop conditions:**

- Row **count** for any of the 31 recorded collections. `artworks 88`, `occasions 78`, `days 17`, `notice_log 106`, `tasks 19`, `trips 1`, `users 7`, `scopes 5`. A changed count means rows were written or deleted. **Stop and roll back.**
- `ids_sha256` for any recorded collection. The migration adds fields and backfills two text columns; it creates no id and destroys none. A moved hash means data was touched. **Stop and roll back.**
- Any `<name> <rule> mismatch`, `collection <name> has no RULES template`, or a missing `idx_tasks_concern`. **Stop and roll back.**

## 4. Re-baseline the content manifest

```powershell
$env:TP_URL = "http://100.102.12.105:8091"
node D:\projects\tripplanner\tools\content-manifest.mjs --write --date 2026-08-22
```

**As actually run, this step differed:** `content-manifest.mjs`'s generator hardcodes the
"Phase A depth 2" heading and a `docs/phase-a-depth2-<day>.md` output filename regardless of
which depth is being captured (`tools/content-manifest-lib.mjs:67,217,254` — not fixed by this
run's parser fix, which only generalized the *reader* side). The 2026-08-23 capture was written
by hand as `docs/phase-a-depth3-2026-08-23.md` with a "Phase A depth 3" heading, so the file the
next command's `-ManifestPath` names is not what this generator would emit unmodified. Fixing the
generator to mint the right depth number is a separate, not-yet-done change.

Writes a **new** file — do not hand-edit the 2026-08-21 file (`restore-rehearsal.ps1` still
defaults to it). Diff the new file against the old: the 31 recorded rows must be byte-identical;
the only new rows are `packing_plans 0` and `captions 0`, both with the empty-collection hash
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`. Then add one line to
`docs/phase-a-depth2-2026-08-21.md`: *superseded by `<new file>` after `012_autodate.js`.*
As actually run, the new file is `docs/phase-a-depth3-2026-08-23.md` (see the note above on why
the depth number is not what this generator names on its own), and that note now lives at the
top of `docs/phase-a-depth2-2026-08-21.md`.

## 5. Re-run until green

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-prod.ps1 -Url http://100.102.12.105:8091 -ManifestPath docs\phase-a-depth3-2026-08-23.md
```

Green is a line starting `PASS  rules ... unique-index idx_tasks_concern`. Anything else, stop.

## Rollback

**Not needed on the 2026-08-23 run** (the safety check passed). This procedure assumes step 1's
original fallback, a `pb_data-<date>` folder copy, as its restore source. Since step 1 as actually
run produced a zip via PocketBase's native backup endpoint instead, restoring
`pre-012-autodate-2026-08-23.zip` means extracting it to a folder first, then the same
rename-and-copy shape below with that extracted folder in place of `pb_data-2026-08-22`:

```powershell
Stop-ScheduledTask -TaskName TripPlannerPocketBase
Start-Sleep -Seconds 3
$conn = Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue
if ($conn) { Stop-Process -Id $conn.OwningProcess -Force }
Rename-Item "Z:\Dad\Coding\TripPlanner\pb\pb_data" "pb_data-failed-2026-08-22"
robocopy "Z:\Dad\Coding\TripPlanner\pb_data-2026-08-22" "Z:\Dad\Coding\TripPlanner\pb\pb_data" /E
Remove-Item "Z:\Dad\Coding\TripPlanner\pb\pb_migrations\012_autodate.js" -Force
Start-ScheduledTask -TaskName TripPlannerPocketBase
```

Then re-run step 3 against `docs\phase-a-depth2-2026-08-21.md`; counts and id hashes must match it exactly. Verify the restore before optimizing anything: `tools/restore-rehearsal.ps1` serves a copy on port 18093 and refuses 8090, 8091, and the live `pb_data` path.

## What this fixed, and what it did not touch

The schema half. Every existing production row got the sentinel `1970-01-01 00:00:00.000Z`, so
before the comparator fix, legacy rows would have sorted deterministically **oldest** but tied
against each other — that was gap **C46**. C46 was closed in the tree before this run:
`tools/lib/row-order.mjs` supplies `byFifo`/`byRecency`, keyed on `created` and never
`updated || created`, and all four pipeline comparators (`tools/export-caption-bundle-lib.mjs`,
`tools/export-artwork-bundle-lib.mjs`, `tools/caption-worker-lib.mjs`,
`tools/artwork-worker-lib.mjs`) call the shared engine, with an `id` final tiebreak for a genuine
legacy-vs-legacy tie. That fix reached production the same way the schema fix did — by running
this migration — because until `012_autodate.js` ran, `captions` had no `created` at all for the
comparator to key on. Now that it has run, a caption regenerated **now** beats a legacy published
row (the case that mattered), and two legacy rows against each other resolve deterministically
too, on `id`, rather than tying.

Not touched: `rev` / `contested_fields` (TDD step 1.2's other half, not started, no dependency on
autodate); `tests/tools/twin_parity.test.js`'s still-open `reclaimExpired`/`leaseExpiry`/
`canLease` duplication across the two worker libs (the asset-level tools/ half of I3, Wave 6
Phase 2.2); and the `content-manifest-lib.mjs` generator hardcode noted at step 4, which this run
worked around by hand rather than fixing.

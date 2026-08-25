# Session handoff - 2026-08-25

Read `CLAUDE.md` first. This file is state and traps, not rules. Where this file and the tree
disagree, trust the tree. It supersedes `docs/SESSION-HANDOFF-2026-08-24.md`, which is kept for the
record of the LLM walk run and the reasoning that replaced it.

---

## 1. Where the tree is

**All of it is merged.** `master` is `deacd61` and carries every branch this session produced. Six
pull requests were opened and merged in dependency order on 2026-08-25:

| PR | Branch | Merge commit on master |
|---|---|---|
| #58 | `phase-1/model-hooks` | `4a40983` |
| #60 | `phase-1/author-admission` | `12e2a10` |
| #62 | `brief-12/ashore-window` | `60ce043` |
| #61 | `brief-13/leave-by` | `1a6431e` |
| #63 | `brief-11/critical-row` | `9073d0a` |
| #59 | `fix/verify-prod-append-only` | `deacd61` |

Each branch had `master` merged into it first, was gated on the merged content, and only then had
its PR merged, so no merge landed ungated. Merge commits, not squashes, so the stack stays readable.

### Gate lines on merged `master` `deacd61`, quoted from the runs that produced them

```
PASS  migrations 15/15  collections 34/34 ruled  assertions 2256/2256  coverage line 99.7 branch 95.43  clones 0
PASS verify-ui  tests 32/32  coverage line 99.19 floor 99
```

`2256` is above every branch tip's count, which is the expected direction: the merges are additive
and two of them needed reconciliation work that added cases.

### What the merges cost, and it was not nothing

`brief-12/ashore-window` auto-merged its registries cleanly but produced **two test failures** that
only exist in the merged world, both in `tests/ashore/hooks.test.js`, both fixed in `5611180`:

- The C1/C24 model-hook seam's fake app store had no `scopes` rows, so `master`'s new
  `assertCreateAuthor` raised `missing scopes/s1` on the model create path before `assertDayAshore`
  ever ran. A fixture gap that only two independently-green branches could expose.
- `assert.equal(Object.keys(catalog.AFTER_WRITE).length, 8)` - author admission registers `tasks`,
  making 9. **A pinned registry count is the wrong assertion**: it fails on any other brief's
  registration and asserts nothing about the row it was written to protect. Replaced with "`days`
  is registered, and every registered name resolves to a function".

That second one is the reusable lesson. A count is not a membership assertion.

### A build-environment gap on this machine

`client/tools/verify-ui.ps1` fails at `VsDevCmd.bat` with `'vswhere.exe' is not recognized`.
`C:\Program Files (x86)\Microsoft Visual Studio\Installer` is on neither the machine nor the user
PATH. Every client-gate run here needs it prepended:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$env:PATH = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer;' + $env:PATH; & 'D:/projects/tripplanner/client/tools/verify-ui.ps1'"
```

No repo file was changed for this. It is a machine PATH gap, and fixing it properly means adding
that directory to the user PATH once.

### A correction to the K10 disclosure

PR #63's body records it and it contradicts what the K10 branch report first said: on the live path
against `:8091`, which has no `days.all_aboard`, the diary paints **one** red row, not zero. The
last-transit-row fallback picks the 15:00 "Return to ship" leg. Zero was the answer for the
originally planned predicate, not for the one that shipped.

---

## 2. Production is untouched and still blocked

**Nothing has reached `:8091` for two sessions.** The live instance still runs migrations
`001`-`012`, 33 collections. It does **not** have migration `013` and does not have Brief 12's hook
set. Migration `015` and the 34th collection (`walks`) are a separate, later ops step; migration
`014` is on `master` and is also not applied.

The block is a capability limit, not a decision: the auto-mode classifier denied a `POST
/api/backups` call - additive, one file, no row and no schema changed - before it ran, and denied an
agent writing permission rules into `.claude/settings.json` as well. Read-only access is fine:
`/api/health` returns 200 on the Tailscale address, `verify-prod.ps1` authenticates, the `Z:` share
lists, and a scheduled-task query over SSH works. Unblocking needs `/permissions` rules for these
shapes, the commands run behind a `!` prefix, or auto mode off for the deploy.

### The deploy sequence — CORRECTED 2026-08-25 after the Walk deploy outage

The 2026-08-24 order ("deploy hooks first, then copy migrations, then restart, and the restart
is the migration event") **cannot work** for a hook set that asserts its schema:
`pipeline/contract.js` fails closed at boot when a descriptor names a collection the schema
lacks, so serving the new hooks before their migration has run refuses to start — that circle
held `:8091` down for about two and a half minutes on 2026-08-25
(`pipeline contract: walk: collection 'walks' is missing`). The order is now:

1. `POST /api/backups` for a rollback point (the `012` precedent is
   `pre-012-autodate-2026-08-23.zip`, 223,187,457 bytes, taken with the service running).
2. Copy the new migrations to `pb_migrations\`; deploy the hook files
   (`tools/ops-occasions-artwork.ps1` ships the wired set).
3. Stop the service, then **apply the migrations before any `*.pb.js` loads**:
   `node tools/migrate-up.mjs --data <pb_data> --migrations <pb_migrations> --hooks <pb_hooks>
   --pb-exe <pocketbase.exe>`. The tool migrates with a libs-only copy of `pb_hooks` it builds
   itself (migrations require `collection_rules.js` and friends, so the libs must travel, but
   with no `*.pb.js` nothing registers and no boot contract runs), and it fails closed on the
   output — PocketBase 0.39 exits 0 even when a migration fails to apply.
4. `register-and-start.ps1 -Restart` with the real hooksDir — the schema now satisfies the boot
   contract. The restart is **not** the migration event any more.
5. Re-run `tools/seed-escape-timeline.mjs` against `:8091` (idempotent, keyed by date; since
   2026-08-25 it names every failed record and exits nonzero on any).
6. Read the fields off a live capture to prove it landed. `verify-prod.ps1` reads only rules, row
   counts and `ids_sha256`, so adding fields moves nothing it can see and it **cannot** prove the
   migration applied.

If `brief-11/critical-row` is merged before this deploy, step 2 also ships that branch's
`ashore_lib.normalizeDayAshore` - see section 3.

### `verify-prod.ps1` fails today, and there is a branch for it

`FAIL collection notice_log count 142 != 130`: the depth-3 manifest pins row counts and
`notice_log` grows on every delivered notice. `fix/verify-prod-append-only` is the fix, unmerged.
It gives the probe a per-collection growth class in `tools/lib/append-only.mjs` (`notice_log`,
`artworks`, `captions` append-only; the rest pinned), and identifies the baseline **prefix by
cardinality** - the oldest N rows sorted `created,id`, N being the manifest's own count - rather
than by a wall-clock cutoff, which could not be recovered after capture and was wrong in both
directions. A deleted baseline row still fails. **The live `:8091` run of that branch is unproven**;
its author had no credentials and no route.

---

## 3. Scope note a reviewer must be told, not left to find

**`brief-11/critical-row`'s second commit `48c5d1f` changes server validation.** A PR titled "Brief
11 K10" reads as client-only; it is not. `48c5d1f` touches:

```
pb/pb_hooks/ashore_lib.js        +35
pb/pb_hooks/after_write_lib.js   +20/-…
tests/ashore/lib.test.js         +54
tests/ashore/hooks.test.js       +43
```

Migration `013` puts no pattern on the seven clock columns and `parseShipTime` trims, so `" 16:30"`
was a **200** and `" 16:30"` was what the wire returned. The client then had two readers of one
legal stored value: the diary trimmed and painted the row red, while `TimeDomain::parseShipHhmm` is
strict and no-trim, so Brief 13's leave-by chip vanished on the same day. `normalizeDayAshore` names
the clock columns that must change and `assertDayAshore` writes them back before validating, so a
value the server accepts after trimming is the value it stores. **Trimming is not rescuing**:
`" 8:00 "` is still a 400. `DayIdentityProject::projectRow` trims at the one client wire seam so a
row written before the fix answers both readers the same.

Name this in the PR body. Do not let the title carry the whole description.

---

## 4. The walk pipeline shipped. Read this before you touch its numbers

The 2026-08-24 handoff said the walk data was not usable. That was true of the **LLM** run and is no
longer the state of the tree.

- **The provider is deterministic.** `tools/walk-providers/geodesic.mjs` is a thin adapter over the
  pure `tools/walk-geo-lib.mjs`: haversine, ceil minutes, berth lookup, basis. It ignores `prompt`
  and `seed`; two seeds give the identical object. `model_id` is
  `geodesic/pier-to-centre-geo-2026.08` - the method, not a model name. It is the **default** in
  `walk-worker.mjs`, `walk-worker-lib.mjs`, `run-local.ps1` and `walk-providers/index.mjs`, all four
  agreeing. `ollama-local.mjs` stays registered as a second opinion and is selected by nobody.
- **Every constant and every coordinate is pack data.** `data/walk_methods/packs/2026.08.1.json`
  carries the method `pier-to-centre-geo-2026.08` and a `berths` table of nine berth/town-centre
  coordinate pairs keyed on the seed's verbatim `country` and `port_name`. Coordinates do **not**
  go in a provider body. `sync-walk-methods.mjs --write` regenerates
  `pb/pb_hooks/walk_method_pack.js` and validates the pack.
- **Nine rows are approved and exported.** `client/assets/leaveby/walk_manifest.json` ships,
  `source: "pipeline"`, bundle `2026.08.25.1`, method `2026.08.1`, per-port `sha256`, a `basis`
  sentence per port. **`client/assets/leaveby/walk_2026.08.1.json` is deleted** - not on disk, not
  in `CMakeLists.txt` RESOURCES, and `tst_leave_by_walk_pack.cpp` fails if either comes back.
- **Halifax is 17/8, and the fixture moved to match.** `escape_day6.json`'s `travelMeta` is
  "17 min walk + buffer" and `tst_leave_by_walk_pack` ties the two: any fixture day painting a walk
  must agree with that port's `walk_min` in the shipped manifest. The tie reads a number beside the
  word in **any** wording, and a string that paints a walk with a number it cannot read is a
  failure, not a skip. The engine's Halifax leave-by is 3:58, not 3:57.
- **The K22 pin lives in `tst_leave_by_walk_pack.cpp` and nowhere else.** A case there sweeps the
  client test sources for `/K22\s*pin/i` and fails on a second claimant. `tst_leave_by_engine.cpp`
  runs synthetic arithmetic minutes and says so.

### Motril's 59-minute walk is real. Do not "fix" it

`Muelle del Dique, Puerto de Motril-Granada -> Plaza de Espana, Motril: great-circle 3.37 km x
route factor 1.3 = 4.38 km; walk at 4.5 km/h = 59 min`. Motril's cruise berth genuinely sits about
3.4 km from the town it serves; the number is the geometry, not a bug in the provider. Its basis
carries `berth position confidence: low`, which is the honest uncertainty about the berth, not about
the arithmetic. Melilla carries the same marker.

---

## 5. Do this next, in this order

1. **Merge #58**, then `phase-1/author-admission` with or straight after it.
2. **Push and open PRs** for `brief-12/ashore-window`, `brief-13/leave-by`,
   `brief-11/critical-row`, in that order. Name the server half of `48c5d1f` in the third PR body.
3. **Merge `fix/verify-prod-append-only`** and re-run `verify-prod.ps1` against `:8091` - that is
   the first thing that will actually exercise it.
4. **Brief 14** (group positions). K9, K22 and K26 were read and edited where Brief 13 invalidated
   them; K26's cross-attach is already implemented on `brief-13/leave-by`.
5. **The rest of Phase 1** - steps 1.2-1.18.
6. **The production rollout** - section 2, when the classifier block is lifted. `013` first, `015`
   and `walks` later.

---

## 6. Open decisions

- **Whether `phase-1/author-admission` merges as part of #58 or after it.** It is a review finding
  of #58 and depends on nothing else, so either works; folding it in makes #58 bigger and
  re-reviewable, merging after leaves a known hole on `master` for the length of one PR.
- **Whether the `walks` rollout waits for a Brief that reads walk rows from the server.** Nothing on
  any branch requires production to hold `walks`: the client reads the exported manifest, and the
  nine rows live in the disposable `_local/` instance. There is no scheduled walk worker on purpose
   - a recurring trigger automates a workload of nine rows that happens once.
- **Whether `docs/phase-a-depth3-2026-08-23.md` gets re-baselined after `013`/`015` land.** Adding
  fields moves no rule string and no `ids_sha256`, so the manifest does not strictly need it; adding
  the 34th collection does.

---

## 7. Traps from this session

**An ungated artefact drifts further than "stale".** The six leave-by look-lock plates painted
"18 min walk + buffer" after the pipeline moved Halifax to 17 - and **five of them were also
mislabelled**, each shifted one skin: `leaveby-programme` held Plain, `leaveby-port` was a byte copy
of it, `leaveby-deck` held Programme. One dropped Ctrl+T during a hand capture, absorbed silently,
and nothing in the build produces a PNG so nothing knew. Wrong content is one class of rot; wrong
identity is another, and the second had been sitting there long enough that nobody could say when it
started. The fix is `client/tools/capture-look-lock.ps1` (asserts the skin by reading the page ground
back, retries a dropped Ctrl+T) plus `client/docs/look-lock/leaveby-fixture.json` and
`tst_look_lock_plates`, which compares the record against the live fixture and asserts every
recorded key reaches a painted property. The record is only written beside a fresh set of PNGs, so
the gate cannot be greened without re-capturing.

**A guard scoped too narrowly is worse than no guard**, because it reads as covered. This session
produced two more of them, on top of Brief 12's clock-body guard:

- The `.ps1` spin-up sweep in `tests/tools/local_instance.test.js` was **non-recursive**, so a copy
  in any of `tools/`'s five subdirectories - exactly where a walk provider or a lib helper lands -
  was invisible. It walks the tree now, and its markers were re-chosen to be unevadable: a copy
  serving a restored database never upserts a superuser, and PowerShell takes `--hooksDir=$dir` as
  readily as the quoted form.
- The fixture/pack tie bound only `travelMeta` matching `^N min walk`, so "about 18 min walk" went
  unchecked and could ship three times the measurement.
- The walk coverage gate matched port names **case-insensitively** while the client's `QHash` lookup
  does not, so a row stamped `HALIFAX` passed the gate and painted no leave-by at all. Everything
  resolves ordinally now, on both sides.

**`tools/restore-rehearsal.ps1` is folded in; the "third copy" note is obsolete.** All three callers
- `verify.ps1`, `run-local.ps1`, `restore-rehearsal.ps1` - are on `pb-local.ps1`'s
`Start-LocalPocketBase`. Two optional parameters carry the deltas: `-HealthAttempts` (60; the
rehearsal passes 80) and `-SkipSuperuser`. **`-SkipSuperuser`'s absence fails silently**: omit it and
the upsert writes into `_superusers` in the served scratch copy, which is not one of the 33
collections in the depth-3 manifest, so every count and hash still matches and the rehearsal prints
PASS while asserting a database it had just written to. The guard is therefore a **positive**
assertion that the script passes the switch. The rehearsal itself cannot be executed: it needs a
dated `pb_data` copy and none exists (the `012` migration used the native backup endpoint, so there
is no `pb_data-2026-08-23`).

**A basis sentence that cannot be redone from its own numbers is not a basis.** Four of the nine
geodesic rows printed a great-circle distance and a route distance that did not multiply out by the
route factor the same sentence stated. Every minute count was right; `deriveWalk` carried the great
circle at full precision into the minutes while `formatBasis` printed two independently rounded
views of one product. Fixed at the source - the great circle is rounded **once**, where it stops
being a float and becomes the number a person reviews, with the precision held in the pack
(`constants.km_decimals`). The test parses the basis for all nine ports and redoes the multiply and
both divisions from the string alone.

**`client/src/artwork/ArtworkEnsure.cpp` carries a cited exemption from the clock-body guard.** Do
not "fix" it by routing it through `TimeDomain::parseShipHhmm`. Its output is slugged into the
artwork subject key `occasions:<dayId>/<start>/<label>`; `parseShipHhmm` is strict per K4 and answers
`-1` for exactly the values it tolerates, so routing it would change subject keys and orphan every
cached occasion plate.

**Two commits on this branch do not stand alone.** `7505cfd` (Walk PR 4) left its own shared-provider
extraction uncommitted and `7fab4e4` (Walk PR 5) swept it in. The tip is green and the content is all
present. Do not cherry-pick either one.

**A commit message that states a gate number or a description is a record.** Quote it from the run,
never from memory. Precedent on this project: five commits carrying a stale client-gate number, and
`98a528e`, whose body described `kCaptionDescriptor` / `notifyAll()` / `onCaptionEnvelopeChanged`
work that appears nowhere in its diff (`3fef2f3` carries the correction; the commit was not
rewritten). This handoff follows the same rule - where a gate line was never recorded, section 1
says **unrecorded** instead of naming a number.

**Other hard-won specifics still true:** `tools/verify.ps1` is ASCII-only and keeps an explicit
`$testFiles` list enforced both directions; `jscpd` runs at `--min-lines 20 --threshold 0` over
`pb/pb_hooks` and `tools` and does **not** read PowerShell, and `clones 0` does not prove a new
adapter is not a hand-copy at small file sizes - the identity checks in `twin_parity` (n-way since
Walk PR 1) are the real gate; `client/tools/verify-ui.ps1` fails closed if any `.cpp` under
`client/src` is missing from the coverage report regardless of percentage, so a new `.cpp` ships with
its `tp_add_cpp_test` entry; `word_budget_check.py`'s `CHROME` is a registry of permitted bind names,
not a budget, and `CHROME_BUDGET` is 23; `pb/pb-superuser.secrets.json` has a UTF-8 BOM; `:8091`
binds the Tailscale address, not loopback; **`$_` and any `$var` inside a Bash-wrapped PowerShell
one-liner gets mangled** - write a `.ps1` and use `-File`, or use the Read/Grep tools.

---

## 8. Reporting rules

`CLAUDE.md` agreement 3 carries a verbatim banned-phrase list. Kelby stated that he **ignores the
entire response** when it contains these violations. A violating report is a report that did not
land.

- No throat-clearing. Open with the finding.
- No credibility-signalling. Never narrate having checked or been honest - give the number.
- "I'd rather X now than Y" is prohibited outright, with every variant.
- When corrected, correct it and continue. Do not write an analysis of the mistake.

Read the list in `CLAUDE.md` rather than working from memory of it; it has been extended twice.

Kelby also stated, repeatedly, that **no decisions are his to take** - orchestrate and decide. The
one genuine exception is capability: the classifier block in section 2 is not a decision handed back,
and it was established by direct test.

---

## 9. Safety net

- `D:/projects/_tripplanner-snapshot-2026-08-22-1945` (607 files) still exists. Delete it once #58
  is merged and the branch is trusted.
- Everything is committed on all five branches.
- `_local/` holds the local PocketBase carrying the nine approved walk rows. It is gitignored and
  disposable; deleting it re-seeds from scratch and **changes every row id**.
- Production's rollback point remains the native PocketBase backup
  `pre-012-autodate-2026-08-23.zip`. Restoring it is a `pb_data` restore, never `migrate down`.
- Never `git restore`, `git checkout <path>`, `git clean`, or `git reset --hard`. A `PreToolUse`
  hook blocks them, because that exact discard cost hours of gate-green work on 2026-08-22.

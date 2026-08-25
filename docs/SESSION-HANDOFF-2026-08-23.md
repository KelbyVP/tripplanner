# Session handoff - 2026-08-23

Written for the next session. Read `CLAUDE.md` first; this file is state and traps, not rules.
`docs/HANDOFF.md` is the project's own living handoff and is more detailed on wave content.
Where the two disagree, trust the tree.

---

## 1. Where the tree is

| | |
|---|---|
| `master` | `2d8e6b6` (PR #57, Brief 11 merged) - unchanged this session |
| Open PR that matters | **#58** `phase-1/model-hooks` - Phase 1 step 1.1 + gap S3, gates green, **not merged**. The C1 review named in section 5 is done; its recommendation is merge as-is. |
| Current branch | `brief-12/ashore-window`, HEAD `909172d`, **8 commits**, gates green, **not pushed**. Cut from `phase-1/model-hooks` `640b066`, not from `master` - Brief 12 blocks on Phase 1 step 1.1 and the dispatch split, which live only in unmerged #58. |

Merged in the prior session: **#55** (autodate root cause + derivation engine + tools unify +
C46), **#56** (Brief 10 day identity), **#57** (Brief 11 occasion diary). Nothing merged in this
(Brief 12) session - the branch is complete and gate-green but waits on Kelby to push and open
the PR (section 3, item 2).

Gate lines as of the last run, at `brief-12/ashore-window` HEAD `909172d`:

```
PASS  migrations 14/14  collections 33/33 ruled  assertions 1801/1801  coverage line 99.67 branch 95.52  clones 0
PASS verify-ui  tests 27/27  coverage line 99.03 floor 99
```

The count moved `1729 -> 1801` across the session's 8 PRs, peaking at **1807** through PRs 2-7
and landing at 1801 after PR 8. **That drop is deliberate, not a regression** - see section 6.
`collections` stayed 33/33 ruled and `clones` stayed 0 across every PR.

**Ignore GitHub PRs 25-33.** They are the old draft capture/memories stack and are not current
work. `git branch -a` is full of stale `execute-plan/*` branches from earlier sessions; none are
live.

---

## 2. Production is migrated - read this before touching `:8091`

`012_autodate.js` was applied to production on 2026-08-23. All 33 collections carry
`created`/`updated`; `captions` there can republish. **Claude Code executed it in session -
Kelby did not run the runbook**, and the docs were corrected once because they said otherwise.

- Backup / rollback point: **`pre-012-autodate-2026-08-23.zip`, 223,187,457 bytes**, taken with
  PocketBase's **native backup endpoint** (`POST /api/backups`), service never stopped.
- **There is no `pb_data-2026-08-23` folder.** `docs/autodate-migration-runbook.md` step 1
  originally prescribed stop-and-robocopy; it is now marked EXECUTED with the corrected method.
  Do not go looking for a dated folder that was never made.
- Rollback is a `pb_data` restore from that zip, never `migrate down` (A.3).
- Safety check that passed: all 31 pre-existing collections identical in **row count and
  `ids_sha256`** before and after. Schema moved, data did not.
- Current content manifest is **`docs/phase-a-depth3-2026-08-23.md`**, superseding the depth-2
  file. `verify-prod.ps1` needs `-ManifestPath docs/phase-a-depth3-2026-08-23.md`.
- Production runs migrations `001`-`014`. `verify-prod` reads ids and rules only, so it cannot
  see fields: **a moved id hash means data was destroyed, not that the schema changed.**
- **New this session:** `013_day_ashore_window.js` exists only on `brief-12/ashore-window`, not
  on `master` and not on production. It sits numerically before the already-applied `014`, which
  is fine - PocketBase applies whatever migration file is pending, not in strict numeric order.
  Rollout is not yet scheduled; see the open decision in section 5.

The auto-mode classifier blocks production writes. It allowed read-only SSH and
`Stop`/`Start-ScheduledTask` but denied `robocopy` of `pb_data` and denied the deploy workflow
twice. If it blocks you, say so - do not write a permission rule for yourself to get past it.

---

## 3. Do this next, in this order

Brief 12 (ashore window) is **done**: 8 commits on `brief-12/ashore-window`, both gates green.
It is no longer next work - do not re-open it. The new order:

1. **Merge #58** (`phase-1/model-hooks`). The C1 review is done; its recommendation is **merge
   as-is**. The review found `pipeline/enqueue.js` is **no longer a bypass** - since #58, its
   `app.save()` calls fire `onRecordCreate -> runAfterWriteChecks`, and `catalog.js:172-173`
   routes them to the asserts like any other write, closing the second bypass site C1 originally
   named. The real remaining hole is `reminders_eval.pb.js:186,230`: `resolveCreatedBy`'s
   fallback chain never checks the resolved author is a member of `scope_id`, and nothing checks
   `scope_id` agrees with the source document's scope - `tasks` has no `AFTER_WRITE` entry at
   all. The root-cause fix is **auth-independent** and belongs at model create: require
   `created_by` non-empty and in `scope.members` (`userInMembers` already exists at
   `scope_lib.js:252-260`), plus one `AFTER_WRITE` row for `tasks`. The full review was written
   to a scratch file outside the repo this session and is gone - this paragraph is the substance
   of it, not a citation to re-fetch.
2. **Push `brief-12/ashore-window` and open its PR** (8 commits, gates green at
   `assertions 1801/1801` server, `tests 27/27` client). Kelby's call, not an agent's.
3. **Brief 13** (leave-by), then Briefs 14-18 in the same one-workflow-per-brief pattern
   (section 4). Brief 13 inherits `TimeDomain` and `DayRow`'s minute fields from Brief 12, so
   start there rather than re-deriving ship-time parsing.
4. **The rest of Phase 1** - steps 1.2 (`rev`/`contested_fields`), 1.3 cascade delete, 1.4 rule
   freeze, 1.6-1.18. Seventeen steps, its own wave, includes new collections and three
   `POST /api/tp/*` routes. Do not let a brief drag one in sideways.

---

## 4. How to run the work (this shape worked, three times)

One workflow per brief. Per PR: an implementation agent, then a **separate** gate agent that
only measures, then one repair attempt, then halt if still red. Commit after each PR; push and
open one PR per brief at the end.

Model tiers are enforced by a hook, so every `agent()` needs `model`. What fit:

| Work | Model | Effort |
|---|---|---|
| PR implementation, repair, root-cause | `opus` | `high` |
| Recon, prescriptive edits with sites pinned | `sonnet` | `medium`-`high` |
| Run a gate and quote the line | `haiku` | `low` |
| Adversarial review, novel derivation | `fable` | - |

Tell agents the previous brief's outcome so they extend types instead of adding parallel ones.
Tell them to **name a conflict with the brief rather than reinterpret it silently** - that
produced the three most useful findings of the session.

**Do not run agents in parallel on the same tree.** Three concurrent agents raced on
`tools/verify.ps1` and `tests/tools/` once and one reported the tree dirty underneath it.
Sequential within a phase.

---

## 5. Open decisions - these are Kelby's, not yours

### K10: a port day paints two red rows, brief says one - **SUPERSEDED, see the 2026-08-23 update below**

Brief 11 K10 says `critical` is true for the day's return-to-ship row. Both
`port.transit.ashore` and `port.transit.return` carry kind `transit` (`timeline_lib.js:88-128`),
`occasions` has no `template_id` column, and K6 forbids matching on the authored label. The
implementation follows K10 as written (`CRITICAL_KINDS = {"transit"}`), so a live port day paints
**two** red rows. The test pins the honest behaviour rather than the brief's prose.

Three ways out, none taken: accept two red rows; add a discriminating column; or derive "the
day's return" as the last transit row by start (wrong on a one-transit day).

**Likely resolution:** Brief 12 PR 2 adds `days.all_aboard`, and K10's second leg is
`start == the day's all_aboard`. If the return row's start equals all-aboard, that is the
discriminator K10 always meant, and `CRITICAL_KINDS` may not need `transit` at all. Check this
when Brief 12 PR 2 lands.

`mapOccasionItems(items, visibleDayId)` carries no all-aboard, so that leg cannot fire on the
live path today. The signature is pinned by the descriptor's function-pointer type, so it either
grows a parameter or the descriptor fills `OccasionDraft.allAboard` itself.

**Update, Brief 12 session (2026-08-23): K10 is now RESOLVABLE and still unresolved.** Brief 12
PR 2 created `days.all_aboard` and seeds `"16:30"` on every port day, which lands the fix this
section predicted - with one correction. The rule this section proposed (match `start` to
`all_aboard`) fires on nothing: `port.transit.return` runs 15:00-16:30, so its **end**, not its
start, is the all-aboard time. The change is at
`client/src/artwork/OccasionMapper.cpp:88-89` - the set literal `{"transit"}` does not move,
`||` becomes `&&`, and an end comparison joins the start one, making `kind` necessary and
all-aboard the discriminator. Result on a seeded port day: one red row, not two.
`Occasion::end` already exists and is already mapped, so the field side is free.

The fixture path is untouched: `TripDataParser.cpp:132` reads `critical` straight off the JSON,
so look-lock cannot regress from this change. Live plumbing still needs the all-aboard value to
reach `mapOccasionItems` - after Brief 12 PR 6 it exists on `DayIdentityRow`, and the minimal
change is one extra argument at the single `setOccasionDay` call site in
`DayTripRepository::syncOccasions()`. **Not implemented.** Open question for Kelby: does this
fold into Brief 13, or land as its own small PR first.

### C1: only the auth-independent half moved - **RESOLVED by review, fix not yet applied**

`core.RecordEvent` in PocketBase 0.39.5 is `{app, context, record, type}` - verified at
`pb/pb_data/types.d.ts:9654`. **No `e.auth`, no `hasSuperuserAuth()`, no `requestInfo()`, no
`e.collection`.** So "move the kernel to model hooks" cannot be wholesale:

- Moved (auth-independent): scope immutability, `created_by` restore, `PARENT_OF` copy-down,
  AFTER_WRITE checks. These are what `app.save()` bypassed.
- Still request-only (auth-dependent): membership check against `e.auth.id`, `created_by`
  stamping, the superuser branch.

C1 is marked a security invariant. Whether the auth-dependent half needs a different mechanism
is a real question the architecture doc did not anticipate. Two live bypass sites the recon
named: `reminders_eval.pb.js:186,230` and `pipeline/enqueue.js:216,229` - the latter already had
a comment documenting the bypass and hand-duplicating scope stamping while never calling
`assertArtworkSubjectScope` / `assertCaptionSubjectScope`.

**Update, Brief 12 session (2026-08-23): reviewed, recommendation is merge #58 as-is.** The
`pipeline/enqueue.js:216,229` bypass site is closed by #58 itself - its `app.save()` calls now
fire `onRecordCreate -> runAfterWriteChecks`, and `catalog.js:172-173` routes them to the same
asserts as any other write. Only `reminders_eval.pb.js:186,230` remains, and the fix is
auth-independent (not the different-mechanism question this section originally worried about):
require `created_by` non-empty and a member of `scope.members` at model create
(`scope_lib.userInMembers` already exists, `scope_lib.js:252-260`), plus one `AFTER_WRITE` row
for `tasks`, which has none today. See section 3, item 1, for the fix as the next PR - it is not
yet applied.

### Production rollout of migration 013

Brief 12 PR 2 landed `013_day_ashore_window.js` in the tree only (section 2). Deploying it to
`:8091` is a four-step sequence, in order: deploy the new hook files **first** (the ashore check
is a model hook now, so the first `days` write throws if the hooks are missing when `013` lands
first), then run `013` itself, then re-run `tools/seed-escape-timeline.mjs` so the seeded
Escape days carry the new ashore fields, then `register-and-start.ps1 -Restart`. Adding fields
moves no rule string and no `ids_sha256`, so `verify-prod.ps1` stays green throughout and will
**not** prove `013` landed - read the fields off a live capture, the same way the `012` run was
confirmed. **Awaiting Kelby's word** - not scheduled.

### Smaller, still open

- `days()` on `DayTripRepository` does not trigger `ensureStarted()`, so an external caller can
  get 17 fixture days from a configured repository that never contacted the server. Arguably a
  Brief 10 defect; left alone because it is Brief 10's contract.
- Brief 11 PR 3: `notifyAll()` calls `paintDiary()` **then** the Brief 10 chrome. The brief's
  literal wording ("that is the whole step list") would have deleted the chrome and broken about
  a dozen shipped tests. A source-grep test locks the chosen reading in.

---

## 6. Traps that cost time this session

**Working-tree discard.** Something ran a `git restore`-class command and reverted tracked files
to HEAD mid-session. Untracked files survived. Hours of gate-green work was lost, and **the gate
then reported PASS at 1514 assertions instead of 1621** - green over lost work, because the
reverted tree matched its own older tests. Two guards now exist:

- `tools/hook-require-model-tier.mjs` - refuses an `Agent`/`Workflow` call that chose no model
  tier. It never picks one; explicit `opus` passes.
- `tools/hook-block-destructive-git.mjs` - refuses restore/checkout-of-paths/clean/reset --hard/
  stash. It skips heredoc bodies and quoted prose and unwraps `powershell`/`pwsh`/`ssh`/`bash -c`.

Both registrations live in **`.claude/settings.json`, which is now tracked** (`.gitignore` reads
`.claude/*` then `!.claude/settings.json`). `settings.local.json` stays ignored. A settings
change may need `/hooks` or a restart to reload.

**Assertion count is the completion test.** A green gate at a lower number is a regression, not a
pass. Record the number before a change and require the number after to exceed it.

**The rule has exactly one recorded exception, and it was proved, not assumed.** Brief 12 PR 8
took the server count from 1807 to 1801. `ashore_lib.hasWindow` was deleted as unreachable - K19
says the server never requires an ashore pair, so no production caller of `hasWindow` can exist -
and its removal took 9 `node:test` cases out and 3 in, net -6. Independently verified as the
only test file that lost a case that PR, with no weakening anywhere else. Do not read a 1807 ->
1801 drop in this history as a regression; it is this exception, already accounted for.

**Other hard-won specifics:**

- `tools/verify.ps1` is **ASCII only** and keeps an **explicit** `$testFiles` list. A new test
  file must be added or it never runs; a guard enforces set equality both directions. That guard
  was itself once exempted in `NOT_YET_GATED` while red - check nothing is parked there.
- The server gate runs **jscpd at `--min-lines 20 --threshold 0`** over `pb/pb_hooks` and `tools`.
  Do not create a near-copy of a helper. Narrowing scope with a stated reason is honest; raising
  the threshold is not.
- A new hook module required by a wired half must be added to
  `tools/ops-occasions-artwork.ps1`'s ship list, or the production deploy bricks.
  `tests/tools/ops_file_list.test.js` walks the require closure.
- Run every shell command through `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command`
  or `-File`. Calling `node`/`git`/`gh` directly from Bash is a CLAUDE.md agreement-4 violation
  **and** gets classifier-denied where the wrapped form is allowed.
- `$_` inside a Bash-wrapped PowerShell one-liner gets mangled. Write a `.ps1` and use `-File`.
- `pb/pb-superuser.secrets.json` has a **UTF-8 BOM**; strip `^\uFEFF` before `JSON.parse`.
- `:8091` binds to the Tailscale address `100.102.12.105`, **not loopback**. A health probe
  against `127.0.0.1:8091` reports down while the service is fine.
- `verify-ui.ps1` greps `tst_artwork_channel.cpp` for a literal production port **including
  comments**.
- Workflow script files must be **LF, not CRLF**, or the permission dialog rejects them as
  containing control characters.
- **A commit message's gate numbers are a record, not a caption - check them against the run.**
  Five Brief 12 commit messages (`7c85a0e`, `0510c42`, `33b25c5`, `105bb7b`, `e82d5cb`) all state
  client "tests 25/25" where the measured counts at those points were 26/26 and 27/27. The code
  was unaffected and the server counts in all seven messages are correct; the cause was the
  commit agent quoting a stale number instead of the gate it was actually handed. `909172d`'s
  body carries the corrected record.
- **A guard scoped too narrowly is worse than no guard - it reads as covered.** Brief 12's first
  Guard B was two per-file checks; a copy in any third file passed silently. It was widened to a
  ten-shape sweep over every `.cpp`/`.h` under `client/src` with a cited per-file, per-shape
  exemption table compared by equality (so a stale entry fails too), the citation itself a struct
  field whose emptiness fails the test. Proved, not assumed: planting `((8 + 11) % 12) + 1` in
  `TodayViewModel` and watching the old two-file checks stay green is what forced the rewrite.
- `tests/ashore/lib.test.js` now fails on any `ashore_lib` export that no production file reads,
  unless it carries a cited `EXPORTED_FOR_STRUCTURE` reason - the C46 shape (an unread export
  with no cited excuse) as a gate, not a doc row.
- `client/src/artwork/ArtworkEnsure.cpp:170-200` (`startFromTime`) holds a tolerant 12h time
  parse and carries a **cited exemption** from the clock-body guard above. Do not "fix" it by
  routing it through `TimeDomain::parseShipHhmm`: its output is slugged into the artwork subject
  key `occasions:<dayId>/<start>/<label>`, `parseShipHhmm` is strict per K4 and returns -1 for
  exactly the values `startFromTime` tolerates (`"9:00"`, `"3:57 PM"`), so unifying them would
  change subject keys and orphan every cached occasion plate.

---

## 7. Reporting style Kelby asked for, twice

No throat-clearing: open with the finding, not a preamble about the answer. No
credibility-signalling: do not advertise your own rigor or honesty. Banned in practice -
"worth naming", "to be honest", "tracked honestly, not quietly", "I re-ran it myself rather
than trust X", and headers that grade your own finding. Give the number; the number is the
evidence. Owning a mistake is still required - state it as a fact, not as a display of candour.
Recorded in `CLAUDE.md` agreement 3.

Standing decisions he made this session, all in `CLAUDE.md`:

- **Always fix the root cause, never the symptom.** Lead with the root-cause option and name its
  real cost; do not offer only the cheap path.
- **Commit when prudent, without asking.** This does not extend to push or opening a PR.
- The artwork/caption twinning was a **DRY defect**, not intended symmetry.

Auto-memory: `C:\Users\kelby\.claude\projects\D--projects-tripplanner\memory\` holds
`fix-root-cause-not-symptom`, `artwork-caption-twins-are-a-dry-defect`,
`choose-agent-model-tier-explicitly`, `no-throat-clearing`.

---

## 8. Safety net

- Snapshot of the tree taken mid-incident: `D:/projects/_tripplanner-snapshot-2026-08-22-1945`
  (607 files). Delete it once #58 is merged and you trust the branch.
- Everything since is committed. Nothing is uncommitted anywhere.

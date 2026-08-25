# Session handoff - 2026-08-23

Written for the next session. Read `CLAUDE.md` first; this file is state and traps, not rules.
`docs/HANDOFF.md` is the project's own living handoff and is more detailed on wave content.
Where the two disagree, trust the tree.

---

## 1. Where the tree is

| | |
|---|---|
| `master` | `2d8e6b6` (PR #57, Brief 11 merged) |
| Open PR that matters | **#58** `phase-1/model-hooks` - Phase 1 step 1.1 + gap S3, gates green, **not merged** |
| Branch you are probably on | `phase-1/model-hooks` |
| Branch created but empty | `brief-12/ashore-window` (cut from `2d8e6b6`, no commits) |

Merged this session: **#55** (autodate root cause + derivation engine + tools unify + C46),
**#56** (Brief 10 day identity), **#57** (Brief 11 occasion diary).

Gate lines as of the last run on `phase-1/model-hooks`:

```
PASS  migrations 13/13  collections 33/33 ruled  assertions 1729/1729
      coverage line 99.67  branch 95.5  clones 0
PASS verify-ui  tests 25/25  coverage line 99.02 floor 99
```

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

The auto-mode classifier blocks production writes. It allowed read-only SSH and
`Stop`/`Start-ScheduledTask` but denied `robocopy` of `pb_data` and denied the deploy workflow
twice. If it blocks you, say so - do not write a permission rule for yourself to get past it.

---

## 3. Do this next, in this order

1. **Merge #58.** Review the C1 finding in section 5 first.
2. **Brief 12** (`docs/design-brief-12-ashore-window.md`, PR Plan line 653), 4 PRs. Branch
   `brief-12/ashore-window` exists and is empty. PR 2 was blocked on Phase 1 step 1.1 and the
   `dispatch/` split - **#58 unblocks it**. Migration number is **013** (012 is autodate,
   014 is Brief 11). PR 2 also adds `days.all_aboard`, which section 5 needs.
3. **Briefs 13-18**: leave-by, group positions, capture, ports, pack list, memories. Each has a
   `## PR Plan` section; the pattern that worked is one workflow per brief, one agent per PR in
   order, both gates after each PR, commit per PR, halt the chain rather than build on red.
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

### K10: a port day paints two red rows, brief says one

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

### C1: only the auth-independent half moved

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

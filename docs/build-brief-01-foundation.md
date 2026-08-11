# Build Brief 01 — Foundation

**For:** the assistant writing the code
**Status:** ready to build
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Written:** 2026-08-11

This is a work order. Everything you need is here or named here. Build it without asking
Kelby questions that this document answers.

---

## 1. What you are building

The data foundation for TripPlanner: a PocketBase instance, its collections, its access
rules, and a test suite that proves the access rules work.

**No phone app in this slice.** No screens, no Qt, no QML. Server only.

The reason is in `access-control-contract.md` §1. Access rules are the one part of this app
where a mistake cannot be undone. They get built first, alone, with tests, before anything
depends on them.

---

## 2. Read these first, in this order

| File | What it gives you |
|---|---|
| `docs/access-control-contract.md` | **The specification for this slice.** Read all of it |
| `docs/product-spec.md` §2, §3 | Why scopes exist; the entity sketch |
| `docs/HANDOFF.md` §5 | Eleven wrong answers already corrected. Do not repeat them |
| `docs/HANDOFF.md` §9 | How Kelby works. Read before your first reply to him |

The access-control contract is authoritative for this slice. Where the product spec and the
contract disagree, the contract wins, because it was written later and more carefully.

---

## 3. The environment — verified 2026-08-11

| Item | Value |
|---|---|
| Server | `SERVER-2019`, Windows 11 Pro |
| Reach it by | `ssh server2019` from dad2023, or Tailscale `100.102.12.105` |
| PocketBase version | 0.39.5 |
| Existing instance | Health tracker, `Z:\Dad\Coding\HealthTracker\pocketbase.exe`, port **8090** — do not touch it |
| Node | v24.15.0 |
| Git | 2.54.0 |
| Go | **not installed** |

Go is absent, so PocketBase extensions in Go are out. Use JavaScript hooks and JavaScript
migrations, which PocketBase runs natively. No compiler needed.

### The new instance

| Item | Value |
|---|---|
| Install path | `Z:\Dad\Coding\TripPlanner\pb\` |
| Port | **8091** — 8090 is taken |
| Data directory | `Z:\Dad\Coding\TripPlanner\pb\pb_data\` |
| Bind | `100.102.12.105:8091`, Tailscale only |

**Do not publish 8091 to the internet in this slice.** The health tracker's public hostname
stays as it is. Public exposure is a later decision with its own review.

---

## 4. Repository

`D:\projects\tripplanner` is **not yet a git repository.** Initialize it before your first
commit. Nothing in this project is version controlled today, which is a real risk.

```
D:\projects\tripplanner\
  docs\                 exists — specifications
  pb\
    pb_migrations\      schema and rules, as code
    pb_hooks\           server-side JavaScript hooks
  tests\
    access\             the isolation suite
    fixtures\           the reference-trip seed data
  tools\
    verify.ps1          the single command that proves the build
```

Do not commit `pb_data\`. It holds the live database and uploaded files. Add it to
`.gitignore` in the first commit.

---

## 5. Non-negotiable: schema is code, not clicks

PocketBase lets you create collections by clicking in its admin web page. **Do not.**

Define every collection, field, and rule in a migration file under `pb_migrations\`.

Three reasons, and each one has bitten this pattern before:

1. **A clicked rule cannot be reviewed.** Kelby cannot read it, and neither can a diff.
2. **A clicked rule cannot be rebuilt.** If the database is lost, the rules are lost.
3. **A clicked rule cannot be tested from a clean state.** The test suite in §7 needs to
   create an empty instance and apply the schema to it. That only works if the schema is a
   file.

If you change a rule in the admin page while debugging, port the change into a migration
before you commit, and re-run from empty to confirm.

---

## 6. The work

### Step 1 — Repository and instance

Initialize git. Create the layout in §4. Install PocketBase 0.39.5 to the path in §3, on
port 8091. Confirm the health tracker on 8090 still answers.

### Step 2 — The access spine

Migration `001_access_spine.js`. Three collections:

- `users` — PocketBase auth collection, plus a `visible_peers` relation field (see step 5)
- `scopes` — `trip`, `label`, `enabled_modules`, and the three membership relations
  `members`, `editors`, `owners`, per contract §3
- `devices`

Rules per contract §5.1.

### Step 3 — The spine hooks

`pb_hooks\scopes.js`. These hooks are what make the rules honest. Without them the rules are
decoration.

| Hook | Enforces |
|---|---|
| `onRecordCreate` on `scopes` | Creator is added to `members`, `editors`, and `owners` |
| `onRecordUpdate` on `scopes` | `owners ⊆ editors ⊆ members`; reject if violated |
| `onRecordUpdate` on `scopes` | Reject removal of the last owner |
| `onRecordCreate` on all scoped collections | Derive `scope` from parent, or verify the user is in `scope.editors`. Reject otherwise |
| `onRecordUpdate` on all scoped collections | Reject any change to `scope` |
| `onRecordCreate` on all scoped collections | Overwrite `created_by` with the authenticated user |

Contract §6 explains each. The rule of thumb there is the one to remember: **if a rule reads
a field, a hook must own that field.**

### Step 4 — The remaining collections

Migrations `002` through `00n`. Work through the inventory in contract §5, in the order the
table lists them, because later collections relate to earlier ones.

Every collection gets a `scope` relation and a `created_by` relation. Every collection gets
one of the five rule templates from contract §4, copied exactly — not paraphrased.

### Step 5 — Peer visibility

Kelby has approved the safe approach from contract §7.1. Build it that way.

Each user record carries `visible_peers`, a relation-multiple to `users`. A hook recomputes
it whenever scope membership changes: a user's peers are everyone sharing at least one scope
with them.

`users.viewRule` becomes:

```
@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers ?= id)
```

One field, one record, no second row to match by mistake. Do **not** use the two-condition
form shown in contract §7.1 — it is written there as an example of the trap.

### Step 6 — Fixtures

`tests\fixtures\reference-trip.js`. Seed the real trip from `product-spec.md` §9.7:
four users, five scopes, and at least two rows in every collection for every scope.

Real data, not `foo` and `bar`. The suite is easier to read when a failure says
"Clint can see Jill's passport" instead of "user3 can see record17".

### Step 7 — The isolation suite

`tests\access\`. Node, using the PocketBase JavaScript SDK. All fifteen assertions from
contract §9.

**Assertion 1 must be generated, not hand-written.** Fetch the live collection list from the
running instance, then loop it. A collection added later without a rule then fails the suite
on the day it appears. A hand-written list silently skips it. This is the single most
important line of test code in the slice.

The suite must run against a **freshly created, empty instance** every time: start
PocketBase on a temporary data directory, apply migrations, seed fixtures, run, tear down.
A suite that runs against a database somebody has been clicking in proves nothing.

---

## 7. Definition of done

`tools\verify.ps1` runs the whole chain and prints one line:

```
PASS  migrations 12/12  collections 31/31 ruled  assertions 15/15
```

or

```
FAIL  assertion 8: Jill's un-promoted photo visible to Kelby in scope B
```

One command, one verdict, named failures. Kelby should not have to read a log to learn
whether the build is good.

**Done means:**

- `verify.ps1` prints PASS from a clean checkout on a clean instance
- Every collection in contract §5 exists and carries a rule
- No rule was created by clicking
- The health tracker on 8090 is unaffected
- No temporary files, scratch scripts, or logs are left anywhere in the workspace

---

## 8. Not in this slice

Do not build these, even if they seem quick:

- Any phone app code, screen, or Qt project
- The enrichment pipeline, or anything that fetches from the web
- Image generation, try-on, or anything touching dad2023
- Backup and sync to OneDrive
- Public internet exposure of port 8091

Each is a later slice. Adding one now means the access rules ship untested.

---

## 9. Decisions already made — do not reopen

| Question | Answer |
|---|---|
| Roles as a join table with a `role` field | **No.** Three membership relations. Contract §3 explains the trap |
| Peer visibility | `visible_peers` relation, maintained by hook. Step 5 |
| Seeing the itinerary requires trip-scope membership | Yes. Confirmed by Kelby |
| Schema in the admin page | No. Migrations only |
| A second PocketBase instance rather than sharing the health tracker's | Yes. Separate port, separate data |

---

## 10. Ask Kelby before you

- Change anything about the private module (contract §8). Ask first
- Expose port 8091 outside the tailnet
- Touch the health tracker instance, its data, or its port
- Add a dependency heavier than the PocketBase SDK and a test runner

Everything else in this brief is yours to build.

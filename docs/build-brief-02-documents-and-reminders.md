# Build Brief 02 — Documents and the Reminder Engine

**For:** the assistant writing the code
**Status:** ready to build
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Written:** 2026-08-11
**Depends on:** Build Brief 01, complete and deployed

This is a work order. Everything you need is here or named here.

---

## 1. What you are building

The engine that tells a traveler to act while there is still time to act, and the document
records it reasons over.

Two kinds of reminder, one engine:

1. **Trip-triggered** — a sailing exists, so check passports, visas, insurance, payments.
2. **Standing** — no trip exists, and a passport still expires. Notice at 12 months and
   again at 6 months.

The second kind is the reason this is not a trip subsystem. Build the engine against
travelers and documents. A trip is one source of deadlines, not the container.

**Specification:** `docs/product-spec.md` §4 (all of it, including §4.3).
**Access rules:** `docs/access-control-contract.md`. Every new collection obeys it.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26. This brief is from 2026-08-11.**

Kelby and Jill's passports are valid through 2030, checked 2026-08-11. So the reference
trip no longer stresses the passport path. Do not let that soften the build: Clint and
Dawnell are unverified, and the standing watch is the feature Kelby asked for.

**Reach these before departure:** final payment date, online check-in opening, dining and
excursion booking windows, card travel notice, cash order lead time. These have real dates
on this sailing and the app is the only thing tracking them.

---

## 3. State as of this brief — verified 2026-08-11

| Item | State |
|---|---|
| PocketBase 0.39.5 on SERVER-2019, port 8091 | Running, Tailscale only |
| Migrations 001 and 002 | Applied to the server instance |
| Collections | 28, every one carrying an API rule |
| Health tracker on 8090 | Unaffected |
| Gate | `tools\verify.ps1` prints PASS, 18 assertions |
| Superuser credential | `Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json` on the server, gitignored |

The foundation is deployed, not merely tested. Build on the running instance.

---

## 4. The model

### 4.1 What a reminder is

A `Task` already exists in the schema. It gains a rule that computes when to fire.

```
fire_date = deadline - remediation_days - buffer_days
```

`remediation_days` is how long the fix takes in the worst case, not how long the user
would like. A passport renewal is months. A card travel notice is minutes. The same engine
serves both because the number is data.

### 4.2 What a document watch is

`Document` gains `watch_rule`: a list of day offsets before `expires_on`.

```
passport   watch_rule = [365, 180]
visa       watch_rule = [90, 30]
insurance  watch_rule = [60, 14]
```

**Do not special-case the passport.** A new document type must be a row, not a branch.

Each offset produces one due notice. Recording a renewal replaces `expires_on` and re-arms
every offset against the new date.

### 4.3 Collapsing the two kinds

If a trip exists, the trip-triggered passport prompt and the standing watch describe one
concern. The user sees one task, not two. Deduplicate on `(traveler, document, concern)`
and keep the earliest fire date.

A user who sees the same worry twice stops reading the worries.

---

## 5. Delivery — FCM, decided

**Firebase Cloud Messaging.** Kelby decided this on 2026-08-11.

The reason: Android suspends background work aggressively, and a notice whose whole purpose
is arriving unprompted a year ahead cannot depend on the app being open. FCM is the channel
the system itself wakes for.

**What that requires:**

- A Firebase project, and its service-account key held on the server, never in the repo.
  Store it beside `pb-superuser.secrets.json` and confirm `.gitignore` covers it before the
  first commit that mentions it.
- A device registration collection: `push_tokens`, one row per device per user, template T4
  from the access contract. A push token is personal.
- Server-side send, never client-side. The key never reaches a phone.

**Do not** send notification content that reveals private-scope data. A notice says
"a document needs attention", not the document's name, until the user opens the app. The
lock screen is a shared surface.

---

## 6. The work

### Step 1 — Schema

Migration `003_reminders.js`.

- `documents` gains `watch_rule` (JSON list of integers) and `last_confirmed_on`.
- `tasks` gains `due_rule`, `lead_days`, `buffer_days`, `source` (trip | watch),
  `concern_key` for deduplication, `fire_date`, and `state`.
- New collection `push_tokens`, template T4.
- New collection `notice_log`: what fired, when, to which device, and the outcome.

Every collection carries `scope` and `created_by`. Follow the contract §5 inventory format
and add these rows to that table in the same commit.

### Step 2 — The evaluator

A pure function, no database and no network:

```
evaluate(travelers, documents, trips, today) -> due notices
```

Keep it pure. It is the piece that must be exhaustively tested, and it cannot be tested
well if it reaches for a clock or a connection. Pass `today` in.

### Step 3 — Scheduled evaluation

A PocketBase cron hook runs the evaluator daily. It writes tasks, and it never sends
directly — sending is step 4, so a send failure cannot lose a task.

### Step 4 — Delivery

Read due tasks, send through FCM, record in `notice_log`, retry on failure with backoff.
Repeat a notice on a schedule until the user confirms or dismisses with a reason.

### Step 5 — Confirmation

Confirming records a date and a value: "passport checked 2026-08-11, expires 2030-07-14."
The app never asks again unless the expiry re-enters a window. A dismissal records a reason.

### Step 6 — Seed the reference trip's real dates

Load the Escape sailing's actual deadlines. This is the point where the app becomes useful
rather than demonstrable.

---

## 7. Definition of done

`tools\verify.ps1` extends to cover this slice and still prints one line.

**Done means:**

- The gate passes, including the new evaluator tests
- The evaluator has tests for expected, edge, and error cases, and full line coverage
- A notice reaches a real Android device through FCM, with the app closed, verified by
  observation and not by inspecting a log
- Every new collection appears in the access contract inventory with a template
- The Escape sailing's real deadlines are loaded and produce correct fire dates
- No temporary files left anywhere

**Edge cases the tests must cover:**

- Expiry inside a window at the moment the watch is created
- Expiry already past
- Two offsets that fall on the same day
- A renewal recorded between two offsets
- A trip prompt and a standing watch describing one concern
- A traveler with no documents
- A document with no expiry
- Time zone boundaries: a notice must not fire twice or skip a day

---

## 8. Not in this slice

- Any phone UI beyond receiving a notice
- The cash planner, packing, wardrobe, journal, enrichment
- Visa and entry-requirement data sourcing, which is Brief 03

---

## 9. Ask Kelby before you

- Spend money on any API
- Send a real notification to anyone but Kelby
- Put document contents, names, or expiry dates into notification text
- Change the private module

---

## 10. Working alongside others

More than one assistant edits this repository. Before you start:

1. Run `git status` and `tools\verify.ps1`. Do not build on an unknown or red state.
2. Commit in small, described steps.
3. If the gate is red when you arrive, say so and fix it before adding anything.

The gate is the contract between whoever is working. Leave it green.

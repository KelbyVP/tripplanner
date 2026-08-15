# Build Brief 03 — Visa and Entry Requirements

**For:** the assistant writing the code
**Status:** ready to build
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Written:** 2026-08-11
**Depends on:** Build Brief 02, complete (gate green; Escape absolute deadlines seeded)
**Design:** `docs/design-brief-03-entry-requirements.md` (authoritative for locked decisions)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the design wins — it was revised through review round 2 for implementer
hazards (party filter, emit vs fitness, meta FCM scope, pack sync).

**Offline (v1, locked):** offline = last synced entry **tasks**, not on-device re-eval of
the rule pack. Do not build a client-side pack evaluator in this slice.

---

## 1. What you are building

Entry-requirement prompts for the Escape sailing (and a reusable pack structure for later
trips), running through the **existing** Brief 02 pipeline:

```
pure prompts → evaluate → upsert tasks → FCM (generic lock-screen text)
```

Prompts are driven by **itinerary countries** (`days.country`) + **traveler nationality** +
a **versioned curated rule pack**. No live scrapers. No paid visa APIs.

Authority wording is checklist-only: `check` | `likely` | `unknown`. Never legal advice.
Never “you are required to obtain X” as an app assertion.

**Specification:** `docs/product-spec.md` §4, §9.7, §17.3.
**Access rules:** `docs/access-control-contract.md` (update §5 inventory for new fields).
**Design detail:** `docs/design-brief-03-entry-requirements.md` — pack schema, BNF,
`selectTripParty` algorithm, Escape coverage matrix, PR stack.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26. This brief is from 2026-08-11.**

Brief 02 finished documents, standing watches, trip-relative prompts, FCM, and Escape
absolute deadlines. It explicitly deferred visa and entry-requirement **data sourcing**
(Brief 02 §8). That gap is now the highest pre-departure priority (product-spec §17.3).

This sailing hits **three entry regimes**: Canada, Schengen (first entry Ponta Delgada),
and Gibraltar (not Schengen). Passport standing watches do not evaluate regime fitness.
EES is live; ETIAS is in flux — verify, do not hardcode certainty.

Entry checks that need weeks of remediation lose value every day they stay unprompted.

---

## 3. State as of this brief — verified 2026-08-11

| Item | State |
|---|---|
| PocketBase on SERVER-2019 `:8091` | Running (Tailscale only) |
| Brief 02 engine | `reminders_lib` / `reminders_eval_lib` / deliver / FCM |
| Gate | `PASS migrations 4/4 collections 30/30 ruled assertions 39/39` |
| Tasks `source` today | `trip` \| `watch` only |
| Travelers | no `nationality` field yet |
| Documents | no `issued_on` yet |
| Escape fixture | `tests/fixtures/reference-trip-data.js` (`DAY_DEFS`) |
| Superuser credential | `Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json` (gitignored) |

Build on the running instance. Leave the gate green when you stop.

---

## 4. Locked product rules (do not “improve”)

1. **Curated pack in repo** — `data/entry_rules/packs/{version}.json` + JS twin
   `pb/pb_hooks/entry_rules_pack.js`. **`tools/sync-entry-pack.mjs` is required** and must
   make `tools\verify.ps1` fail on drift.
2. **No US “needs Canada eTA” task** for this cruise. US citizens are eTA-exempt; cruise/boat
   arrivals generally do not need eTA. Pure tests must assert absence of any eTA-required
   claim for US + Escape. Canada still gets passport + entry-docs **check** tasks.
3. **Party filter** — never all travelers × all trips. Use the pinned `selectTripParty`
   algorithm in the design (seed allowlist Kelby+Jill for reservation `65851725`; cron uses
   trip-scope membership). Outsider → zero `entry:` keys.
4. **Same task engine** — new `source: "entry"`, concern prefix `entry:`, module `"entry"`.
   FCM stays generic for **every** source.
5. **Schengen passport check** uses `emit_mode: always_until_confirmed`. **v1 emit ignores
   `passportMeetsRule.ok`.** Neutral title only (“Confirm Schengen passport rules…”). Fitness
   math is for tests / a later title fork — do not gate emission on `ok`.
6. **Confirm stamp** — stamp `documents.last_confirmed_on` only when `concern_key` starts
   with `watch:`. Never use `source === "watch"` alone. `entry:` never stamps.
7. **Scope precedence** — `evaluate` uses `pr.scope_id || trip.scope_id || trip.scope`.
   Entry sets personal document scope when known. Relative/passport prompts that omit
   `pr.scope_id` must keep Brief 02 scope behavior (regression required).
8. **Money** — no paid APIs, no scrapers, no spend without Kelby approval.
9. **Meta `pre_departure_verify`** — concern
   `entry:{trip}:meta:pre_departure_verify:system`, `scope_id` = trip primary scope,
   `traveler_id` null. Curator re-check for Kelby; ops must keep non-Kelby `push_tokens`
   off `:8091` before real FCM.

Authority enum (closed): `check` | `likely` | `unknown`. No synonym tokens
(`check_official`, etc.).

---

## 5. The model (short)

```
fire_date = deadline − remediation_days − buffer_days
```

`buildEntryPrompts(...)` is pure: no DB, no network, **no `today`**. It returns the full
prompt set. Due/not-due gating stays solely in `evaluate`.

Shared pipeline (cron and seed must call the same function):

```
buildTripPromptBundle = relative + passport(party docs) + entry
```

Concat order locked: **relative → passport → entry**. Seed may prepend absolute Escape
payment/dining prompts; cron does not.

**concern_key shapes** (max 200 chars — already the column limit):

```
entry:{tripId}:{regimeId}:{checkId}:{travelerId}
entry:{tripId}:meta:{metaCheckId}:{travelerId|system}
```

Escape regimes from `DAY_DEFS` (expected visits):

| Regime | firstEntryDate |
|---|---|
| canada | 2026-09-28 (Halifax) |
| schengen | 2026-10-04 (Ponta Delgada) |
| gibraltar | 2026-10-07 |

Country match strings are exact (`Canada`, `Portugal`, `Spain`, `UK territory`,
`Gibraltar`). Pure test: every Escape `DAY_DEFS` country maps or is intentionally
empty/sea/`USA`. A rename that drops Gibraltar or Schengen fails the gate.

Pack location and schema: see design § “Source of truth” and the concrete JSON example.
Implement that schema; do not invent a parallel one.

---

## 6. The work

Ship as the PR stack in the design (PR1→PR5). Each PR leaves `tools\verify.ps1` green.

### Step 1 — Pack + pure library (PR1, no migration)

Files: `data/entry_rules/...`, `entry_rules_pack.js`, `entry_rules_lib.js`,
`tests/entry/entry_rules.test.js`, **`tools/sync-entry-pack.mjs` (required)**, gate wiring.

Implement: `loadPack`, `normalizeCountry`, `resolveRegimeVisits`, `selectTripParty`,
`buildEntryPrompts`, `buildTripPromptBundle` (or thin wrapper), concern-key helpers,
`passportMeetsRule`, `ACTIVE_PACK_VERSION`.

Pure tests from the design test plan, including: US+cruise no eTA-required claim; outsider
zero keys; always-emit ignores fitness; DAY_DEFS coverage; detail length <= 1000 for
longest Escape templates; pack/JS twin equality.

Gate: migrations still **4/4**.

### Step 2 — Schema migration 005 (PR2)

Migration `005_entry_requirements.js`:

- `travelers.nationality` — text max 2, ISO alpha-2, optional
- `documents.issued_on` — date, optional; `issuing_country` — text max 2, optional
- `tasks.source` SelectField values become `trip | watch | entry` (mutate existing field)
- `tasks.authority` — select `check | likely | unknown`
- `tasks.pack_version` — text max 32
- `tasks.detail` — text max 1000 (raise only if templates prove overflow; document it)

Down migration: **throw** if any `source=entry` rows exist; then revert.

Update `docs/access-control-contract.md` §5 inventory in the same commit.

Gate: migrations **5/5**.

### Step 3 — Engine wire + stamp + FCM string (PR3)

- `reminders_eval_lib`: load days, party filter, party docs, `buildTripPromptBundle`
- `reminders_lib` evaluate trip loop: `source: pr.source || "trip"`;
  `scope_id: pr.scope_id || trip...`; copy `authority`, `pack_version`, `detail`
- `noticeToTaskFields` / `applyNoticeToRecord`: pass those fields through
- Confirm stamp gate: `concern_key` starts with `watch:` only
- Passport trip prompts: pass **party-filtered** docs only (locked)
- **FCM (cross-cutting):** body/title = `"Something needs your attention"` in
  `deliver-notices.mjs`, `fcm-send.mjs`, `finish-fcm.mjs`, and README examples — for
  **all** sources, not entry-only. Call this out in the PR description; it rewrites
  Brief 02 lock-screen copy. Privacy tests: no nationality, country names, or passport
  dates in the payload.

### Step 4 — Escape seed + fixtures (PR4)

- Kelby + Jill `nationality: "US"` in production seed and matching fixtures
- Seed allowlist party = Kelby + Jill for reservation `65851725`
- Extend `tools/seed-escape-deadlines.mjs` to use the shared bundle + evaluate/upsert
- Meta `pre_departure_verify` with trip scope and subject `system`
- Assert seed entry keys ⊆ cron/eval keys for non-absolute concerns

### Step 5 - Build brief polish + ops (PR5)

This file is the work order. PR5 lands the ops checklist, FCM audit result, and a light
`docs/HANDOFF.md` status touch-up so the next assistant does not restart Brief 03.

#### FCM string audit (done in PR5)

| Surface | Expected | Result |
|---|---|---|
| `tools/fcm-send.mjs` (`FCM_GENERIC_COPY`) | `"Something needs your attention"` | OK |
| `tools/deliver-notices.mjs` / `tools/finish-fcm.mjs` | use `FCM_GENERIC_COPY` only | OK |
| `README.md` examples | generic string | OK |
| Gate | `tests/reminders/pr3_wire.test.js` asserts no `"A document needs attention"` in those tools | OK |
| In-app task `title` fallbacks in `reminders_lib` / `reminders_eval_lib` | may stay specific (`"A document needs attention"`) | OK by design (lock-screen != in-app) |

Do **not** put nationality, country names, passport numbers, or expiry/issue dates in any
FCM title/body/`data` payload. Brief 02 lock-screen copy ("a document needs attention") is
superseded for **every** source.

#### Ops checklist - before real FCM on `:8091`

Entry multiplies per-traveler tasks, so a stray token is worse than in Brief 02.

1. On production PocketBase `:8091`, list `push_tokens` and confirm **only Kelby** rows
   (no Jill / Clint / Dawnell / guest devices).
2. Dry-run deliver (`tools/deliver-notices.mjs` without `FCM_SERVICE_ACCOUNT_PATH`, or with
   dry_run) and confirm candidate notices look right before enabling the service account.
3. First live probe: Kelby's device only; confirm lock-screen text is exactly
   `"Something needs your attention"` for trip, watch, and entry sources.
4. Keep non-Kelby tokens off `:8091` until an explicit delivery allowlist exists (out of
   this slice - ops discipline only).
5. After seed/eval spikes, re-check token inventory; entry cron can create many tasks fast.

Also in this PR: refresh `docs/HANDOFF.md` status so Brief 02 is marked shipped and Brief 03
points at the PR stack + this brief.

Cron emits entry for **all trip-scope members**; seed allowlist is Kelby+Jill only. Remove extra travelers from the Escape scope or accept cron fan-out (keep their push_tokens off).

---

## 7. Definition of done

`tools\verify.ps1` covers this slice and still prints **one** PASS/FAIL line.

**Done means:**

- Gate green: migrations 5/5, collections ruled, entry pure + integration pass, pack/JS
  twin equality enforced
- Escape seed produces Canada (passport + entry_docs, **not** false eTA), Schengen
  (confirm rules, issue-date needed when missing, EES, ETIAS verify), Gibraltar, and
  nationality meta when needed
- Party filter: outsider has no `entry:` tasks
- Metadata on tasks (`authority`, `pack_version`, `detail`); stamp regressions green
  (trip+`watch:` stamps; `entry:` does not)
- FCM generic string everywhere; no nationality/country/passport dates in payload
- v1 offline contract honored (synced tasks only — stated in this brief)
- No paid APIs, no scrapers, no temp cruft

**Edge / required tests (minimum):** see design Test Plan. Do not skip outsider,
always-emit-vs-fitness, DAY_DEFS coverage, scope-precedence regression, or pack drift.

---

## 8. Not in this slice

- Phone UI beyond existing task list / FCM receive
- Cash planner (next priority after this)
- Paid visa APIs, government scrapers, continuous web refresh
- Full world visa matrix (Escape regimes + pack structure only)
- Vaccination / drug-import rules
- Client-side “you are cleared to enter” UX
- On-device re-eval of the rule pack
- Opening T5 `facts`/`sources` to clients
- Delivery allowlist code for non-Kelby tokens (ops checklist only)

---

## 9. Ask Kelby before you

- Spend money on any API
- Send a real notification to anyone but Kelby
- Put nationality, country names, document numbers, or expiry/issue dates into FCM text
- Add a live scraper or “helpful” paid aggregator
- Change the private module / access-contract templates without updating the contract
- Claim eTA (or any auth) is legally required for a nationality the pack marks `check` /
  `unknown` only

---

## 10. Working alongside others

More than one assistant edits this repository. Before you start:

1. Run `git status` and `tools\verify.ps1`. Do not build on an unknown or red state.
2. Prefer the PR stack order (pack → migration → engine → seed → polish).
3. Commit in small, described steps. Leave the gate green.
4. Read the design’s Key Decisions (K1–K14) and the pinned `selectTripParty` algorithm
   before writing party-filter code — do not invent a third interpretation.

The gate is the contract between whoever is working. Leave it green.

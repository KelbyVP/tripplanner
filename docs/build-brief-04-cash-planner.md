# Build Brief 04 — Cash Planner

**For:** the assistant writing the code  
**Status:** ready to build  
**Owner:** Kelby (`kelbyvp@gmail.com`)  
**Written:** 2026-08-12  
**Depends on:** Build Briefs 01–03 complete (gate green; Brief 03 on production `:8091`)  
**Design:** `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` (authoritative for locked decisions K1–K21)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins** — it was revised through review (privacy, multi-scope
filter, normalize, port-day rule, merge, A→B cutover).

**Offline (v1, locked):** offline = last synced **`cash_plans`** + cash **`expenses`** + the
**`cash_order` task on the bank-order scope** (Scope B for Escape). Do not require on-device
recompute of the pure library in this slice.

---

## 1. What you are building

A **cash carry plan per country** for Escape, plus a bank-order reminder that shows **what
to order** (amounts), without leaking couple amounts to trip-scope members.

```
pack + days → pure buildCashPlans → Scope B cash_plans
filtered plans → summarizeForCashOrder → buildCashOrderPrompt (scope = B)
→ evaluate → upsert tasks (K21 cutover) → FCM (generic lock-screen text)
```

**Reuse** existing collections `cash_plans` (T1) and `expenses` (T2). **No new money
collections.** Collection count stays **30**.

**No paid FX API.** Optional static display rates in pack only. Pack JSON is the only
normative source of `unit_amount` values — do not copy illustrative ranges from docs into
code as locked constants.

**Specification:** `D:\projects\tripplanner\docs\product-spec.md` §6.3, §4 (cash order), §9.7, §17.3.  
**Access rules:** `D:\projects\tripplanner\docs\access-control-contract.md` (update §5 Money for new fields).  
**Design detail:** `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` — pure API,
pack schema, K15–K21, cutover algorithm, PR stack, test matrix.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

Product-spec §17.3 ranks cash planner as pre-departure priority **2** after document + entry
prompts (Briefs 01–03). Escape uses **four currencies** (USD, CAD, EUR, GBP). Banks **order**
foreign cash; lead time is weeks.

Brief 02 already fires `trip:{id}:cash_order` (start − 14 − 3 days) with a bare title on
**trip Scope A**. That title does not say how much to order. Enrichment with amounts must
**not** stay on Scope A — Clint/Dawnell are T1 members of trip scope and must not read
couple cash numbers.

This slice must ship:

1. Per-country plans for **Canada / Portugal / UK territory / Spain** on **Scope B**.
2. Bank-order task on **Scope B** with CAD / EUR / GBP in `detail`.
3. K21 cutover so production Brief 02 Scope A rows do not swallow amount detail.

---

## 3. State as of this brief — verified 2026-08-12

| Item | State |
|---|---|
| Gate (local) | `PASS migrations 6/6 collections 30/30 ruled assertions 99/99` |
| PocketBase production | SERVER-2019 `http://100.102.12.105:8091` (Tailscale only) |
| Briefs 01–03 | Shipped; entry pack + seed on `:8091` |
| `cash_plans` / `expenses` | Exist in `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` (basic fields) |
| Relative `cash_order` | In `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` — trip scope, bare title |
| Production A cash_order | May already exist from Brief 02 — **K21 cutover required** |
| `push_tokens` on `:8091` | Kelby-only, currently **disabled** (ops discipline) |
| Superuser credential | `Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json` (gitignored) |
| Design | `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` approved |

Build on the running instance. Leave the gate green when you stop.

---

## 4. Locked product rules (do not “improve”)

1. **Reuse only** — expand `cash_plans` + `expenses`. No new collections. No `source: "cash"`.
2. **Plan grain** — one row per `(trip, scope, country)`. Currency is a field on the row.
3. **Lines** — JSON `lines` on the plan row (not a child collection).
4. **Escape defaults** — curated pack + seed; not empty plans; not full occasion auto-sum.
5. **Scope B for production Escape** — plans and `cash_order` task on **Kelby & Jill** scope.
   Party size default **2**.
6. **K15 privacy** — amounts only on Scope B task `detail`. **Never** amount-bearing detail
   on trip primary scope. FCM stays `"Something needs your attention"`.
7. **K16** — `summarizeForCashOrder` only plans whose scope ∈ `bank_order_scope_ids`.
   Escape production: **`[Scope B id]` only**. Never sum all trip plans.
8. **K17** — `normalizeCashCountry` is **not** entry `normalizeCountry`. Returns DAY_DEFS /
   pack keys (`Canada`, `UK territory`, …). Alias: `Gibraltar` → `UK territory`.
9. **K18** — port-day count: `kind ∈ {port, disembark}` only. **Never** `embark`.
   Expected Escape counts: CA 2, PT 2, UK territory 1, ES 5, USA 0.
10. **K19** — merge: `user_edited` bool + `forcePack` only. No notes-parsing.
11. **K20** — `allocateDenominations` greedy; sum of counts × notes equals amount.
12. **K21 cutover** — if existing `cash_order` scope ≠ notice scope: **delete then create**.
    `upsertTask` sets scope only on create; scope is immutable after create; `concern_key`
    unique alone. Ops + integration test required (fresh gate DB is not enough).
13. **Missing `bank_order_scope_id` → zero cash_order prompts.** No trip-scope fallback.
14. **USA/USD** not a foreign bank-order line by default.
15. **Money** — no paid FX APIs, no spend without Kelby approval.
16. **Pack is normative** for unit amounts. Ship reasonable pack in PR1; curator may edit.

---

## 5. The model (short)

```
plan_amount(country) = sum(line amounts after party_size + port days + contingency)
fire_date(cash_order) = trip.start − 14 − 3
cash_order.scope_id   = bank_order_scope   // Scope B for Escape — NOT trip Scope A
```

Pure layer: **no DB, no network, no clock, no `today`.** Due/not-due stays in `evaluate`.

Shared prompt concat order (locked):

```
relative (no cash_order) → cash_order (0–1) → passport → entry
```

`resolveBankOrderScope` (single algorithm):

1. Explicit `bank_order_scope_id` if set  
2. Else Escape constant for reservation `65851725` when known  
3. Else unique plan-scope set only if length === 1  
4. Else **null** → emit **zero** cash_order prompts  

---

## 6. The work (PR stack)

Ordered. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green.

### Step 1 — Pack + pure library (PR1)

| | |
|---|---|
| **Title** | Add cash defaults pack and pure cash planner library |
| **Files** | `D:\projects\tripplanner\data\cash_defaults\packs\2026.08.1.json`  
| | `D:\projects\tripplanner\data\cash_defaults\README.md`  
| | `D:\projects\tripplanner\pb\pb_hooks\cash_defaults_pack.js`  
| | `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js`  
| | `D:\projects\tripplanner\tests\cash\cash_planner.test.js`  
| | `D:\projects\tripplanner\tools\sync-cash-defaults.mjs`  
| | `D:\projects\tripplanner\tools\verify.ps1` (cash tests + pack twin gate) |
| **Depends on** | None |
| **Migrations** | Still **6/6** |

Implement pure exports (signatures in design):

- `buildCashPlans`
- `summarizeForCashOrder`
- `buildCashOrderPrompt`
- `reconcileCashPlans`
- `normalizeCashCountry`
- `portDaysByCountry`
- `allocateDenominations`
- `loadCashPack` / `ACTIVE_CASH_PACK_VERSION`

`tools\sync-cash-defaults.mjs` must fail the gate on JSON ↔ JS twin drift (same pattern as
`D:\projects\tripplanner\tools\sync-entry-pack.mjs`).

**Minimum pure tests:** Escape port-day counts; embark never counted; party_size math;
EUR rollup PT+ES; USD omitted by default; A+B Canada filter → B only; prompt `scope_id` =
bank scope; missing bank_order_scope_id → `[]`; trip-primary scope → no amount detail;
merge user_edited / forcePack; Gibraltar normalize; denomination sum identity; reconcile
cash vs card vs unallocated; pack twin equality.

### Step 2 — Migration 007 (PR2)

| | |
|---|---|
| **Title** | Migration 007 fields on cash_plans and expenses |
| **Files** | `D:\projects\tripplanner\pb\pb_migrations\007_cash_planner.js`  
| | `D:\projects\tripplanner\docs\access-control-contract.md` |
| **Depends on** | Prefer after PR1 |
| **Gate** | migrations **7/7**; collections still **30** |

**`cash_plans` add:** `party_size`, `lines` (json), `guidance` (json), `pack_version`,
`status` (`draft` \| `active` \| `reconciled`), `user_edited` (bool), `actual_amount`,
`notes`. Keep existing: `trip`, `country`, `currency`, `amount`, `denominations`, `reasons`,
`scope`, `created_by`.

**`expenses` add:** `payment_method` (`cash` \| `card` \| `other`), `country`.

**No change** to `tasks.source` values. Down migration drops new fields only.

### Step 3 — Engine wire + K21 cutover (PR3)

| | |
|---|---|
| **Title** | Wire cash_order on bank-order scope; extend bundle; cutover upsert |
| **Files** | `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js`  
| | `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` (bundle only if co-located)  
| | `D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js`  
| | `D:\projects\tripplanner\tools\seed-escape-deadlines.mjs`  
| | `D:\projects\tripplanner\tests\reminders\**`  
| | `D:\projects\tripplanner\tests\entry\**` as needed  
| | `D:\projects\tripplanner\tests\access\**` (privacy isolation) |
| **Depends on** | PR1, PR2 |

Required behavior:

1. **Remove** `cash_order` from `buildRelativeTripPrompts`. Update pure/relative tests.
2. **`buildTripPromptBundle`** accepts cash opts (6th arg / options object per design).
   Concat: relative → cash_order → passport → entry.
3. Eval/seed load cash_plans outside pure; filter by bank_order scopes; call pure summary
   + `buildCashOrderPrompt`.
4. **K21** in upsert path for `concern_key` ending `:cash_order` (or shared cutover helper):
   scope mismatch → delete then create; never amount detail if resulting scope is trip
   primary.
5. Missing `bank_order_scope_id` → no cash_order notice.
6. FCM string unchanged (generic).

**Required integration tests:**

- Pre-seed Scope A bare `trip:{id}:cash_order` → after eval with B: **A gone, B has amounts**.
- No amount-bearing detail on any task whose scope is trip primary.
- Scope C / non-B members cannot read Scope B cash_order or plans.
- Bundle without cashOpts produces no cash_order.

### Step 4 — Escape seed (PR4)

| | |
|---|---|
| **Title** | Seed Escape Scope B cash plans; single ops path plans→cutover→eval |
| **Files** | `D:\projects\tripplanner\tests\fixtures\reference-trip.js`  
| | `D:\projects\tripplanner\tools\seed-escape-deadlines.mjs` and/or  
| | `D:\projects\tripplanner\tools\seed-escape-cash.mjs` (prefer **one** entrypoint)  
| | integration tests |
| **Depends on** | PR1–PR3 |

- Upsert plans for Canada, Portugal, UK territory, Spain on **Scope B**.
- Enable `budget` module on Scope B if not already.
- Remove or isolate conflicting Scope A Escape cash placeholders from the production seed path.
- **One command:** plans → K21 cutover → re-eval.
- Assert: cash_order on B with CAD/EUR/GBP detail; zero cash_order on A for that key.

### Step 5 — Docs + ops (PR5)

| | |
|---|---|
| **Title** | Brief 04 polish; HANDOFF; production cutover checklist |
| **Files** | This brief (already present); refresh  
| | `D:\projects\tripplanner\docs\HANDOFF.md`  
| | `D:\projects\tripplanner\README.md`  
| | optional `D:\projects\tripplanner\tools\ops-brief04-cash.ps1` |
| **Depends on** | PR3–PR4 preferred |

#### Ops checklist — SERVER-2019 `:8091` (blocking before amounts trusted)

1. Deploy migration 007 + hooks that include **K21**.
2. Restart `TripPlannerPocketBase` via  
   `Z:\Dad\Coding\TripPlanner\tools\register-and-start.ps1 -Restart`  
   (or path under `Z:\Dad\Coding\TripPlanner\pb\` if that is the registered launcher).
3. Confirm Health Tracker **8090** still healthy.
4. Optional: superuser-delete any existing `concern_key ~ cash_order` still on **trip** scope.
5. Run single seed/eval entrypoint (plans → cutover → eval).
6. Assert:
   - one task `trip:{escapeId}:cash_order` with **scope = Scope B**
   - `detail` contains CAD / EUR / GBP (no requirement for home-currency total)
   - **zero** cash_order rows on Scope A for that concern_key
   - Scope C cannot list the B task
7. Keep non-Kelby `push_tokens` off; do not live-FCM to anyone but Kelby.
8. After first human edit of plan lines on `:8091`, ensure `user_edited = true`.

---

## 7. Definition of done

`D:\projects\tripplanner\tools\verify.ps1` covers this slice and still prints **one**
PASS/FAIL line.

**Done means:**

- Gate green: migrations **7/7**, collections **30/30** ruled, cash pure + integration +
  pack twin gate pass; access isolation covers cash privacy
- Escape Scope B plans for CA / PT / UK territory / ES with pack_version stamped
- `cash_order` on Scope B with amount detail; **never** amount detail on trip primary scope
- K21 integration: pre-seeded A row becomes B with amounts
- Relative builder no longer emits cash_order; missing cashOpts → no cash_order
- FCM generic string only; no currency amounts in lock-screen payload
- No paid APIs; no scrapers; no temp cruft left in the workspace
- Production cutover checklist executed or explicitly deferred with reason (and A rows cleared)

**Edge / required tests (minimum):** design Test Plan in  
`D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` — do not skip port-day,
privacy isolation, K21 cutover, or pack drift.

---

## 8. Not in this slice

- Full occasion / activity graph product work
- Rich Qt/QML cash UI (seeded rows + task detail are enough)
- Live FX APIs or paid rate feeds
- Shared Scope A multi-couple settlement UI
- Clint/Dawnell production cash plans
- Onboard VAT modeling
- On-device pack re-eval requirement
- Changing FCM privacy rule
- New `tasks.source` value for cash

---

## 9. Ask Kelby before you

- Spend money on any FX or rates API
- Send a real notification to anyone but Kelby
- Put currency amounts, party names, or plan totals into FCM title/body/`data`
- Put couple cash amounts on a **trip Scope A** task “to share with the group”
- Change the private module or access-contract templates without updating the contract
- Broaden K21 delete-then-create to all task concerns without a new design decision

---

## 10. Working alongside others

1. Run `git status` and `D:\projects\tripplanner\tools\verify.ps1`. Do not build on red.
2. Prefer PR stack order: pack → migration → engine+cutover → seed → ops docs.
3. Commit in small, described steps.
4. Full paths in commits and notes.
5. If the gate is red when you arrive, fix it before adding Brief 04 work.

The gate is the contract between whoever is working. Leave it green.

---

## 11. Quick path map

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` | Locked design K1–K21 |
| `D:\projects\tripplanner\docs\build-brief-04-cash-planner.md` | This work order |
| `D:\projects\tripplanner\docs\product-spec.md` | §6.3 product requirement |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1 cash_plans / T2 expenses |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | Existing cash schema |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` | Relative prompts today |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js` | upsertTask; K21 cutover site |
| `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` | Do not reuse for cash country keys |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | `DAY_DEFS` |
| `D:\projects\tripplanner\tools\verify.ps1` | Gate |
| `Z:\Dad\Coding\TripPlanner\pb\` | Production instance root |

---

*End of Build Brief 04.*

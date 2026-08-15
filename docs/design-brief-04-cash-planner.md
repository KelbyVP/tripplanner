# Design: Brief 04 — Cash Planner (product-spec §6.3)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 04 (cash planner) |
| **Project** | TripPlanner — Android (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-12 |
| **Revised** | 2026-08-12 (review round 2 — cash_order A→B cutover, single bank_order_scope resolve, no trip-scope fallback) |
| **Status** | Draft |
| **Depends on** | Briefs 01–03 complete (access, reminders/FCM, entry requirements) |
| **Reference trip** | Norwegian Escape, 2026-09-26 → 2026-10-12, reservation `65851725` |
| **Gate today** | `PASS migrations 6/6 collections 30/30 ruled assertions 99/99` |
| **Production** | SERVER-2019 `:8091` has Brief 03 deployed; Escape entry seeded |

This document locks data model, pure planner shape, Escape defaults, FX stance, bank-order task integration, scope ownership, reconciliation, offline contract, and Brief 04 boundaries. It is detailed enough that `D:\projects\tripplanner\docs\build-brief-04-cash-planner.md` can be written largely by transcription.

**Build Brief 04 offline note (v1):** offline = last synced `cash_plans` + cash `expenses` + the `cash_order` task on the **bank-order scope** (Scope B for Escape). On-device recompute of the pure library is optional later; it is not required for Escape sailing readiness.

---

## Overview

Briefs 01–03 shipped access control, the pure reminder evaluator, document watches, trip-relative prompts (including **Order foreign cash**), FCM with generic lock-screen text, and entry-requirement tasks for Escape. Product-spec §17.3 ranks **cash planner (§6.3)** as the next pre-departure capability: four currencies on one sailing, and banks **order** foreign cash rather than stock it.

Brief 04 ships a **pure cash planner library**, expands the existing `cash_plans` / `expenses` collections only as needed, seeds a **Kelby & Jill (Scope B) Escape plan** for CAD / EUR / GBP, and emits an enriched **`cash_order` task on Scope B** (amounts in `detail` only where couple members can read). No paid FX API. No new task engine. Occasion-driven auto-estimate is deferred until the occasion graph is thick enough.

**Default stance (locked):** pure planner + migration fields + Escape-seeded editable country plans for the couple scope. Reuse `cash_plans` and `expenses`. Wire bank lead time through pure `buildCashOrderPrompt` + existing evaluator. Port-day heuristics + curated line items for Escape v1. No paid rates. **Couple amounts never appear on Scope A tasks.**

---

## Background & Motivation

### Current state (Briefs 01–03)

| Piece | Path / behavior |
|---|---|
| `cash_plans` collection | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — T1; fields: `trip`, `country`, `currency`, `amount`, `denominations` (json), `reasons` (json); plus `scope`, `created_by` |
| `expenses` collection | Same migration — T2; fields: `trip`, `day`, `amount`, `currency`, `payer`, `split_rule`, `note` |
| `days.currency` | Already on each day row; Escape fixture fills USD/CAD/EUR/GBP |
| `activities.cash_required` | Bool exists; occasions/activities are thin for Escape production |
| Relative `cash_order` prompt | `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` → `buildRelativeTripPrompts`: `concern_key` `trip:{id}:cash_order`, deadline = trip start, remediation **14**, buffer **3**, title **"Order foreign cash"**, module `"budget"`, **today `scope_id` = trip scope** |
| Task ACL / delivery | `tasks` T1 — any scope member lists/views; `tools/deliver-notices.mjs` fans out to `task.scope` members; FCM body generic |
| Fixture seed | `D:\projects\tripplanner\tests\fixtures\reference-trip.js` inserts sample `cash_plans` (Canada/Portugal Scope A, Spain Scope B) — placeholders; Scope B `enabled_modules` lacks `budget` |
| Escape days | `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` → `DAY_DEFS` |
| Entry `normalizeCountry` | `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` — returns **regime ids** (`canada`, `schengen`, `gibraltar`), not DAY_DEFS country keys |
| Bundle today | `buildTripPromptBundle(tripPlain, days, partyTravelers, partyDocuments, pack)` = relative ∥ passport ∥ entry |
| Pure + cron pattern | `reminders_lib.js` / `reminders_eval_lib.js` / `entry_rules_lib.js` — no DB/network/clock inside pure functions |
| Access | `D:\projects\tripplanner\docs\access-control-contract.md` §5 Money: `expenses` T2, `cash_plans` T1 |
| Gate | `D:\projects\tripplanner\tools\verify.ps1` |

### Product requirement (authoritative)

`D:\projects\tripplanner\docs\product-spec.md` §6.3:

- Tell the user **how much hard currency** to carry into each country, and **why**.
- Collect cash needs: taxis, cash-only operators, markets, tips, beach chairs/lockers/fees, contingency.
- Per country answer: currency, amount, denominations, where to get it, card vs cash, tipping norms.
- Plan updates when excursions change; reconciles actual cash spend for the next estimate.

§4 table already lists **Cash order from the bank** (foreign currency is ordered, not stocked). Brief 02 implemented the lead-time task; Brief 04 must make the **amounts and reasons** real for the couple who will order the cash.

### Escape fixture stress (why this is not optional)

From product-spec §9.7 and `DAY_DEFS`:

| Country (day.country) | Currency | Port-side days (cash count rule — K18) |
|---|---|---|
| USA | USD | `embark` only — **never** counts for port-day cash |
| Canada | CAD | 2× `port` (Halifax, Sydney NS) |
| Portugal | EUR | 2× `port` (Ponta Delgada, Madeira) |
| UK territory (Gibraltar) | GBP | 1× `port` — product also notes vendors may take EUR at poor rates; **one GBP bank-order plan** |
| Spain | EUR | 4× `port` + 1× `disembark` Barcelona = **5** cash port days |

Four orderable foreign sets for the bank window: **CAD, EUR, GBP** (USD is home; not a foreign bank order line by default). EUR spans Portugal and Spain — plans stay **per country**; bank-order summary **rolls up by currency** within the selected plan scope(s) only.

### Pain points Brief 04 must close

1. **Empty product meaning for `cash_plans`.** Schema and fixture rows exist; no pure planner, no Escape-complete reasons, no reconciliation path.
2. **`cash_order` is a bare title.** Fire math works (`start − 14 − 3`); the traveler does not see *what* to order — but enrichment must not leak couple amounts to Scope A.
3. **Occasion graph is still thin.** Full “walk every occasion” auto-sum is not honest for Escape production yet.
4. **Deadline.** Ship sails **2026-09-26**. Bank foreign-cash order needs weeks.
5. **Money.** No paid FX API without Kelby approval.

---

## Goals & Non-Goals

### Goals

1. Pure function(s) that turn itinerary days + curated defaults + optional overrides into **per-country cash plan lines** (currency, amount, denominations, reasons, sourcing/tipping/card guidance).
2. Expand `cash_plans` / `expenses` only as needed; **no parallel money collections**.
3. Seed Escape plans for **Kelby & Jill couple scope (Scope B)** covering Canada, Portugal, UK territory, Spain.
4. Emit **Scope B** `cash_order` task with plan-derived `detail` (amounts); FCM stays generic. **Never put amounts on a Scope A task.**
5. Record cash actuals via `expenses` with a clear cash marker; pure reconcile planned vs actual by country/currency/scope.
6. Offline-ready rows on device after sync; gate stays green with expected/edge/error tests.
7. Leave a clean path for later occasion-driven recompute without schema rewrite.

### Non-Goals (out of Brief 04)

- Full occasion/activity graph product work (next priority after cash per HANDOFF).
- Rich Qt/QML cash UI polish (data + pure lib ship first; phone surface may stay tasks + raw collection reads until a later UI brief).
- Live FX APIs, paid rate feeds, or continuous rate refresh.
- Shared Scope A multi-couple settlement (group budget splits stay as existing `expenses.split_rule`; cash *carry plan* for Escape is couple Scope B).
- Trip-visible shared bank-order **amounts** on Scope A (rejected privacy model — see K15 / A7).
- Onboard VAT modeling (product-spec note; not cash-carry).
- Client-side pack re-eval requirement (same offline posture as Brief 03 tasks).
- Changing FCM privacy rule (still generic lock-screen text only).
- Clint/Dawnell production cash plans (fixture may keep isolation rows; production seed is Kelby+Jill).

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Reuse `cash_plans` + `expenses`. No new money collections in Brief 04.** | Schema already matches product-spec §3 `CashPlan` / `Expense`. Access inventory already lists them. Avoid dual sources of truth. |
| **K2** | **Plan grain = one row per `(trip, scope, country)`.** Currency is a field on the row (from day data / pack). | Product answers “per country.” EUR appears on Portugal and Spain as two rows; bank order rolls up EUR **within one scope**. |
| **K3** | **Line items live in structured JSON `lines` on `cash_plans` (not a child collection).** | Editable by scope editors as one plan update; offline-friendly; no new collection/rules. |
| **K4** | **Escape defaults = curated port-day heuristics pack + seed, not empty plans and not occasion auto-sum.** | Occasion model is incomplete; Escape needs real numbers now. Lines remain user-editable. |
| **K5** | **FX: none required for plan amounts. Optional static display rates only (seed JSON). No paid API.** | Plans are in local currency. Home-currency total is nice-to-have, not blocking. |
| **K6** | **Bank order concern_key stays `trip:{id}:cash_order` for v1 single bank-order scope.** Fire math 14+3; module `"budget"`; source `"trip"`. Do not invent `source: cash`. | Collapse, confirm, FCM already work. Multi-couple later may extend key — out of Brief 04. |
| **K7** | **Production Escape cash plans scope = Scope B (Kelby & Jill).** | Party of two; couple carry plan; matches product “for two people.” |
| **K8** | **Party size default = 2 for Escape Scope B seed.** Planner multiplies `per_person*` units by `party_size`. | Explicit field on plan. |
| **K9** | **Reconciliation: `expenses.payment_method = cash` + country (or day→country), same scope as plan.** Pure `reconcileCashPlans`; does not auto-overwrite planned `amount`. Expenses with neither country nor resolvable day are **excluded** (optional `unallocated[]`). | Preserves intent; avoids Scope A spend polluting Scope B plan recon. |
| **K10** | **Offline v1 = synced `cash_plans` + cash expenses + Scope B cash_order task.** Pure lib on server/seed; on-device recompute deferred. | Mid-Atlantic needs numbers on device. |
| **K11** | **USA/USD is not a foreign bank-order line by default.** | Bank prompt is about foreign currency lead time. |
| **K12** | **Gibraltar day.country = `UK territory` (currency GBP).** Aliases only: `Gibraltar` → `UK territory`. Pack guidance may note EUR acceptance at poor rates; still one GBP plan row. | Matches `DAY_DEFS`; product dual-currency note without dual bank order. |
| **K13** | **Authority language: practical checklist, not legal/financial advice.** | Parallel to entry tone; amounts are estimates. |
| **K14** | **Minimum surface: seeded plan rows + Scope B cash_order detail + pure library tests.** Qt polish out of scope unless trivial. | Escape value is “know what to order.” |
| **K15** | **Privacy model (locked): couple-private amounts.** `cash_order` task for Escape has `scope_id` = **Scope B** (bank-order scope). `detail` may list CAD/EUR/GBP amounts. **Never write plan amounts into a Scope A task `detail`.** FCM stays generic for all scopes. | Tasks are T1; Scope A members include Clint/Dawnell. Putting amounts on trip-scope task defeats K7. Delivery fans out to task.scope only → couple only. |
| **K16** | **Bank-order summary scope filter (locked).** `summarizeForCashOrder` and eval load use only plans whose `scope_id` ∈ `opts.bank_order_scope_ids`. Escape production: **`[Scope B id]` only**. Never sum all plans for the trip. | Prevents double-count when fixture has Scope A + B plans, or later Scope C plans exist. |
| **K17** | **`normalizeCashCountry` is separate from entry `normalizeCountry`.** Returns pack/DAY_DEFS country keys (`Canada`, `UK territory`, …). **Must not** call `entry_rules_lib.normalizeCountry` (regime ids). | Entry maps to `canada`/`schengen`/`gibraltar`; pack keys would miss. |
| **K18** | **Port-day count (locked):** count days where country matches **and** `kind ∈ { "port", "disembark" }`. **Never count `embark`.** Sea/empty country ignored. | Escape expected: Canada 2, Portugal 2, UK territory 1, Spain 5, USA 0. |
| **K19** | **Merge / override algorithm (locked) — see Proposed Design.** Field `user_edited` bool on plan; seed `--force-pack` ↔ pure `opts.forcePack`. | One deterministic rule; no notes-parsing. |
| **K20** | **`allocateDenominations(amount, prefs)` greedy from largest note; remainder into smallest pref; sum equals amount.** | Product §6.3 denominations; pure and testable. |
| **K21** | **cash_order scope cutover (locked).** Same `concern_key` `trip:{id}:cash_order` already exists on Scope A from Brief 02. `upsertTask` sets `scope` **only on create**; access contract §6.2 / `denorm.pb.js` make scope immutable; unique index is on `concern_key` alone. **On upsert:** if existing task `scope` ≠ notice `scope_id`, **delete the existing row then create** (never try to mutate scope; never `applyNoticeToRecord` amount detail onto the old A row). Ops on `:8091` must delete stale A `cash_order` before or as part of first Brief 04 eval. **Never write amount-bearing `detail` if the resulting task scope would be the trip primary scope.** | Without delete-then-create, PR3/PR4 would fill CAD/EUR/GBP into a Scope A row — K15 privacy fails while gate (fresh data dir) still passes. |

---

## Proposed Design

### High-level architecture

```mermaid
flowchart TB
  subgraph data [Curated + itinerary data]
    Pack["cash_defaults pack JSON\nper-country heuristics"]
    Days["days: country + currency"]
    PlansB["cash_plans Scope B only\nfor bank order"]
    Exp["expenses payment_method=cash\nsame scope"]
  end

  subgraph pure [Pure layer — test exhaustively]
    Build["buildCashPlans(...)"]
    Sum["summarizeForCashOrder\nfiltered scopes"]
    Order["buildCashOrderPrompt\nscope_id = bank scope"]
    Recon["reconcileCashPlans(...)"]
  end

  subgraph server [PocketBase]
    Seed["seed Escape cash_plans B"]
    Eval["evaluate → tasks"]
    Cron["cron 06:15 UTC"]
    TaskB["tasks cash_order\nscope = B\ndetail amounts"]
  end

  subgraph device [Android offline]
    SyncPlans["Synced cash_plans B"]
    SyncTasks["Synced cash_order B"]
    SyncExp["Synced expenses"]
  end

  Pack --> Build
  Days --> Build
  Build --> Seed
  PlansB --> Sum
  Sum --> Order
  Order --> Eval
  Eval --> Cron
  Cron --> TaskB
  Exp --> Recon
  Build --> Recon
  Seed --> SyncPlans
  TaskB --> SyncTasks
  Exp --> SyncExp
```

### Design principle

```
plan_amount(country) = sum(line.amount for line in lines after party_size + contingency)
fire_date(cash_order) = trip.start − remediation_days(14) − buffer_days(3)   // already shipped
cash_order.scope_id   = bank_order_scope   // Scope B for Escape — NOT trip Scope A
```

Planner builds **intent**. Evaluator only decides **when to fire** the order reminder. Reconciliation never silently replaces intent. **Amounts are private to the bank-order scope.**

### Country vs currency

```mermaid
flowchart LR
  subgraph perCountry [cash_plans rows Scope B]
    CA["Canada / CAD"]
    PT["Portugal / EUR"]
    GI["UK territory / GBP"]
    ES["Spain / EUR"]
  end
  subgraph bank [cash_order summary Scope B only]
    CAD["Order CAD"]
    EUR["Order EUR = PT + ES"]
    GBP["Order GBP"]
  end
  CA --> CAD
  PT --> EUR
  ES --> EUR
  GI --> GBP
```

### Pure planner surface

File (new): `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js`  
Pack twin (new): `D:\projects\tripplanner\data\cash_defaults\packs\{version}.json` + `D:\projects\tripplanner\pb\pb_hooks\cash_defaults_pack.js`  
Sync script (required, same discipline as entry): `D:\projects\tripplanner\tools\sync-cash-defaults.mjs`

```js
/**
 * Pure. No DB, no network, no clock.
 * @param {object} input
 * @param {object} input.trip   { id, start, end, scope_id }  // trip.scope_id is trip primary (A); plans use opts.scope_id
 * @param {object[]} input.days  from DAY_DEFS / days collection
 * @param {object} input.pack    cash defaults pack
 * @param {object} input.opts
 * @param {string} input.opts.scope_id          // plan scope to write (Scope B for Escape)
 * @param {number} input.opts.party_size        // default pack.default_party_size or 2
 * @param {object[]} [input.opts.existingPlans] // same trip+scope for merge
 * @param {boolean} [input.opts.forcePack]      // rebuild all lines from pack
 * @param {object[]} [input.opts.activities]    // optional; v1 may be empty
 * @returns {object[]} plan drafts ready to upsert into cash_plans
 */
function buildCashPlans(input)

/**
 * Roll plans into bank-order summary (local currencies only).
 * CALLER must pre-filter plans to bank_order scopes OR pass opts.bank_order_scope_ids
 * and let this function filter: keep plan iff asId(plan.scope_id) ∈ set.
 * Omits USD / home_currency by default (opts.includeHomeCurrency !== true).
 * Never double-counts two scopes for the same country.
 */
function summarizeForCashOrder(plans, opts)

/**
 * Build 0–1 prompt for evaluate.
 * Requires opts.bank_order_scope_id — if missing, return [] (never trip.scope fallback).
 * scope_id on prompt = opts.bank_order_scope_id.
 * If no plans after filter but bank_order_scope_id set: bare title on that scope (no amounts).
 * detail may include amounts ONLY when scope_id is bank-order scope and !== trip primary (K15/K21).
 */
function buildCashOrderPrompt(tripPlain, summary, opts)

/**
 * @returns {{ rows: object[], unallocated: object[] }}
 * rows: per plan { country, currency, planned, actual, delta, expense_ids[] }
 * unallocated: cash expenses that matched trip but not country/day for any plan
 */
function reconcileCashPlans(plans, expenses, opts)

/**
 * Canonical pack / DAY_DEFS country key. NOT entry regime ids.
 * - trim; empty → ""
 * - exact match on pack country keys / DAY_DEFS when provided
 * - alias map only: "Gibraltar" | "gibraltar" → "UK territory"
 * - case-fold match against known keys (Canada, Portugal, Spain, USA, UK territory)
 * - never call entry normalizeCountry
 */
function normalizeCashCountry(countryStr, knownKeys)

/**
 * port_day_count map: K18
 * kind ∈ {port, disembark}, country non-empty after normalize
 */
function portDaysByCountry(days)

/**
 * Greedy denomination allocation (K20).
 * prefs = ordered list largest→smallest note values as strings, e.g. ["20","10","5"]
 * remainder always lands on smallest pref so sum(count_i * note_i) === amount
 */
function allocateDenominations(amount, prefs)

function ACTIVE_CASH_PACK_VERSION
function loadCashPack()
```

**`buildCashPlans` does not take `today`.** Due/not-due for the order task stays in `evaluate`.

#### Plan draft shape (maps to collection fields)

```js
{
  trip_id: "...",
  scope_id: "...",           // Scope B for Escape production
  country: "Canada",         // exact DAY_DEFS / pack key after normalizeCashCountry
  currency: "CAD",
  party_size: 2,
  amount: 240,               // rolled total in currency units
  // Example: allocateDenominations(240, ["20","10","5"]) → { "20": 12 }  (12*20=240)
  // or with mixed prefs: greedy largest first, remainder on smallest
  denominations: { "20": 12 },
  lines: [
    {
      id: "taxi",
      category: "taxi",
      label: "Taxis / local transit",
      unit: "per_port_day",   // per_port_day | per_person | per_person_per_port_day | flat
      unit_amount: 40,
      amount: 80,             // after multiply
      source: "pack",         // pack | user | activity
      note: ""
    },
  ],
  reasons: ["taxi", "tips", "markets", "contingency"],
  guidance: {
    where: "Order from your bank before departure. Port ATMs charge a fee.",
    card_vs_cash: "Restaurants often take cards. Taxis and stalls often need cash.",
    tipping: "Round up in local cash.",
    denom_note: "Prefer small notes. Vendors rarely break a large bill."
  },
  pack_version: "2026.08.1",
  status: "draft",           // draft | active | reconciled
  user_edited: false,        // K19 — explicit flag; seed/UI sets true on human edit
  actual_amount: null,
  notes: ""
}
```

#### Line amount rules (locked)

| `unit` | Formula |
|---|---|
| `flat` | `unit_amount` |
| `per_person` | `unit_amount * party_size` |
| `per_port_day` | `unit_amount * port_day_count(country)` |
| `per_person_per_port_day` | `unit_amount * party_size * port_day_count(country)` |

`amount` on the plan = sum of line `amount` values (after formula). Contingency is a normal line — **v1: flat only** (no percent operator).

`denominations` = `allocateDenominations(plan.amount, country.denominations_pref)` after amount is final.

#### Port-day count (K18 — single rule)

```
port_day_count(country, days) =
  count of days D where
    normalizeCashCountry(D.country) === normalizeCashCountry(country)
    AND D.kind is "port" OR D.kind is "disembark"
// embark never counts
// sea / empty country ignored
```

| Escape country | Expected count |
|---|---|
| Canada | 2 |
| Portugal | 2 |
| UK territory | 1 |
| Spain | 5 (4 port + Barcelona disembark) |
| USA | 0 |

#### Merge / override algorithm (K19 — single rule)

Match existing plan by `(trip_id, scope_id, country)` after `normalizeCashCountry`.

```
function mergePlan(existing, builtFromPack, opts):
  if opts.forcePack === true:
    return builtFromPack with user_edited = false
  if existing is null:
    return builtFromPack with user_edited = false
  if existing.user_edited === true:
    // Keep human intent entirely
    return {
      ...existing fields for: lines, amount, denominations, guidance, reasons, notes, party_size, status,
      pack_version: existing.pack_version,  // do not stamp new pack over edit
      user_edited: true,
      // allow refresh of trip_id/scope_id/country/currency identity only if unchanged keys
    }
  // Not user-edited: rebuild from pack (including first seed and pack bumps)
  return builtFromPack with user_edited = false
```

**Who sets `user_edited`:**

- Pack seed / `forcePack` path: `false`.
- Any client or admin edit of lines/amount/denominations/guidance: must set `user_edited: true` (document in access/hooks or seed docs; v1 may be admin-only).
- Seed CLI: `--force-pack` sets `opts.forcePack = true` and overwrites even `user_edited` plans (ops recovery only).

**No other conditions.** Do not parse `notes`. Do not treat `status === "active"` alone as “preserve.” Do not treat `pack_version === null` alone as preserve.

#### Activity hook (forward-compatible, thin in v1)

If `opts.activities` contains rows with `cash_required: true` and a resolvable country (via occasion→day):

```
unit_amount = activity.cost
if unit_amount is missing or not finite:
  unit_amount = pack.default_cash_operator  // top-level pack number; required field in pack schema
if unit_amount still missing:
  skip the activity line (do not invent zero)
else:
  append { id: "activity:"+activityId, category: "operator", unit: "flat", unit_amount, source: "activity" }
```

If activities array is empty (Escape production today), pack heuristics alone produce the plan.

### Cash defaults pack

**Location:**

```
D:\projects\tripplanner\data\cash_defaults\
  packs\
    2026.08.1.json
  README.md
```

**Schema (conceptual):**

```json
{
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-12",
  "disclaimer": "Estimates for planning only. Not financial advice. Verify bank order cutoffs.",
  "default_party_size": 2,
  "default_cash_operator": 50,
  "home_currency": "USD",
  "display_rates_to_home": {
    "CAD": 0.73,
    "EUR": 1.10,
    "GBP": 1.28,
    "USD": 1.0
  },
  "country_aliases": {
    "Gibraltar": "UK territory",
    "gibraltar": "UK territory"
  },
  "countries": {
    "Canada": {
      "currency": "CAD",
      "denominations_pref": ["20", "10", "5"],
      "lines": [
        { "id": "taxi", "category": "taxi", "label": "Taxis / local transit", "unit": "per_port_day", "unit_amount": 40 },
        { "id": "tips", "category": "tips", "label": "Tips", "unit": "per_person_per_port_day", "unit_amount": 15 },
        { "id": "markets", "category": "markets", "label": "Markets / small vendors", "unit": "per_port_day", "unit_amount": 30 },
        { "id": "contingency", "category": "contingency", "label": "Contingency", "unit": "flat", "unit_amount": 40 }
      ],
      "guidance": {
        "where": "Order CAD from your bank before departure.",
        "card_vs_cash": "Cards common in cities; keep cash for taxis and small shops.",
        "tipping": "Tip in CAD cash where service is not included.",
        "denom_note": "Small notes preferred."
      }
    },
    "Portugal": { "currency": "EUR", "...": "..." },
    "UK territory": {
      "currency": "GBP",
      "denominations_pref": ["20", "10", "5"],
      "lines": ["..."],
      "guidance": {
        "where": "Order GBP from your bank before departure (one day in Gibraltar).",
        "card_vs_cash": "Some vendors take EUR at a poor rate; plan on GBP cash for the bank order.",
        "tipping": "Small cash tips in GBP.",
        "denom_note": "Small notes preferred."
      }
    },
    "Spain": { "currency": "EUR", "...": "..." }
  },
  "currency_rollup_notes": {
    "EUR": "Portugal + Spain share EUR; order one EUR total for the bank."
  }
}
```

**Pack JSON is the only normative source of `unit_amount` values.** Any illustrative range table in docs is **non-normative**. Build Brief 04 must state that explicitly and must not copy range tables as locked numbers.

**Suggested Escape order-of-magnitude (non-normative, curator judgment only):** Canada ~200–280 CAD; Portugal ~180–260 EUR; UK territory ~80–120 GBP; Spain ~250–400 EUR. Jill mockup CAD 120 / Europe EUR 180 is a UI sketch, not pack authority.

### Bank-order integration

**Existing prompt today (Brief 02 — will change in PR3):**

```270:277:D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js
    {
      concern_key: "trip:" + id + ":cash_order",
      deadline: start,
      remediation_days: 14,
      buffer_days: 3,
      title: "Order foreign cash",
      module: "budget",
      scope_id: scope,  // trip scope — CHANGE: bank-order scope for Escape
    },
```

**Brief 04 locked behavior:**

1. **`buildRelativeTripPrompts` stops emitting `cash_order`.** Pure tests that assumed it is inside relative must update. Defensive: bundle still filters any leftover `cash_order` from relative before concat.
2. **`buildCashOrderPrompt` owns the key** `trip:{id}:cash_order` with:
   - `deadline` = trip.start  
   - `remediation_days` = 14, `buffer_days` = 3  
   - `title` = `"Order foreign cash"`  
   - `module` = `"budget"`  
   - `source` = `"trip"`  
   - **`scope_id` = `opts.bank_order_scope_id` (Scope B for Escape)** — **not** trip primary scope  
   - `detail` = summary text with amounts (≤ 1000 chars) when plans exist **and** `bank_order_scope_id` is set and is **not** the trip primary scope; bare lead-time sentence (no amounts) only when plans empty **but** bank-order scope is still set  
3. **Missing `bank_order_scope_id` → emit zero cash_order prompts.** Do **not** fall back to `trip.scope_id`. Avoids re-creating Scope A bare rows that later collide under the same concern_key (K21). Callers that omit `cashOpts` get relative without cash_order only.
4. **K15 privacy:** amounts appear only because task scope is B. Integration test: Scope C user (Clint) **cannot** list the cash_order task; Scope A-only membership without B **cannot** read amounts.
5. **No Scope A bare cash_order task in v1** (no second task, no trip-scope fallback). Lead time for the couple is enough for production Escape (Kelby+Jill only).
6. **`detail` example (Scope B only):**

```
Order before sailing. Estimate (Kelby & Jill):
CAD 240 (Canada) · EUR 520 (Portugal+Spain) · GBP 100 (Gibraltar).
Prefer small notes. Port ATMs charge fees. Estimates only — edit cash plans if needed.
pack 2026.08.1
```

7. **Wire purity (E1 locked):** no DB inside pure builders. Eval/seed load plans, filter by `bank_order_scope_ids`, pass plains into pure summary + prompt.

### cash_order scope cutover (K21 — required for production)

**Verified today** (`D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js` `upsertTask`):

```js
// scope set ONLY when !existing
if (!existing) {
  rec.set("scope", notice.scope_id)
  rec.set("created_by", createdBy)
}
// then applyNoticeToRecord writes title/detail/fire_date — scope unchanged on update
```

Unique index (`006_unique_concern_key.js`) is on `concern_key` alone → one row for `trip:{id}:cash_order`. Access contract §6.2: scope immutable after create.

**Locked cutover algorithm (eval + seed upsert path):**

```
upsertCashOrderTask(app, notice):
  // notice.scope_id MUST be bank_order_scope_id (B for Escape)
  // notice.detail may contain amounts only if notice.scope_id !== trip.primary_scope_id

  1. If notice has amount-bearing detail AND notice.scope_id === trip.primary_scope_id:
       REFUSE: strip amounts from detail OR skip notice (log error). Never save amounts on trip scope.

  2. existing = find tasks where concern_key = notice.concern_key

  3. If existing and asId(existing.scope) !== asId(notice.scope_id):
       // Prefer path for v1: delete-then-create
       if existing.state is confirmed or dismissed:
         // Still must not leave amounts on wrong scope: delete and recreate
         // (user re-confirms on new B row — acceptable for one-time cutover)
       app.delete(existing)
       existing = null
       log "cash_order cutover: deleted scope-mismatch row for " + concern_key

  4. Proceed with normal upsertTask create/update (create sets scope = B)

  5. Assert after save: task.scope === bank_order_scope_id and
     (if detail has currency amounts, scope !== trip.primary_scope_id)
```

**Implementer placement (locked):**

- Preferred: specialize in `upsertTask` **or** a thin wrapper `upsertTaskWithScopeCutover` used for all notices where `concern_key` ends with `:cash_order` (or whenever `notice.force_scope_recreate` is true). Scope-mismatch delete-then-create is correct for cash_order; do not broaden to all tasks unless a later brief needs it.
- Seed path (`seed-escape-deadlines.mjs` and cash seed) must use the same cutover, not a raw update that passes `scope: B` against an A row.

**Ops checklist (SERVER-2019 `:8091`) — blocking before amount detail is trusted:**

1. Deploy hooks/migration that include K21 cutover **or** manually delete first.
2. Optional explicit one-liner before first re-eval:

   ```
   # Superuser: delete any trip cash_order still on trip scope
   # Filter: concern_key ~ "cash_order"  (then confirm scope is trip primary and delete)
   ```

3. Run single ops command: plans → eval (creates B row with amounts).
4. Verify: one task with `concern_key = trip:{escape}:cash_order`, **scope = B**, detail has CAD/EUR/GBP; **zero** tasks with that concern_key on Scope A.

**Gate vs production:** `verify.ps1` uses a fresh data dir (no pre-existing A row). **Required integration test (not only green gate):**

1. Create task `trip:{id}:cash_order` on **Scope A** with bare title (simulate Brief 02).
2. Run Brief 04 seed/eval with bank_order_scope_id = B and amount summary.
3. Assert: no row on A with that concern_key; one row on B with amount detail; Scope C cannot read B task.

### Multi-scope plan selection (K16)

```js
function filterPlansForBankOrder(allTripPlans, bankOrderScopeIds) {
  var set = {}
  for (var i = 0; i < bankOrderScopeIds.length; i++) set[asId(bankOrderScopeIds[i])] = true
  return allTripPlans.filter(function (p) { return set[asId(p.scope_id || p.scope)] })
}
```

| Context | `bank_order_scope_ids` |
|---|---|
| Escape production seed / cron | `[scopeB.id]` |
| Pure unit tests | explicit test scopes |
| Future multi-couple | one eval pass per bank-order scope with distinct concern keys (out of Brief 04) |

**Pure test (required):** two Canada plans (Scope A amount 100, Scope B amount 200); filter `[B]` → summary CAD = 200 only, never 300.

**Fixture cleanup (PR4):** replace mixed-scope placeholders with Scope B production shape for Escape party paths; keep a deliberate dual-scope fixture case only in pure tests, not as production seed confusion.

### Who is the plan for

| Plan set | Scope | Members | Escape production |
|---|---|---|---|
| Couple carry plan | **B** | Kelby, Jill | **Yes — seed this** |
| Group trip budget expenses | A | all four | Existing expenses path; not bank-order summary input |
| Clint & Dawnell | C | them | Not production seed |
| Personal | D / E | one | Not required for cash order |

**Uniqueness:** one plan row per `(trip, scope, country)` via app upsert filter (no unique index required in Brief 04).

**Scope B modules (ops):** seed/ops **adds `budget`** to Scope B `enabled_modules` when seeding production cash plans (fixture today: `wardrobe`, `private`, `journal` only). Access rules do not gate on modules, but future UI may. Document non-gating for pure PB ACL in Brief 04; still enable for product honesty.

### Reconciliation path

```mermaid
sequenceDiagram
  participant User
  participant Expenses as expenses T2
  participant Plans as cash_plans T1
  participant Pure as reconcileCashPlans

  User->>Expenses: cash expense with country or day
  Pure->>Plans: planned amount same scope
  Pure->>Expenses: sum payment_method=cash matching country+scope
  Pure-->>User: delta + unallocated[]
```

**Matching rules (locked):**

1. Expense must have `payment_method === "cash"`. Null and `card`/`other` ignored.
2. Resolve country: `expense.country` if set; else `day.country` via provided day map; else **unallocated** (not applied to any plan).
3. Match plan where same `trip`, same `scope` (as plan under recon), same `normalizeCashCountry(country)`.
4. Currency should match plan.currency; if currency mismatches, still unallocated (do not cross-apply CAD expense to EUR plan).
5. Never auto-mutate planned `amount`.

### Offline contract

| Asset | On device when offline | Notes |
|---|---|---|
| `cash_plans` rows (Scope B) | Synced | Primary offline “how much / why” |
| `expenses` (cash) | Synced | Actuals if recorded before disconnect |
| `cash_order` task (Scope B) | Synced | Lead-time + amount detail snapshot |
| Defaults pack | **Not required on device for v1** | Numbers already on plan rows |
| Live FX | None | N/A |

**Guarantee:** After pre-departure sync of seeded plans and re-eval, couple phones hold amounts offline. Scope C phones never receive couple plan rows or the Scope B cash_order task.

### Minimum surface decision

| Layer | Brief 04 |
|---|---|
| Pure lib + pack | **Ship** |
| Migration fields | **Ship** |
| Escape seed Scope B plans + budget module | **Ship** |
| Scope B cash_order detail | **Ship** |
| Gate tests including isolation | **Ship** |
| Qt cash screen | **Defer** |
| Client recompute | **Defer** |

---

## API / Interface Changes

### Pure library exports (required)

| Export | Inputs | Output | Throws |
|---|---|---|---|
| `loadCashPack()` | none / override | pack | missing version/countries |
| `buildCashPlans(input)` | trip, days, pack, opts | plan drafts[] | never on empty days |
| `filterPlansForBankOrder(plans, scopeIds)` | plans, ids | filtered plans | never |
| `summarizeForCashOrder(plans, opts)` | plans + bank_order_scope_ids | `{ currencies[], detail, ... }` | never |
| `buildCashOrderPrompt(tripPlain, summary, opts)` | trip, summary, bank_order_scope_id required | prompts[] length 0–1 | missing bank_order_scope_id or trip id → [] |
| `reconcileCashPlans(plans, expenses, opts)` | + optional days map | `{ rows, unallocated }` | never |
| `portDaysByCountry(days)` | days | map | never |
| `normalizeCashCountry(str, knownKeys?)` | string | pack key or `""` | never |
| `allocateDenominations(amount, prefs)` | number, string[] | count map | never (0 amount → {}) |
| `ACTIVE_CASH_PACK_VERSION` | — | string | — |

### `buildTripPromptBundle` signature (locked)

**Today** (`entry_rules_lib.js`):

```js
function buildTripPromptBundle(tripPlain, days, partyTravelers, partyDocuments, pack)
```

**Brief 04 (locked pure signature — no DB):**

```js
/**
 * @param {object} tripPlain
 * @param {object[]} days
 * @param {object[]} partyTravelers
 * @param {object[]} partyDocuments
 * @param {object} pack  entry pack (unchanged)
 * @param {object} [cashOpts]
 * @param {object[]} [cashOpts.cashPlans]  already filtered to bank_order scopes OR raw + bank_order_scope_ids
 * @param {string[]} [cashOpts.bank_order_scope_ids]  required to filter if cashPlans not prefiltered
 * @param {string}   [cashOpts.bank_order_scope_id]   scope for cash_order prompt (Escape: Scope B)
 * @param {object}   [cashOpts.cashPack]  optional; not required if cashPlans already built
 */
function buildTripPromptBundle(
  tripPlain,
  days,
  partyTravelers,
  partyDocuments,
  pack,
  cashOpts
)
```

**Assembly (locked):**

```js
function buildTripPromptBundle(tripPlain, days, partyTravelers, partyDocuments, pack, cashOpts) {
  cashOpts = cashOpts || {}
  var relative = buildRelativeTripPrompts(tripPlain).filter(function (p) {
    var ck = String(p.concern_key || "")
    return ck.indexOf(":cash_order") === -1
  })
  var cashOrder = []
  // K15/K21: no trip-scope fallback. Missing bank_order_scope_id → zero cash_order prompts.
  if (cashOpts.bank_order_scope_id) {
    var plans = cashOpts.cashPlans || []
    var scopeIds = cashOpts.bank_order_scope_ids
    if (!scopeIds || !scopeIds.length) {
      scopeIds = [cashOpts.bank_order_scope_id]
    }
    plans = filterPlansForBankOrder(plans, scopeIds)
    var summary = summarizeForCashOrder(plans, cashOpts)
    cashOrder = buildCashOrderPrompt(tripPlain, summary, {
      bank_order_scope_id: cashOpts.bank_order_scope_id,
      trip_primary_scope_id: cashOpts.trip_primary_scope_id || asId(tripPlain.scope_id || tripPlain.scope),
    })
    // buildCashOrderPrompt: if bank_order_scope_id === trip_primary_scope_id,
    // detail MUST NOT include currency amounts (defense). Prefer never call that way for Escape.
  }
  var passport = buildPassportTripPrompts(tripPlain, partyDocuments)
  var entry = buildEntryPrompts(tripPlain, days, partyTravelers, partyDocuments, pack)
  return relative.concat(cashOrder).concat(passport).concat(entry)
}
```

**Prompt concat order (locked):**

```
relative (no cash_order) → cash_order (0 or 1) → passport → entry
```

Seed may still prepend absolute Escape payment/dining prompts **before** the bundle.

### Eval / seed load path (locked — I/O only outside pure)

**Single ordered algorithm: `resolveBankOrderScope(trip, cashPlans, opts)` (v1)**

```
inputs:
  trip              // has id, scope (trip primary / Scope A)
  cashPlans[]       // all cash_plans for this trip (any scope)
  opts.bank_order_scope_id?   // explicit override (seed always sets this for Escape)
  opts.escape_bank_order_scope_id?  // constant resolved for reservation 65851725 → Scope B id

algorithm:
  1. If opts.bank_order_scope_id is a non-empty id:
       id = that id
  2. Else if opts.escape_bank_order_scope_id is set AND trip is Escape (reservation 65851725
       or seed allowlist):
       id = opts.escape_bank_order_scope_id
  3. Else:
       ids = unique asId(plan.scope) among cashPlans for this trip
       if ids.length === 1:
         id = ids[0]
       else:
         // 0 plans or multi-scope residual — do NOT invent multi cash_order under one concern_key
         // do NOT fall back to trip.scope
         return { bank_order_scope_id: null, bank_order_scope_ids: [], reason: "ambiguous_or_empty" }

  4. return {
       bank_order_scope_id: id,
       bank_order_scope_ids: [id],
       trip_primary_scope_id: asId(trip.scope || trip.scope_id)
     }
```

**Callers must not invent other heuristics.** PR4 hard-requires Escape cash_plans only on Scope B so step 3 yields `[B]` when override is omitted. Seed **always** passes step 1 with Scope B id.

When `bank_order_scope_id` is null: `buildTripPromptBundle` emits **zero** cash_order prompts (relative already has none). Log once per trip in cron.

**Concern key (v1):** still `trip:{id}:cash_order` for the single bank-order scope. Multi-couple concern keys are out of Brief 04.

**PR4 must delete or migrate fixture Scope A Canada/Portugal cash_plans** off Escape production paths so only B remains for the reference trip used in gate integration.

**`reminders_eval_lib.js` (cron) — ordered steps:**

1. Load trip, days, party, documents, entry pack (existing).
2. Load `cash_plans` for trip id.
3. `resolved = resolveBankOrderScope(trip, cashPlans, opts)` with Escape constant when applicable.
4. If `resolved.bank_order_scope_id` null → bundle with empty cashOpts (no cash_order prompt).
5. Else pass `cashOpts = { cashPlans, bank_order_scope_ids: [id], bank_order_scope_id: id, trip_primary_scope_id }`.
6. `evaluate` + **upsert with K21 cutover** for cash_order notices.

**`tools/seed-escape-deadlines.mjs` (and/or combined cash seed):**

1. Upsert Scope B cash_plans via `buildCashPlans` + merge.
2. Enable `budget` on Scope B modules.
3. **Delete or cutover** any existing `trip:{id}:cash_order` on wrong scope (K21); seed may call the same upsert wrapper.
4. Call **same** `buildTripPromptBundle(..., { cashPlans, bank_order_scope_ids: [B], bank_order_scope_id: B, trip_primary_scope_id: A })`.
5. `evaluate` + upsert with K21 cutover.

**Single ops command (PR4/PR5):** one script (or one ordered entrypoint) that **always**: (a) upserts plans, (b) cutover/delete stale A cash_order, (c) re-eval. Do not run deadlines-only seed after cash without re-eval.

### Engine wire file list (PR3)

| File | Change |
|---|---|
| `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` | Remove cash_order from `buildRelativeTripPrompts`; keep 14+3 constants exportable if needed |
| `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` | Extend `buildTripPromptBundle` signature; no trip-scope cash_order fallback; call cash planner |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js` | Load cash_plans; `resolveBankOrderScope`; **K21 scope-mismatch delete-then-create** in upsert path for cash_order |
| `D:\projects\tripplanner\tools\seed-escape-deadlines.mjs` | Pass cashOpts; use same cutover; plans before eval |
| `D:\projects\tripplanner\tests\reminders\**` | Relative without cash_order; bundle order; **A→B cutover integration** |
| `D:\projects\tripplanner\tests\entry\**` | Bundle arity / order; seed ⊆ eval; missing cashOpts → no cash_order |
| `D:\projects\tripplanner\tests\cash\**` | Pure planner (PR1) |
| `D:\projects\tripplanner\tests\access\**` | Scope C cannot read B cash_order after cutover |

### Client (future)

- List `cash_plans` for visible scopes (B members see amounts).
- Show `lines`, `guidance`, `amount`, `denominations`.
- Edit lines → set `user_edited: true`.
- Log cash `expenses` on same scope.
- No new PocketBase routes in Brief 04.

---

## Data Model Changes

```mermaid
erDiagram
  trips ||--o{ cash_plans : has
  trips ||--o{ expenses : has
  days ||--o{ expenses : "optional day"
  scopes ||--o{ cash_plans : owns
  scopes ||--o{ tasks : "cash_order on B"
  cash_plans {
    relation trip
    relation scope
    string country
    string currency
    number amount
    number party_size
    json denominations
    json lines
    json reasons
    json guidance
    string pack_version
    string status
    bool user_edited
    number actual_amount
    text notes
  }
  expenses {
    relation trip
    relation day
    number amount
    string currency
    string payment_method
    string country
    relation payer
    string split_rule
    text note
  }
```

### Migration `007_cash_planner.js` (next number after 006)

**`cash_plans` — add:**

| Field | Type | Notes |
|---|---|---|
| `party_size` | number, optional | Default 2 in seed |
| `lines` | json, optional | Structured line items |
| `guidance` | json, optional | where / card_vs_cash / tipping / denom_note |
| `pack_version` | text max 32, optional | |
| `status` | select `draft` \| `active` \| `reconciled`, optional | |
| `user_edited` | bool, optional | K19; default false |
| `actual_amount` | number, optional | |
| `notes` | text max 400, optional | |

Existing fields stay: `trip`, `country`, `currency`, `amount`, `denominations`, `reasons`.

**`expenses` — add:**

| Field | Type | Notes |
|---|---|---|
| `payment_method` | select `cash` \| `card` \| `other`, optional | null = unknown → excluded from cash recon |
| `country` | text max 80, optional | Prefer explicit; else day.country |

**No change** to `tasks.source` (cash_order remains `source: "trip"`).  
**No new collections.** Collection count stays **30**.

**Down migration:** drop new fields.

**Access contract:** update `D:\projects\tripplanner\docs\access-control-contract.md` §5 Money notes for new fields. Templates stay T1 / T2.

**Denorm:** `scope` immutable after create. Seed sets Scope B on plans and on cash_order task via prompt `scope_id`.

### Seed / fixture updates

| File | Change |
|---|---|
| `reference-trip-data.js` | Keep `DAY_DEFS` stable |
| `reference-trip.js` | Scope B cash_plans for Escape countries; add `budget` to Scope B modules; remove conflicting Scope A Escape cash placeholders or isolate them off reservation path |
| Seed tools | **Plans before eval** in one entrypoint |
| `data/cash_defaults/...` | Pack |

---

## Alternatives Considered

### A1 — New `cash_plan_lines` collection

**Reject for v1:** extra collection/rules/sync; JSON lines on parent suffice.

### A2 — Occasion-first auto plan only

**Reject as sole approach:** occasion graph incomplete. Keep thin activity hook.

### A3 — Live FX API

**Reject:** money, network, offline.

### A4 — Scope A trip-wide cash plan only

**Reject for production carry plan:** couple privacy and party size.

### A5 — Seed-only rows, no pure library

**Reject as sole approach:** untestable; breaks pure-lib culture.

### A6 — Separate cash checklist / new task source

**Reject:** forks engine; cash_order exists.

### A7 — Scope A task with amount detail (shared bank order)

**Reject.** Tasks are T1 on Scope A → Clint/Dawnell read couple amounts. Contradicts K7 privacy.  
**Chosen instead (K15):** cash_order on Scope B with amounts; no Scope A amount detail.  
**Not chosen for v1:** dual tasks (bare A + detailed B) — extra noise; production party is Kelby+Jill only.

### A8 — Bare Scope A cash_order + amounts only on plan rows (no task detail)

**Reject as primary.** Works for privacy but loses “prompt with numbers” at fire time unless UI reads plans. K15 Scope B task detail is better for Escape deadline.

---

## Security & Privacy Considerations

| Threat / concern | Severity | Mitigation |
|---|---|---|
| Couple cash amounts visible to Scope C / Scope A members | **High** | Plans on Scope B; cash_order task `scope_id` = B; **never amounts on Scope A task detail**; isolation tests |
| Lock-screen leak of amounts | Medium | FCM remains `"Something needs your attention"` |
| Wrong-scope seed (plans or task on A) | High | Seed tests assert Scope B for Escape plans **and** cash_order task |
| Double-count multi-scope summary | Medium | K16 filter; pure test A+B Canada |
| Expense author spoof | Low | T2 `created_by` server-set |
| Pack presents as bank advice | Low | Disclaimer + estimate wording |
| Non-Kelby FCM on production | High (ops) | Unchanged: Kelby-only tokens on `:8091` |

---

## Observability

| Signal | Where |
|---|---|
| Gate | `tools\verify.ps1` PASS with cash + isolation counts |
| Tasks | `concern_key = trip:…:cash_order` **and** scope = B; inspect `detail` |
| Plans | filter by trip + scope B; `pack_version`, `user_edited` |
| Cron log | existing eval counts |

---

## Rollout Plan

1. PR stack; each leaves `D:\projects\tripplanner\tools\verify.ps1` green.
2. Deploy migration 007 + hooks (including **K21 cutover**) to SERVER-2019 **`:8091` only**.
3. **Production cutover (blocking):** ensure no amount detail is written while a Scope A `cash_order` still exists. Either:
   - rely on first eval after deploy to **delete A + create B** (K21 in hooks), **or**
   - ops deletes `concern_key ~ cash_order` rows for Escape trip first, then runs seed.
4. Run **single** Escape cash ops command: upsert Scope B plans + enable budget module + re-eval with cutover.
5. Assert: one cash_order on **B** with CAD/EUR/GBP detail; **zero** cash_order on A; Scope C cannot list B task.
6. FCM token discipline unchanged.
7. Kelby edits plans → `user_edited: true`.

**Rollback:** prior hooks; delete Scope B plans / cash_order task rows if needed; migration down drops fields. If rollback to Brief 02 relative cash_order, a new create will land on trip scope again (expected).

### Risk register

| Risk | Severity | Mitigation |
|---|---|---|
| **A row gains amount detail on update (scope stuck A)** | **Critical** | **K21 delete-then-create**; never amount detail on trip scope; cutover integration test |
| Implementer puts amounts on trip-scope task | High | K15 + pure refuse + isolation test |
| Double cash_order keys | High | Relative filter + single builder + unique concern_key |
| Multi-scope double-count / ambiguous resolve | High | K16 + resolveBankOrderScope single algorithm |
| Entry normalize reused for cash | High | K17 + pure test regime id ≠ pack key |
| Relative/bundle test breakage | Medium | Explicit updates in PR1/PR3 |
| Deadlines seed without cash seed | Medium | Single ops entrypoint plans→cutover→eval |
| Gate green / production wrong | High | Integration test starts from pre-seeded A row |
| Underestimate Spain cash | Medium | per_port_day + disembark; curator edit |
| Paid FX creep | High | Design forbids |

---

## Test Plan

### Pure — `D:\projects\tripplanner\tests\cash\cash_planner.test.js`

| Case | Expect |
|---|---|
| Escape `DAY_DEFS` port counts | CA 2, PT 2, UK territory 1, ES 5, US 0 |
| `embark` never counted | USA 0; no country gains embark |
| Party size multiplies `per_person*` | Math pinned |
| `summarizeForCashOrder` EUR rollup | PT+ES under EUR |
| Summary omits USD by default | |
| **Two Canada plans A+B; filter [B]** | CAD = B only |
| `buildCashOrderPrompt` detail ≤ 1000 | |
| Prompt `scope_id` = bank_order_scope_id | not trip A when B passed |
| Without bank_order_scope_id | **zero** cash_order prompts (not trip-scope bare) |
| bank_order_scope_id === trip primary | detail has **no** currency amounts |
| resolveBankOrderScope multi plan scopes | null id, no amounts |
| resolveBankOrderScope single plan scope | that id |
| Single concern_key shape | `trip:{id}:cash_order` |
| Fire math 14+3 vs start | |
| **Merge: user_edited true** | forcePack false keeps lines |
| **Merge: forcePack true** | rebuilds even if user_edited |
| **Merge: user_edited false** | pack rebuild |
| Empty days | `[]` plans |
| Unknown country | skip / empty; no throw |
| `normalizeCashCountry("Gibraltar")` | `UK territory` |
| `normalizeCashCountry` vs entry | does not return `gibraltar` regime id as pack key |
| `allocateDenominations(240, ["20","10","5"])` | counts sum to 240 |
| Reconcile cash + country | delta ok |
| Reconcile day-only country | resolves |
| Reconcile no country no day | unallocated |
| Reconcile wrong scope / card / null method | ignored |
| Activity missing cost uses `default_cash_operator` | |
| Activity missing cost and no default | line skipped |
| Pack/JS twin equality | gate fails on drift |

### Integration

| Case | Expect |
|---|---|
| Escape seed plans Scope B only for party path | |
| cash_order task scope = B; detail has CAD/EUR/GBP | |
| **Pre-seed Scope A cash_order bare → eval with B amounts** | **A row gone; B row has amounts (K21 cutover)** |
| **No amount-bearing detail on any task with trip primary scope** | |
| Scope C user cannot read cash_order task or Scope B plans | isolation |
| Scope A member who is not in B cannot read amounts | isolation |
| Relative builder has no cash_order | |
| Bundle without cashOpts | no cash_order in output |
| Bundle order relative → cash_order → passport → entry | |
| Seed plans before eval in one command | detail non-empty on B |
| expense payment_method cash OK after migration | |
| Migrations 7/7; collections 30 | |

### Access / gate

- Isolation suite extended for cash privacy.
- `verify.ps1` runs `tests/cash/**` + `sync-cash-defaults.mjs` (fail on drift), same pattern as entry pack.

---

## Open Questions

| # | Status | Locked answer |
|---|---|---|
| **Q1** Exact Escape `unit_amount` values | **Open (curator)** | Pack JSON is normative; ship reasonable pack in PR1; Kelby may edit on `:8091`. Non-normative ranges only. |
| **Q2** Port-day counting | **Resolved → K18** | `port` + `disembark` only; never `embark`. |
| **Q3** Home-currency total in task detail | **Resolved** | **Omit** from task detail (brevity + privacy surface). Optional later in UI via static rates. |
| **Q4** Unique DB index (trip, scope, country) | **Resolved** | App upsert only in Brief 04. |
| **Q5** Qt minimal list in Brief 04 | **Resolved** | None (K14). |
| **Q6** Privacy model for cash_order | **Resolved → K15** | Scope B task with amounts; never amounts on Scope A. |
| **Q7** Multi-scope summary | **Resolved → K16** | Filter by bank_order_scope_ids; Escape = B only. |
| **Q8** Existing A cash_order after Brief 02 | **Resolved → K21** | Delete-then-create on scope mismatch; ops + integration test. |
| **Q9** Missing cashOpts | **Resolved** | Emit zero cash_order prompts; no trip-scope fallback. |

No open architecture questions block transcription after this revision. Q1 is data fill, not design structure.

---

## PR Plan

Ordered, mergeable. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green.

### PR1 — Cash defaults pack + pure `cash_planner_lib` (no migration)

| | |
|---|---|
| **Title** | Add cash defaults pack and pure cash planner library |
| **Files** | `data/cash_defaults/packs/2026.08.1.json`, `data/cash_defaults/README.md`, `pb/pb_hooks/cash_defaults_pack.js`, `pb/pb_hooks/cash_planner_lib.js`, `tests/cash/cash_planner.test.js`, `tools/sync-cash-defaults.mjs`, **`tools/verify.ps1` (add cash tests + sync-cash-defaults gate, mirror entry pack)** |
| **Depends on** | None |
| **Description** | Implement build/summarize/filter/reconcile/normalize/allocate/merge/port-day/`buildCashOrderPrompt`. Pure tests for K15–K20 math and privacy-safe prompt scope. Migrations still 6/6. Pack is sole normative unit_amounts. |

### PR2 — Migration 007 cash planner fields

| | |
|---|---|
| **Title** | Migration 007 fields on cash_plans and expenses |
| **Files** | `pb/pb_migrations/007_cash_planner.js`, `docs/access-control-contract.md` |
| **Depends on** | Prefer after PR1 |
| **Description** | party_size, lines, guidance, pack_version, status, **user_edited**, actual_amount, notes; expenses payment_method + country. Gate migrations **7/7**. |

### PR3 — Engine wire: Scope B cash_order + bundle signature

| | |
|---|---|
| **Title** | Wire cash_order on bank-order scope; extend buildTripPromptBundle |
| **Files** | `reminders_lib.js`, `entry_rules_lib.js`, `reminders_eval_lib.js`, `tools/seed-escape-deadlines.mjs`, `tests/reminders/**`, `tests/entry/**`, `tests/access/**` (privacy) |
| **Depends on** | PR1, PR2 (soft: enrichment can use amount/currency/country without lines; lines still migrate in PR2) |
| **Description** | Remove cash_order from relative; bundle cashOpts; `resolveBankOrderScope`; **K21 upsert cutover** (delete A then create B); missing bank_order_scope_id → zero cash_order; **integration: pre-seed A → post-eval B with amounts**; assert no amount strings on trip-scope tasks; FCM unchanged. |

### PR4 — Escape seed + fixtures (plans before eval)

| | |
|---|---|
| **Title** | Seed Escape Scope B cash plans; single ops path plans→cutover→eval |
| **Files** | `tests/fixtures/reference-trip.js`, helpers, seed scripts, integration tests, optional `tools/seed-escape-cash.mjs` folded into one entrypoint |
| **Depends on** | PR1–PR3 |
| **Description** | Upsert CA/PT/UK territory/ES on Scope B; enable `budget` module on B; remove conflicting A plan placeholders; **one command** plans → K21 cutover → re-eval; assert detail on B + isolation. |

### PR5 — Build brief + HANDOFF + ops

| | |
|---|---|
| **Title** | Document Brief 04 cash planner work order and ops |
| **Files** | `docs/build-brief-04-cash-planner.md`, `docs/HANDOFF.md`, optional `tools/ops-brief04-cash.ps1` |
| **Depends on** | PR4 preferred |
| **Description** | Transcribe locked decisions incl. **K21 production cutover checklist**; pack-only normative amounts; privacy checklist; verify.ps1 expectation migrations 7/7. |

**Merge order:** PR1 → PR2 → PR3 → PR4 → PR5.

---

## References

| Doc / code | Why |
|---|---|
| `D:\projects\tripplanner\docs\product-spec.md` §3, §4, §6.3, §9.7, §10.10, §17.3 | Product; Escape currencies; GBP/EUR Gibraltar note |
| `D:\projects\tripplanner\docs\HANDOFF.md` | Build order |
| `D:\projects\tripplanner\docs\access-control-contract.md` §4–5 | T1/T2 |
| `D:\projects\tripplanner\docs\build-brief-03-entry-requirements.md` | Work-order style |
| `D:\projects\tripplanner\docs\design-brief-03-entry-requirements.md` | Predecessor design |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | cash_plans, expenses, days |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` | relative cash_order today |
| `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` | normalizeCountry regime ids; buildTripPromptBundle |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js` | Cron load path; upsertTask scope only on create (K21 hazard) |
| `D:\projects\tripplanner\pb\pb_migrations\006_unique_concern_key.js` | concern_key unique → A/B cannot both exist |
| `D:\projects\tripplanner\docs\access-control-contract.md` §6.2 | scope immutable after create |
| `D:\projects\tripplanner\tools\deliver-notices.mjs` | Fan-out by task.scope |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | DAY_DEFS |
| `D:\projects\tripplanner\tests\fixtures\reference-trip.js` | mixed cash_plans; Scope B modules |
| `D:\projects\tripplanner\docs\jill-review\mockups\screens.html` | UI sketch non-authoritative |
| `D:\projects\tripplanner\tools\verify.ps1` | Gate |

Architecture claims re-verified against the tree for review round 1 (2026-08-12).

---

## Revision Summary

**2026-08-12 review round 1:**

1. **K15 privacy:** cash_order on Scope B with amounts; never amounts on Scope A task detail.
2. **K16:** bank_order_scope_ids filter; Escape = B only; no multi-scope double-count.
3. **K17:** `normalizeCashCountry` separate from entry regime `normalizeCountry`.
4. **K18:** port + disembark only; never embark; Spain = 5 locked.
5. **K19:** single merge algorithm via `user_edited` + `forcePack`.
6. **K20:** `allocateDenominations` greedy; fixed example math.
7. Bundle signature + eval/seed load path locked; PR3 file list expanded.
8. Reconcile unallocated rules; Scope B `budget` module; Gibraltar EUR note; pack `default_cash_operator`; A7/A8 privacy alternatives; PR4 single plans→eval command; pack-only normative amounts.

**2026-08-12 review round 2:**

1. **K21 cutover:** if existing cash_order scope ≠ notice scope_id, **delete then create**; never amount detail on trip primary scope; production ops + A→B integration test (gate fresh-dir is not enough).
2. **`resolveBankOrderScope` single ordered algorithm** (explicit id → Escape constant → unique plan scope only if length===1 → else null / no prompt).
3. **Missing `bank_order_scope_id` → zero cash_order prompts** (removed trip-scope bare fallback).

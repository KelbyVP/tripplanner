# Build Brief 07 — Packing Recommender

**For:** the assistant writing the code  
**Status:** ready to build  
**Owner:** Kelby (`kelbyvp@gmail.com`)  
**Written:** 2026-08-13  
**Depends on:** Build Briefs **01–05 server** complete (gate green; Brief 05 timeline on production `:8091`). **Independent of UI Brief 06** (A01 visual core may land in parallel; packing does not require the client shell).  
**Design:** `D:\projects\tripplanner\docs\design-brief-07-packing-recommender.md` (authoritative for locked decisions **Brief 07 K1–K24**)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins** — it was revised through review and a code-alignment pass
(Brief 05 occasion keys, migration 003 pattern, K9 stages, K10 merge, empty-input edges).

**Exception — amendments A1–A8 (§4.1).** A code review on 2026-08-13 found gaps that the design
could not answer. Section **4.1** resolves each one. The same text is now in the design brief, so
the two documents agree. Where §4.1 speaks, §4.1 wins.

**Key Decision numbering:** Every **K*** below is a **Brief 07** decision. Cross-brief refs
always use the full form, e.g. **Brief 05 K4 (outfits off PARENT_OF)** vs **Brief 07 K4
(occasion binding)** vs **Brief 06 K\*** (UI only). Do not renumber. Do not call this slice
“Brief 06.”

**Offline (v1, locked):** offline = last synced **member-scoped** `items` + `packing_plans` +
Scope A timeline (Brief 05) + pack **tasks** on member scopes. Pure recompute on device is
**not** required. Pack at home pre-departure; at sea the list is a frozen checklist (+ optional
`items.state` updates later).

---

## 1. What you are building

A **deterministic packing recommender** for Escape: occasion graph + climate bands + wardrobe
library → durable plans with reasons, leave-outs, and gaps — **before** outfits.

```
occasions (Scope A) + climate twin + items (Scope B)
        ↓
pure packing_lib.recommendPacking  (stages A–J)
        ↓
mapOccasionKeysToIds → packing_plans (Scope B, one row per traveler)
        ↓
pack_suitcase task (Scope B) + optional packing_gaps task
```

```
data/packing_climate JSON  ↔  packing_climate_pack.js twin  ↔  verify fail-closed
items library (canonical attributes)  →  plans reference item ids
```

**New collection:** `packing_plans` (T1). Collection count **30 → 31**.  
**No outfit generation.** Engine must not create or update `outfits` rows (HANDOFF #3).  
**No private neckline fields** in plan JSON (K23).  
**No paid weather API.** Curated climate pack only (K5).

**Specification:** `D:\projects\tripplanner\docs\product-spec.md` §7.1–7.3, §7.8, §9.7, §17.3.  
**Access rules:** `D:\projects\tripplanner\docs\access-control-contract.md` (add `packing_plans`).  
**Design detail:** `D:\projects\tripplanner\docs\design-brief-07-packing-recommender.md` — full K9
algorithm, constants, facet table, pure API, test matrix, PR stack.

**Numbering:** Brief **06** = A01 UI (`design-brief-06-ui-appearance.md`). This slice = **07**.
**Never edit** UI Brief 06 design/build files for packing work. `docs/app-spec.md` may still say
“Brief 06 packing” — stale; HANDOFF is authority.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

Product-spec §17.3 ranks packing recommender as pre-departure priority **4**. Two climates
(~10 °C Canada → ~27 °C Med) in one suitcase. Brief 05 shipped the thick occasion graph
(17 days, ~75 occasions). Nothing yet turns that graph into a suitcase set.

Today:

- No `packing_lib.js`, no climate pack, no `packing_plans`, no `tests/packing/`.
- Fixture wardrobe is **two** Scope B items with **legacy** `{ color, formal }` attrs.
- Cosmetic task `"Pack formal night outfits"` on Scope B has **empty** `concern_key`.
- `items` / `outfits` schema already exist; outfits correctly **not** in `PARENT_OF`.

This slice must ship:

1. Pure `packing_lib.js` + climate twin + fail-closed verify step.
2. Migration **009** `packing_plans` (collections **31**).
3. Escape Kelby+Jill libraries (~22–32 owned items each) + **2** packing plans on **Scope B**.
4. Zero production gaps for Escape; every include line’s occasion ids resolve.
5. `trip:{id}:pack_suitcase` on Scope B (remediation **7**, buffer **3**).
6. Isolation: Clint cannot list B plans/items; Kelby lists **both** traveler plans.

---

## 3. State as of this brief — verified 2026-08-13

| Item | State |
|---|---|
| Gate (local) | `PASS migrations 8/8 collections 30/30 …` via `tools/verify.ps1` (coverage 99% line / 95% branch) |
| PocketBase production | SERVER-2019 `http://100.102.12.105:8091` (Tailscale only) |
| Briefs 01–05 server | Shipped **and** deployed (timeline 17 days / ~75 occasions Scope A) |
| Brief 06 UI | Separate workstream (`client\`); do not block or rewrite for packing |
| `items` / `outfits` | In `pb/pb_migrations/002_collections.js`; outfits not in `PARENT_OF` |
| Fixture wardrobe | `tests/fixtures/reference-trip.js` — legacy attrs; Scope C isolation rows |
| Cash merge precedent | `cash_planner_lib.mergePlan` — K10 mirrors preserve-all |
| Brief 05 occasion keys | Seed upsert `dayId\|kind\|start`; template map `date\|template_id` — **not** packing key |
| New-collection pattern | Migration **003** `new Collection` (not 007 field-adds) |
| Superuser credential | `Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json` (gitignored) |
| Design | `docs/design-brief-07-packing-recommender.md` review-approved + code-aligned; amendments **A1–A8** applied 2026-08-13 |
| `port_tags` field | **Does not exist** on `days` or `occasions`. Climate pack carries it (**A1**) |
| Plan grain index | **None.** `(trip, scope, traveler)` is an ops invariant, not a DB constraint |
| Packing code | **None yet** |

Build on the running gate and production. Leave the gate green when you stop.

---

## 4. Locked product rules (do not “improve”)

1. **New collection `packing_plans` (T1).** Count **30 → 31**. Do **not** store the plan only on
   `items.attributes` or only on `tasks.detail` (K1).
2. **Items = library; plans reference item ids** (K2). Optional `to_buy` only if ops sets
   `materialize_gaps` (pure default **false**). A `to_buy` item is **not** a packing candidate
   (**A6**).
3. **Plan grain = one row per `(trip, scope, traveler)`.** Escape: Kelby + Jill on **Scope B**.
   Couple T1 read of both plans is intentional (K3).
4. **Never put packing plans or garment lists on Scope A** (Clint/Dawnell leak).
5. **Occasion binding required.** Include lines need non-empty `covers_occasion_ids` after seed
   maps pure keys → PB ids. Bare-day packing rejected (K4).
6. **Packing key ≠ Brief 05 seed key.** Use only:

   ```
   occasionNaturalKey(occ, day) = date|kind|start|label
   ```

   Do **not** reuse `timeline.occasionDraftKey` (`dayId|kind|start`) or `date|template_id`.
7. **Weather = curated climate twin** (JSON + JS + `sync-packing-climate.mjs` + verify
   fail-closed). No live API. No new weather columns on `days` (K5–K6). Band schema is normative
   in **A2**; the band carries `precip_likely` and `port_tags`.
8. **Attributes** live in `items.attributes`. Seed upsert **replaces** attributes (no deep merge).
   Pure adapter accepts legacy `{ color, formal }` in tests only (K7).
9. **Formality 0–4.** Escape max demand **3** (`evening`). Map: casual/active → 1, smart casual → 2
   (default unknown), evening → 3. Never emit 0 or 4 from dress codes (K8).
10. **Algorithm = ordered stages A–J with design constants.** Toy golden ≤8 occasions / ≤15 items
    is pure acceptance; full Escape zero-gap is PR3/PR4 (K9). **Copy constants from design** —
    do not invent soft undefined scores.
11. **Merge = cash-identical** (K10): `forcePack` → rebuilt `user_edited=false`; else if
    `user_edited===true` → **preserve entire body**; else rebuild. No line-level partial merge.
12. **Gaps + leave_outs** on the plan (K11–K12). Production Escape target **zero gaps**.
13. **Awkward specifics** when occasions warrant: AC layer, rain shell, water shoes, closed hike
    shoes — missing → gaps (K13). The water-shoe rule reads `port_tags` from the climate band
    (**A1**), because no schema field holds it.
14. **Laundry** = `prefs.laundry` boolean only. Bag/airline hard limits **deferred**. NCL
    prohibited stub may warn fail-open in `stats.warnings` (K14).
15. **No outfit writes** (K15). Outfit consumer contract only (later briefs read plan lines).
16. **Pack task** `trip:{id}:pack_suitcase` on Scope B: remediation **7**, buffer **3**,
    `module=wardrobe`, `source=trip`, title `"Pack suitcase"`, `detail` ≤1000, no neckline data.
    **No A→B cutover** (new concern keys) (K16).
17. **Gap task** `trip:{id}:packing_gaps` only when `gap_count > 0` (K17).
18. **Pure lib:** no DB, network, clock, or filesystem. Climate via `require("./packing_climate_pack.js")`
    only (K19).
19. **Seed idempotent** by natural keys; single-threaded ops; no unique DB index required (K20).
20. **Qt packing UI out of scope** (K22). Minimum surface: pure + migration + seed + tasks + tests + ops.
21. **FCM stays generic** lock-screen text. No non-Kelby push_tokens.
22. **verify.ps1:** explicit test file list (no globs). Twin step fail-closed **before** tests.
    Coverage floors **99% line / 95% branch**.

---

## 4.1 Design amendments A1–A8 (added 2026-08-13 after code review)

These eight items close gaps the design left open. Each one is now also in
`docs/design-brief-07-packing-recommender.md`. Do not re-open them.

### A1 — `port_tags` come from the climate pack, not from `days`

`days` has only `date`, `kind`, `port_name`, `country`, `currency`, `ship_time_offset_min`
(`pb/pb_migrations/002_collections.js:183`). `occasions` has no tag field. No `port_tags` field
exists in the schema or in `DAY_DEFS`. The curator sets `port_tags` on the **climate band** for
each date. `resolveClimateForDay` returns the band; the facet rules read `band.port_tags`.
Do **not** add a column to `days` (K6 still holds).

### A2 — Climate band schema (normative)

Pack file (`data/packing_climate/packs/2026.08.1.json`):

| Key | Type | Notes |
|---|---|---|
| `pack_version` | string | `"2026.08.1"`; twin must match |
| `observed_on` | string | ISO date the curator wrote the bands |
| `disclaimer` | string | "Climate bands for packing estimates only. Not a forecast." |
| `default_band` | band | used when no date and no kind matches |
| `by_date` | map date → band | prefer all 17 Escape dates |
| `by_kind` | map day kind → band | fallback before `default_band` |

Band object:

| Key | Type | Notes |
|---|---|---|
| `t_low_c` | number | finite; required |
| `t_high_c` | number | finite; required; `>= t_low_c` |
| `precip_likely` | bool | drives the `shell` facet |
| `port_tags` | string[] | e.g. `["water"]`; drives `foot_water` and Stage G |

`loadClimatePack` throws when `pack_version` is missing, when a band lacks a finite `t_low_c` or
`t_high_c`, or when `t_high_c < t_low_c`. The sync tool hashes exactly these keys, in this order:
`pack_version`, `observed_on`, `disclaimer`, `default_band`, `by_date`, `by_kind`.

### A3 — One AFTER_WRITE check, named `assertPackingPlanRefsExist`

`catalog.AFTER_WRITE` maps a collection to **one** function name, and `runAfterWriteChecks`
resolves that single name (`pb/pb_hooks/catalog.js:27`, `pb/pb_hooks/scope_lib.js:359`). The design
named two checks; the catalog cannot hold two. Write **one** function that asserts the `trip`
relation resolves and the `traveler` relation resolves. Register it in `catalog.js` **and** in
`AFTER_WRITE_IMPL` (`pb/pb_hooks/scope_lib.js:336`) — a name in one and not the other throws at
bootstrap.

### A4 — Write the toy expectation before the engine

The design said the golden may be "frozen after one reference run". That records the output of the
code under test, which `CLAUDE.md` §1 forbids. Do this instead:

1. Hand-write the toy fixture and the expected include names, leave-out count, and gap count.
2. Run the test. See it fail.
3. Write the stages until it passes.
4. Only then add the header line: `golden hand-derived 2026-08-13, engine 2026.08.1`.

If a hand-derived expectation turns out wrong, fix the expectation in the same commit and say why
in the commit message. Never paste engine output into the test and call it a golden.

### A5 — Stage B tie-break

The mode of `color_family` is undefined on a tie. Locked: on a tie, take the tied value that sorts
first alphabetically. If no candidate item has a `color_family`, use `"navy"`. Determinism and the
frozen golden both depend on this.

### A6 — `to_buy` items are **not** packing candidates

Stage 0 accepts `state` in `{ "owned", "packed", "worn" }` only. The design listed `to_buy` as well.
That is wrong: K11 lets ops materialize a gap as a `to_buy` item, and a candidate `to_buy` item
would close on the next run the very gap that created it. A gap stays a gap until the traveler owns
the item. `worn` still counts as owned (design stage 0 note holds).

### A7 — Merge fallbacks and defaults

In the `user_edited === true` branch of `mergePackingPlan`, read the version fields with a fallback,
the way cash does for `country` and `currency` (`pb/pb_hooks/cash_planner_lib.js:151`):

```js
engine_version: existing.engine_version || built.engine_version,
climate_pack_version: existing.climate_pack_version || built.climate_pack_version,
```

A row stored before a field existed must not merge to `undefined`. Plan `status` defaults to
`"draft"` on every build.

### A8 — Both inputs empty

When `items` and `occasions` are both empty, the empty-occasions short-circuit wins: empty `lines`,
empty `leave_out` (there is no library), empty `gaps`. `stats.warnings` contains **both**
`"empty_library"` and `"empty_occasions"`. No throw.

---

## 5. The model (short)

```
packing_plans (T1, Scope B):
  trip, traveler, status, user_edited,
  engine_version, climate_pack_version, prefs,
  lines[], leave_out[], gaps[], stats, notes

line: item_id, name, category, decision=include, reason, covers_occasion_ids[], roles[]
```

**Not in PARENT_OF.** Client/seed supplies `scope`. AFTER_WRITE: one check,
`assertPackingPlanRefsExist` — trip exists and traveler exists (mirror the outfits existence
check — no JSON FK walk). See **A3**.

### Pure library (`packing_lib.js`) — required exports

| Export | Role |
|---|---|
| `ACTIVE_PACKING_ENGINE_VERSION` | `"2026.08.1"` (bump when algorithm changes) |
| `ACTIVE_CLIMATE_PACK_VERSION` | from twin |
| `loadClimatePack` / `resolveClimateForDay` | twin only; every DAY_DEFS date resolves |
| `FORMALITY_MAP` / `formalityOfDressCode` / `formalityOfItem` | K8 + adapter |
| `normalizeItemAttributes` / `validateItemAttributes` / `CATEGORY_DEFAULTS` | K7 |
| `occasionNaturalKey` | `date\|kind\|start\|label` |
| `recommendPacking` | stages A–J → plan drafts |
| `validatePlanDraft` / `assertNoPrivateLeak` | empty covers fail; neckline throws |
| `mapOccasionKeysToIds` | pure keys → PB ids; fail closed on unknown |
| `mergePackingPlan` | K10 cash-identical |
| `summarizeForPackTask` / `buildPackSuitcasePrompt` / `buildPackingGapsPrompt` | Scope B only |

Full stage order, facet table, score constants, empty-input edges: **design § Coverage algorithm**.
Do not re-derive constants in this brief — open the design.

### Empty-input edges (locked)

| Input | Behavior |
|---|---|
| Empty items for traveler | no throw; formality gaps; `stats.warnings` includes `empty_library` |
| Empty occasions | skip B–G; **empty lines** (no underwear/sleep staples); leave_out all library; no `"trip:all"`; `stats.warnings` includes `empty_occasions` |
| Both empty | empty-occasions path wins: empty lines, empty leave_out, empty gaps; `stats.warnings` includes **both** warnings (**A8**) |

### Formality map (K8)

| dress_code (lower) | value |
|---|---|
| `casual`, `active / sportswear`, `active`, `sportswear` | 1 |
| `smart casual` / unknown | 2 |
| `evening` | 3 |

### Climate pack layout

```
D:\projects\tripplanner\data\packing_climate\packs\2026.08.1.json   # authority
D:\projects\tripplanner\data\packing_climate\README.md
D:\projects\tripplanner\pb\pb_hooks\packing_climate_pack.js          # twin
D:\projects\tripplanner\tools\sync-packing-climate.mjs               # compare / --write
```

Disclaimer in pack: “Climate bands for packing estimates only. Not a forecast.”  
Prefer all **17** Escape dates under `by_date` (or `by_kind` + `default_band` with tests that
resolve every `DAY_DEFS` row without throw).

Band and pack fields are normative in **A2**. `port_tags` live on the band (**A1**); the schema has
no `port_tags` column and Brief 07 does not add one. Example entry:

```json
"by_date": {
  "2026-09-28": { "t_low_c": 8, "t_high_c": 15, "precip_likely": true, "port_tags": [] },
  "2026-10-10": { "t_low_c": 19, "t_high_c": 27, "precip_likely": false, "port_tags": ["water"] }
}
```

### Schema — migration `009_packing_plans.js`

**Pattern:** migration **003** (`new Collection` + inline T1 rules), **not** 007 field-adds.

**Number 009 belongs to packing.** `design-brief-08-artwork.md` also claims `009` and "collections
31". Brief 07 is first in the queue and holds 009 / 31. Artwork takes **010** and 32.

| Field | Type | Notes |
|---|---|---|
| `scope` | relation scopes | required; `denorm.pb.js` makes it immutable after create |
| `created_by` | relation users | server-set on user requests; the **seed must supply it** (a superuser write is refused without it — `pb/pb_hooks/denorm.pb.js:33`) |
| `trip` | relation trips | required |
| `traveler` | relation travelers | required |
| `status` | select `draft \| active \| packed \| archived` | engine writes `"draft"` (**A7**) |
| `user_edited` | bool | K10 |
| `engine_version` | text max 32 | |
| `climate_pack_version` | text max 32 | |
| `prefs` | json | |
| `lines` | json | |
| `leave_out` | json | |
| `gaps` | json | |
| `stats` | json | |
| `notes` | text max 400 | |

Down migration: delete collection `packing_plans`.  
Gate after PR2: migrations **9/9**, collections **31/31**. Read the migration count honestly:
`tools/verify.ps1:56` counts **files** in `pb\pb_migrations\`, so `9/9` proves the file is there,
not that it applied. The proof that 009 applied is that PocketBase starts and the audit counts 31
collections.

**No unique index on `(trip, scope, traveler)`** (K20). Nothing in the database stops a second
plan row for the same traveler. The ops script must therefore read the existing plans first and
refuse when it finds more than one row for a natural key (see Step 4).

### Item library contract (Escape seed)

Canonical `attributes` keys: `color_family`, `formality`, `layer`, `warmth`, `waterproof`,
`wet_ok`, `shoe_type`, `roles`, optional `weight_g`.  
Natural key items: `(scope, traveler, name)`.  
Seed size ~22–32 owned items per traveler; include underwear/sleep for Stage F staples.

### Tasks (K16 / K17)

```
concern_key: trip:{id}:pack_suitcase
scope: Scope B
module: wardrobe
source: trip
remediation_days: 7
buffer_days: 3
deadline: trip.start
title: Pack suitcase
detail: line counts + gap count + versions (≤1000 chars; tasks.detail from migration 005)
```

Fixture task `"Pack formal night outfits"`: leave cosmetic **or** delete in PR3; document
“not engine-managed.” Do not reuse its empty concern_key for production.

### Seed natural keys

| Entity | Key |
|---|---|
| packing_plans | `(trip, scope, traveler)` — no DB index; ops enforces it |
| items | `(scope, traveler, name)` — no DB index; ops enforces it |
| pack tasks | `concern_key` — **partial** unique index, `WHERE concern_key != ''` (`pb/pb_migrations/006_unique_concern_key.js:70`). Empty keys may repeat, which is why the cosmetic fixture task is legal. |

---

## 6. The work (PR stack)

Ordered for **code**. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green
(twin + coverage floors + explicit packing tests).

### Step 1a — Climate twin + formality helpers (PR1a)

| | |
|---|---|
| **Title** | Add packing climate pack twin and formality helpers |
| **Files** | `data/packing_climate/packs/2026.08.1.json`  
| | `data/packing_climate/README.md`  
| | `pb/pb_hooks/packing_climate_pack.js`  
| | `tools/sync-packing-climate.mjs`  
| | `pb/pb_hooks/packing_lib.js` (helpers only: loadClimatePack, formality*, normalize/validate attributes, CATEGORY_DEFAULTS, resolveClimateForDay, occasionNaturalKey)  
| | `tests/packing/climate.test.js`  
| | `tests/packing/formality.test.js`  
| | **`tools/verify.ps1`** (twin step after cash; append packing test paths) |
| **Depends on** | None |
| **Migrations** | Still **8/8** |

Mirror `tools/sync-cash-defaults.mjs` hash selection (version + content fields). Fail closed on drift.

**verify.ps1 (non-negotiable):**

1. After cash twin check, run `node tools/sync-packing-climate.mjs` fail-closed.  
2. Append packing test paths to the **explicit** `node --test` ArgumentList (no globs).
   **Every later PR that adds a test file appends it in the same PR.** A test file that the gate
   never runs is worse than no test — it reads as coverage and provides none.  
3. Add a **per-file** coverage assertion for `pb/pb_hooks/packing_lib.js`. Today the gate reads the
   aggregate `all files` row and names per-file offenders only after that row fails
   (`tools/verify.ps1:216`). `packing_lib.js` will be the largest branch-dense file in the repo, so
   it can sit under the floor behind well-covered neighbours. Parse its own row and fail on
   line < `$MinLineCoverage` or branch < `$MinBranchCoverage`.  
4. Synopsis may note Brief 07 packing; do not claim UI Brief 06 is part of this gate.

**Minimum pure tests:**

- `resolveClimateForDay` for **every** Escape `DAY_DEFS` date — no throw; finite t_low/t_high  
- Twin version matches JSON  
- `formalityOfDressCode` map + unknown → 2. Production never reaches the unknown branch:
  `pb/pb_hooks/timeline_lib.js` emits only `casual`, `active / sportswear`, `smart casual`, and
  `evening`, and all four are mapped. Write a synthetic case, or the branch floor drops.  
- `loadClimatePack` throws: missing `pack_version`; band with a non-finite `t_low_c`;
  band with `t_high_c < t_low_c` (**A2**)  
- Legacy `{ formal: true }` → formality 3 via adapter  
- `validateItemAttributes` legacy-only → warnings; missing category → not ok  
- `occasionNaturalKey` stable for fixed occ+day  

### Step 1b — recommendPacking + toy golden (PR1b)

| | |
|---|---|
| **Title** | Implement deterministic packing recommend with toy golden |
| **Files** | `pb/pb_hooks/packing_lib.js` (stages A–J, F3/F4 staples, constants, validatePlanDraft, assertNoPrivateLeak, mapOccasionKeysToIds)  
| | `tests/packing/recommend_toy.test.js`  
| | `tests/packing/toy_fixture.js` |
| **Depends on** | PR1a |

**Locked:**

- Stages A–J and constants from design (copy, do not invent).  
- Stage 0 candidates: `state` in `{ owned, packed, worn }`. **Exclude `to_buy`** (**A6**).  
- Stage B tie-break: alphabetical, then `"navy"` (**A5**).  
- Facet inputs read `band.precip_likely` and `band.port_tags` from the climate pack (**A1**, **A2**).  
- Toy ≤8 occasions / ≤15 items; library includes **≥1 underwear and ≥1 sleep**.  
- Golden **hand-written first**, seen to fail, then made to pass (**A4**). Header:
  `golden hand-derived 2026-08-13, engine 2026.08.1`.  
- Determinism: two runs deep-equal.  
- Cases: complete → gaps 0; gappy → gaps ≥1; empty items; empty occasions (empty lines, no
  staples); **both empty** (**A8**); a `to_buy` item does not close a gap (**A6**); Stage D
  re-scan; laundry spare counts; private leak throws.  
- Full Escape zero-gap **not** required here.

Staple cost, accepted: F3/F4 attach every trip occasion id to each underwear and sleep line. On
Escape that is up to 12 lines with ~75 ids each, about 900 ids in one plan row. This is the price
of the "no synthetic `trip:all` key" rule. Do not change it; do keep the id arrays unique.

### Step 1c — merge + pack prompts (PR1c)

| | |
|---|---|
| **Title** | Packing plan merge (cash-identical) and pack task prompts |
| **Files** | `packing_lib.js` (`mergePackingPlan`, `summarize*`, `build*Prompt`)  
| | `tests/packing/merge.test.js`  
| | `tests/packing/prompts.test.js`  
| | `tests/packing/validate.test.js` |
| **Depends on** | PR1b |

- merge: forcePack / user_edited preserve-all / fresh  
- merge: version fields fall back to the built plan when the stored row lacks them (**A7**);
  test a stored `user_edited` row with no `engine_version`  
- prompts: require `pack_scope_id`; **no** trip Scope A fallback  
- detail length ≤1000; packing_gaps omit when gap_count 0  
- validate empty covers → not ok  

*PR1a–1c may squash to one PR only if all three land green together; default is three reviewable PRs.*

### Step 2 — Migration 009 + access + isolation (PR2)

| | |
|---|---|
| **Title** | Add packing_plans collection (T1) and access coverage |
| **Files** | `pb/pb_migrations/009_packing_plans.js`  
| | `docs/access-control-contract.md`  
| | `pb/pb_hooks/catalog.js` / `scope_lib.js` (one check, `assertPackingPlanRefsExist` — **A3**)  
| | `tests/access/isolation.test.js` |
| **Depends on** | Prefer after PR1c |
| **Gate** | migrations **9/9**, collections **31/31** |

- T1 rules: AUTH + scope members/editors (same strings as 002 / 003).  
- Not in PARENT_OF.  
- Register the AFTER_WRITE name in **both** `catalog.js` and `AFTER_WRITE_IMPL` in
  `scope_lib.js`. A name in one and not the other throws at bootstrap
  (`pb/pb_hooks/scope_lib.js:343`).  
- Isolation: Clint cannot list/getOne Scope B plans; Kelby lists both traveler plans.  

### Step 3 — Escape wardrobe seed + fixture plans (PR3)

| | |
|---|---|
| **Title** | Seed Escape Kelby/Jill libraries and packing plans |
| **Files** | `tests/fixtures/reference-trip-data.js` (ITEM_DEFS canonical attrs)  
| | `tests/fixtures/reference-trip.js`  
| | `tests/packing/integration.test.js` (named file, not "or fixture-driven")  
| | **`tools/verify.ps1`** (append the new test path)  
| **Depends on** | PR1a–c, PR2 |

- Replace legacy `{ color, formal }` Scope B items with full canonical attributes (keep a pure
  unit fixture for legacy adapter).  
- ~22–32 owned items per traveler including underwear/sleep, jackets, rain shell, water/closed
  shoes, swim, evening anchors.  
- recommend → mapOccasionKeysToIds → insert **2** plans Scope B.  
- Assert every include `covers_occasion_ids` resolves to Escape trip occasions.  
- Target **zero gaps**. If the engine demands an item the seed lacks, **add the seed item**. Never
  weaken a facet rule, a constant, or the engine to reach zero. A gap that cannot be closed with a
  plausible garment is a design question for Kelby, not a code change.  
- Seam tests, all three kinds, in `tests/packing/integration.test.js`: expected (fresh seed writes
  2 plans), edge (re-seed is a no-op; a `user_edited` plan survives without `--force-pack`), error
  (an occasion key missing from `keyToIdMap` fails the seed closed).  
- Cosmetic pack task documented or removed.  

### Step 4 — Production seed + pack tasks + ops (PR4)

| | |
|---|---|
| **Title** | Production Escape packing upsert and pack-by tasks |
| **Files** | `tools/seed-escape-packing.mjs`  
| | helpers as needed (`seed-escape-helpers.mjs`, `pb-upsert.mjs`)  
| | `tools/ops-brief07-packing.ps1` |
| **Depends on** | PR1–PR3 |

- Idempotent single-threaded upsert on `:8091`.  
- **Read before write.** No unique index protects the plan grain. Load the plans for the trip and
  scope first. On exactly one match, update it. On zero, create. On two or more, **stop and report
  the ids** — do not guess which row is real.  
- Set `created_by` on every create. A superuser write with no `created_by` is refused
  (`pb/pb_hooks/denorm.pb.js:33`); `tools/seed-escape-cash.mjs:99` shows the pattern.  
- Respect `user_edited` (no force unless ops flag).  
- Upsert `pack_suitcase`; upsert `packing_gaps` only if needed.  
- **No** outfit writes. **No** A→B task cutover.  
- Log created / updated / skipped.  

### Step 5 — Docs polish (PR5)

| | |
|---|---|
| **Title** | Brief 07 work order polish; HANDOFF; README |
| **Files** | This brief (already present); refresh after PR4 ops truth  
| | `docs/HANDOFF.md`  
| | `README.md`  
| | optional one-line fix of stale packing brief number in `docs/app-spec.md` |
| **Depends on** | Draft done; final ops note after PR4 |

**Never modify** `design-brief-06-ui-appearance.md` or `build-brief-06-ui-appearance.md`.

#### Ops checklist — SERVER-2019 `:8091` (after PR4)

1. Deploy migration 009 + packing hooks (twin under `pb_hooks`).  
2. Restart via `Z:\Dad\Coding\TripPlanner\tools\register-and-start.ps1 -Restart`.  
3. Confirm Health Tracker **8090** still healthy.  
4. Confirm `node tools/sync-packing-climate.mjs` clean on deploy host checkout.  
5. Run **one** seed: `ops-brief07-packing.ps1`.  
6. Assert: **2** packing_plans Scope B; lines non-empty; covers ids resolve.  
7. Assert: `pack_suitcase` on Scope B; Clint cannot list B plans.  
8. Assert: no outfit churn; Brief 04 cash_order still Scope B.  
9. Keep non-Kelby `push_tokens` off.  
10. Local gate green with packing tests + twin + coverage floors.

---

## 7. Definition of done

`D:\projects\tripplanner\tools\verify.ps1` covers this slice and still prints **one**
PASS/FAIL line.

**Done means:**

- Gate green: migrations **9/9**, collections **31/31** ruled, packing pure + isolation pass  
- Climate twin fail-closed in verify; packing tests **explicit** in ArgumentList  
- Coverage floors still **99% line / 95% branch**, aggregate **and** on the
  `pb/pb_hooks/packing_lib.js` row alone  
- Seed seam covered: fresh seed, re-seed no-op, `user_edited` preserved, unknown occasion key fails
  closed  
- Every pure export: expected + edge + error/boundary coverage across packing tests  
- Toy golden frozen; Escape fixture/production: zero gaps; 2 Scope B plans  
- Include lines’ occasion ids resolve; no `"trip:all"` cover keys  
- Merge preserve-all for `user_edited`; forcePack rebuilds  
- pack_suitcase on B; no amount/garment data on Scope A  
- No outfit writes; no neckline fields in plans  
- Production seed idempotent; ops checklist executed or deferred with reason  
- No paid APIs; no scrapers; no temp cruft; no edits to UI Brief 06 docs  

**Edge / required tests:** design Test Plan — do not skip empty library, empty occasions,
legacy adapter, Stage D re-scan, private leak, climate resolve for all DAY_DEFS, or isolation.

---

## 8. Not in this slice

- Full Qt/QML packing UI (Brief 06 is visual shell only; packing screens later)  
- Visual try-on / dad2023 generation  
- Private neckline module implementation  
- Full attribute quota night-by-night assignment  
- Outfit scoring / regenerate-around-lock loops  
- NCL prohibited-item catalog scrape  
- Live weather / flight SKU weight enforcement  
- Photo inventory at pack / disembark  
- Clint/Dawnell production wardrobe graphs  
- On-device pure recompute requirement  
- Changing FCM privacy or cash_order Scope B rules  
- Rewriting UI Brief 06 design/build docs  

---

## 9. Ask Kelby before you

- Put packing plans or garment lists on Scope A  
- Call paid weather or clothing APIs  
- Generate outfit rows “for convenience”  
- Implement neckline / private module rules in packing  
- Invent partial merge when `user_edited` (must preserve entire plan)  
- Prune user items on re-seed by default  
- Overwrite Brief 06 UI design/build docs  
- Redesign grain when real closet data arrives (map into attributes instead)  
- Drop coverage floors or switch verify to globs  

---

## 10. Working alongside others

1. Run `git status` and `D:\projects\tripplanner\tools\verify.ps1`. Do not build on red.  
2. Prefer PR order: **1a → 1b → 1c → 2 → 3 → 4**; docs PR5 anytime after this brief.  
3. UI Brief 06 may land in parallel under `client\` — do not block packing pure work on UI.  
4. Commit in small, described steps. Full paths in notes.  
5. If gate is red when you arrive, fix it before adding Brief 07 work.  

The gate is the contract between whoever is working. Leave it green.

---

## 11. Quick path map

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-07-packing-recommender.md` | Locked design Brief 07 K1–K24 |
| `D:\projects\tripplanner\docs\build-brief-07-packing-recommender.md` | This work order |
| `D:\projects\tripplanner\docs\product-spec.md` | §7 packing; §17.3 priority 4 |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1 wardrobe; add packing_plans |
| `D:\projects\tripplanner\docs\HANDOFF.md` | Brief 07 packing; UI = 06 |
| `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` | UI Brief 06 — **do not overwrite** |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | items/outfits schema |
| `D:\projects\tripplanner\pb\pb_migrations\003_reminders.js` | New-collection pattern |
| `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js` | mergePlan reference |
| `D:\projects\tripplanner\pb\pb_hooks\cash_defaults_pack.js` + `tools/sync-cash-defaults.mjs` | Twin pattern |
| `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js` | Occasions / parseShipTime (not packing key) |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | PARENT_OF / AFTER_WRITE (one check name per collection) |
| `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` | Scope immutability; `created_by` rule for superuser writes |
| `D:\projects\tripplanner\pb\pb_migrations\006_unique_concern_key.js` | Partial unique index on `concern_key` |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | DAY_DEFS; ITEM_DEFS (PR3) |
| `D:\projects\tripplanner\tools\verify.ps1` | Explicit tests; twins; coverage |
| `Z:\Dad\Coding\TripPlanner\pb\` | Production instance root |

---

## 12. Outfit consumer contract (forward only — do not implement)

Later briefs may assume:

- Packing plans exist per `(trip, scope, traveler)` with include lines and reasons.  
- Each include line lists occasion ids the item covers.  
- Shared itinerary stays Scope A; wardrobe/plans stay private (Scope B for Escape couple).  
- Outfit generation may assign items from packed lines to occasions — packing does not create those rows.

---

*End of Build Brief 07.*

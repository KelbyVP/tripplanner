# Design: Brief 07 — Packing Recommender (product-spec §7.2)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 07 (packing recommender) |
| **Project** | TripPlanner — Android (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-12 |
| **Revised** | 2026-08-13 (code alignment pass — Brief 05 key vs packing key; migration 003 pattern) |
| **Status** | Draft (review-approved; code-aligned) |
| **Depends on** | Briefs **01–05 server** code complete and on production `:8091`. Gate green: `PASS migrations 8/8 collections 30/30 …`. **Independent of UI Brief 06** code (A01 visual core may land in parallel; packing does not require client shell). |
| **Reference trip** | Norwegian Escape, 2026-09-26 → 2026-10-12, reservation `65851725` |
| **Gate today** | migrations **8/8**, collections **30/30**, via `D:\projects\tripplanner\tools\verify.ps1` (coverage floors **99% line / 95% branch**) |
| **Production** | SERVER-2019 `:8091` (Tailscale `http://100.102.12.105:8091`) — Brief 05 timeline live (17 days, ~75 occasions Scope A) |
| **Numbering** | **Brief 06** = A01 visual core (`docs/design-brief-06-ui-appearance.md`, `docs/build-brief-06-ui-appearance.md`). **Brief 06b** = A01 remainder. **This slice = Brief 07** packing. HANDOFF is authority over stale “Brief 06 packing” notes in product-spec §12 / Brief 05 forward text. |

This document locks pure packing engine shape, packing-plan storage, scope ownership, Escape wardrobe seed attributes, weather stance, gap detection, task integration, outfit contract, offline contract, migration/hooks/tests/ops, and PR stack. It is detailed enough that `docs/build-brief-07-packing-recommender.md` can be written largely by transcription.

**Amendments A1–A8 (2026-08-13, after a code review):** eight gaps are now closed. They are written
into the sections below and listed in full in `docs/build-brief-07-packing-recommender.md` §4.1:
A1 `port_tags` live on the climate band, A2 normative band schema, A3 one AFTER_WRITE check,
A4 hand-written toy golden, A5 Stage B tie-break, A6 `to_buy` is not a candidate, A7 merge
fallbacks and `status` default, A8 both inputs empty.

**Key Decision numbering:** All **K1–K24** in this document are **Brief 07** decisions. Cross-brief refs always use the full form, e.g. **Brief 05 K4 (outfits off PARENT_OF)** vs **Brief 07 K4 (occasion binding)** vs **Brief 06 K\*** (UI only). Build brief must keep that prefix.

**Offline (v1, locked):** offline = last synced **member-scoped** `items` + `packing_plans` + Scope A timeline rows the device may already hold (Brief 05) + pack-related **tasks** on member scopes. Pure recompute on device is **not** required for Escape packing readiness. Pack at home pre-departure; at sea the list is a frozen checklist + optional `state` updates (`packed` → `worn` later).

---

## Overview

Briefs 01–05 shipped access control, reminders/FCM, entry requirements, cash planner, and the Escape trip/day/occasion graph. Product-spec §17.3 ranks **packing recommender (§7.2)** as pre-departure priority 4. **Project numbering (HANDOFF, locked 2026-08-12):** packing is **Brief 07**, after **Brief 06** A01 visual core. Two climates (~10 °C Canada → ~27 °C Med) in one suitcase, driven by a thick occasion graph (dress codes, exposure, activity levels), not by “one outfit per day.”

HANDOFF correction #3 is explicit: **packing comes before outfits**. The hard problem is what goes in the suitcase. Outfits per occasion, visual try-on, private neckline module, and quota assignment loops are later.

**Default stance (locked):** pure packing library + **one new** T1 collection `packing_plans` (plan header + structured JSON lines) + Escape **item library seed** for Kelby and Jill on **Scope B** + curated **climate pack** with **JSON + JS twin + verify fail-closed sync** (entry/cash pattern) + pack-by **task** on Scope B + pure tests under `tests/packing/`. **Do not** write outfit generation. **Do not** implement private neckline rules. **Do not** scrape NCL catalogs. Collection count moves **30 → 31** with explicit justification (K1).

---

## Background & Motivation

### Current state (Briefs 01–05 server; Brief 06 UI separate)

| Piece | Path / behavior |
|---|---|
| Schema `items` | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — T1; fields: `traveler`, `category`, `name`, `attributes` (json), `state` ∈ `owned \| to_buy \| packed \| worn` + `scope`, `created_by` |
| Schema `outfits` | Same migration — T1; `occasion`, `traveler`, `items` (multi-rel), `score`; **not** in `PARENT_OF` after Brief 05 K4 |
| Timeline inputs | 17 Escape days + ~75 Scope A occasions with `label`, `kind`, `dress_code`, `exposure`, `activity_level`, zero-padded `start`/`end` (`timeline_lib.js`, migration 008) |
| Fixture wardrobe | `tests/fixtures/reference-trip.js` — **two** Scope B items with **legacy attrs** `{ color, formal }` (not yet `color_family`/`formality`); thin Scope C isolation items; Clint/Dawnell Scope C rows for isolation only |
| Fixture outfits | Scope B outfits → Scope A occasions (cross-scope pointer OK; outfits not in `PARENT_OF`) |
| Tasks | Fixture task `"Pack formal night outfits"` on Scope B, module `wardrobe` — **empty `concern_key`** (cosmetic); not engine-managed. Engine tasks use `tasks.detail` (migration **005**, max 1000) + `concern_key` / `remediation_days` / `buffer_days` / `source` from 003–005 |
| Pure + pack twins | `entry_rules_lib.js` + `entry_rules_pack.js`; `cash_planner_lib.js` + `cash_defaults_pack.js`; `timeline_lib.js`; `tools/sync-entry-pack.mjs` / `tools/sync-cash-defaults.mjs` fail-closed in `verify.ps1` before tests |
| Cash merge precedent | `cash_planner_lib.mergePlan`: `forcePack` rebuild; `user_edited===true` → preserve body; else rebuild — **K10 mirrors this** |
| Brief 05 occasion keys | Production seed upsert: `timeline.occasionDraftKey(dayId, {kind,start})` = `dayId\|kind\|start`. Seed template map: `date\|template_id` (**not** persisted on occasion rows). **Packing uses a different pure key** (see K4) built only from fields that exist on stored day+occasion rows |
| New-collection precedent | Migration **003** adds collections via `new Collection({…})` + inline RULES (e.g. `push_tokens`). Migration **007** only *extends* existing `cash_plans`. **009 must follow 003 style**, not 007 |
| Catalog denorm | `catalog.js` PARENT_OF: no outfits; AFTER_WRITE outfits = existence-only. Any new scoped collection with `scope` is auto-discovered by `denorm.pb.js` membership stamping |
| Access | `docs/access-control-contract.md` — items/outfits T1; wardrobe private |
| Gate | `tools/verify.ps1` — explicit test paths; coverage **99% line / 95% branch** |
| Numbering | HANDOFF + `build-brief-06-ui-appearance.md`: Brief 06 = UI A01; **Brief 07 = packing**. `docs/app-spec.md` still says packing “Brief 06, not built” — **stale prose**, not authority |
| Client | `client\` Brief 06 fixture UI (Today / Leave-by / stubs). **No packing engine or packing screens.** Prepare may stub-route only |
| Production | Brief 05 ops seed passed (`:8091`); no packing_plans collection yet |
| Packing code | **None yet** — no `packing_lib.js`, no `data/packing_climate/`, no `tests/packing/` |

### Product requirement (authoritative)

`docs/product-spec.md` §7.1–7.3, §7.8, §9.7, §17.3:

```
Itinerary + weather + occasions + dress codes
        ↓
   What to pack        ← primary output (Brief 07)
        ↓
   Outfits per occasion   ← later
        ↓
   What was worn          ← later
```

Recommender must:

- Cover every occasion at required formality.
- Cover full temp/precip range with **layers**, not bulk.
- Maximize combinations; coherent color base.
- Respect bag volume + airline weight (product full vision; **v1 soft / defer** — K14).
- Account for laundry if planned (v1: boolean reduce only — K14).
- Include awkward specifics: AC dining layer, rain shell, water shoes, closed hike shoes.
- Output list with **reason per line**; name leave-outs and why.
- Gap-detect before trip if library cannot cover.

### Escape stress (why this is not optional)

| Stress | Implication for packing |
|---|---|
| ~10 °C Nova Scotia → ~27 °C western Med | Layers + climate bands; cannot “pack more of everything” |
| 16 nights, multi occasion/day | ~70 occasions; formality coverage is occasion-keyed |
| NCL Freestyle | Free-text dress codes (`casual`, `smart casual`, `evening`, `active / sportswear`) from Brief 05 K11 |
| Mid-Atlantic offline | Plan must sync before sail; no live recompute required |
| Deadline 2026-09-26 | Useful from ~2 weeks out; ship does not slip |

### Pain points Brief 07 must close

1. **No packing engine.** Occasions exist; nothing turns them into a suitcase set.
2. **Token wardrobe seed.** Two formal items cannot exercise climate or multi-occasion coverage; legacy attrs need adapter.
3. **No durable plan row.** Item `state` alone is multi-trip-hostile and cannot hold leave-outs / gaps / regenerate-with-user_edited cleanly.
4. **No weather inputs.** Product asks for forecast; Escape needs honest climate bands without paid API delay.
5. **Outfit generation temptation.** Must ship packing **without** writing outfits (HANDOFF #3).

---

## Goals & Non-Goals

### Goals

1. Pure function(s) that turn **occasions + climate bands + item library + traveler prefs** into a **deterministic packing plan** (include lines with reasons, leave-outs, gaps).
2. Durable storage: **`packing_plans`** collection (T1) with structured JSON — mirror `cash_plans` culture.
3. Escape production seed: **Kelby + Jill** item libraries on **Scope B** with minimal recommender attributes; run pure engine → upsert plans.
4. **Pack-by task** on Scope B via seed/ops upsert (lead time before trip.start); gap tasks when gaps > 0.
5. Offline-ready plan rows after sync; gate green with expected / edge / error tests **and** coverage floors.
6. Document **outfit consumer contract** (what later briefs may read) without generating outfits.
7. Keep private neckline module (§7.7) **consumable later** — packing never emits neckline fields into shared surfaces.
8. Climate pack **JSON authority + JS twin + verify fail-closed** (same as entry/cash).

### Non-Goals (out of Brief 07)

- Full Qt/QML packing UI (data + pure lib ship first; phone may read plans/tasks raw). Brief 06 UI shell is separate and must not be blocked by packing.
- Visual try-on / dad2023 generation (§7.5).
- Private neckline module implementation (§7.7) — only non-leak packing contract.
- Full attribute quota engine loops (§7.6) — packing may emit coarse formality coverage stats; night-by-night outfit assignment is later.
- Outfit scoring / regenerate-around-lock loops (§7.4).
- NCL prohibited-item full catalog scrape; paid weather/FX APIs without Kelby approval.
- Airline weight/size hard enforcement from live flight SKUs (flight sandbox later).
- Photo inventory at pack / disembark (§7.8) — later.
- Clint/Dawnell full wardrobe production graphs (fixture isolation items only).
- On-device pure recompute requirement.
- Changing FCM privacy (still generic lock-screen text).
- Touching `docs/design-brief-06-ui-appearance.md` or `docs/build-brief-06-ui-appearance.md`.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **New collection `packing_plans` (T1). Collection count 30 → 31.** Do **not** encode the plan only on `items.attributes` or only on `tasks.detail`. | Cash pattern: plan-shaped durable rows with `user_edited`, version, structured lines. Item attributes are multi-trip-hostile. Task `detail` is notice text, not a multi-traveler packing document. |
| **K2** | **Items remain the wardrobe library; plans reference item ids.** Engine never invents durable garments without a gap line (and optional `to_buy` item). | Product §3 `Item` is source of truth for owned clothing. |
| **K3** | **Plan grain = one row per `(trip, scope, traveler)`.** Escape production: two rows (Kelby, Jill) on **Scope B**. Kelby reading Jill’s plan on B is **intentional** couple T1, not a leak. | Couple can read both lists; wardrobe module is B (HANDOFF). Avoid Scope A (would leak wardrobe to Scope C). |
| **K4** | **Occasion binding is required for coverage math** (engine + seed invariant, **not** a DB foreign key). Every include line must have non-empty `covers_occasion_ids` after seed maps pure natural keys → PB ids. Bare-day packing rejected. Integration test asserts every Escape plan line’s occasion ids resolve under Scope A for that trip. | Brief 05 contract + product §7.1–7.4; HANDOFF #4. JSON cannot enforce FK; seed+tests enforce. |
| **K5** | **Weather v1 = curated climate pack** with **JSON authority + JS twin + `tools/sync-packing-climate.mjs` + fail-closed step in `verify.ps1`**. Path: `data/packing_climate/packs/<version>.json` + `pb/pb_hooks/packing_climate_pack.js`. Pure lib **loads JS twin only** (no filesystem in pure path). | Parallel entry/cash; Escape deadline; no paid API. PocketBase hooks cannot reliably require arbitrary repo JSON. |
| **K6** | **No new weather columns on `days` in Brief 07.** Climate resolved in pure lib from pack + date, then kind, then `default_band`. Every fixture Escape day must resolve without throw (test). | Avoid migration churn; days already dense from Brief 05. |
| **K7** | **Item recommender attributes live in `items.attributes` JSON** (convention). Seed upsert **replaces** `attributes` with seed document when natural key matches (seed wins). Legacy `{ color, formal }` accepted only via pure **adapter** during transition tests; production seed always writes canonical keys. | Schema already has `attributes`; prevents stale shape after re-seed. |
| **K8** | **Formality scale 0–4 locked** (see table in Proposed Design). Escape max demand from dress codes = **3** (`evening`). `formalityOfDressCode` never emits 0 or 4; items may use full range. | Clear endpoints; no engineer guess. |
| **K9** | **Coverage algorithm = ordered rule stages with named constants** (not multi-term underspecified score). Same inputs → same outputs. Toy golden (≤8 occasions, ≤15 items) is pure PR acceptance; full Escape zero-gap is PR3/PR4. | Implementable; testable first; product combo maximization via stage order + multi-cover selection with explicit scoring formula below. |
| **K10** | **Merge = cash-identical.** `forcePack` → built, `user_edited=false`. Else if `existing.user_edited === true` → **preserve entire plan body** (lines, leave_out, gaps, prefs, notes, status, versions as stored). Else rebuild from engine. **No** line-level partial merge in v1. Client sets `user_edited=true` on any user edit of the plan; seed never sets it without force. Drop `locked` / `user_decision` from v1 line schema. | Matches `cash_planner_lib.mergePlan`; testable; K10 partial merge was not specified enough. |
| **K11** | **Gaps:** `gaps[]` on plan. Ops **may** upsert `items` with `state: "to_buy"` when `opts.materialize_gaps` true; pure default **false**. Production Escape seed targets **zero gaps**. | Product §7.3; avoid silent library pollution. |
| **K12** | **Leave-outs:** `leave_out[]` on plan: `{ item_id, name, reason }`. Owned-library items not selected. | Product “saves the suitcase.” |
| **K13** | **Awkward specifics checklist (v1 hard requirements when occasions warrant):** (a) mid/outer **indoor cold** layer if any indoor dinner/show; (b) rain shell if outdoor/mixed + precip_likely; (c) water footwear if outdoor high + `band.port_tags` include `water` (**A1** — the tags live on the climate band; no schema field holds them); (d) closed shoes if outdoor high activity. Missing → gap lines. | Product §7.2. |
| **K14** | **Laundry / bag volume / airline weight:** laundry v1 = `prefs.laundry: boolean`. **Bag volume and airline hard limits deferred.** Soft optional `weight_g` sum in `stats` only if attributes present. NCL prohibited: stub file, fail open with `stats.warnings` in v1. | Escape value is climate + formality first. |
| **K15** | **Outfits: contract only. Packing engine does not create/update `outfits` rows.** | HANDOFF #3. |
| **K16** | **Pack-by task:** `concern_key = trip:{id}:pack_suitcase`, `scope_id` = packing scope (Escape **B**), `module = "wardrobe"`, `source = "trip"`, deadline = trip.start, remediation **7**, buffer **3**, title `"Pack suitcase"`. `detail` = short summary (line counts + gap count + pack versions), **no private neckline data**. FCM stays generic. **New concern_keys — no A→B cutover required** (unlike cash_order). | Parallel cash privacy lesson; pack tasks never lived on A. |
| **K17** | **Gap tasks:** `concern_key = trip:{id}:packing_gaps` Scope B when `gap_count > 0`; omit upsert when zero. | Product “before the trip.” |
| **K18** | **Offline v1 = synced `packing_plans` + member `items` + Scope B pack tasks + existing Scope A timeline.** Climate pack and pure lib **not** required on device. | Mid-Atlantic checklist; pack decision pre-departure. |
| **K19** | **Pure library `packing_lib.js`** — no DB, no network, no clock, **no filesystem**. Climate via `require("./packing_climate_pack.js")` only. | Match entry/cash/timeline. |
| **K20** | **Production seed idempotent** by natural key `(trip, scope, traveler)` for plans; items by `(scope, traveler, name)`. Single-threaded ops. No unique DB index required in Brief 07 — so the ops script **reads before it writes**: one match updates, zero creates, two or more stops and reports the ids. | Same as Brief 05 K21 pattern; no database constraint protects the grain. |
| **K21** | **Scope rules:** library items Scope B; travelers remain D/E; plans Scope B with `traveler` relation; timeline occasions Scope A read-only inputs. Clint cannot list B items/plans. | access-control-contract + fixture shape. |
| **K22** | **Qt packing UI out of scope for Brief 07 server work.** Minimum surface: pure lib + migration + Escape seed + pack task + tests + ops. (Brief 06 UI shell is a different workstream.) | Same server-brief pattern as 03–05. |
| **K23** | **Private module safety:** packing plan JSON **must not** include neckline depth scores or §7.7 targets. | Shareable surface stays clean. |
| **K24** | **Migration `009_packing_plans.js`.** Hooks: pure lib for v1 (no cron plan recompute). Pack tasks: seed/ops upsert only. AFTER_WRITE: trip exists + traveler exists (mirror outfits — **no** “member-writable” invent). | Minimal surface; proven denorm patterns. |

---

## Proposed Design

### High-level architecture

```mermaid
flowchart TB
  subgraph scopeA [Scope A — trip shared]
    Days[days 17]
    Occ[occasions ~75]
  end

  subgraph scopeB [Scope B — couple wardrobe]
    Items[items library Kelby+Jill]
    Plans[packing_plans per traveler]
    PackTask[tasks pack_suitcase + packing_gaps]
  end

  subgraph curated [Repo curated — twin gate]
    ClimateJSON[data/packing_climate/packs JSON]
    ClimateJS[pb_hooks/packing_climate_pack.js]
    Sync[tools/sync-packing-climate.mjs]
  end

  subgraph pure [Pure — no DB / no FS]
    PL[packing_lib.js]
  end

  ClimateJSON --> Sync
  Sync --> ClimateJS
  Days --> PL
  Occ --> PL
  ClimateJS --> PL
  Items --> PL
  PL --> Plans
  Plans --> PackTask
```

### Data flow (recommend → persist)

```mermaid
sequenceDiagram
  participant Ops as seed/ops
  participant Items as items Scope B
  participant TL as days+occasions Scope A
  participant Climate as packing_climate_pack.js
  participant Pure as packing_lib
  participant Plans as packing_plans
  participant Tasks as tasks Scope B

  Ops->>Items: upsert Escape library (attributes replace)
  Ops->>TL: load timeline plains
  Ops->>Climate: load twin pack_version
  Ops->>Pure: recommendPacking(input with occasion natural keys or ids)
  Pure-->>Ops: plan drafts per traveler
  Ops->>Ops: map covers_occasion_ids natural keys → PB ids
  Ops->>Plans: mergePackingPlan user_edited-aware
  Ops->>Tasks: upsert pack_suitcase; packing_gaps if gap_count>0
```

### Entity relationship

```mermaid
erDiagram
  TRIP ||--o{ PACKING_PLAN : has
  SCOPE ||--o{ PACKING_PLAN : owns
  TRAVELER ||--o{ PACKING_PLAN : for
  TRAVELER ||--o{ ITEM : owns
  PACKING_PLAN {
    string trip
    string scope
    string traveler
    string status
    bool user_edited
    string engine_version
    string climate_pack_version
    json prefs
    json lines
    json leave_out
    json gaps
    json stats
    string notes
  }
  ITEM {
    string category
    string name
    json attributes
    string state
  }
```

### Formality scale (K8 — full table)

| Value | Meaning | Produced by `formalityOfDressCode`? | Escape demand |
|---|---|---|---|
| **0** | Underwear / sleep / non-occasion base only | **No** | Items may use 0 |
| **1** | Casual / active / sportswear | Yes (`casual`, `active / sportswear`) | Common |
| **2** | Smart casual | Yes (`smart casual`); **default for unknown** | Common |
| **3** | Evening | Yes (`evening`) | Max Escape demand |
| **4** | Black-tie / formal-mandatory | **No** (unused on Escape seed) | Items may use 4; no occasion demands 4 in Escape v1 |

```js
// Canonical map (also export FORMALITY_MAP)
var FORMALITY_MAP = {
  "casual": 1,
  "active / sportswear": 1,
  "active": 1,
  "sportswear": 1,
  "smart casual": 2,
  "evening": 3,
}
// formalityOfDressCode: trim+lower; lookup; else return 2
```

### Pure library API (`packing_lib.js`)

**Path:** `D:\projects\tripplanner\pb\pb_hooks\packing_lib.js`  
**Climate twin:** `D:\projects\tripplanner\pb\pb_hooks\packing_climate_pack.js`  
**JSON authority:** `D:\projects\tripplanner\data\packing_climate\packs\2026.08.1.json`  
**Sync:** `D:\projects\tripplanner\tools\sync-packing-climate.mjs` (mirror cash: compare pack_version + content hash; `--write` regenerates twin)  
**Tests:** `D:\projects\tripplanner\tests\packing\` (split files OK — all must be **explicit** in verify.ps1 ArgumentList)  
**Gate:** fail-closed twin sync **before** tests; coverage floors **99% line / 95% branch** over pure surface.

| Export | Inputs | Output | Rules |
|---|---|---|---|
| `ACTIVE_PACKING_ENGINE_VERSION` | — | `"2026.08.1"` | bump when algorithm changes |
| `ACTIVE_CLIMATE_PACK_VERSION` | — | from twin | |
| `loadClimatePack(override?)` | optional pack | pack | throws if missing version / structure |
| `FORMALITY_MAP` | — | map | K8 |
| `formalityOfDressCode(str)` | string | 0–4 int | unknown → 2; never 0/4 from dress codes |
| `formalityOfItem(item)` | item plain | int | adapter → attributes.formality → category default table |
| `normalizeItemAttributes(item)` | item | `{ attributes, warnings[] }` | legacy adapter + defaults (pure, non-mutating). `warnings` non-empty when only legacy keys present |
| `validateItemAttributes(item)` | item | `{ ok, errors[], warnings[] }` | soft: `ok` true unless category missing; warns on legacy-only keys / missing formality before defaults |
| `CATEGORY_DEFAULTS` | — | map category → `{ formality, layer, warmth }` | used only when key absent after adapter |
| `resolveClimateForDay(day, pack)` | day, pack | band | by_date → by_kind → default_band; never throw on empty day (return default_band) |
| `occasionNaturalKey(occ, day)` | occasion plain, day plain | string | **Locked format** (K4): see Occasion id mapping |
| `recommendPacking(input)` | see below | `{ plans, engine_version, climate_pack_version }` | K9; empty items/occasions → no throw |
| `validatePlanDraft(plan)` | plan | `{ ok, errors[] }` | include lines must have non-empty covers; no private keys |
| `mergePackingPlan(existing, built, opts)` | existing, draft, `{ forcePack? }` | merged plain | **K10 cash-identical** |
| `summarizeForPackTask(plans, opts)` | plans | `{ detail, gap_count, line_count }` | detail ≤ 1000 chars |
| `buildPackSuitcasePrompt(tripPlain, summary, opts)` | + `pack_scope_id` | prompts[] 0–1 | no Scope A fallback |
| `buildPackingGapsPrompt(tripPlain, plans, opts)` | | prompts[] 0–1 | empty if gap_count=0 |
| `assertNoPrivateLeak(plan)` | plan | throws if neckline keys present | K23 |
| `mapOccasionKeysToIds(plan, keyToId)` | draft, map | plan with PB ids | keys must be `occasionNaturalKey` strings or already-PB-ids |
| `TOY_GOLDEN` or test-only fixture module | — | fixed input/output | pure tests |

**No DB. No network. No wall clock. No filesystem.**

#### `recommendPacking(input)` shape

```js
/**
 * @param {object} input
 * @param {object} input.trip
 * @param {object[]} input.days
 * @param {object[]} input.occasions  // each: day ref; dress_code; exposure; activity_level; kind; label; start; optional id
 * @param {object[]} input.items
 * @param {object[]} input.travelers
 * @param {string} input.scope_id
 * @param {object} [input.climatePack]
 * @param {object} [input.prefs]   // { laundry?: bool, color_base?: string }
 * @param {object} [input.opts]    // { traveler_ids?: string[] }
 */
```

Pure drafts put **`occasionNaturalKey(occ, day)`** strings in `covers_occasion_ids` (or PB ids if already known). Seed **must** call `mapOccasionKeysToIds` before persist so stored rows hold PocketBase ids only.

#### `PlanDraft` / stored plan body (v1)

```js
{
  trip_id, scope_id, traveler_id,
  status: "draft" | "active" | "packed" | "archived",
  user_edited: false,
  engine_version: "2026.08.1",
  climate_pack_version: "2026.08.1",
  prefs: { laundry: false, color_base: "navy" },
  lines: [
    {
      item_id: "...",
      name: "Navy blazer",
      category: "jacket",
      decision: "include",
      reason: "…",
      covers_occasion_ids: ["…"],  // non-empty after validatePlanDraft
      roles: ["formality_anchor", "color_anchor"]
      // no locked, no user_decision in v1
    }
  ],
  leave_out: [{ item_id, name, reason }],
  gaps: [{ id, kind, formality, suggested_category, reason, closes_occasion_ids }],
  stats: { /* see algorithm */ },
  notes: ""
}
```

### Coverage algorithm (K9 — locked, implementable)

**Strategy:** ordered stages with **named constants** at the top of `packing_helpers.js`, re-exported from `packing_lib.js`. Prefer multi-cover items via an **explicit score** only inside Stage C (formality anchors). No undefined soft terms.

#### Constants (normative — code must match)

```js
var ENGINE_VERSION = "2026.08.1"

// Spares (tops / similar base layers counted by category in {shirt, top})
var SPARE_TOPS_DIVISOR_NO_LAUNDRY = 3   // ceil(nights / 3)
var SPARE_TOPS_DIVISOR_LAUNDRY = 5      // ceil(nights / 5)
var SPARE_TOPS_CAP = 6                 // Escape max spare tops
var SPARE_BOTTOMS_BASE = 3
var SPARE_BOTTOMS_LAUNDRY = 2

// Staples — not formality facets; Stage F only (R1)
var SPARE_UNDERWEAR_CAP = 10           // spareUnderwearTarget = min(nights, SPARE_UNDERWEAR_CAP)
var SPARE_SLEEP_BASE = 2               // no laundry adjust in v1
var SPARE_SLEEP_LAUNDRY = 2            // same; constant reserved for later tune

// Climate / warmth
var CLIMATE_SPAN_LAYER_C = 12          // °C span triggers mandatory base+mid
var INDOOR_AC_MIN_WARMTH = 2           // mid/outer warmth for indoor dinner/show
var COOL_OUTDOOR_MIN_WARMTH = 3        // when t_low_c <= 12
var RAIN_SHELL_CATEGORIES = ["outer", "jacket"] // + attributes.waterproof === true preferred

// Selection score (Stage C only) — all integers
var SCORE_NEW_FORMALITY_OCC = 10       // per occasion newly gaining formality cover from this item
var SCORE_NEUTRAL_COLOR = 3            // color_family in NEUTRAL_COLORS
var SCORE_BASE_MATCH = 5               // color_family === prefs.color_base
var SCORE_MULTI_FORMALITY_BAND = 2     // if formalityOfItem >= 3 (works evening + below)
var PENALTY_WARMTH_OVER = 4            // if item.warmth >= 5 and trip t_high_c_max >= 24
var PENALTY_ALREADY_HAVE_CAT = 1       // soft: another include already same category (still allow)

var NEUTRAL_COLORS = ["navy", "grey", "black", "white", "khaki", "blue"]

// Categories that can satisfy formality facet (not shoes/swim alone)
var FORMALITY_LAYER_OK = {
  1: ["shirt", "top", "bottom", "dress", "jacket", "layer", "other"],
  2: ["shirt", "top", "bottom", "dress", "jacket", "layer"],
  3: ["jacket", "dress", "shirt", "bottom", "layer"],
  4: ["jacket", "dress", "shirt", "bottom"],
}
```

#### Facet model (per occasion)

Each occasion has boolean facets initially **uncovered**:

| Facet | When required | Item covers if |
|---|---|---|
| `formality` | always | `formalityOfItem(item) >= need_formality` **and** `category` ∈ `FORMALITY_LAYER_OK[need_formality]` (use OK[1] if need is 0) |
| `warmth` | if `need_warmth > 0` | `attributes.warmth >= need_warmth` **and** `layer` ∈ `{ mid, outer, layer, jacket }` **or** category `jacket`/`layer`/`outer` |
| `shell` | if `band.precip_likely` and exposure ∈ outdoor\|mixed | `attributes.waterproof === true` **or** (`category` ∈ rain shell cats and roles includes `rain`) |
| `foot_closed` | if activity_level=high and exposure outdoor\|mixed | `layer===shoe` or category `shoe`, and `shoe_type===closed` |
| `foot_water` | if activity_level=high and `band.port_tags` has `water` and outdoor\|mixed | shoe with `shoe_type===water` **or** `wet_ok===true` on shoe |

`band` is `resolveClimateForDay(day, pack)` for the occasion's day. `precip_likely` and `port_tags`
are band fields (**A1**, **A2**). Neither `days` nor `occasions` carries them.

**`need_formality`** = `formalityOfDressCode(dress_code)`.  
**`need_warmth`**:

```
need_warmth = 0
if exposure is indoor or mixed, and kind in {dinner, show}:
  need_warmth = max(need_warmth, INDOOR_AC_MIN_WARMTH)
if climate.t_low_c <= 12 and exposure in {outdoor, mixed}:
  need_warmth = max(need_warmth, COOL_OUTDOOR_MIN_WARMTH)
```

One item may cover **multiple facets** on **multiple occasions** in one add.

**Stage C multi-mark (locked):** when an item is added in Stage C (or later), mark **every** facet it satisfies on **every** occasion (formality, warmth, shell, feet) — not formality only. Stage D still re-scans includes first (below) so partial implementer bugs cannot leave false open facets.

#### Library filter (stage 0)

Treat as available candidates any item for this `traveler_id` with:

```
state in { "owned", "packed", "worn" }
```

**Locked:** `worn` means still in the library (previously worn / still owned). Pre-trip packing includes it. No `retired` state in schema today — when/if added later, exclude it. Do **not** exclude `worn`.

**A6 — `to_buy` is excluded.** An earlier draft listed `to_buy` as a candidate. That is wrong: K11
lets ops materialize a gap as a `to_buy` item, and a candidate `to_buy` item would close on the next
run the very gap that created it. A gap stays a gap until the traveler owns the garment.

Apply `normalizeItemAttributes` before scoring.

#### Legacy attribute adapter (inside `normalizeItemAttributes`)

```
if attributes.formality missing and attributes.formal === true → formality = 3
if attributes.formality missing and attributes.formal === false → formality = 1
if attributes.color_family missing and attributes.color string → color_family = lower(color)
then apply CATEGORY_DEFAULTS for any still-missing formality/layer/warmth
```

`validateItemAttributes` is a **named export** (see API table). It **warns** (does not fail seed) if only legacy keys present; `ok` stays true unless `category` is missing/empty. Seed still rewrites to canonical on upsert. Prefer calling `normalizeItemAttributes` for engine path (returns attributes + warnings); call `validateItemAttributes` in seed/tests for checklist clarity.

#### Category defaults (when keys still absent)

| category | formality | layer | warmth |
|---|---|---|---|
| jacket | 3 | outer | 3 |
| shirt | 2 | base | 1 |
| top | 1 | base | 1 |
| bottom | 2 | bottom | 1 |
| dress | 3 | base | 1 |
| shoe | 1 | shoe | 0 |
| swim | 1 | swim | 0 |
| outer | 1 | outer | 3 |
| layer | 2 | mid | 2 |
| accessory | 1 | accessory | 0 |
| underwear | 0 | base | 0 |
| sleep | 0 | base | 1 |
| other | 1 | base | 1 |

#### Stages (ordered)

**A — Index.** Sort occasions by `(day.date, start minutes via timeline parse or string HH:MM, label, id/natural_key)`. Build facet demand per occasion. Compute trip `nights` from trip.start/end inclusive count − 1 (Escape 16; if start/end missing, `nights = 0`). Compute `t_low_c_min`, `t_high_c_max` over days. If `days` is empty, derive the span from occasion day views so Stage E can still run.

**Empty occasions short-circuit (locked — R6):** If `occasions.length === 0` after filtering, **skip stages B–G entirely** (no color base selection for packing, no formality/awkward/layers/spares/swim includes). Set `stats.warnings` to include `"empty_occasions"`. Jump to **H** with empty include set (every library candidate becomes leave_out with reason “No occasions to cover”), then **I/J** with empty `lines` and empty `gaps`. **Do not** invent synthetic cover keys (`"trip:all"` is **forbidden**). **Do not** run F3/F4 underwear/sleep staples when there are no occasions.

**B — Color base.** (Only if occasions non-empty.) `prefs.color_base` if set; else mode of `color_family` among items with layer in `{base, bottom}` and formality≥1; else `"navy"`.

**A5 — tie-break (locked).** On a tie for the mode, take the tied value that sorts first
alphabetically. Determinism and the frozen golden depend on it.

**C — Formality anchors (greedy multi-cover).**  
While any occasion has `formality` uncovered:

1. Score each candidate not yet included:
   ```
   score = SCORE_NEW_FORMALITY_OCC * (count of uncovered-formality occasions this item would cover)
         + (color_family === color_base ? SCORE_BASE_MATCH : 0)
         + (NEUTRAL_COLORS has color_family ? SCORE_NEUTRAL_COLOR : 0)
         + (formalityOfItem >= 3 ? SCORE_MULTI_FORMALITY_BAND : 0)
         - (warmth>=5 && t_high_c_max>=24 ? PENALTY_WARMTH_OVER : 0)
         - (same category already in include set ? PENALTY_ALREADY_HAVE_CAT : 0)
   ```
2. Pick max score; ties break by `category` asc, `name` asc, `item id` asc.
3. If best score’s new-formality count is **0**, stop Stage C (remaining → gaps later).
4. Add item to include set; **mark all facets** it satisfies on all occasions (formality + warmth + shell + feet); record `covers_occasion_ids` for every occasion where any facet was marked.

**D — Awkward specifics (K13).** For each still-open facet among shell / foot_closed / foot_water / warmth:

1. **Re-scan already included items first.** If any included item covers the open facet, mark that facet covered and add the occasion to that item’s `covers_occasion_ids` if missing. **Do not** add a new line.
2. Else score **not-yet-included** candidates that cover the facet (tie-break: `category` asc, `name` asc, `id` asc). Add best; mark all facets it satisfies.
3. Else emit gap with `closes_occasion_ids`.

**E — Climate layer span.** If `(t_high_c_max - t_low_c_min) >= CLIMATE_SPAN_LAYER_C`, ensure at least one include with layer/base category base **and** one mid/outer. Else gap `kind: "layer_span"`.

**F — Spares (tops, bottoms, underwear, sleep).**  
**Prerequisite:** `occasions.length > 0`. If empty, this stage was skipped (empty-occasions short-circuit). Never run F when there are no occasions.

```
spareTopsTarget = min(SPARE_TOPS_CAP, ceil(nights / (laundry ? SPARE_TOPS_DIVISOR_LAUNDRY : SPARE_TOPS_DIVISOR_NO_LAUNDRY)))
spareBottomsTarget = laundry ? SPARE_BOTTOMS_LAUNDRY : SPARE_BOTTOMS_BASE
spareUnderwearTarget = min(nights, SPARE_UNDERWEAR_CAP)   // nights>=1 only reached if occasions non-empty
spareSleepTarget = laundry ? SPARE_SLEEP_LAUNDRY : SPARE_SLEEP_BASE
```

When `nights < 1`, every spare target is 0. A trip with missing or inverted dates does not pack bottoms or sleep.

| Sub-pass | Categories | Target | Selection |
|---|---|---|---|
| F1 tops | `shirt`, `top` | spareTopsTarget | among not-yet-included; tie-break name/id; still count includes of these cats |
| F2 bottoms | `bottom` | spareBottomsTarget | same |
| F3 underwear | `underwear` | spareUnderwearTarget | **staple pass** — not Stage C; pick `category === "underwear"` until target or library exhausted |
| F4 sleep | `sleep` | spareSleepTarget | **staple pass** — `category === "sleep"` until target or exhausted |

Rules for F3/F4 (only when occasions non-empty):

- Staples do **not** need formality facets. They are trip-length packing staples.
- Include reason: `"Underwear spare {i}/{target} for {nights}-night trip."` / `"Sleep spare …"`.
- `covers_occasion_ids` for staples: attach **all** trip occasion ids (or natural keys from `occasionNaturalKey`). Staples “support the whole trip,” not one dress code. **No** synthetic `"trip:all"` key — ever.
- Shortfall (library has fewer than target): **no gap** — `stats.warnings` push `"spare_underwear_short"` / `"spare_sleep_short"` / tops/bottoms short. Production complete library must meet targets.

**G — Swim.** If any occasion kind `pool`, or `band.port_tags` has `water` with outdoor exposure, ensure a swim item or gap `kind: "swim"`. Mixed exposure on a water day needs water shoes (`foot_water`). It does not demand swim.

**H — Leave-outs.** Every library candidate not included → `leave_out` with reason from first matching rule:

1. warmth ≥ 5 and t_high ≥ 24 → “Too warm for Med highs; layers cover Canada.”
2. `category` in `{underwear, sleep}` → “Spare cap — enough underwear/sleep already included.” (only valid after F3/F4; these cats never use formality leave-out)
3. formalityOfItem < 1 and category **not** in `{underwear, sleep}` → “No occasion needs this formality.”
4. duplicate category already well covered (count ≥ 2 same category in include) → “Duplicate; multi-cover item preferred.”
5. color_family not neutral and not color_base → “Off color base.”
6. else → “Not required after multi-cover selection.”

**I — Reasons.** For each include line, build reason string (max 200 chars) from roles:

```
"{name} — formality {f} for {n} occasions ({labels sample ≤3}). {extra roles}."
```

Staples use the spare reason template in F3/F4 instead.

`covers_occasion_ids` = all occasions where item contributed any facet cover, **or** all trip occasions for underwear/sleep staples (non-empty required — if empty, do not include line; programming error).

**J — Gaps & stats.** Emit formality gaps for still-uncovered formality facets. Fill stats (include counts of underwear/sleep). Sum `weight_g` into `stats` when any candidate has that attribute. Push `ncl_prohibited:{name}` into `stats.warnings` on a stub name match; stay silent otherwise. Run `validatePlanDraft`. Run `assertNoPrivateLeak`.

**Empty-input edges (locked):**

| Input | Behavior |
|---|---|
| `items` empty (or none for traveler) | empty `lines`/`leave_out`; `gaps` for each occasion formality (and awkward facets as gaps); `stats.warnings` includes `"empty_library"`; **no throw** |
| `occasions` empty | **skip B–G**; **empty `lines`** (no staples, no `"trip:all"`); `leave_out` = all library candidates, reason “No occasions to cover”; `gaps` empty; `stats.warnings` includes `"empty_occasions"`; **no throw** |
| both empty (**A8**) | empty-occasions path wins: empty `lines`, empty `leave_out`, empty `gaps`; `stats.warnings` includes **both** `"empty_library"` and `"empty_occasions"`; **no throw** |

#### Toy golden (pure acceptance — PR1b)

**Trip:** 3 days, 5 occasions (keys via `occasionNaturalKey`).  
**Library:** 12 items including **≥1 underwear and ≥1 sleep** (documented in `tests/packing/toy_fixture.js`).  
**Expect (locked in test file, not only prose):**

| Traveler | include names (sorted) | leave_out count ≥ | gaps |
|---|---|---|---|
| toy-A | (exact list in test) **must include ≥1 underwear and ≥1 sleep when present in library** | 1 | 0 if library complete; separate case gappy → 1+ |

**A4 — hand-derive the golden.** Implementers write the toy fixture **and** the expected output by
hand, run the test, and see it fail before any stage code exists. Do **not** paste engine output
into the test: `CLAUDE.md` §1 forbids it, and a recorded golden proves only that the code does what
it does. When a hand-derived expectation proves wrong, correct it in the same commit and say why.
Test header: “golden hand-derived 2026-08-13, engine 2026.08.1”.

Worked facet example (narrative):

```
Occasion evening indoor dinner, dress_code=evening → formality need 3, warmth need 2 (AC).
Item "Navy blazer" formality 3, category jacket, warmth 3 → covers formality + warmth.
Item "Rain shell" waterproof → not needed if precip false.
```

### mergePackingPlan (K10 — cash-identical)

Mirror `cash_planner_lib.mergePlan`:

```js
function mergePackingPlan(existing, built, opts) {
  opts = opts || {}
  if (opts.forcePack === true) {
    var forced = Object.assign({}, built)
    forced.user_edited = false
    return forced
  }
  if (!existing) {
    var fresh = Object.assign({}, built)
    fresh.user_edited = false
    return fresh
  }
  if (existing.user_edited === true) {
    // Preserve entire body — do not refresh stats/lines/leave_out/gaps/prefs
    return {
      trip_id: existing.trip_id || built.trip_id,
      scope_id: existing.scope_id || built.scope_id,
      traveler_id: existing.traveler_id || built.traveler_id,
      status: existing.status || "draft",
      user_edited: true,
      // A7: fall back to the built plan; a row stored before a field existed
      // must not merge to undefined (cash does the same for country/currency).
      engine_version: existing.engine_version || built.engine_version,
      climate_pack_version: existing.climate_pack_version || built.climate_pack_version,
      prefs: existing.prefs,
      lines: existing.lines,
      leave_out: existing.leave_out,
      gaps: existing.gaps,
      stats: existing.stats,
      notes: existing.notes || "",
    }
  }
  var rebuilt = Object.assign({}, built)
  rebuilt.user_edited = false
  return rebuilt
}
```

**Who sets `user_edited`:** client/API on any human edit of the plan row. Seed and pure engine emit `false`. Ops `--force-pack` passes `forcePack: true`.

### Climate pack (K5) — twin gate

**Locations:**

```
D:\projects\tripplanner\data\packing_climate\
  packs\
    2026.08.1.json          # authority
  README.md
D:\projects\tripplanner\pb\pb_hooks\packing_climate_pack.js   # twin module.exports = {…}
D:\projects\tripplanner\tools\sync-packing-climate.mjs        # compare / --write
```

**verify.ps1 (required):** after cash twin check, run:

```
node tools/sync-packing-climate.mjs
```

Fail closed on pack_version or content-hash drift. Hash exactly these pack keys, in this order:
`pack_version`, `observed_on`, `disclaimer`, `default_band`, `by_date`, `by_kind`.

**A2 — pack and band schema (normative).**

| Pack key | Type | Notes |
|---|---|---|
| `pack_version` | string | twin must match |
| `observed_on` | string | ISO date the curator wrote the bands |
| `disclaimer` | string | “Climate bands for packing estimates only. Not a forecast.” |
| `default_band` | band | used when no date and no kind matches |
| `by_date` | map date → band | prefer all 17 Escape dates |
| `by_kind` | map day kind → band | fallback before `default_band` |

| Band key | Type | Notes |
|---|---|---|
| `t_low_c` | number | finite; required |
| `t_high_c` | number | finite; required; `>= t_low_c` |
| `precip_likely` | bool | drives the `shell` facet |
| `port_tags` | string[] | e.g. `["water"]`; drives `foot_water` and Stage G (**A1**) |

`loadClimatePack` throws on a missing `pack_version`, a non-finite `t_low_c` or `t_high_c`, or
`t_high_c < t_low_c`.

**JSON content policy:** either list **all 17** Escape dates under `by_date`, **or** rely on `by_kind` + `default_band` — **tests must call `resolveClimateForDay` for every `DAY_DEFS` row** and assert no throw + finite t_low/t_high. Prefer filling all 17 dates in the normative JSON for curator clarity.

**Disclaimer** in pack: “Climate bands for packing estimates only. Not a forecast.”

### Item library contract (Escape seed)

**Scope:** B for Kelby and Jill.  
**Traveler:** relation to D/E traveler rows.

**Canonical `attributes` keys:**

| Key | Type | Meaning |
|---|---|---|
| `color_family` | string | navy, grey, black, white, blue, khaki, other |
| `formality` | 0–4 | max formality satisfied |
| `layer` | string | base, mid, outer, bottom, shoe, accessory, swim |
| `warmth` | 0–5 | thermal contribution |
| `waterproof` | bool | |
| `wet_ok` | bool | |
| `shoe_type` | string | closed, sandal, water, dress, none |
| `roles` | string[] | ac_layer, hike, swim, evening_anchor, rain |
| `weight_g` | number | optional |

**Seed attribute policy (K7):** on upsert match `(scope, traveler, name)`:

1. Update category/state as seed specifies.
2. **Replace** entire `attributes` object with seed document (canonical keys only).
3. Do not deep-merge with legacy leftover keys.

**Fixture PR3:** replace legacy `{ color, formal }` rows with canonical attributes (or same names with full attributes). Pure unit test keeps a **legacy-shaped** item to prove adapter.

**Escape seed size:** ~22–32 owned items per traveler; production target **zero gaps**.

### Occasion id mapping (K4)

**Locked pure helper — single format for toy, Escape-shaped tests, and seed `keyToIdMap`:**

```js
/**
 * Packing pure key for occasion coverage (NOT the Brief 05 seed upsert key).
 * Brief 05 production upsert uses occasionDraftKey = dayId|kind|start.
 * Brief 05 seed maps templates by date|template_id (template_id is not a DB field).
 * Packing needs a key rebuildable from **stored** day.date + occasion fields after load.
 * Empty fields become "" so the pipe count stays 3 separators (4 segments).
 * @param {object} occ  { kind, start, label, ... }
 * @param {object} day  { date }  // ISO date YYYY-MM-DD on the day plain
 * @returns {string} e.g. "2026-10-04|dinner|18:30|Dinner onboard"
 */
function occasionNaturalKey(occ, day) {
  var date = String((day && day.date) || "").slice(0, 10)
  var kind = String((occ && occ.kind) || "")
  var start = String((occ && occ.start) || "") // zero-padded HH:MM from Brief 05
  var label = String((occ && occ.label) || "")
  return date + "|" + kind + "|" + start + "|" + label
}
```

**Do not reuse** `timeline.occasionDraftKey` (uses day **id**, not date) or `date|template_id` for packing coverage ids. Seed `keyToIdMap` **loads** Escape occasions + days from PB, then builds `occasionNaturalKey(occ, day)` → `occ.id`.

| Stage | `covers_occasion_ids` content |
|---|---|
| Pure unit tests (toy) | `occasionNaturalKey(occ, day)` for each occasion |
| Pure Escape-shaped tests | same helper against fixture DAY_DEFS + occasion plains |
| Seed `keyToIdMap` | `map[occasionNaturalKey(occ, dayById[occ.day])] = occ.id` for every listed occasion |
| Production / fixture persist | **PocketBase occasion ids only** after `mapOccasionKeysToIds` |

```js
function mapOccasionKeysToIds(plan, keyToIdMap) {
  // for each line/gap closes_occasion_ids:
  //   if value already looks like a PB id present as a map value, leave it
  //   else if key in keyToIdMap, replace with id
  //   else collect error (seed must fail closed)
}
```

**Integration invariant (PR3/PR4):** for every Escape packing plan line with `decision===include`, every id in `covers_occasion_ids` loads as an occasion whose day.trip is the Escape trip. Fail test if empty covers or orphan id.

**AFTER_WRITE:** do **not** deep-validate JSON occasion ids in v1 (no FK). Binding is engine/seed/test invariant.

### Schema — migration `009_packing_plans.js`

**New collection `packing_plans` (T1):**

| Field | Type | Notes |
|---|---|---|
| `scope` | relation scopes | client/seed supplies; immutable after create |
| `created_by` | relation users | server-set |
| `trip` | relation trips | required |
| `traveler` | relation travelers | required |
| `status` | select `draft \| active \| packed \| archived` | |
| `user_edited` | bool | K10 |
| `engine_version` | text max 32 | |
| `climate_pack_version` | text max 32 | |
| `prefs` | json | |
| `lines` | json | |
| `leave_out` | json | |
| `gaps` | json | |
| `stats` | json | |
| `notes` | text max 400 | |

**Not in PARENT_OF.**

**AFTER_WRITE (mirror outfits) — A3: one check, not two.**

`catalog.AFTER_WRITE` maps a collection to a **single** function name, and `runAfterWriteChecks`
resolves that one name (`pb/pb_hooks/catalog.js:27`, `pb/pb_hooks/scope_lib.js:359`). Two entries
cannot coexist for one collection.

| Check | Rule |
|---|---|
| `assertPackingPlanRefsExist` | `trip` relation resolves **and** `traveler` relation resolves |

Register the name in `catalog.js` **and** in `AFTER_WRITE_IMPL` (`pb/pb_hooks/scope_lib.js:336`).
A name in one and not the other throws at bootstrap.

Do **not** assert “member-writable” in AFTER_WRITE (no request actor pattern like outfits’ existence-only check). Scope membership = denorm create path + T1 createRule.

**Down migration:** delete collection `packing_plans`.  
**Collection count:** **31**. Update HANDOFF/README **when 009 merges**, not before.

### Access contract updates

| Collection | Template | Notes |
|---|---|---|
| `items` | T1 | Escape production Scope B; traveler D/E |
| `outfits` | T1 | Unchanged Brief 05 |
| `packing_plans` | T1 | Brief 07; grain `(trip, scope, traveler)`; Escape Scope B; not PARENT_OF |
| `attribute_packs` / `quota_targets` | T3 | Unchanged |

Isolation:

1. Clint cannot list Scope B packing_plans or couple items.
2. Clint cannot getOne Kelby plan by id.
3. Kelby lists **both** traveler plans on B (intentional couple access).

### Task / reminder integration (K16 / K17)

**Seed/ops upsert only** (no mandatory cron recompute of packing plans).

```
concern_key: trip:{id}:pack_suitcase
remediation_days: 7, buffer_days: 3
scope_id: pack_scope_id (B) — NEVER trip primary scope
module: wardrobe, source: trip
detail example:
  "Pack for Escape (~28 lines Kelby, ~26 Jill). 0 gaps. Climate 2026.08.1. Engine 2026.08.1."
```

**Cutover:** pack concern_keys are **new**. No Scope A historical row. **No** cash-style A→B delete-then-create required.

**Fixture task** `"Pack formal night outfits"`: leave as **cosmetic** empty-`concern_key` row **or** delete in PR3; document “not engine-managed.” Do **not** reuse its empty key for production. Prefer production row only via `pack_suitcase` concern_key on B after plans exist.

### Outfit consumer contract (forward only)

Later briefs may read `packing_plans.lines` include item_ids + occasions. Packing v1 does not write outfits.

### Offline contract

| Asset | On device | Notes |
|---|---|---|
| `packing_plans` (B) | Synced | Primary list |
| `items` (member) | Synced | Library + state |
| pack tasks (B) | Synced | Lead-time |
| Scope A timeline | Brief 05 | Context |
| Climate twin | Not required | Baked into plan |

### Minimum surface decision

| Layer | Brief 07 |
|---|---|
| Pure lib + climate twin + sync + tests | **Ship** |
| Migration 009 | **Ship** |
| Access + isolation | **Ship** |
| Escape item library + plans seed | **Ship** |
| Pack tasks Scope B | **Ship** |
| Ops `ops-brief07-packing.ps1` | **Ship** |
| Live weather / bag hard limits / outfits / neckline / Qt packing UI | **Defer** |

---

## API / Interface Changes

### Migration 009

Create `packing_plans` as a **new** base collection with T1 rules (AUTH + scope members/editors), `scope` + `created_by` required, plus plan fields. **Pattern:** migration **003** (`new Collection({…})` for `push_tokens` / `notice_log`), not migration 007 (field adds on existing `cash_plans`). Plan *shape* (JSON lines, `user_edited`, versions) mirrors cash culture; collection *creation* does not. Do not rewrite 002 historically.

### Hooks / tools

| File | Change |
|---|---|
| `pb/pb_hooks/packing_lib.js` | **New** pure engine |
| `pb/pb_hooks/packing_climate_pack.js` | **New** twin |
| `data/packing_climate/packs/2026.08.1.json` | Authority |
| `tools/sync-packing-climate.mjs` | Twin sync |
| `tools/verify.ps1` | Twin step + explicit packing tests; synopsis Briefs 01–05 server + 07 packing (UI 06 separate) |
| `pb/pb_hooks/catalog.js` / `scope_lib.js` | One AFTER_WRITE check, `assertPackingPlanRefsExist` (**A3**) |
| Reminders cron | **No** plan recompute required |

### Seed natural keys

| Entity | Key |
|---|---|
| packing_plans | `(trip, scope, traveler)` |
| items | `(scope, traveler, name)` |
| pack_suitcase | `trip:{id}:pack_suitcase` |
| packing_gaps | `trip:{id}:packing_gaps` |

---

## Data Model Changes

### Before → After

- +`packing_plans` (31 collections).
- ~45–65 Scope B items canonical attributes.
- 2 packing plans; pack_suitcase on B.

---

## Alternatives Considered

### A1 — No new collection (items.attributes + tasks only)

**Reject.** Multi-trip collision; weak leave-out/gap/user_edited.

### A2 — `packing_lines` child collection

**Reject for v1.** JSON lines sufficient (~30/traveler).

### A3 — Live weather API

**Reject for Brief 07.** Climate twin pack; product may add Open-Meteo later.

### A4 — Plans on Scope A

**Reject.** Wardrobe privacy.

### A5 — One shared plan for both travelers

**Reject.** Per-traveler libraries.

### A6 — Generate outfit shells in Brief 07

**Reject.** HANDOFF #3.

### A7 — Full bag/airline solver

**Reject for v1.**

### A8 — Neckline inside packing

**Reject.**

### A9 — Store packing in `facts` T5

**Reject.** Wrong access model.

### A10 — Partial line-level merge when user_edited

**Reject for v1.** Cash preserve-all is the proven pattern (K10).

---

## Security & Privacy Considerations

| Threat | Severity | Mitigation |
|---|---|---|
| Wardrobe leak via Scope A plan/task | **High** | K3/K16 Scope B only; isolation list + getOne |
| Neckline data in packing JSON | **High** | K23 assertNoPrivateLeak |
| FCM garment lists | **High** | Generic FCM only |
| Wrong-scope create | Medium | T1 + denorm membership |
| Couple reads partner plan | **None (by design)** | Scope B T1 intentional |

---

## Observability

| Signal | Where |
|---|---|
| Gate | verify.ps1 PASS; twin sync OK; coverage floors; collections **31** after 009 |
| Plans | Escape count 2 |
| Gaps | production 0 |
| Isolation | C blocked; Kelby sees both |

---

## Rollout Plan

1. PR stack; each leaves verify.ps1 green.
2. Deploy 009 + hooks to `:8091`.
3. Single-threaded packing seed.
4. Verify plans, tasks, isolation.
5. No FCM changes. No UI Brief 06 file edits.

**Rollback:** down 009; delete tasks by concern_key; leave items unless Kelby asks purge.

### Risk register

| Risk | Severity | Mitigation |
|---|---|---|
| Wrong brief number / path clash with UI 06 | **High** | This doc is **Brief 07**; archive `design-brief-07-*` only |
| Algorithm drift | **High** | K9 constants + toy golden |
| Twin drift hooks empty | **High** | sync + verify fail-closed |
| user_edited clobber | Medium | K10 preserve-all |
| Orphan occasion ids in lines | Medium | mapOccasionKeysToIds + integration invariant |
| Coverage floor fail on large pure file | Medium | split tests; every export expected/edge/error |
| verify omits packing tests | **High** | explicit ArgumentList |

---

## Test Plan

### Gate acceptance (all Brief 07 PRs)

- `tools/verify.ps1` fail-closed; synopsis includes packing.
- **Coverage floors:** 99% lines / 95% branches (defaults) on measured pure files, **and** on the
  `pb/pb_hooks/packing_lib.js` row alone. The gate reads the aggregate `all files` row and names
  per-file offenders only after that row fails (`tools/verify.ps1:216`), so the largest file in the
  repo can hide under the floor. PR1a adds the per-file assertion.
- **Every pure export** in the API table: ≥1 expected, ≥1 edge, ≥1 error/boundary case across the packing test files.
- Climate twin sync step green before tests.

### Pure — `tests/packing/` (explicit paths in verify.ps1)

Suggested split (all listed explicitly):

- `tests/packing/climate.test.js` — resolve every DAY_DEFS date; loadClimatePack throws; twin version
- `tests/packing/formality.test.js` — map, adapter, category defaults
- `tests/packing/recommend_toy.test.js` — toy golden determinism
- `tests/packing/merge.test.js` — forcePack / user_edited preserve / fresh
- `tests/packing/prompts.test.js` — pack_scope_id required; detail length; gaps omit
- `tests/packing/validate.test.js` — empty covers fail; private leak throws

| Case | Expect |
|---|---|
| Determinism twice on toy | deep-equal |
| Toy complete library | golden includes + gap 0; **≥1 underwear + ≥1 sleep included** |
| Gappy library | gaps ≥ 1 |
| Cold+precip facets | shell/warmth covered or gap |
| Indoor dinner AC | warmth facet |
| High outdoor + water tag | feet facets |
| Laundry true vs false | spare top counts differ |
| Stage D re-scan | warmth already on included blazer closes AC without second item when applicable |
| merge user_edited | lines identical to existing |
| merge forcePack | rebuilt user_edited false |
| Legacy `{formal:true}` | formalityOfItem → 3 via adapter |
| `validateItemAttributes` legacy-only | warnings non-empty; ok true if category set |
| `validateItemAttributes` missing category | ok false |
| `occasionNaturalKey` stable | same occ+day → same string; matches seed map keys |
| validate empty covers | not ok |
| All DAY_DEFS climate resolve | no throw |
| **Empty items** | no throw; formality gaps; `stats.warnings` has `empty_library` |
| **Empty occasions** | no throw; **empty lines** (zero underwear/sleep includes); leave_out all library; `stats.warnings` has `empty_occasions`; no `"trip:all"` |
| assertNoPrivateLeak | throws on neckline key |
| **Both inputs empty** (**A8**) | no throw; empty lines, leave_out, gaps; both warnings present |
| **`to_buy` item** (**A6**) | not a candidate; the gap it was created for stays open |
| **Stage B tie** (**A5**) | two colour families tied → alphabetically first wins; twice deep-equal |
| **`band.port_tags` water** (**A1**) | `foot_water` facet demanded; water shoe covers it, or gap |
| **`band.precip_likely`** | true → `shell` facet demanded; false → not demanded |
| **`loadClimatePack` bad band** | throws on non-finite `t_low_c` and on `t_high_c < t_low_c` |
| **merge fallback** (**A7**) | stored `user_edited` row with no `engine_version` takes the built value |
| **`formalityOfDressCode` unknown** | synthetic input only; production emits four mapped codes |

### Integration / access

| Case | Expect |
|---|---|
| Migrations 9/9; collections 31/31 | after PR2 |
| 2 packing_plans Escape B | |
| Every include line covers_occasion_ids resolve on trip | |
| Clint list/getOne blocked | |
| Kelby lists both plans | |
| pack_suitcase on B; no A cutover needed | |
| Re-seed idempotent; user_edited preserved without force | |
| Item upsert replaces attributes | legacy keys gone after seed |
| Unknown occasion key in `keyToIdMap` | seed fails closed, writes nothing |
| Two plan rows for one natural key | ops stops and reports both ids (K20) |
| Superuser create without `created_by` | refused (`pb/pb_hooks/denorm.pb.js:33`) |

---

## Open Questions

| # | Status | Notes |
|---|---|---|
| **Q1** Exact real closet inventory | **Open (curator)** | Seed ships recommender-complete set |
| **Q2** Laundry package on Escape? | **Resolved default** | `prefs.laundry = false` |
| **Q3** Live weather before sail? | **Resolved** | Curated twin pack (K5) |
| **Q4** Intentional production gaps? | **Resolved** | No — zero gaps production |
| **Q5** Pack remediation 7 vs 14? | **Resolved default** | **7** |
| **Q6** New collection vs items-only | **Resolved** | packing_plans (K1) |
| **Q7** Brief number 06 vs 07 | **Resolved** | **Brief 07** (HANDOFF / UI 06) |
| **Q8** Line-level merge | **Resolved** | Cash preserve-all v1 (K10) |

---

## Ask Kelby before you

1. Do **not** put packing plans or garment lists on Scope A.
2. Do **not** implement neckline / private module rules in packing.
3. Do **not** call paid weather or clothing APIs without approval.
4. Do **not** generate outfit rows in this brief.
5. Do **not** prune user items on re-seed by default.
6. Do **not** overwrite `docs/design-brief-06-ui-appearance.md` or `build-brief-06-ui-appearance.md`.
7. Do **not** invent partial merge when `user_edited` — preserve entire plan (K10).
8. If real closet data arrives, map into attributes convention — do not redesign grain.

---

## PR Plan

Ordered, mergeable. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green (twin + coverage floors).

### PR1a — Climate twin + formality helpers

| | |
|---|---|
| **Title** | Add packing climate pack twin and formality helpers |
| **Files** | `data/packing_climate/packs/2026.08.1.json`, `data/packing_climate/README.md`, `pb/pb_hooks/packing_climate_pack.js`, `tools/sync-packing-climate.mjs`, `pb/pb_hooks/packing_lib.js` (helpers: loadClimatePack, formality*, normalizeItemAttributes, validateItemAttributes, CATEGORY_DEFAULTS, resolveClimateForDay, occasionNaturalKey), `tests/packing/climate.test.js`, `tests/packing/formality.test.js`, **`tools/verify.ps1`** (twin step + test paths) |
| **Depends on** | None |
| **Description** | Cash/entry twin pattern. Fail-closed sync. Resolve climate for every Escape DAY_DEFS date. Formality scale + legacy adapter. No full recommend yet. Migrations still 8/8. |

### PR1b — recommendPacking ordered algorithm + toy golden

| | |
|---|---|
| **Title** | Implement deterministic packing recommend with toy golden |
| **Files** | `pb/pb_hooks/packing_lib.js` (stages A–J incl. F3/F4 underwear/sleep, constants, validatePlanDraft, assertNoPrivateLeak, mapOccasionKeysToIds), `tests/packing/recommend_toy.test.js`, `tests/packing/toy_fixture.js` |
| **Depends on** | PR1a |
| **Description** | K9 ordered stages + facet table + scores + staple spares. Toy ≤8 occasions / ≤15 items golden frozen (includes underwear+sleep). Gappy + empty items + empty occasions cases. Determinism test. Full Escape zero-gap **not** required here. |

### PR1c — merge + pack prompts

| | |
|---|---|
| **Title** | Packing plan merge (cash-identical) and pack task prompts |
| **Files** | `packing_lib.js` (mergePackingPlan, summarize*, build*Prompt), `tests/packing/merge.test.js`, `tests/packing/prompts.test.js`, `tests/packing/validate.test.js` |
| **Depends on** | PR1b |
| **Description** | K10 preserve-all. Prompts require pack_scope_id. Private leak + empty covers validation. |

*Note: PR1a–1c may squash to one PR only if all three land green together; default is three reviewable PRs.*

### PR2 — Migration 009 + access + isolation

| | |
|---|---|
| **Title** | Add packing_plans collection (T1) and access coverage |
| **Files** | `pb/pb_migrations/009_packing_plans.js`, `docs/access-control-contract.md`, catalog/scope_lib AFTER_WRITE (trip+traveler exists), `tests/access/isolation.test.js` |
| **Depends on** | Prefer after PR1c |
| **Description** | Collections **31/31**, migrations **9/9**. Clint blocked; Kelby both plans. |

### PR3 — Escape wardrobe seed + fixture plans

| | |
|---|---|
| **Title** | Seed Escape Kelby/Jill libraries and packing plans |
| **Files** | `tests/fixtures/reference-trip-data.js` (ITEM_DEFS canonical attrs), `tests/fixtures/reference-trip.js`, packing integration tests, occasion key→id mapping in seed path |
| **Depends on** | PR1a–c, PR2 |
| **Description** | Replace legacy formal attrs; complete libraries; recommend + map ids + insert 2 plans; assert covers_occasion_ids resolve; zero gaps; cosmetic fixture task documented. |

### PR4 — Production seed + pack tasks + ops

| | |
|---|---|
| **Title** | Production Escape packing upsert and pack-by tasks |
| **Files** | `tools/seed-escape-packing.mjs`, helpers, `tools/ops-brief07-packing.ps1` |
| **Depends on** | PR1–PR3 |
| **Description** | Idempotent ops on `:8091`; respect user_edited; pack_suitcase; packing_gaps only if needed. No outfit writes. No A→B cutover. |

### PR5 — Build brief + HANDOFF + design archive

| | |
|---|---|
| **Title** | Document Brief 07 packing recommender work order |
| **Files** | `docs/build-brief-07-packing-recommender.md`, `docs/design-brief-07-packing-recommender.md` (archive of this design), `docs/HANDOFF.md` (next slice / gate 31 **when shipped**), `README.md` |
| **Depends on** | Draft anytime after design approval; final ops after PR4 |
| **Description** | Transcribe Brief 07 K1–K24. **Never modify** `design-brief-06-ui-appearance.md` or `build-brief-06-ui-appearance.md`. Note packing = 07, UI = 06. |

**Merge order (code):** PR1a → PR1b → PR1c → PR2 → PR3 → PR4.  
**Docs:** PR5 parallel after design approval.

---

## Ops checklist (`:8091`)

1. Deploy migration 009 + packing hooks (twin loads under pb_hooks).
2. Confirm `node tools/sync-packing-climate.mjs` clean on deploy host checkout.
3. Run **one** seed: `ops-brief07-packing.ps1`.
4. Assert: 2 packing_plans; lines non-empty; covers ids resolve.
5. Assert: pack_suitcase on Scope B; Clint cannot list.
6. Assert: no outfit churn.
7. Local gate green with packing tests + twin + coverage floors.

---

## References

| Doc / code | Why |
|---|---|
| `docs/product-spec.md` §7.1–7.8, §9.7, §17.3 | Packing authority |
| `docs/HANDOFF.md` | Packing = **Brief 07**; UI = Brief 06; correction #3 |
| `docs/design-brief-06-ui-appearance.md` | Occupies Brief 06 number — do not overwrite |
| `docs/build-brief-06-ui-appearance.md` | UI work order |
| `docs/design-brief-04-cash-planner.md` | mergePlan preserve-all; pack twin culture |
| `docs/design-brief-05-trip-day-occasion.md` | Occasion contract (forward packing note was pre-UI renumber) |
| `docs/access-control-contract.md` | T1 wardrobe |
| `pb/pb_hooks/cash_planner_lib.js` | mergePlan reference |
| `pb/pb_hooks/cash_defaults_pack.js` + `tools/sync-cash-defaults.mjs` | Twin pattern |
| `tools/verify.ps1` | Twin steps; coverage floors; explicit tests |
| `pb/pb_migrations/002_collections.js` | items/outfits schema |
| `pb/pb_hooks/catalog.js` | outfits non-parent |
| `tests/fixtures/reference-trip.js` | Legacy item attrs to replace |

Architecture claims verified against the tree on 2026-08-12/13 (migrations 001–008, UI Brief 06 files, HANDOFF Brief 07 packing, cash merge preserve-all, entry/cash twin in verify.ps1, fixture legacy attrs, collection count 30).

---

## Appendix A — Escape climate narrative (non-normative)

Normative numbers live in `data/packing_climate/packs/2026.08.1.json`. Tests assert every DAY_DEFS day resolves.

## Appendix B — Reason string examples

- `"Navy blazer — formality 3 for 3 occasions (evening dinner, …). Color base anchor."`
- `"Packable fleece — indoor dining AC; warmth 3 mid layer."`
- `"Leave out heavy parka — Too warm for Med highs; layers cover Canada."`

## Appendix C — Why collection count may rise

Briefs 03–05 preferred zero new collections when schema already matched. Packing plan was not in `002`. Adding `packing_plans` is the smallest durable fix. Gate prints dynamic `collections N/N` — expect **31** after 009.

## Appendix D — Brief numbering map (locked)

| Brief | Subject |
|---|---|
| 01–05 | Server foundation → timeline |
| **06** | A01 visual core (UI) |
| **06b** | A01 registration/store/sync/installer |
| **07** | **Packing recommender (this document)** |
| later | Outfits, ports, offline pre-download, … |

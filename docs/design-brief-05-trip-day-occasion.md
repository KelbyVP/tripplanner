# Design: Brief 05 — Trip / Day / Occasion Model (product-spec §3)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 05 (trip / day / occasion model) |
| **Project** | TripPlanner — Android (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-12 |
| **Revised** | 2026-08-12 (review round 1 — verify.ps1 path, cash K17/K18 reuse, HH:MM parse, T5 places offline, drop activity.currency) |
| **Status** | Draft |
| **Depends on** | Briefs 01–04 **code complete** (access, reminders/FCM, entry, cash planner). Gate green locally. |
| **Reference trip** | Norwegian Escape, 2026-09-26 → 2026-10-12, reservation `65851725` |
| **Gate today** | `PASS migrations 7/7 collections 30/30 ruled assertions 129/129` (local `verify.ps1`) |
| **Production** | SERVER-2019 `:8091` — **depends on Brief 04 deploy complete** before cash cutover ops. Pure/fixture Brief 05 work does **not** block on production cash state. Confirm live cash Scope B + K21 before any cash rebuild tied to timeline seed. |

This document locks what Brief 05 **builds** (seed completeness, pure helpers, Escape occasion graph, validation, denorm invariants) versus the schema that already exists. It is detailed enough that `D:\projects\tripplanner\docs\build-brief-05-trip-day-occasion.md` can be written largely by transcription.

**Key Decision numbering:** All **K1–K22** in this document are **Brief 05** decisions. Cross-brief refs always use the full form, e.g. **Brief 04 K18 (port-day counts)** vs **Brief 05 K18 (AFTER_WRITE)**. Build brief must keep that prefix.

**Offline (v1, locked):** offline = last synced **scoped timeline rows** the device may read: `trips`, `segments`, `days`, `occasions`, `activities` (Scope A for Escape), plus private `outfits` for member scopes. **`places` is T5 server-only** — not client-listed/synced under current rules (access-control-contract §4 T5 / §7.2). Device shows place meaning via `activities.name` and occasion `label` until a §7.2 reference route exists. No on-device pure recompute required for sailing readiness. Packing and outfit **generation** stay out of Brief 05; the **contract** for outfits-on-occasions ships.

---

## Overview

Briefs 01–04 shipped access control, reminders, entry requirements, and the cash planner. Product-spec §17.3 ranks **trip / day / occasion model (§3)** next: packing, ports, wardrobe, and outfits all hang off a thick occasion graph. HANDOFF correction #4 is explicit: **a day holds several occasions**, each with its own dress code, exposure, and activity level — not one outfit per day.

The collections already exist (`trips`, `segments`, `days`, `occasions`, `activities`, `places`, `outfits` in `D:\projects\tripplanner\pb\pb_migrations\002_collections.js`). Escape **days** are sparse (12 of 17 calendar days). Occasions/activities in the fixture are **three sample rows**, not a product graph. Cash planner already accepts optional `cash_required` activities (`cash_planner_lib.js`) but production seed has almost none.

**Default stance (locked):** complete Escape day calendar + curated occasion/activity seed + pure timeline helpers + thin validation/denorm fixes on **existing** collections. **No new collections.** Trip timeline stays on **Scope A**. Outfit rows stay private (Scope B / D / E) and must **not** inherit occasion scope. Leave outfit generation and packing recommender to later briefs; leave a clean hook for cash recompute from `activities.cash_required`.

---

## Background & Motivation

### Current state (Briefs 01–04)

| Piece | Path / behavior |
|---|---|
| Schema | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — trips T1, segments T1, days T1, places T5 (unscoped), occasions T1, activities T1, outfits T1 |
| Parent denorm | `D:\projects\tripplanner\pb\pb_hooks\catalog.js` `PARENT_OF`: segments←trip, days←trip, occasions←day, activities←occasion, **outfits←occasion** |
| Denorm hooks | `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` — on create, copy parent scope; scope immutable after create |
| Escape days | `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` → `DAY_DEFS` — **12 rows**, ports + embark/disembark + **one** sea sample |
| Escape occasions | `D:\projects\tripplanner\tests\fixtures\reference-trip.js` — **3** occasions (PD excursion + dinner, one sea show), **2** activities |
| Segments | Fixture seeds sail `2026-09-26`→`2026-10-12` + flight home TBD |
| Cash activity hook | `cash_planner_lib.js` `buildCashPlans` optional `opts.activities` with `cash_required`, `country`, `cost`, `name` — **`activities` schema has no `name` field today** |
| Entry / cash consumers | `entry_rules_lib.js`, `cash_planner_lib.js` walk **days**, not occasions |
| Access | `D:\projects\tripplanner\docs\access-control-contract.md` — timeline collections T1; re-parenting note §1 |
| Gate | `D:\projects\tripplanner\tools\verify.ps1` |
| Outfit fixture anomaly | Seeds outfits on **Scope B** pointing at **Scope A** occasions via superuser (denorm skips parent stamp for superuser). **Non-superuser create would force Scope A** via `PARENT_OF.outfits` — wrong for private wardrobe |

### Product requirement (authoritative)

`D:\projects\tripplanner\docs\product-spec.md` §3:

```
Trip → Segment → Day → Occasion → Activity
Occasion: day_id, kind (excursion | dinner | show | pool | transit), start, end,
          dress_code, exposure (indoor | outdoor), activity_level
Activity: occasion_id, place_id, cost, booking_ref, cash_required, status
Outfit:   occasion_id, traveler_id, item_ids[], score
```

§7.4 day view: several occasions per day, each with its own outfit line.  
§6.3 cash: “walks the planned occasions and collects each cash need” (Brief 04 deferred full walk; Brief 05 thickens the graph so the thin activity hook becomes real).  
§17.3 priority 3: this model unblocks packing and ports.

### Escape stress (why sparse data fails)

From product-spec §9.7 and published Escape itinerary (16 nights NY→BCN):

- **17 calendar days** (2026-09-26 … 2026-10-12 inclusive).
- ~**6 sea days**, multiple port days, embark + disembark.
- Two climates (cool Canada / warm Med) → packing needs **per-occasion** dress and exposure, not one row per port.
- First Schengen entry at **Ponta Delgada** (entry Brief 03 already keys off day.country; calendar completeness must not silently move that date without curator check).
- Cash planner port-day counts (K18) use `kind ∈ {port, disembark}` — filling sea days must not change those counts.

### Pain points Brief 05 must close

1. **Schema exists; product graph does not.** Three occasions cannot drive packing or a day view.
2. **Sparse `DAY_DEFS`.** Missing sea days break “every calendar day has a row” for journal filing, DeviceClock later, and day-index UX.
3. **No human labels.** Occasions have `kind` only; product UI needs “Snorkel excursion”, “Main dining”, etc. Activities lack `name` though cash lib reads `act.name`.
4. **Outfit denorm is wrong for private wardrobe.** `PARENT_OF.outfits → occasion` forces trip Scope A on normal creates; wardrobe is Scope B (HANDOFF scopes).
5. **Cash still mostly pack-heuristic.** Thin `cash_required` activities on port days give Brief 04’s activity path real Escape data.
6. **Deadline.** Ship sails **2026-09-26**. Packing (priority 4) needs this graph within ~two weeks of sail.

---

## Goals & Non-Goals

### Goals

1. **Complete Escape calendar** — one `days` row per calendar date from trip.start through trip.end (17 rows for Escape).
2. **Curated Escape occasion graph** — realistic multi-occasion days (port / sea / embark / disembark templates) as seed data, Scope A.
3. **Activities where useful** — booked/planned activities with optional `cash_required` + place links; expand Escape `places`.
4. **Pure timeline library** — query/order/validate helpers with no DB/network/clock; tests under `tests/timeline/`.
5. **Minimal schema fields** only as needed for labels and cash/packing contracts — **no new collections** (count stays **30**).
6. **Lock outfit scope contract** — outfits hang off occasions by relation; scope stays private (not parent-copied from occasion).
7. **Thin cash bridge** — seed enough `cash_required` activities that `buildCashPlans({ activities })` is exercised; optional ops re-seed does not force auto-overwrite of `user_edited` plans.
8. **Validation / denorm integrity** — parent scope for timeline children; AFTER_WRITE checks for broken parent links.
9. **Gate green** with expected / edge / error tests; production seed path for `:8091`.
10. **Packing-ready contract** — document inputs later packing will read (occasion list + dress_code + exposure + activity_level + day weather place).

### Non-Goals (out of Brief 05)

- Full packing recommender or outfit generation / scoring (§7.2–7.4 product work).
- Return-to-ship alerts, offline maps, live GPS (§6.4).
- Qt/QML day-view polish (data + pure lib ship first).
- Flight sandbox completion (flight segment may stay operator TBD).
- Weather forecast ingestion.
- NCL shore-excursion live catalog scrape or paid APIs.
- Private per-couple **occasion** forks (timeline is trip-shared; private **outfits** hang off shared occasions).
- Changing FCM privacy, cash_order scope (Brief 04 K15/K21 stay).
- DeviceClock solver implementation (segment + days remain enough inputs).
- Clint/Dawnell private wardrobe graphs (fixture isolation rows only as needed).

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **No new collections.** Reuse trips / segments / days / occasions / activities / places / outfits. Collection count stays **30**. | Schema already matches product-spec §3. Avoid dual sources of truth. |
| **K2** | **Brief 05 delivers data completeness + pure helpers + validation, not a new domain subsystem.** | Collections and T1 rules exist; product gap is seed + query API + denorm fix. |
| **K3** | **Trip timeline ownership = Scope A (trip-shared).** `trips`, `segments`, `days`, `occasions`, `activities` for Escape production live on Scope A. | All four travelers share itinerary; ports and times are not private. Matches fixture and enabled_modules `timeline` on A. |
| **K4** | **Outfits (and later packing choices) are private-scope.** Relation `outfit.occasion` may point at a Scope A occasion; `outfit.scope` is B (couple) or D/E (personal). **Remove `outfits` from `PARENT_OF`.** On create, client supplies scope; hook verifies membership (same path as other non-parented T1 rows). | HANDOFF correction #4 + wardrobe on Scope B. Parent-copy would leak couple outfits to Scope A members (Clint/Dawnell). Superuser seed already depends on cross-scope pointer. |
| **K5** | **Activities stay parented to occasion → Scope A.** Shared bookings and cash-relevant shore costs are trip-visible. | Cash plans remain Scope B; activity rows are inputs the couple planner may read, not the bank-order task surface. |
| **K6** | **Complete calendar: one day row per date from `trip.start` through `trip.end` inclusive.** Escape = **17** days. Insert missing **sea** days. Do not invent ports. | Journal, packing, and “today” UX need continuous days. Sea days carry pool/dinner/show occasions. |
| **K7** | **Port / embark / disembark dates: product-spec + existing `DAY_DEFS` are authority unless Kelby supplies NCL confirmation overrides.** Published third-party itineraries may differ by one day (e.g. Azores). **Do not shift first Schengen entry date without re-checking Brief 03 entry tasks.** Fill only the gaps (sea days between known ports). | Entry fire dates and user trust. Sparse→dense expansion preserves known port rows. |
| **K8** | **Occasion templates by day.kind (curated seed, not runtime generator required on server for v1).** Seed expands templates into concrete rows. Pure helper may expose `defaultOccasionsForDayKind(kind)` for tests and future “add day” UI. | Predictable Escape graph; editors may edit after seed. |
| **K9** | **Minimum fields to add (migration 008):** `occasions.label` (text, optional, max 120); `activities.name` (text, optional, max 120). **Do not add `activities.currency` in Brief 05.** **No** `days.segment`. | Labels for UI/packing; cash lib already expects `act.name`. Currency for cash lines comes from day/pack country path in `buildCashPlans` — a schema-only currency field without a consumer is incomplete (review). Segment on day is DeviceClock polish — defer. |
| **K10** | **Occasion kind enum stays schema values:** `excursion \| dinner \| show \| pool \| transit \| lunch \| other`. Product §3 lists a subset; schema already has `lunch`/`other` — keep them. | No migration churn on select values. |
| **K11** | **Dress code strings are free text (not a closed enum) for v1.** Escape seed uses a small vocabulary: `casual`, `smart casual`, `evening`, `active / sportswear`. NCL Freestyle has no mandatory formal night; seed optional “evening” dinners for packing pressure, not legal formality. | Avoid over-modeling; packing scores formality later. |
| **K12** | **Time fields stay text ship-local** (`start`/`end` on occasions). **Canonical form is zero-padded `HH:MM` (24h).** `validateOccasion` **parses to minutes** (or requires `^\d{2}:\d{2}$`); reject malformed when either bound is set; compare as minutes so `"09:00"` vs `"10:00"` is correct (string compare of unpadded `"9:00"` is forbidden as the sole rule). Seed + templates always emit zero-padded times. No timezone column on occasion. Day holds `ship_time_offset_min` already. | Schema is free text max 32; lexicographic compare fails without pad/parse. |
| **K13** | **Ordering: sort occasions by start ascending (minutes); empty start last; stable tie-break `label` then id.** Pure helper owns order. No `sort_index` field in Brief 05. **Overlapping occasion intervals are allowed in v1** (e.g. excursion 09:00–14:00 and lunch 13:00–14:30); do not add interval-overlap validation. | Enough for day view; packing graph tolerates overlap. |
| **K14** | **Cash bridge: seed `cash_required: true` activities only where cash is plausible** (independent taxi/market/tip shells — not prepaid NCL ship excursions). Wire through existing `opts.activities`. **Country resolution reuses `cash_planner_lib.normalizeCashCountry` only** (Brief 04 K17) — never entry `normalizeCountry` (regime ids). **Port-day maps reuse `cash_planner_lib.portDaysByCountry` only** (Brief 04 K18) — do not reimplement in `timeline_lib`. **Do not auto-recompute user_edited cash plans** unless `--force-pack` / existing cash seed path. | Prevent pure-helper drift on aliases (`Gibraltar` → `UK territory`) and port+disembark rules. |
| **K15** | **Places: expand Escape port/attraction places (T5) for admin/seed only** — PD, Halifax, Sydney, Madeira, Gibraltar, Motril, Melilla, Ibiza, Palma, Barcelona, New York. Link activities via `place` where concrete. **T5 stays server-only** (all API rules null). Expanding places does **not** put them on traveler devices. Offline labels come from `activities.name` / occasion `label`. | Sparse places today; §7.2 route out of Brief 05. |
| **K16** | **Segments: lock sail segment as Escape primary; keep homebound flight segment with operator TBD.** No new segment kinds. No days→segment relation in Brief 05. | Fixture already correct shape; DeviceClock uses segment today. |
| **K17** | **Pure library `timeline_lib.js`** — no DB, no network, no clock. Pass plain objects. Mirror entry/cash pure culture. **May `require`/`import` cash_planner_lib for normalize + portDays only** (or inject those two functions) — no second country table. | Testable; single source for cash geography. |
| **K18** | **Brief 05 K18 (AFTER_WRITE validation)** — occasion.day exists and scope matches day.scope; activity.occasion exists and scope matches occasion.scope. Outfit: occasion exists; **no** scope equality with occasion; non-parent create path membership via existing denorm. **Not** Brief 04 K18 (port-day counts). | Closes silent orphan / cross-trip links. Naming collision with Brief 04 K18 — always prefix brief number. |
| **K19** | **Re-parent occasion to another day:** allowed if same scope as target day (Escape: all Scope A). Scope field immutable — day move within Scope A does not change scope. **Reject** re-parent to a day with different scope (AFTER_WRITE → 400). | access-control-contract re-parenting risk. |
| **K20** | **Offline v1 = synced scoped timeline rows only** (`trips`/`segments`/`days`/`occasions`/`activities` + member `outfits`). **Not** T5 `places`. Pack templates not required on device. Pure lib server/tests. | Mid-Atlantic needs day+occasion graph after pre-departure sync. |
| **K21** | **Production seed is idempotent upsert by natural key**, single-threaded ops (no concurrent seed writers). Day key `(trip, date)`; occasion `(day, kind, start, label)`; activity `(occasion, name)`. **No new seed_key field.** **No unique DB indexes in Brief 05** (same pattern as other seeds). Ops logs created/updated/skipped; loose filters must still set all natural-key fields on every seed row. Optional later: unique index on days `(trip, date)` — not required to ship. | Race under multi-writer can duplicate ~70 occasions; ops is one writer. |
| **K22** | **Qt UI out of scope.** Minimum surface: seeded rows + pure tests + isolation still green. | Same pattern as Briefs 03–04. |

---

## Proposed Design

### High-level architecture

```mermaid
flowchart TB
  subgraph scopeA [Scope A — trip shared]
    Trip[trips]
    Seg[segments sail + flight]
    Days[days 17 calendar rows]
    Occ[occasions multi per day]
    Act[activities]
    Places[places T5 unscoped]
  end

  subgraph scopeB [Scope B — couple private]
    Outfits[outfits → occasion_id]
    Cash[cash_plans Brief 04]
  end

  subgraph pure [Pure libs — no DB]
    TL[timeline_lib.js]
    CashLib[cash_planner_lib.js]
    Entry[entry_rules_lib.js]
  end

  Trip --> Seg
  Trip --> Days
  Days --> Occ
  Occ --> Act
  Act --> Places
  Occ -.->|relation only| Outfits
  Days --> Entry
  Days --> CashLib
  Act -->|cash_required + country| CashLib
  Days --> TL
  Occ --> TL
  Act --> TL
```

### Entity graph (product §3)

```mermaid
erDiagram
  TRIP ||--o{ SEGMENT : has
  TRIP ||--o{ DAY : has
  DAY ||--o{ OCCASION : has
  OCCASION ||--o{ ACTIVITY : has
  OCCASION ||--o{ OUTFIT : "referenced by (cross-scope)"
  ACTIVITY }o--o| PLACE : at
  DAY {
    date date
    kind embark_port_sea_disembark
    port_name text
    country text
    currency text
  }
  OCCASION {
    label text
    kind select
    start text
    end text
    dress_code text
    exposure select
    activity_level select
  }
  ACTIVITY {
    name text
    cost number
    cash_required bool
    status select
    booking_ref text
  }
```

### Complete Escape calendar (K6 / K7)

**Expand** `DAY_DEFS` to every date 2026-09-26 … 2026-10-12. **Preserve** existing port/embark/disembark rows’ dates and countries from today’s fixture unless Kelby overrides.

| Date | kind | port_name | country | currency | Notes |
|---|---|---|---|---|---|
| 2026-09-26 | embark | New York | USA | USD | existing |
| 2026-09-27 | sea | Atlantic | | | **new** |
| 2026-09-28 | port | Halifax | Canada | CAD | existing |
| 2026-09-29 | port | Sydney NS | Canada | CAD | existing |
| 2026-09-30 | sea | Atlantic crossing | | | **new** |
| 2026-10-01 | sea | Atlantic crossing | | | existing sample kept |
| 2026-10-02 | sea | Atlantic crossing | | | **new** |
| 2026-10-03 | sea | Atlantic crossing | | | **new** (if first Azores stays 10-04) |
| 2026-10-04 | port | Ponta Delgada | Portugal | EUR | existing — **first Schengen** |
| 2026-10-05 | sea | | | | **new** |
| 2026-10-06 | port | Madeira | Portugal | EUR | existing |
| 2026-10-07 | port | Gibraltar | UK territory | GBP | existing |
| 2026-10-08 | port | Motril | Spain | EUR | existing |
| 2026-10-09 | port | Melilla | Spain | EUR | existing |
| 2026-10-10 | port | Ibiza | Spain | EUR | existing |
| 2026-10-11 | port | Palma de Mallorca | Spain | EUR | existing |
| 2026-10-12 | disembark | Barcelona | Spain | EUR | existing |

**Port-day cash counts (Brief 04 K18) after expansion:** Canada 2, Portugal 2, UK territory 1, Spain 5, USA 0 — **unchanged** (sea/embark never count).

**Curator note:** if NCL confirmation shows Ponta Delgada on 2026-10-03, move that port row and re-run entry seed; do not invent a second Azores day.

### Occasion templates (K8)

Templates are data in pure lib / seed module. Seed materializes them per Escape day. Editors may delete or edit rows after seed.

#### Port day (default)

| # | kind | label (example) | start–end | dress_code | exposure | activity_level |
|---|---|---|---|---|---|---|
| 1 | transit | Ashore / tender | 08:00–09:00 | casual | mixed | moderate |
| 2 | excursion | Port time / excursion | 09:00–14:00 | active / sportswear | outdoor | high |
| 3 | lunch | Lunch ashore | 13:00–14:30 | casual | mixed | low |
| 4 | transit | Return to ship | 15:00–16:30 | casual | mixed | moderate |
| 5 | dinner | Dinner onboard | 18:30–21:00 | smart casual | indoor | low |
| 6 | show | Evening entertainment | 20:30–22:00 | smart casual | indoor | low |

**Overlap (locked):** excursion and lunch intervals may overlap (09:00–14:00 vs 13:00–14:30). **Allowed in v1.** Sort by start only; no interval-overlap validation (K13).

**Tune per port in seed (curated, not blind clone):**

- **Short call / early all-aboard:** drop lunch or shorten excursion.
- **Gibraltar:** excursion outdoor high; note GBP cash activity optional.
- **Ponta Delgada:** keep excursion; first Schengen day — no extra occasion kind for EES (entry tasks already cover).
- **Long call (e.g. Motril):** keep full set; optional second outdoor block as `other` / second excursion only if curated.

#### Sea day

| # | kind | label | start–end | dress_code | exposure | activity_level |
|---|---|---|---|---|---|---|
| 1 | pool | Pool / open deck | 10:00–16:00 | casual | outdoor | low |
| 2 | dinner | Dinner onboard | 18:30–21:00 | smart casual | indoor | low |
| 3 | show | Show / theater | 20:00–21:30 | evening *or* smart casual | indoor | low |

\*Seed **two** Atlantic sea nights with `dress_code: "evening"` (packing pressure). Others `smart casual`. NCL Freestyle — not formal-mandatory.

#### Embark

| # | kind | label | start–end | dress_code | exposure | activity_level |
|---|---|---|---|---|---|---|
| 1 | transit | Embark / muster | 14:00–17:00 | casual | mixed | moderate |
| 2 | dinner | First night dinner | 18:30–21:00 | smart casual | indoor | low |

#### Disembark

| # | kind | label | start–end | dress_code | exposure | activity_level |
|---|---|---|---|---|---|---|
| 1 | transit | Disembark / transfer | 06:30–10:00 | casual | mixed | moderate |

**Do not** seed a full port excursion template on disembark.

### Activities (thin, curated)

Not every occasion needs an activity. Seed when it adds cash, place, or booking signal:

| Day | Occasion | Activity name | cash_required | notes |
|---|---|---|---|---|
| Halifax | excursion | Independent waterfront walk | false | optional |
| Sydney NS | excursion | Port explore | false | |
| Ponta Delgada | excursion | NCL or independent Azores | false | keep sample booking_ref shape |
| Ponta Delgada | lunch | Café / market | **true** | EUR cash shell |
| Madeira | excursion | Funchal / cable car class | false | |
| Gibraltar | excursion | Rock / town | false | |
| Gibraltar | transit | Taxi / cable cash buffer | **true** | GBP |
| Motril / Melilla / Ibiza / Palma | lunch or transit | Shore cash buffer | **true** (1–2 ports) | EUR — do not spam every port |
| Sea show nights | show | Theater | false | no cash |

`country` for cash planner is **not** stored on activity; pure bridge resolves:

```
activity → occasion → day → day.country
  → cash_planner_lib.normalizeCashCountry(day.country)   // Brief 04 K17 only
```

**Never** call entry `normalizeCountry` here (returns regime ids `schengen` / `canada` / `gibraltar`). Output country on `activitiesForCash` rows is a **cash pack key** (or `""`), safe as `opts.activities[].country` for `buildCashPlans`.

### Segments (K16)

| Segment | kind | start | end | operator |
|---|---|---|---|---|
| Sail | sail | 2026-09-26 | 2026-10-12 | Norwegian Cruise Line |
| Homebound | flight | 2026-10-12 | 2026-10-13 | TBD homebound |

No additional segments in Brief 05. Flight sandbox remains non-goal.

### Pure library API (`timeline_lib.js`)

Path: `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js`  
Tests: `D:\projects\tripplanner\tests\timeline\timeline.test.js`  
**Gate:** `tools/verify.ps1` must pass this file **by explicit path** (see PR1) — the gate does **not** glob `tests/timeline/**`.

| Export | Inputs | Output | Rules |
|---|---|---|---|
| `OCCASION_KINDS` | — | string[] | schema enum |
| `DAY_KINDS` | — | string[] | schema enum |
| `defaultOccasionsForDayKind(kind)` | day kind | occasion draft[] | templates K8; pure; times zero-padded `HH:MM` |
| `parseShipTime(str)` | string | minutes `0…1439` or `null` | accept only `^\d{2}:\d{2}$` with valid hour 00–23 and minute 00–59; unpadded → null |
| `sortOccasions(occasions)` | list | new sorted list | K13; order by `parseShipTime(start)`; null/empty last |
| `occasionsForDay(dayId, occasions)` | id, list | filtered+sorted | |
| `buildDayTimeline(day, occasions, activities)` | plains | `{ day, occasions: [{ …occ, activities[] }] }` | nest by occasion id |
| `buildTripTimeline(days, occasions, activities)` | plains | day timelines sorted by date | |
| `resolveActivityCountry(activity, occasionsById, daysById)` | | **cash pack key** or `""` | walk activity→occasion→day; then **`cash_planner_lib.normalizeCashCountry(day.country)`** (Brief 04 K17). Never entry regime ids. |
| `activitiesForCash(activities, occasions, days)` | | `{ id, name, cost, cash_required, country }[]` only where `cash_required` | `country` = pack key from `resolveActivityCountry`. **Safe as `opts.activities` for `buildCashPlans`.** No currency field. |
| `validateOccasion(occ)` | plain | `{ ok, errors[] }` | kind required; if start set, must parse; if end set, must parse; if both set, start minutes less than end minutes; exposure/level in enum if set. **Do not** raw-string-compare times. |
| `validateDay(day)` | plain | `{ ok, errors[] }` | date+kind; port kinds should have country for Escape ports |
| `assertParentScope(childScope, parentScope)` | ids | bool | for tests / hook twin |
| `expandCalendar(start, end, existingDays)` | ISO dates, partial days | full day list with gaps filled as `{ kind: "sea", … }` | **does not invent ports** |

**Do not export a second `countPortDaysByCountry` / `normalizeCashCountry`.** Tests call `cash_planner_lib.portDaysByCountry` and `normalizeCashCountry` directly. Required pure assertion: after `expandCalendar` on Escape sparse ports, `portDaysByCountry(expanded)` is **bit-identical** to `portDaysByCountry(sparse DAY_DEFS)` for CA/PT/UK territory/ES/USA (Brief 04 K18).

**Cash reuse (locked):**

```js
// timeline_lib.js (Node / hook load shape as other libs)
var cash = require("./cash_planner_lib.js") // or inject for pure unit tests

function resolveActivityCountry(activity, occasionsById, daysById) {
  // … resolve day …
  return cash.normalizeCashCountry(day.country || "")
}
```

**No `today`. No DB. No network.** (require of pure cash helpers is allowed; cash_planner_lib itself is pure.)

### Denorm / catalog changes (K4, Brief 05 K18)

**`catalog.js`:**

```js
PARENT_OF: {
  segments: { field: "trip", collection: "trips" },
  days: { field: "trip", collection: "trips" },
  occasions: { field: "day", collection: "days" },
  activities: { field: "occasion", collection: "occasions" },
  // outfits REMOVED — private scope, cross-link to shared occasion
  album_media: { field: "album", collection: "albums" },
  // …
}
```

**`AFTER_WRITE` (new checks in `scope_lib.js`):**

| Check | Collection | Rule |
|---|---|---|
| `assertOccasionDayScope` | occasions | day exists; `occasion.scope === day.scope` |
| `assertActivityOccasionScope` | activities | occasion exists; scopes equal |
| `assertOutfitOccasionExists` | outfits | occasion exists; **scopes may differ**; optional: trip consistency not required in v1 |

Register names in `catalog.js` `AFTER_WRITE` map (same pattern as `assertAlbumMediaScope`).

**Access contract §6.1 wording (locked for PR2 doc edit):**

| Path | Who sets `scope` | Check |
|---|---|---|
| **Parent path** (`PARENT_OF` entry exists) | Server stamps parent’s scope; **client scope ignored** | Parent record must exist |
| **Non-parent path** (no `PARENT_OF`, e.g. **outfits after K4**, tasks, cash_plans, …) | Client supplies `scope` | Denorm: `userInMembers` (membership). **API `createRule` remains T1 = editors.** Both must pass: member to stamp membership check; editor to pass PocketBase createRule. |
| Superuser seed | Client/seed supplies scope | Superuser branch does not reparent; still runs AFTER_WRITE |

Implementers must not “fix” only the denorm layer or only the API rule.

### Cash integration sequence

```mermaid
sequenceDiagram
  participant Seed as Escape seed
  participant Days as days Scope A
  participant Occ as occasions Scope A
  participant Act as activities cash_required
  participant PureT as timeline_lib
  participant PureC as cash_planner_lib
  participant Plans as cash_plans Scope B

  Seed->>Days: upsert 17 days
  Seed->>Occ: upsert templates
  Seed->>Act: upsert thin cash shells
  PureT->>Act: activitiesForCash(...)
  PureC->>Plans: buildCashPlans with activity lines
  Note over Plans: user_edited plans skip overwrite unless forcePack
```

Brief 05 **may** extend cash seed/ops to pass activities into `buildCashPlans` when rebuilding non-edited plans. It must not break K15 privacy or K21 cutover.

### Packing contract (forward, no implementation)

Brief 06+ packing recommender **inputs** (document only):

```
for each traveler:
  occasions[] = trip timeline occasions (Scope A)
  per occasion: kind, label, dress_code, exposure, activity_level, day.date, day.country, day.port_name
  weather[] = future
  items[] = Scope B/D/E library
output:
  packing list
  outfits[] with outfit.occasion_id + outfit.scope private
```

Brief 05 acceptance for this contract: **every Escape calendar day has ≥1 occasion** (disembark may be single transit); port days have outdoor + dinner coverage; labels non-empty on seeded rows.

### Offline contract

| Asset | On device when offline | Notes |
|---|---|---|
| `trips`, `segments`, `days` (Scope A) | **Synced** | Calendar |
| `occasions`, `activities` (Scope A) | **Synced** | Day view + cash shells; use `label` / `name` for human place meaning |
| `places` (T5) | **Not on device (v1)** | Server-only: `listRule`/`viewRule` null (`002_collections.js` T5; contract §4 / §7.2). Expand for admin seed and activity `place` relations on server. Client reference route is **out of Brief 05**. |
| `outfits` (B/D/E) | Synced per membership | May be empty until packing brief |
| Templates / pure lib | Not required on device for v1 | Graph already in rows |

**Guarantee:** After pre-departure sync, couple phones hold the full Escape **day + occasion + activity** graph offline (names/labels on those rows). Scope C also holds Scope A timeline (shared). Scope C does **not** hold Scope B outfits. Phones do **not** hold T5 `places` rows under current rules.

### Minimum surface decision

| Layer | Brief 05 |
|---|---|
| Pure `timeline_lib` + tests | **Ship** |
| Migration 008 `label` + `name` only | **Ship** |
| Denorm: outfits off PARENT_OF + AFTER_WRITE | **Ship** |
| Escape full DAY_DEFS + occasion/activity seed | **Ship** |
| Places expansion (server/seed only) | **Ship** |
| Cash `activitiesForCash` bridge + tests | **Ship** |
| Production upsert seed tool | **Ship** |
| `activities.currency` | **Defer** (not in 008) |
| T5 client list / §7.2 place route | **Defer** |
| Qt day view | **Defer** |
| Packing / outfit generation | **Defer** |
| Weather | **Defer** |

---

## API / Interface Changes

### Schema (migration `008_timeline_fields.js`)

**`occasions` — add:**

| Field | Type | Notes |
|---|---|---|
| `label` | text max 120, optional | Human title; seed fills |

**`activities` — add:**

| Field | Type | Notes |
|---|---|---|
| `name` | text max 120, optional | Cash lib + UI |

**Do not add `activities.currency` in Brief 05** (K9). Cash amount currency remains plan/day/pack path.

**No new unique indexes** for v1 (K21). Trip day list is small.  
**Down migration:** drop `label` and `name`.  
**Collection count:** 30.

### Access contract

Update `D:\projects\tripplanner\docs\access-control-contract.md`:

- §5 notes on `occasions.label`, `activities.name`.
- §5 `places` stays T5; note Brief 05 expands seed only; offline clients use activity/occasion labels.
- §6.1 rewrite for parent vs non-parent scope paths (table above): API createRule = **editors** (T1); denorm non-parent requires **membership** + explicit scope; parent path stamps parent scope and ignores client scope. **Outfits use non-parent path after K4.**
- Isolation suite: Scope C lists Scope A occasions; Scope C **cannot** list Scope B outfits that reference those occasions.

### Pure exports (required)

See table above. Re-export nothing into reminder bundle unless a future prompt needs “today’s occasion” (out of Brief 05).

### Seed / tools

| File | Role |
|---|---|
| `tests/fixtures/reference-trip-data.js` | Full `DAY_DEFS` (17 rows); optional `OCCASION_DEFS` / export templates |
| `tests/fixtures/reference-trip.js` | Seed occasions/activities/places for all days; outfits Scope B (non-parent path) |
| `tools/seed-escape-timeline.mjs` (or extend helpers) | Production `:8091` idempotent upsert: days → places (admin) → occasions → activities |
| `tools/ops-brief05-timeline.ps1` | Optional single ops entrypoint |
| `tools/verify.ps1` | **Explicit** ArgumentList entry: `tests/timeline/timeline.test.js` (and integration file if added). Update synopsis comment Briefs 01–05. **No** rely on glob. |

**Upsert algorithm (production) — single-threaded ops (K21):**

1. Find trip by reservation `65851725`.
2. For each `DAY_DEFS` row: find day by filter `(trip, date)` or create Scope A. Always set date.
3. For each planned occasion: find by filter `(day, kind, start, label)` or create. Always set all four natural-key fields (zero-padded start).
4. For each activity: find by filter `(occasion, name)` or create.
5. Do not delete user-edited extras. Optional `--prune-seed` later — **not** default.
6. Log `created` / `updated` / `skipped` counts. Assume **one ops writer** (no concurrent seed jobs).

---

## Data Model Changes

### Before (Escape fixture)

- 12 days (gaps between ports).
- 3 occasions, 2 activities.
- 2 places.
- Outfits parented in catalog (wrong for private).

### After (Brief 05)

- 17 days continuous.
- ~60–90 occasions (port×~6 + sea×~3 + embark/disembark) — curated, not random.
- ~10–20 activities (mostly non-cash; few cash_required).
- ~10+ places.
- `label` / `name` fields populated on seed rows.
- Outfits denorm fixed.

### Migration strategy

1. Land migration 008 (additive fields).
2. Deploy hooks (catalog + AFTER_WRITE).
3. Run timeline seed on `:8091` (idempotent).
4. Existing 3 fixture-style rows on production (if any) merge via natural key or left as duplicates once — seed should use same labels as fixture for PD excursion to collapse.

**Risk:** production may have only days from earlier seeds without occasions — seed fills forward. Harmless.

---

## Alternatives Considered

### A1 — New collections (`day_templates`, `occasion_templates`)

**Reject for v1.** Templates as pure JS/JSON in repo suffice; avoids rules/sync surface.

### A2 — Generate occasions at runtime in cron from day.kind only

**Reject as sole approach.** Editors need stable rows to attach bookings, outfits, and cash. Templates may help create; **rows** are source of truth.

### A3 — Private occasions per couple (Scope B timeline)

**Reject for Escape v1.** Splits itinerary; doubles seed; breaks shared port planning. Private **outfits** on shared occasions are enough.

### A4 — Keep outfits in PARENT_OF (force Scope A outfits)

**Reject.** Leaks wardrobe to all trip members; contradicts Scope B wardrobe module.

### A5 — Schema-only brief (no Escape seed)

**Reject.** Priority 3 exists to unblock packing with real Escape data before sail.

### A6 — Full NCL excursion SKU import

**Reject.** Money/scrape; curated labels enough for packing dress codes.

### A7 — Add `days.segment` + ship clock table now

**Reject for Brief 05.** DeviceClock already points at segment; day offsets exist. Avoid scope creep.

### A8 — Closed dress_code enum migration

**Reject for v1.** Free text + seed vocabulary; enum when packing scores need it.

---

## Security & Privacy Considerations

| Threat / concern | Severity | Mitigation |
|---|---|---|
| Private outfits forced onto Scope A via denorm | **High** | K4 remove PARENT_OF.outfits; isolation test Scope C cannot read B outfits |
| Scope C writes trip occasions (OK — editor) vs private cash | Low | Occasions are shared by design; cash stays B |
| Cross-trip occasion/day link | Medium | AFTER_WRITE parent existence + scope match for timeline children |
| Re-parent occasion to other scope’s day | Medium | K19 reject scope mismatch |
| T5 places client-listable | Low | Rules stay null; seed/admin only; offline labels on activities/occasions |
| Seed wipe of user edits | Medium | Idempotent upsert; no default prune; single-threaded ops |
| Cash activity amounts on Scope A | Low | Costs on activities are trip-visible by design; **bank-order amounts** stay Scope B tasks/plans (Brief 04) |

---

## Observability

| Signal | Where |
|---|---|
| Gate | `tools\verify.ps1` PASS with timeline tests |
| Day count | Escape trip days length **17** |
| Occasion count | per-day ≥1; port days ≥ outdoor + dinner |
| Isolation | C sees A occasions; C does not see B outfits |
| Cash bridge | pure test: `activitiesForCash` → country CAD/EUR/GBP |
| Ops | seed script logs created/updated/skipped counts |

---

## Rollout Plan

1. PR stack; each leaves `D:\projects\tripplanner\tools\verify.ps1` green.
2. Deploy migration 008 + hook catalog/denorm changes to SERVER-2019 **`:8091`**.
3. Run timeline seed (days → places → occasions → activities).
4. Confirm day count 17; spot-check PD occasions; confirm outfits still Scope B.
5. Optional: rebuild cash plans **only** if not `user_edited`, passing `activitiesForCash` output.
6. No FCM changes.

**Rollback:** prior hooks restore PARENT_OF.outfits (not desirable); migration down drops label/name; delete seeded occasions/activities if needed. Days expansion is low risk (additive sea rows).

### Risk register

| Risk | Severity | Mitigation |
|---|---|---|
| Outfit denorm change breaks create path | **High** | Explicit tests: B editor creates outfit on A occasion; scope stays B |
| Shifting port dates break entry tasks | **High** | K7 preserve DAY_DEFS port dates |
| Sea-day flood confuses cash port counts | Medium | Brief 04 K18 via `portDaysByCountry` only; pure pin bit-identical map |
| Country rule fork (timeline vs cash) | **High** | K14/K17: reuse cash normalize only |
| Unpadded time false validate | Medium | K12 parseShipTime |
| Duplicate occasions on re-seed | Medium | Natural-key upsert; single-threaded ops; no unique index v1 |
| Over-template port days (noise) | Low | Curate long/short ports; editors delete |
| `activities.name` missing breaks cash labels | Medium | Migration + seed names |
| Gate skips timeline tests | **High** | PR1 explicit `tests/timeline/timeline.test.js` in ArgumentList |
| Gate assertion count drift | Low | verify.ps1 honest counts |

---

## Test Plan

### Pure — `tests/timeline/timeline.test.js` (explicit in `verify.ps1`)

| Case | Expect |
|---|---|
| `expandCalendar` Escape start/end + sparse ports | 17 days; ports preserved; gaps `sea` |
| **`cash.portDaysByCountry(expanded)` vs sparse** | **Bit-identical** CA2 PT2 UK territory1 ES5 USA0 (Brief 04 K18) |
| `normalizeCashCountry("Gibraltar")` used via resolve | `UK territory` (not entry `gibraltar`) |
| `defaultOccasionsForDayKind("port")` | includes excursion + dinner + transit; times zero-padded |
| `defaultOccasionsForDayKind("sea")` | pool + dinner + show |
| `defaultOccasionsForDayKind("disembark")` | single transit-like set; no excursion required |
| `sortOccasions` by start | ordered by minutes; empty start last |
| `parseShipTime("9:00")` | null (unpadded rejected) |
| `parseShipTime("09:00")` | 540 |
| `validateOccasion` end before start (padded) | errors |
| `validateOccasion` unpadded start | errors |
| `validateOccasion` bad exposure | errors |
| `activitiesForCash` resolves country via chain | PD lunch → `Portugal` pack key |
| `activitiesForCash` output passable to `buildCashPlans` opts | operator lines; no throw |
| `activitiesForCash` skips cash_required false | |
| Missing parent ids | empty country / skip; no throw |
| Template kind ⊆ schema enum | |
| Overlapping port times still validate ok | no overlap error |

### Integration / fixture / access

| Case | Expect |
|---|---|
| Seed reference trip day count | 17 |
| Every day has ≥1 occasion | |
| Port days have outdoor exposure occasion | |
| Isolation: outsider sees no Scope A Escape rows | existing |
| Isolation: Clint lists A occasions | yes |
| **(3) Isolation: Clint cannot list Scope B outfits** that reference A occasions | yes |
| **(2) Non-superuser Kelby** (`authWithPassword`) creates outfit `scope=B`, `occasion`=A row | **stored scope remains B** (denorm fix; not superuser path) |
| **(1) Editor updates `occasion.day`** to a day whose `scope` ≠ occasion.scope | **400** (Brief 05 K19) |
| Create occasion without day | fail |
| Activity name field round-trip | ok |
| Cash: sample cash_required → `activitiesForCash` → `buildCashPlans` lines | bridge test |
| Migrations 8/8; collections 30 | |

### Access / gate

- Isolation cases (1)(2)(3) above are **acceptance** for PR2 — fixture seed is superuser and skips parent stamp; (2) **must** use real user session.
- `verify.ps1` ArgumentList **must include** `tests/timeline/timeline.test.js` (and any second explicit file). Fail-closed pass/fail parse unchanged. Synopsis: Briefs 01–05.

---

## Open Questions

| # | Status | Notes |
|---|---|---|
| **Q1** Exact NCL all-aboard / port arrival times | **Open (curator)** | Seed uses approximate zero-padded ship-local times; return-to-ship brief will refine |
| **Q2** Confirm PD date vs third-party itineraries | **Open (Kelby)** | K7: keep fixture 2026-10-04 until confirmation |
| **Q3** How many “evening” sea dinners | **Resolved default** | **Two** Atlantic nights; curator may edit |
| **Q4** `activities.currency` field | **Resolved → drop** | **Not** in migration 008; cash uses country→pack (K9) |
| **Q5** Qt day list in Brief 05 | **Resolved** | None (K22) |
| **Q6** Auto cash rebuild on timeline seed | **Resolved** | **No** by default; optional flag; respect user_edited |
| **Q7** seed_key field | **Resolved** | No field; natural key upsert; no unique index v1 (K21) |
| **Q8** T5 places on device | **Resolved** | Not offline in v1; labels on activities/occasions |

No open architecture question blocks transcription after this revision. Q1–Q2 are data pins, not structure.

---

## PR Plan

Ordered, mergeable. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green.

### PR1 — Pure `timeline_lib` + unit tests (no migration)

| | |
|---|---|
| **Title** | Add pure timeline library and Escape calendar helpers |
| **Files** | `pb/pb_hooks/timeline_lib.js`, `tests/timeline/timeline.test.js`, **`tools/verify.ps1`** |
| **Depends on** | None |
| **Description** | Implement expandCalendar, templates (padded times), parseShipTime, sort, buildTripTimeline, validate*, activitiesForCash using **cash_planner_lib.normalizeCashCountry**. **Edit verify.ps1 ArgumentList** to append `"tests/timeline/timeline.test.js"` next to existing cash/entry paths; update header comment to Briefs 01–05. Pin Escape 17-day expand + **bit-identical** `portDaysByCountry` vs sparse DAY_DEFS (Brief 04 K18). Migrations still 7/7. |

### PR2 — Migration 008 + denorm/catalog outfit fix + AFTER_WRITE

| | |
|---|---|
| **Title** | Timeline field migration; fix outfit scope denorm; parent integrity checks |
| **Files** | `pb/pb_migrations/008_timeline_fields.js`, `pb/pb_hooks/catalog.js`, `pb/pb_hooks/scope_lib.js`, `docs/access-control-contract.md` (§5 fields; §6.1 parent vs non-parent; outfits non-parent), `tests/access/isolation.test.js` |
| **Depends on** | Prefer after PR1 |
| **Description** | Add `occasions.label`, `activities.name` only. Remove outfits from PARENT_OF. Register assertOccasionDayScope, assertActivityOccasionScope, assertOutfitOccasionExists. **Acceptance tests:** (1) re-parent occasion to other-scope day → 400; (2) Kelby non-superuser creates outfit B on A occasion → scope B; (3) Clint cannot list those B outfits. Gate migrations **8/8**. |

### PR3 — Escape DAY_DEFS complete + fixture occasions/activities/places

| | |
|---|---|
| **Title** | Complete Escape day calendar and occasion/activity seed graph |
| **Files** | `tests/fixtures/reference-trip-data.js`, `tests/fixtures/reference-trip.js`, fixture assertions in `tests/timeline/timeline.test.js` or access/integration, entry/cash tests if brittle on `days[i]` |
| **Depends on** | PR1–PR2 |
| **Description** | 17 DAY_DEFS rows; materialize templates; expand places (admin seed); cash_required shells; keep port dates stable (K7). **Grep/fix all `days[n]`** — prefer date-based lookup (Appendix B). |

### PR4 — Production seed tool + cash activity bridge

| | |
|---|---|
| **Title** | Production Escape timeline upsert; optional cash activity input |
| **Files** | `tools/seed-escape-timeline.mjs`, `tools/seed-escape-helpers.mjs` (shared), optional wire in cash seed to pass activitiesForCash when rebuilding, bridge test, `tools/ops-brief05-timeline.ps1` |
| **Depends on** | PR1–PR3 |
| **Description** | Idempotent single-threaded upsert on `:8091`; log created/updated/skipped; do not prune user rows; do not force cash overwrite. Confirm Brief 04 production state before any cash rebuild. |

### PR5 — Build brief + HANDOFF + design archive

| | |
|---|---|
| **Title** | Document Brief 05 trip/day/occasion work order |
| **Files** | `docs/build-brief-05-trip-day-occasion.md`, `docs/design-brief-05-trip-day-occasion.md` (copy of this design), `docs/HANDOFF.md`, `README.md` next-slice note |
| **Depends on** | **None for draft build brief** — may land **after design approval in parallel with PR1**. Prefer re-touch after PR4 for ops checklist truth. Design archive in-repo when implementation starts. |
| **Description** | Transcribe Brief 05 K1–K22 (always prefix Brief 05 vs Brief 04 K*), templates, PR stack, ops checklist, packing contract for Brief 06. Call out verify.ps1 explicit path and cash-lib reuse as non-negotiable. |

**Merge order (code):** PR1 → PR2 → PR3 → PR4.  
**Docs:** PR5 draft may merge anytime after design approval; final ops pass optional after PR4.

---

## References

| Doc / code | Why |
|---|---|
| `D:\projects\tripplanner\docs\product-spec.md` §3, §6.2–6.3, §7.1–7.4, §9.7, §17.3 | Authoritative model + Escape + priorities |
| `D:\projects\tripplanner\docs\HANDOFF.md` | Correction #4 occasions; build order |
| `D:\projects\tripplanner\docs\access-control-contract.md` §1, §4–6 | T1, denorm, re-parenting |
| `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` | Cash activity hook; K15–K21; pure-lib culture |
| `D:\projects\tripplanner\docs\build-brief-04-cash-planner.md` | Work-order style |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | Existing schema |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | PARENT_OF |
| `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` | Scope stamp / immutability |
| `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js` | activities cash_required consumer |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | DAY_DEFS |
| `D:\projects\tripplanner\tests\fixtures\reference-trip.js` | Thin occasions seed |
| `D:\projects\tripplanner\tools\verify.ps1` | Gate — **explicit** test file list (not glob) |
| `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js` | `normalizeCashCountry`, `portDaysByCountry` — sole cash geography |

Architecture claims verified against the tree on 2026-08-12 (migrations 001–007, hooks, fixtures, cash activity loop, outfit PARENT_OF hazard, T5 places server-only, verify.ps1 explicit ArgumentList).

---

## Appendix A — Escape occasion count estimate

| Day class | Count | Occasions each | Subtotal |
|---|---|---|---|
| embark | 1 | 2 | 2 |
| port | 9 | 5–6 | ~50 |
| sea | 6 | 3 | 18 |
| disembark | 1 | 1 | 1 |
| **Total** | **17** | | **~70** |

Acceptable variance ±15 after curator trim.

## Appendix B — Fixture index migration note

Today consumers use `days[4]` as Ponta Delgada (0-based index into sparse DAY_DEFS). After expansion, **indices change**. PR3 must:

1. Prefer `days.find(d => d.date === "2026-10-04")` in fixture and tests.
2. Grep for `days[\d]` and `DAY_DEFS[` assumptions in `tests/**` and fix.

Known sparse indices today (for implementers):

| Index | Date | Port |
|---|---|---|
| 0 | 09-26 | NY embark |
| 1 | 09-28 | Halifax |
| 2 | 09-29 | Sydney |
| 3 | 10-01 | sea |
| 4 | 10-04 | Ponta Delgada |
| 5 | 10-06 | Madeira |
| 6 | 10-07 | Gibraltar |
| 7 | 10-08 | Motril |
| 8 | 10-09 | Melilla |
| 9 | 10-10 | Ibiza |
| 10 | 10-11 | Palma |
| 11 | 10-12 | Barcelona |

## Appendix C — Ops checklist (`:8091`)

1. Deploy migration 008 + hooks.
2. Run **one** seed job only (single-threaded): `node tools/seed-escape-timeline.mjs` (or ops ps1).
3. Assert: 17 days; occasions present on PD and one sea day; activities with `cash_required` ≥ 1.
4. Assert: sample outfit (if any) still Scope B; Clint cannot list it.
5. Do **not** run cash force rebuild unless Kelby asks. If rebuilding cash, confirm Brief 04 Scope B plans + K21 cutover already on `:8091`.
6. Leave gate green locally after PR merge (`verify.ps1` includes `tests/timeline/timeline.test.js`).

---

## Revision Summary

**2026-08-12 review round 1** (all open issues addressed):

1. **Issue 1 (major) — verify.ps1:** PR1 must append explicit `tests/timeline/timeline.test.js` to ArgumentList; synopsis Briefs 01–05; no glob discovery.
2. **Issue 2 (major) — cash K17/K18:** `timeline_lib` reuses `cash_planner_lib.normalizeCashCountry` and `portDaysByCountry` only; no parallel country/port helpers; pure test bit-identical port maps; never entry regime ids.
3. **Issue 3 (major) — HH:MM:** `parseShipTime` requires zero-padded `HH:MM`; compare minutes; reject unpadded; seed/templates padded (K12).
4. **Issue 4 (major) — T5 places offline:** places remain server-only; offline labels from `activities.name` / occasion `label`; no member list claim.
5. **Issue 5 (minor) — currency:** drop `activities.currency` from Brief 05 / 008 (K9, Q4).
6. **Issue 6 (minor) — tests:** explicit acceptance (1) re-parent scope mismatch 400; (2) non-superuser Kelby outfit scope B; (3) Clint cannot list B outfits.
7. **Issue 7 (minor) — upsert:** single-threaded ops; natural keys fully set; no unique index in Brief 05 (K21).
8. **Issue 8 (minor) — production header:** softened to depend on Brief 04 deploy; pure work unblocked.
9. **Issue 9 (minor) — §6.1:** parent stamp vs non-parent membership + T1 editor createRule documented for outfits.
10. **Issue 10 (nit) — K18 collision:** Brief 05 K18 = AFTER_WRITE; always prefix brief number vs Brief 04 K18 port-day counts.
11. **Issue 11 (nit) — overlap:** port template overlap allowed in v1 (K13).
12. **Issue 12 (nit) — PR5:** build brief may land after design approval in parallel with PR1.

# Build Brief 05 — Trip / Day / Occasion Model

**For:** the assistant writing the code  
**Status:** ready to build  
**Owner:** Kelby (`kelbyvp@gmail.com`)  
**Written:** 2026-08-12  
**Depends on:** Build Briefs 01–04 complete (gate green; Brief 04 on production `:8091`)  
**Design:** `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` (authoritative for locked decisions **Brief 05 K1–K22**)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins** — it was revised through review (verify.ps1 path, cash
K17/K18 reuse, HH:MM parse, T5 places offline, outfit denorm).

**Key Decision numbering:** Every **K*** below is a **Brief 05** decision. Cross-brief refs
always use the full form, e.g. **Brief 04 K18 (port-day counts)** vs **Brief 05 K18
(AFTER_WRITE)**. Do not renumber.

**Offline (v1, locked):** offline = last synced **scoped** timeline rows: `trips`,
`segments`, `days`, `occasions`, `activities` (Scope A for Escape) plus private `outfits`.
**`places` is T5 server-only** — not client-synced. Labels on device come from
`activities.name` and occasion `label`. Do not require on-device pure recompute.

---

## 1. What you are building

A **complete Escape trip timeline graph** on collections that already exist:

```
Trip → Segment → Day (17 calendar rows) → Occasion (multi per day) → Activity (thin)
```

```
pure timeline_lib → expand calendar + templates + validate
seed / fixture → Scope A days + occasions + activities
catalog fix → outfits no longer inherit occasion scope
```

**No new collections.** Count stays **30**.

**Not a packing engine.** Brief 05 ships the occasion graph and the **contract** for private
outfits on shared occasions. Outfit **generation** and packing recommender are later.

**Specification:** `D:\projects\tripplanner\docs\product-spec.md` §3, §6.2–6.3, §7.1–7.4, §9.7, §17.3.  
**Access rules:** `D:\projects\tripplanner\docs\access-control-contract.md` (update §5 / §6.1 for outfits non-parent).  
**Design detail:** `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` — templates, pure API, denorm fix, PR stack, test matrix.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

Product-spec §17.3 ranks **trip / day / occasion** as pre-departure priority **3**. Packing,
ports, wardrobe, and outfits all hang off a thick occasion graph. HANDOFF correction #4:
**a day holds several occasions**, each with its own dress code, exposure, and activity
level — not one outfit per day.

Today the schema exists, but Escape is thin:

- `DAY_DEFS` has **12** of **17** calendar days (missing sea gaps).
- Fixture has **3** occasions and **2** activities, not a product graph.
- `PARENT_OF.outfits → occasion` would force private outfits onto Scope A for non-superuser
  creates — wardrobe leak to Clint/Dawnell.

This slice must ship:

1. **17** Escape day rows (fill sea gaps; **do not** move first Schengen date without Kelby).
2. Curated occasions (~70 ±15) on **Scope A** from day-kind templates.
3. Thin activities + a few `cash_required` shells for Brief 04’s activity path.
4. Pure `timeline_lib.js` + gate tests.
5. Migration 008 fields + **remove outfits from PARENT_OF** + AFTER_WRITE integrity.

---

## 3. State as of this brief — verified 2026-08-12

| Item | State |
|---|---|
| Gate (local) | `PASS migrations 7/7 collections 30/30 ruled assertions 129/129` |
| PocketBase production | SERVER-2019 `http://100.102.12.105:8091` (Tailscale only) |
| Briefs 01–04 | Shipped **and** deployed (cash Scope B + K21 verified) |
| Collections | `trips`, `segments`, `days`, `occasions`, `activities`, `places`, `outfits` already in `002_collections.js` |
| `DAY_DEFS` | Sparse 12 rows in `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` |
| Outfit denorm | `PARENT_OF.outfits` still points at occasion in `catalog.js` — **must fix** |
| Superuser credential | `Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json` (gitignored) |
| Design | `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` approved |

Build on the running instance. Leave the gate green when you stop.

---

## 4. Locked product rules (do not “improve”)

1. **No new collections.** Count stays **30**.
2. **Timeline on Scope A** — shared Escape itinerary. Not private per couple.
3. **Outfits private** — Scope B / D / E. Relation to Scope A occasion is OK. **Remove
   `outfits` from `PARENT_OF`.** Client supplies outfit scope; membership enforced.
4. **Activities stay on occasion → Scope A** (shared bookings / cash shells).
5. **17 calendar days** from start through end inclusive. Fill **sea** gaps only. Keep
   existing port dates (first Schengen = **2026-10-04** Ponta Delgada unless Kelby
   confirms a move — then re-check Brief 03 entry tasks).
6. **Templates by day.kind** — port / sea / embark / disembark (see design tables). Materialize
   at seed; do not invent a second generator stack.
7. **Migration 008 only:** `occasions.label`, `activities.name`. **No** `activities.currency`.
   **No** `days.segment`.
8. **Times:** zero-padded `HH:MM` ship-local. Parse to **minutes** for compare/sort. Reject
   unpadded when either bound is set.
9. **Overlapping occasions allowed** (excursion + lunch). Sort by start only.
10. **Cash geography:** reuse **only** `cash_planner_lib.normalizeCashCountry` and
    `portDaysByCountry` (Brief 04 K17 / Brief 04 K18). **Never** reimplement. **Never**
    use entry `normalizeCountry` (regime ids).
11. **Do not** auto-rebuild user_edited cash plans unless existing cash `--force-pack` path.
12. **Places T5** — expand for admin/seed; **not** offline on device.
13. **Seed upsert** natural keys, single-threaded ops. **No** unique index in Brief 05.
14. **verify.ps1** uses an **explicit** test file list — not globs. PR1 must **append**
    `tests/timeline/timeline.test.js` to the ArgumentList.
15. **Qt UI out of scope.**

---

## 5. The model (short)

```
days: one row per calendar date [start..end]
occasions: multi per day; kind + label + start/end + dress_code + exposure + activity_level
activities: optional; name + cash_required + cost + place
outfits: private scope → occasion_id (cross-scope pointer OK after PARENT_OF fix)
```

Pure layer (`timeline_lib.js`): **no DB, no network, no clock.**

Required exports (names may match design; behavior locked):

| Function | Role |
|---|---|
| `expandCalendar(start, end, knownDays)` | Fill sea gaps; preserve known port rows |
| `defaultOccasionsForDayKind(kind)` | Template list (zero-padded times) |
| `parseShipTime(s)` | Zero-padded `HH:MM` → minutes; reject bad |
| `sortOccasions(list)` | By start minutes; empty last |
| `buildTripTimeline(...)` | Nest days → occasions → activities |
| `validateOccasion` / day / activity | AFTER_WRITE rules (Brief 05 K18) |
| `activitiesForCash(...)` | Map to cash planner activity plains using cash_lib country helpers |

**Port-day cash counts after 17-day expand must stay:** CA 2, PT 2, UK territory 1, ES 5, USA 0.

### Templates (summary)

| Day kind | Occasions (kinds) |
|---|---|
| **port** | transit ashore, excursion, lunch, transit return, dinner, show |
| **sea** | pool, dinner, show (two Atlantic nights `dress_code: evening`) |
| **embark** | transit embark/muster, dinner |
| **disembark** | transit only (no full port set) |

Full label/time tables: design § Occasion templates.

### Cash-required activity shells (curated, not every port)

Examples (design is normative): Ponta Delgada café/market EUR; Gibraltar taxi/cable GBP;
1–2 Spanish shore buffers EUR. Prefer independent cash, not prepaid NCL ship tours.

---

## 6. The work (PR stack)

Ordered for **code**. Each PR leaves `D:\projects\tripplanner\tools\verify.ps1` green.

### Step 1 — Pure `timeline_lib` + tests (PR1)

| | |
|---|---|
| **Title** | Add pure timeline library and Escape calendar helpers |
| **Files** | `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js`  
| | `D:\projects\tripplanner\tests\timeline\timeline.test.js`  
| | `D:\projects\tripplanner\tools\verify.ps1` |
| **Depends on** | None |
| **Migrations** | Still **7/7** |

Implement pure helpers. **Require** cash geography from
`D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js` only.

**verify.ps1 (non-negotiable):** append
`"tests/timeline/timeline.test.js"` to the existing **explicit** `node --test` ArgumentList
(next to cash/entry paths). Update synopsis to Briefs 01–05. Do **not** switch to globs.

**Minimum pure tests:**

- Expand Escape sparse → **17** days; port dates unchanged
- `portDaysByCountry` on expanded days **bit-identical** to sparse `DAY_DEFS` (Brief 04 K18)
- Templates emit zero-padded times
- `parseShipTime("9:00")` rejects; `"09:00"` OK
- Sort by minutes; empty start last
- Overlapping excursion/lunch allowed
- `activitiesForCash` uses cash normalize (Gibraltar → UK territory)
- No second country alias table in timeline_lib

### Step 2 — Migration 008 + denorm + AFTER_WRITE (PR2)

| | |
|---|---|
| **Title** | Timeline fields; fix outfit scope denorm; parent integrity |
| **Files** | `D:\projects\tripplanner\pb\pb_migrations\008_timeline_fields.js`  
| | `D:\projects\tripplanner\pb\pb_hooks\catalog.js`  
| | `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js` / denorm path as needed  
| | `D:\projects\tripplanner\docs\access-control-contract.md`  
| | `D:\projects\tripplanner\tests\access\isolation.test.js` |
| **Depends on** | Prefer after PR1 |
| **Gate** | migrations **8/8**; collections still **30** |

**Schema add only:**

- `occasions.label` — text, optional, max 120  
- `activities.name` — text, optional, max 120  

**Denorm:** remove `outfits` from `PARENT_OF` in `catalog.js`. Outfit create uses client
`scope` + membership (non-parent T1 path).

**AFTER_WRITE (Brief 05 K18):**

- occasion.day exists; occasion.scope === day.scope  
- activity.occasion exists; activity.scope === occasion.scope  
- outfit.occasion exists; **no** scope equality required with occasion  
- re-parent occasion to day with **different** scope → **400**

**Acceptance tests (required):**

1. Re-parent occasion to other-scope day → 400  
2. Kelby **non-superuser** creates outfit on Scope B for Scope A occasion → scope stays B  
3. Clint cannot list those Scope B outfits  

Update access contract §5 fields and §6.1 parent vs non-parent (outfits non-parent).

### Step 3 — Escape fixture graph (PR3)

| | |
|---|---|
| **Title** | Complete Escape day calendar and occasion/activity seed graph |
| **Files** | `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js`  
| | `D:\projects\tripplanner\tests\fixtures\reference-trip.js`  
| | timeline / access tests; **fix `days[n]` index assumptions** |
| **Depends on** | PR1–PR2 |

- Expand `DAY_DEFS` to 17 rows (table in design § Complete Escape calendar).  
- Materialize templates → occasions + thin activities + places (admin seed).  
- Keep port dates stable (K7).  
- **Grep** `days[\d]` / brittle indices in `tests/**` — prefer
  `days.find(d => d.date === "2026-10-04")` (design Appendix B).  
- Isolation still green.

### Step 4 — Production seed + cash bridge (PR4)

| | |
|---|---|
| **Title** | Production Escape timeline upsert; optional cash activity input |
| **Files** | `D:\projects\tripplanner\tools\seed-escape-timeline.mjs`  
| | helpers as needed; optional cash seed wire for `activitiesForCash`  
| | `D:\projects\tripplanner\tools\ops-brief05-timeline.ps1`  
| | bridge test |
| **Depends on** | PR1–PR3 |

- Idempotent single-threaded upsert on `:8091`.  
- Natural keys: day `(trip, date)`; occasion `(day, kind, start, label)`; activity `(occasion, name)`.  
- Log created / updated / skipped.  
- Do **not** prune user-edited rows.  
- Do **not** force cash plan overwrite unless existing cash force path.  
- Confirm Brief 04 cash production state before any cash rebuild.

### Step 5 — Docs polish (PR5)

| | |
|---|---|
| **Title** | Brief 05 work order polish; HANDOFF; README |
| **Files** | This brief (already present); refresh after PR4 ops truth  
| | `D:\projects\tripplanner\docs\HANDOFF.md`  
| | `D:\projects\tripplanner\README.md` |
| **Depends on** | None for draft (this file); re-touch after PR4 optional |

#### Ops checklist — SERVER-2019 `:8091` (after PR4)

1. Deploy migration 008 + hooks (catalog denorm fix + AFTER_WRITE).  
2. Restart via `Z:\Dad\Coding\TripPlanner\tools\register-and-start.ps1 -Restart`.  
3. Confirm Health Tracker **8090** still healthy.  
4. Run `seed-escape-timeline.mjs` (or ops wrapper).  
5. Assert: **17** days for Escape; occasions count ≈ 70 ±15; all Scope A.  
6. Assert: private outfit create on B still works; Clint cannot list B outfits.  
7. Assert: Brief 04 cash_order still Scope B with amounts (no regression).  
8. Keep non-Kelby `push_tokens` off.

---

## 7. Definition of done

`D:\projects\tripplanner\tools\verify.ps1` covers this slice and still prints **one**
PASS/FAIL line.

**Done means:**

- Gate green: migrations **8/8**, collections **30/30** ruled, timeline pure + isolation pass  
- `verify.ps1` ArgumentList includes **`tests/timeline/timeline.test.js`** explicitly  
- Escape fixture: 17 days; port-day cash counts unchanged; occasion graph seeded  
- Outfits **not** in `PARENT_OF`; private create path tested  
- AFTER_WRITE rejects bad re-parent / orphan links  
- Cash lib geography reused only (no second country helper)  
- Places remain T5 server-only; no claim of offline place sync  
- Production seed idempotent; ops checklist executed or deferred with reason  
- No paid APIs; no scrapers; no temp cruft  

**Edge / required tests:** design Test Plan — do not skip denorm privacy, HH:MM parse,
calendar expand, or cash port-map identity.

---

## 8. Not in this slice

- Packing recommender / outfit generation  
- Return-to-ship alerts / live leave-by  
- Rich Qt day/occasion UI  
- Flight sandbox / homebound flight booking  
- Weather ingestion  
- NCL excursion catalog scrape or paid APIs  
- Private per-couple **occasion** forks (timeline stays shared)  
- Changing FCM or Brief 04 cash_order scope rules  
- DeviceClock solver  
- Clint/Dawnell wardrobe product graphs  

---

## 9. Ask Kelby before you

- Shift Escape port dates (especially first Schengen / Ponta Delgada)  
- Spend money on any itinerary or excursion API  
- Re-add `outfits` to `PARENT_OF` “for convenience”  
- Put T5 places into client sync without access-contract change  
- Auto-force cash plan rebuild for all users on timeline seed  
- Change the private module  

---

## 10. Working alongside others

1. Run `git status` and `D:\projects\tripplanner\tools\verify.ps1`. Do not build on red.  
2. Prefer PR order: pure → migration+denorm → fixture → production seed → docs polish.  
3. Commit in small, described steps. Full paths in notes.  
4. If gate is red when you arrive, fix it before adding Brief 05 work.  

The gate is the contract between whoever is working. Leave it green.

---

## 11. Quick path map

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` | Locked design Brief 05 K1–K22 |
| `D:\projects\tripplanner\docs\build-brief-05-trip-day-occasion.md` | This work order |
| `D:\projects\tripplanner\docs\product-spec.md` | §3 model; §17.3 priority |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1 timeline; denorm |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | Existing schema |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | PARENT_OF (fix outfits) |
| `D:\projects\tripplanner\pb\pb_hooks\cash_planner_lib.js` | Sole cash geography |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | DAY_DEFS |
| `D:\projects\tripplanner\tools\verify.ps1` | Explicit test list |
| `Z:\Dad\Coding\TripPlanner\pb\` | Production instance root |

---

## 12. Packing contract for Brief 06 (do not implement here)

Brief 06 may assume:

- Every packing decision hangs off an **occasion**, not a bare day.  
- Occasion has `dress_code`, `exposure`, `activity_level`, ordered start time.  
- Shared itinerary is Scope A; wardrobe/outfits stay private scope with occasion relation.  
- Continuous 17-day calendar exists so “what to pack for sea days” is answerable.  

---

*End of Build Brief 05.*

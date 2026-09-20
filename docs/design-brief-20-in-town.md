# Design: Brief 20 — In Town

| Field | Value |
|---|---|
| **Document** | Product spec for Build Brief 20 — In Town (group itinerary for a place: a port town or a multi-day city stay) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft (rev 8 — lunch prior-stop, AFTER_WRITE array, miniature) |
| **Depends on** | `D:\projects\tripplanner\docs\product-spec.md` §6.1–§6.2. `D:\projects\tripplanner\docs\app-spec.md` §7.3. Briefs 05, 10, 12, 13, 14, 16. TDD 01 **I2**, **I3**, **I6**. `D:\projects\tripplanner\docs\access-control-contract.md` T1 / T2 / T4 / §7.5. Phase G day-kind flags. |
| **Immediate use** | Overlay `intown` over the Ports tab (Plan destination). `--page intown`. |
| **Generation host** | Host AI channel, same shape as artwork / captions / walks. Provider registry id `spacexai`. Client never links `Qt6::Network`. |
| **Numbering** | This brief is **20**. Latest living brief on disk is `D:\projects\tripplanner\docs\design-brief-19-screening.md`. Cross-brief references use the full form, for example **Brief 13 K9**. |

This document locks In Town as a product. The K table and the PR Plan are the contract. The PR Plan is **Proposed. Not locked for execution.**

**Working name is In Town.** Overlay `intown`, `--page intown`, module `TripPlanner.InTown`, kit `InTownFit` / `assembleInTown`, home `D:\projects\tripplanner\client\intown\`. An earlier draft used a calendar-day unit and the name Day Out; Kelby rejected both (2026-09-10). Shall We, Show of Hands, and The Shortlist are rejected: they name a vote, not the place, and other screens may also vote. Alternatives **Around Town** and **On Land** stay in Alternatives only.

**Key Decision numbering:** all **K1–K48** below are **Brief 20** decisions.

**Where this brief and Brief 16 disagree, Brief 16 wins on the Ports list and the tap-to-Today sequence.** This brief does not steal `Ports.activateRow`. **Where this brief and Brief 13 disagree, Brief 13 wins on leave-by *paint*.** In Town does not call `computeLeaveBy` and does not compare to `LeaveBySnapshot.leaveByMin` (**K19**). **Where this brief and Brief 05 disagree, Brief 05 wins on Occasion/Activity as the committed diary.** The *plan* is per place; the *diary* is still per calendar day. No occasion row exists until a trip-scope **editor** accepts (**K33**).

---

## Overview

When the four of them are in a town — eight hours in Halifax, or three days in Barcelona — they need a short list of things they can actually do there, a way to say which ones they want, and one itinerary that uses the whole stay.

In Town is that screen. Each traveler does a short, city-agnostic interview once. For a **place window** (consecutive land days that share a name) the host proposes one shortlist. Each person votes **once for that place**. A kit scorer lays the winning options across the days and slots that exist — one port-call afternoon, or a three-day city with lunch and dinner each day. A trip-scope editor accepts. Today still paints ordinary per-day Occasion and Activity rows.

It is the product-spec §6.2 ranking and the app-spec §7.3 port-plan screen, generalized to a stay. It is not a directory, not a booking desk, not a map, and not a vote-named feature.

---

## Background and motivation

### Who it is for, and when it appears

Kelby, Jill, Clint, and Dawnell. Norwegian Escape, 2026-09-26 → 2026-10-12, New York → Barcelona. Brief 16 lists 11 land days (9 port + embark + disembark). In Town plans the places you spend money ashore, not the boarding morning.

A **place window** (**K23**) is a consecutive run of calendar days that all have:

1. The same non-empty `place_name` + `country`. Kit field is `InTownDay.placeName`. Wire/last-good is `DayIdentityRow.portName` (`days.place_name`) in `D:\projects\tripplanner\kit\DayIdentity.h`. Client paint uses `DayRow.portName` in `D:\projects\tripplanner\client\ITripRepository.h`. Parse minutes once at the repository boundary; kit never includes `DayRow`.
2. Day-kind flag `is_moving == false`.
3. Day-kind flag `spends_local_cash == true`.

Flags come from `D:\projects\tripplanner\kit\data\vocabulary\packs\2026.09.1.json`. Never `kind === "port"`. A sea or drive day breaks the run. Embark is out (`spends_local_cash: false`). Disembark Barcelona is in.

Escape v1 is mostly one-day port windows (Halifax, Sydney NS, … Palma) plus a Barcelona disembark window. A later hotel stay of three nights in one city is the same product: one overlay, one ballot, one scorer.

`D:\projects\tripplanner\kit\DestinationCatalogue.cpp` files Ports under destination `plan`. App-spec §4.1 puts the port plan in Plan. In Town is a Plan overlay (`overTab: "ports"`), the same shape as Leave-by over Today and Screening over Memories. It is not a fifth tab. Ports tap still opens Today (**Brief 16 K15**). A second control on a Ports row opens the **place window** that contains that day. A Today chip on a qualifying day does the same.

### Current state

| Piece | State |
|---|---|
| Product | `D:\projects\tripplanner\docs\product-spec.md` §6.1 effective time ashore, §6.2 ranking, §9.3 Open-Meteo named (not wired). |
| App | `D:\projects\tripplanner\docs\app-spec.md` §2.8 drawn plate or image; §7.3 candidate cards; §12 honesty. |
| Brochure | `D:\projects\tripplanner\docs\brochure\phone-plan-port.png`, `D:\projects\tripplanner\docs\brochure\phone-plan-itinerary.png`. Visual references. |
| Ports | `D:\projects\tripplanner\client\PortsViewModel.h`. Land-day list. Tap → Today. |
| Plan VM | `D:\projects\tripplanner\client\PlanViewModel.h`. Counts and `upcomingPorts`. Not this screen. Fresh instance; do not align with Ports. |
| Today | Brief 11 occasion diary. Per calendar day. |
| Leave-by | `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h`. Snapshot types `D:\projects\tripplanner\kit\LeaveByTypes.h`. Client must not include the engine header (`D:\projects\tripplanner\kit\LeaveByTypes.h:9–10`). Walk pack `D:\projects\tripplanner\client\assets\leaveby\walk_manifest.json`: `default_buffer_min` 15, Halifax walk 17, Motril 59, Palma 38. Geometry constants `D:\projects\tripplanner\kit\data\walk_methods\packs\2026.08.1.json` (`route_factor` 1.3). |
| Occasion / Activity | `D:\projects\tripplanner\host\pb_migrations\002_collections.js`. T1 editor-only create. `places` T5 unlistable. |
| Travelers | T1 JSON `dietary` and `preferences`. Unused by this brief for health. |
| Weather | `D:\projects\tripplanner\kit\data\packing_climate\packs\2026.08.1.json`. Halifax 28 Sep: 8–15 °C, `precip_likely` true. |
| Check-ins | `D:\projects\tripplanner\host\CheckinDescriptor.cpp` `checkinActorAllowed`. Sync pack `D:\projects\tripplanner\kit\data\sync_collections\packs\2026.09.1.json` does not include votes. |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py`. `CHROME_BUDGET = 23`. `BIND_RE` already matches any singleton. |
| Pipeline | `D:\projects\tripplanner\host\pb_hooks\pipeline\descriptors.js`. Walks require `all_aboard`. In Town must not copy that list (**K12**). |
| Production | Tree contains `017`–`021`. `022` is not independently applicable. |

### Pain this brief closes

1. Ports names the day. It does not answer what to do in that town, or how a two-night stay should use both days.
2. A calendar-day planner would ask them to vote three times in Barcelona and never see that Tuesday's museum sits next to Wednesday's lunch.
3. Dining is not chained to the last stop *that day*.
4. Split-group is first-class and absent.
5. A miss must not invent a venue.

### What this is not

- Live maps, tiles, routing, or GPS (Brief 13 K1).
- Vendor booking.
- Replacing Today, Ports, Leave-by paint, or `PlanViewModel` counts.
- A per-port quiz, or a per-calendar-day ballot.
- A requirement that every option delight all four.
- A JS twin of `LeaveByEngine`.
- Flight sandbox (app-spec §7.4).
- Push text that names a place or a person.

---

## Goals and non-goals

### Goals

1. Overlay `intown` over tab `ports`, module `TripPlanner.InTown`. `--page intown` opens `InTownScreen`, never `StubScreen`.
2. One interview per traveler, Socratic, generic, on-device, ~10 minutes, refreshable.
3. One shortlist **per place window**: ~8–12 cards on a port call, ~12–18 on a 3-day stay. Drawn plates.
4. One ballot per traveler per place. Unique ranks 1–3; **Can't** / **Skip**.
5. Kit `assembleInTown` lays options across the window's days and slots. Lunch/dinner chained to the prior stop **that day**. Split may differ by day.
6. A trip-scope **editor** accepts; that write creates per-day Occasion + Activity `planned`. Contributors cannot. 2–2 is never auto-applied.
7. Offline-first. Interview on-device. Options generate ahead. Last-good paints. Never invent a venue.
8. Deadline physics on a port-call day: last return uses **activity coords** against **`all_aboard`**, not `leaveByMin`. Stay days: per-day back-by (default 21:00), origin stay coords, never the berth.
9. Word budget and contrast stay gates. Empty copy **No plan for this place yet.**
10. Tests first.

### Non-goals

- Live weather HTTP in v1 (climate pack). Open-Meteo is a named later seam (**K20**).
- Live maps / tiles.
- Booking / payment / vendor inventory.
- Opening T5 `places`.
- Writing the interview or `hard_*` onto trip-scope `travelers`.
- A second `ArtworkSession` or a Client Network link.
- Sea-day planning.
- A Feature folder (Briefs 15–19 precedent).
- Push that names the restaurant.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Working name is In Town.** Module `TripPlanner.InTown`, overlay id `intown`, `--page intown`, screen `D:\projects\tripplanner\client\qml\InTownScreen.qml`, kit `D:\projects\tripplanner\kit\InTownFit.h`. Alternatives **Around Town** and **On Land** stay in Alternatives. Day Out is the rejected day-unit name; it is not a live identifier. Shall We, Show of Hands, and The Shortlist are rejected (they name a vote). | Names the place, not a calendar day and not a vote. An 8-hour Halifax call and a 3-day Barcelona stay are both in town. |
| **K2** | **Overlay over Ports, not a fifth tab.** `D:\projects\tripplanner\kit\DestinationCatalogue.cpp` overlays gain `{ id: "intown", overTab: "ports" }`. Ports tap → Today is unchanged (**Brief 16 K15**). Qualifying-day chip on Today; second control on a Ports row. Both open the **place window** that contains that date (**K23**). Chip visibility uses **K27** flags. | App-spec §4.1 files this under Plan. |
| **K3** | **Interview once per traveler, city-agnostic, refreshable, on-device, no LLM.** 14 questions, about 10 minutes. First open with no profile starts it. Retake is a control, not a per-place quiz. | Kelby's flow step 1–2. |
| **K4** | **Taste profile is T4 on the traveler's personal scope.** Raw answers and `hard_*` never sit on trip-scope `travelers`. `travelers.dietary` is unused by this brief. Host `assertInTownTags` refuses diet / mobility / hard_* keys on trip-scope `travelers.dietary` and `travelers.preferences`. | `D:\projects\tripplanner\docs\access-control-contract.md` §4 T4. Product-spec §10.7 is media share, not this row. |
| **K5** | **Trip-visible profile is interest only.** T2 `intown_interests` on Scope A: `interest_tags[]`, `split_ok`. No stairs, no cuisine, no minutes. Host generation reads this row. **The host envelope does not carry `has_hard_rules`.** No `who_fits` on `activities`. Hard rules reach other phones only as T2 `cant` marks via **K41** local projection onto each traveler's `intown_votes` row. | I6. The host worker cannot read T4. |
| **K6** | **Can't vs Skip on screen; wire mark has no reason.** Screen: **Can't** / **Skip**. Wire T2 vote: `{ optionId, rank?, mark: "up" \| "skip" \| "cant" }`. A Can't tap writes home-scope tags only where the pack marks `veto_on_cant: true` (**K8**, **K44**). `assembleInTown` is **votes-only**. | Mixing them is how a fort dislike becomes a medical veto. |
| **K7** | **Not every option must delight everyone.** Shortlist mixes shared-fit and split-pair cards. | Kelby's mix rule. |
| **K8** | **Hard activity veto storage.** T4: `hard_food[]`, `soft_food[]`, `hard_activity[]`, `soft_activity[]`, `mobility` (`high` \| `moderate` \| `low`), `max_walk_min`. A Can't tap writes only `veto_on_cant: true` tags (v1: `stairs`, `hills`, cuisine names). Q9 writes `soft_activity` unless Q11 already promoted. | Without the allowlist, one Can't on an outdoor ruin vetoes every outdoor card. |
| **K9** | **Dining is first-class, per calendar day inside the window.** A port-call day has a **lunch** slot. A stay day has **lunch and dinner**. Meal prior-stop A is **not** “the day’s last outing.” **Lunch** chains from the **morning** outing if placed, else the pack `town` pair. **Dinner** chains from the **afternoon** outing if placed, else lunch if placed, else `town`. Eligible iff K18 minutes from that A ≤ 12 walk or ≤ 8 taxi (**K42**). Overnight does not chain Tuesday dinner to Wednesday breakfast; Wednesday’s first stop uses pack `town`. Skip-all-meals that day is legal. | Slot order is morning → lunch → afternoon → dinner. Lunch cannot use afternoon coords. |
| **K10** | **Vendor booking is out.** Accept writes `status: "planned"`, `booking_ref` empty. | Planned is enough for Today, packing, and cash. |
| **K11** | **v1 universe is the option pack.** LLM writes reason lines and interest clusters from pack facts. Unverified extras need review. Unverified cannot be the only meal or the last return-critical slot of a day. | Closed-venue hallucination. |
| **K12** | **`INTOWN_DESCRIPTOR` on the existing pipeline. Collection `intown_options`.** Subject is **`intown_windows`**, not a single `days` row. **`requiredValues`: `trip`, `place_name`, `country`, `first_date`, `last_date`.** Member days may carry `all_aboard`; absence on a member day selects that day's stay window (**K19**). Do **not** copy walk `requiredValues`. No `InTownChannel` class. Catalog table `INTOWN_OF`. Coalesce `restamp-and-supersede`. | One shortlist per place, not N lists for N days. Walks' `all_aboard` required would drop Barcelona. |
| **K13** | **Provider registry id `spacexai`.** Module `D:\projects\tripplanner\host\tools\intown-providers\spacexai.mjs` (not in the tree today). Tests use `fake`. No tree-resident SDK. Account, base URL, and model id are Kelby's (**Q6**). | Slot name behind `D:\projects\tripplanner\host\tools\provider-registry.mjs`. |
| **K14** | **Client does not link `Qt6::Network`.** Transport is async `IAssetTransport`. Cache paints first. | TDD I2, Brief 16 K10. |
| **K15** | **Last-good never blanks, and a miss never invents.** Idle empty `TP_URL` does **not** read last-good (**Brief 10 K6**). Empty copy: **No plan for this place yet.** Fixture `D:\projects\tripplanner\client\fixtures\escape_day6.json` does not supply outings. Look-lock uses an in-memory set (**K36**). | Honesty. |
| **K16** | **Fit and synthesis live in kit, on-device.** `inTownFitsDeadline`, `inTownTravelMin`, `inTownAshore`, `assembleInTown` are pure kit (`D:\projects\tripplanner\kit\InTownFit.h`). **They never call `computeLeaveBy` and never include `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h`.** Kit types are `InTownDay` / `PlaceWindow` (**K48**), never `DayRow`. Host greys with the same K19 inequality (golden-vector gated — not a JS port of the Feature). Each device synthesises when it has the T2 vote set. | Kit cannot include Client or a Feature. |
| **K17** | **Scoring is integer; fill is the procedure in this cell.** Per option per traveler: unique rank 1/2/3 → 5/3/1; unmarked → 0; Skip → −2; Can't → illegal in any slot that includes them. Group-score is the sum. **Fill (locked):** (1) Take outing cards (`kind` activity) that have at least one `up`. Sort by group-score desc, then option id. Place each in the earliest fitting outing slot: earliest date, then morning before afternoon, that satisfies K19 and K46 (two `high` on one day only if no later member day can take the second). Skip meal slots for outings. If no slot fits, drop that outing. (2) **Do not** fill leftover outing slots from unmarked cards; empty is legal. (3) Meals: for each day with an empty lunch/dinner slot, auto-pick the highest group-score dining card legal under K42 from the **K9 prior-stop** (lunch ← morning outing or `town`; dinner ← afternoon outing, else lunch, else `town`). Dining cards carrying `cant` for ANY traveler in the candidate party subset are strictly excluded from auto-pick. Meals do **not** require `up`. If every dining card is Skip-all, carries `cant`, or none legal, leave empty. (4) Build **exactly two** window itineraries: together (every traveler in every `party`) and one split plan. Split: one 2–2 (or 1–3 iff every singleton has `split_ok`); assign each placed outing to the subset with the higher personal score for that option (tie → keep together-side). Pairs may differ by day. Compare **window totals** (sum of per-day, per-placed-outing group scores over each subset's actual assigned outings) with `split * 4 >= together * 5`. Ties: together, then fewer taxis, then lower cash, then option id. If `split == together == 0`, together wins. **2–2 is never auto-applied** (**K33**). | Three ranks cannot fill twelve holes. Unmarked fill would invent a day they did not pick. |
| **K18** | **Travel minutes use the walk-pack geometry.** `route_km = round(great_circle_km × 1.3, 2)`; walk = ceil(`route_km` / 4.5 × 60); taxi = ceil(`route_km` / 25 × 60) + 4. Constants: `D:\projects\tripplanner\kit\data\walk_methods\packs\2026.08.1.json` `route_factor` 1.3, `walk_speed_kmh` 4.5, `taxi_speed_kmh` 25, `taxi_overhead_min` 4, ceil, `km_decimals` 2. Mode switch: walk if walk minutes ≤ 15, else taxi. Town-centre ↔ berth distances derive from coordinates in `walk_methods` pack via `inTownTravelMin` (17 min Halifax, 59 min Motril). Origin for return **that day**: berth when the day's `has_departure_deadline`; else the option pack **`town` coordinate pair** for this `country`+`place_name` (Barcelona included). **v1 has no stay-segment lat/lon field.** Never the berth on a stay day. Overnight: next day's first stop originates from that town pair, not last night's restaurant. Tests: Wednesday morning uses pack `town`, not Tuesday dinner. | `days` have no coords. Walk berths omit Barcelona. |
| **K19** | **Per-day deadline inequality, against that day's `all_aboard` or stay-end, never against `leaveByMin`.** `back = lastEnd + returnTravel(from last coords that day) + (tender ? tenderBackMin : 0) + gangwayQueueMin + bufferMin(15) + planningMargin`. Fits iff `back ≤ deadlineMin`. `planningMargin` is **20** when that day `has_departure_deadline`, **30** on a stay day (default stay end **21:00**). Activity budgeted duration is `max(catalog + 20, catalog × 1.2)`. | Comparing to leave-by double-counts town-centre walk + buffer. |
| **K20** | **v1 weather is the packing climate band.** `precip_likely` true → chip **Rain likely**, outdoor-only −3 group-score. Missing band → **Sky unknown**; outdoor-only cannot be last return-critical slot of a day. Never paint sunshine. Client does not call weather HTTP. Later host-only Open-Meteo: `https://api.open-meteo.com/v1/forecast?latitude={berth_lat}&longitude={berth_lon}&daily=precipitation_probability_max&timezone=auto`, ≥ 50 ⇒ likely; timeout → climate + **Sky unknown**. | Product-spec §9.3. Brief 07 chose climate for Escape. |
| **K21** | **Opening hours convert through that day's offset.** Pack stores local civil `hours_open` / `hours_close`. `InTownFit` converts with `InTownDay.segmentTimeOffsetMin` via `TimeDomain::parseShipHhmm` (`D:\projects\tripplanner\kit\TimeDomain.h`). Missing hours: **Hours unknown**; cannot be last slot of that day. | Halifax offset is not Ponta Delgada's. |
| **K22** | **Votes are one T2 row per traveler per place window, PATCH of `marks`.** Unique index `(window, created_by)`. Latest write wins. `inTownVoteActorAllowed` refuses the artwork-client and empty login. **Do not reuse `AssetGroupOps.createBody`.** New vote ops: GET by window+author, POST-if-missing, PATCH `marks`. Traveler login, not the calendar repository (**K28**). `intown_votes` stays out of the sync pack. Do not add `travelers` or `activities` to `D:\projects\tripplanner\kit\data\sync_collections\packs\2026.09.1.json`. Do not ride I-2. | One ballot per place, not per calendar day. Rank cycling needs PATCH. |
| **K23** | **The planning unit is a place window, not a calendar day.** Grouping (kit `groupInTownWindows`, host `intown_lib.groupWindows`) is the longest consecutive run sharing `place_name` + `country` with `is_moving == false` and `spends_local_cash == true`, ordered by date then id. A sea/drive day breaks the run. Embark is out. Disembark Barcelona is in. **The host upserts `intown_windows` on a `days` write.** `D:\projects\tripplanner\host\pb_hooks\catalog.js` `AFTER_WRITE.days` is the array `["assertDayAshore", "rebuildInTownWindows"]` — Brief 12’s check stays first (`packing_plans` already uses an array; `checkNamesFor` in `D:\projects\tripplanner\host\pb_hooks\dispatch\after_write.js:65–68`). Register `rebuildInTownWindows` in `AFTER_WRITE_IMPL` (dispatch) pointing at `D:\projects\tripplanner\host\pb_hooks\after_write_lib.js`, which calls `D:\projects\tripplanner\host\pb_hooks\intown_lib.js` (same shape as `assertDayAshore` over `ashore_lib.js`). **Rebuild must not throw on a legal ashore save.** Window upsert does **not** write `days` (no recursion). Replacing the string `"assertDayAshore"` with only `rebuildInTownWindows` is forbidden. Natural key `(trip, place_name, country, first_date, last_date)`; PocketBase id is the vote/options key. **The client GETs `intown_windows` and uses that id.** It does not regroup days to mint an id. Kit grouping tests compare the natural key, not a server id. Last-good is keyed by window id. Idle empty `TP_URL` paints no windows (**Brief 10 K6**). **Commit still writes per-day `occasions` + `activities`.** Two shapes: **(a) Port call:** K19 vs `all_aboard`, lunch, berth origin. **(b) Multi-day stay:** one ballot; fill **K17**; origin pack `town` pair; per-day back-by 21:00. | Two phones must not vote Halifax under different ids. |
| **K24** | **Ranks 1–3 are unique per voter per window.** Tap cycles `empty → 1 → 2 → 3 → empty`. A second card set to 1 demotes the previous 1. A fourth `up` is refused. | Duplicate firsts inflate K17. |
| **K25** | **Empty / offline / unready copy (locked).** No interview: **Tell us about you.** No last-good, no live: **No plan for this place yet.** Options ready, this user has not voted: **Your picks.** Others outstanding: **Waiting on Jill.** Last-good + offline: last-good + **Offline**. Contributors: **Ask an editor.** Never invented rows. | Honesty. |
| **K26** | **QML computes nothing.** Bind `InTown.*`. Add at-rest binds (`InTown.emptyLine`, interview/split/waiting) to `CHROME` / `CONTENT` in `D:\projects\tripplanner\client\tools\word_budget_check.py`. **Do not edit `BIND_RE`.** Pin ViewModel words in `D:\projects\tripplanner\client\tests\tst_intown_chrome.cpp`. | Brief 16 K24. |
| **K27** | **Enqueue one options row-set per place window, using flags.** Member days: place name non-empty AND `is_moving == false` AND `spends_local_cash == true`. Do not copy Brief 16's `{port, embark, disembark}` set. `has_departure_deadline` on a *member day* selects that day's K19 shape. | Phase G / C43. Rest day with a place name joins or starts a window. |
| **K28** | **Unique home `D:\projects\tripplanner\client\intown\`.** Fit / travel / ashore / assemble live in `D:\projects\tripplanner\kit\`. Host: `INTOWN_DESCRIPTOR` + `D:\projects\tripplanner\host\pb_hooks\intown_lib.js`. **`ITripRepository::inTownWindows()`** returns host-GET / last-good window rows (id + member day ids). Options GET may use the same repository / artwork-client. **Votes, T4, T2 interests, and commit use the traveler login.** Sequence must not send commit through `Repo`. | Calendar login is the service account K33 refuses. Window ids come from GET, not from grouping `DayRow`. |
| **K29** | **Generate ahead** when dad2023 / :8091 has a network. Unpersonalized shortlist is legal if T2 interests are missing. At sea they vote on last-good. | Ship internet. |
| **K30** | **Tag changes dirty the place window's option set.** `INTOWN_OF.dirtyOn` is window fields. `dirtySignals`: a write to `intown_interests` restamps every window of the same trip. A `days` write already runs `assertDayAshore` then `rebuildInTownWindows` (**K23**); rebuild restamps options for windows whose natural key or `day_ids` changed and does not 400 a legal ashore save. Test: tag write enqueues; a caption-only day write does not; a sea day inserted between two land days splits one window into two and restamps both. | A traveler PATCH does not touch `days`. |
| **K31** | **Test first.** Golden vectors: **(H1)** Halifax one-day window, town-centre last stop walk 17 min vs 16:30 → lastEnd ≤ 15:38, ashore **7 h 41 m**; **(H2)** closer-than-town *route* walk 8 min → lastEnd ≤ 15:47; **(M)** Motril 59 min walk fails a port-call window and is legal on a full stay day with 12 h; **(S3)** three `up` outings + dining cards, **two outings on one stay day**: place the three ups first (K17); Tuesday morning + Tuesday afternoon; **lunch 12/8 is to morning coords, not afternoon**; leftover outing slots empty; Wednesday first stop uses pack `town` not Tuesday dinner; **(W)** sea day between two land days ⇒ two host window rows, client GET returns two ids. **(Meal Veto)** Top dining card has `cant` by one member; second legal card picked; all-cant leaves slot empty. **(Degenerate)** Zero-ups leaves outings empty; all-skips leaves meals empty; group-score ties break deterministically by option id; zero-score tie together wins. **(Meal Threshold)** 13m walk with 9m taxi ineligible; 11m walk eligible; 8m taxi eligible. T4 `hard_food: ["shellfish"]` plus a lunch tagged **`shellfish`** upserts T2 `cant` before assemble. Q11 `boat` plus a `boat` card yields `cant`. `split * 4 >= together * 5` on window totals. Unique ranks. Clint cannot GET Jill's T4. Kit tests never include `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h`. | Agreement 1. |
| **K32** | **Agents do not author option blurbs.** Pack holds names, durations, costs, hours, coords, tags. Model writes the reason line. | Brief 16 K12. |
| **K33** | **Commit is `POST /api/tp/intown/commit`.** PR 8 amends `D:\projects\tripplanner\docs\access-control-contract.md` §7.5 with this exact path (fifth bypass). `D:\projects\tripplanner\host\tests\schema\hook_entry_shape.test.js` holds the list both ways. Handler: (1) traveler token; (2) refuse artwork-client and empty login; (3) **`intown_lib.mayCommit(auth, windowScope)`** — true iff trip-scope **editor**; (4) not `_superusers`. **Do not call `sync_lib.pushConjuncts` or `routes_lib.mayPush`.** Those refuse `create` (`D:\projects\tripplanner\host\pb_hooks\sync_lib.js:405–409`). **Body is the proposal payload**, not a T1 id: `{ window, split, days: [{ date, stops: [{ optionId, slot, startMin, endMin, party[] }] }] }`. Local assemble stays ViewModel state. The route creates the itinerary receipt (`accepted_at`), then **per-day** occasions and activities. Mid-loop failure writes nothing the diary will paint. Tests: contributor 403; editor 200; `mayPush("occasions", "create")` on today's `sync_lib` is **not** the passing assertion. **2–2 is never auto-applied.** `planned` is sticky until **Clear place**. | A `routerAdd` that §7.5 does not name fails the server gate. Calling `mayPush(..., "create")` 403s every Accept. |
| **K34** | **Interview → tags live in the pack** as `tags_from_answer`. Host validates projected `interest_tags` against that map. | Closed lists below. |
| **K35** | **v1 cards are drawn plates**, kind glyph + Skin, not photographs and not a fifth artwork type. | App-spec §2.8. |
| **K36** | **Look-lock injects an in-memory Halifax place window** into `InTownViewModel` when `--look-lock` is set. Not last-good disk, not `escape_day6.json`. Idle `--page intown` remains the empty plate. Five skins. | Brief 10 K6. |
| **K37** | **`PlanViewModel` stays counts + upcoming ports.** Cite `D:\projects\tripplanner\client\PlanViewModel.h`. Do not align lifetime with Ports. In Town does not bind `Plan.*`. | Wave 16. |
| **K38** | **Accepted split writes `activities.party` JSON** on Scope A, per stop, after editor Accept. No `who_fits`. | Brief 05 graph stays the diary. |
| **K39** | **Independence class is informational.** Glyphs ship / local / self. Too-far stays visible and grey. | App-spec §7.3. |
| **K40** | **Migration `022_intown.js` is tree-only until Kelby schedules the apply window.** Not independently applicable to `:8091`. Serve-guard refuses a serve while any file in `D:\projects\tripplanner\host\pb_migrations\` is unapplied. The window is every unapplied file through `022` (tree already has `017`–`021`). Confirm live `_migrations`. `down()` is a no-op. | Wave 19 B-12. |
| **K41** | **Local hard-tag → T2 `cant` projection.** On shortlist paint, each traveler's device intersects card pack tags with their local T4 `hard_*` tags. If conflict found, auto-upsert mark `cant` for that card into that traveler's `intown_votes` (T2 trip scope). When votes sync to PocketBase, other devices receive the `cant` mark, ensuring `assembleInTown` excludes it from party subsets containing that traveler without exposing private reasons. Do **not** filter by `veto_on_cant` (that bounds only the Can't tap, **K8**). Q11 `boat` plus a `boat` card yields `cant`. Assemble stays votes-only. | T4 is author-only. |
| **K42** | **Meal distance cap is not the K18 mode switch.** Eligible iff `inTownMealEligible(walkMin, taxiMin)` returns true (walk ≤ **12** OR taxi ≤ **8**). A is the **K9 prior-stop**: lunch ← morning outing or pack `town`; dinner ← afternoon outing, else lunch, else `town`. Not “the day’s last outing.” | Lunch must not use afternoon coords. |
| **K43** | **Hero and `?` are kit `inTownAshore`, not Leave-by paint.** **(a) One-day deadline window:** product §6.1; missing town coordinates in pack → no numeral, not 0. Halifax → **7 h 41 m**. **(b) Stay window:** if one day, stayEnd − stayStart (default 09:00–21:00 → **12 h**), no 2×walk; `?` lists those clocks. If 2+ days, the giant numeral is **N days** (e.g. **3 days**); `?` lists each day's 12 h. Barcelona has no walk-pack berth; stay origin is the pack **`town` pair** (**K18**). Do not call `computeLeaveBy`. Pin Halifax **7 h 41 m**, Barcelona one-day **12 h**, and a 3-day stay **3 days** in `D:\projects\tripplanner\client\tests\tst_intown_chrome.cpp`. | Walk berths filter embark/disembark. |
| **K44** | **Pack `veto_on_cant`.** v1 true on `stairs`, `hills`, and every `cuisine_tags` name. False on `outdoor`, `indoor`, `mixed`, `museum`, `town`, `market`, `beach`, `cafe`, `hike`, `sit`, `queue`, `long_walk`, `boat`, `swim`, `lively`, `quiet`. | Bounds K8 only. |
| **K45** | **Slot grid, per calendar day in the window.** Slots: `morning`, `lunch`, `afternoon`, `dinner`. A deadline day with `all_aboard` 16:30 offers morning, lunch, afternoon (dinner only if K19 still fits). A stay day offers all four; dinner must end by that day's back-by (21:00). `assembleInTown` assigns at most one non-meal outing per morning and per afternoon slot. | The diary is still per day; the scorer needs named holes to fill. |
| **K46** | **Energy spread and no repeats.** Pack `activity_level` is `high` \| `moderate` \| `low`. Two `high` outings on the same calendar day only if no legal assignment puts them on different member days. An option id is used at most once in a window. Far/inland (budgeted duration that fails K19 on a short port-call day) is legal on a stay day with enough hours (**K31** M vs S3). | Otherwise a 3-day stay stacks Tuesday and leaves Wednesday empty. |
| **K47** | **Window identity is the host `intown_windows` id the client GET returns.** Natural key `(trip, place_name, country, first_date, last_date)`. Host upserts (**K23**). `D:\projects\tripplanner\client\ITripRepository.h` gains `inTownWindows()` filled from that GET / last-good; the ViewModel copies the id onto votes and options. **The client does not mint a window id** by grouping `DayRow`s. Two windows split by a moving day stay two rows. Votes that named a deleted id are restamped, not merged across the sea day. | Local grouping cannot match a PocketBase id. |
| **K48** | **Kit day type is `InTownDay`, not `DayRow`.** Fields: `id`, `date`, `placeName`, `country`, `scope`, flags `isMoving` / `spendsLocalCash` / `hasDepartureDeadline`, `allAboardMin`, `arrivalMin`, tender/queue minutes, `segmentTimeOffsetMin`. No lat/lon (origin is pack `town` or berth walk pair). `PlaceWindow` is `{ id, placeName, country, QVector<InTownDay> days }`. `D:\projects\tripplanner\client\ITripRepository.h` `DayRow` is parsed to `InTownDay` at the repository boundary. `D:\projects\tripplanner\kit\DayIdentity.h` `DayIdentityRow` is the wire/last-good day. Kit never includes `ITripRepository.h`. | `DayRow` is Client. Kit cannot include Client. |

---

## Proposed design

### Interview pack (`D:\projects\tripplanner\kit\data\intown\packs\2026.08.1.json` section `interview`)

Closed vocabularies (host refuses unknown tags):

**`interest_tags`** (T2 `intown_interests`): `town`, `museum`, `market`, `beach`, `cafe`, `hike`, `sit`, `lively`, `quiet`, `sitdown_lunch`, `quick_lunch`.

**`cuisine_tags`** (T4 only): `shellfish`, `fish`, `meat`, `pork`, `gluten`, `dairy`, `spicy`, `vegetarian`, `vegan`, `nuts`.

**`activity_tags`**: `stairs`, `hills`, `heat`, `queue`, `long_walk`, `indoor`, `outdoor`, `mixed`, `boat`, `swim`.

**`tags_from_answer`:**

| Q | Screen prompt (≤ 12 words) | Projection |
|---|---|---|
| 1 | What do you do first in a new place? | chips → `interest_tags` |
| 2 | Which of those would you be sad to miss? | rank up to 3 |
| 3 | How do you feel about a long walk? | `love it` → `mobility: high`; `a bit` → `moderate`; `keep it short` → `low` |
| 4 | Lively square or a quiet street? | `lively` / `quiet` |
| 5 | What do you look forward to eating? | `cuisine_tags` likes |
| 6 | Anything you cannot or will not eat? | `cuisine_tags` |
| 7 | Is that a hard no, or a preference? | hard → `hard_food`, else `soft_food` |
| 8 | Sit-down lunch, or something quick? | `sitdown_lunch` / `quick_lunch` |
| 9 | Stairs, hills, heat, queues — anything that spoils a day? | `soft_activity` unless Q11 already promoted |
| 10 | How far before you'd rather take a taxi? | `max_walk_min` 5–40, default 20. T4 only |
| 11 | Anything your body has ruled out? | optional skip; → `hard_*` |
| 12 | Happy to split for part of a day? | `yes` / `sometimes` → `split_ok: true`; `rather not` → false |
| 13 | Anyone you usually pair with? | T4 only |
| 14 | Anything else we should know? | T4 raw text only |

Host generation matches option pack tags to `interest_tags`. It does not read Q ids or `hard_*`.

On shortlist paint, this device runs **K41**: local T4 `hard_*` ∩ card tags → T2 `cant`. `veto_on_cant` is not in this intersection.

### Who does what

```mermaid
flowchart TB
  subgraph once [Once per traveler — on device]
    I[About you interview]
    P[T4 taste profile]
    Int[T2 intown_interests]
    I --> P --> Int
  end

  subgraph ahead [Host]
    Days[days flags]
    Win[intown_windows]
    Pack[Option pack]
    Clim[Climate band]
    Gen[INTOWN_DESCRIPTOR / spacexai]
    Opt[intown_options last-good]
    Days --> Win --> Gen
    Pack --> Gen
    Clim --> Gen
    Int --> Gen
    Gen --> Opt
  end

  subgraph vote [Phones]
    List[Shortlist per place]
    Proj[K41 local hard_* to T2 cant]
    V[T2 vote PATCH per window]
    Opt --> List --> Proj --> V
  end

  subgraph synth [kit]
    Fit[InTownFit per member day]
    A[assembleInTown across the window]
    V --> A
    Fit --> A
    A --> Tog[Together proposal]
    A --> Spl[Split proposal]
  end

  subgraph commit [Editor]
    Acc[POST /api/tp/intown/commit]
    Occ[per-day occasions + activities]
    Tog --> Acc --> Occ
    Spl --> Acc
  end
```

### Sequence

```mermaid
sequenceDiagram
  participant T as Traveler
  participant VM as InTownViewModel
  participant Repo as ITripRepository
  participant Disk as last-good
  participant Host as host worker
  participant Fit as kit InTownFit
  participant A as kit assembleInTown
  participant TravelerCh as traveler AssetChannel
  participant Ed as trip-scope editor
  participant Route as POST /api/tp/intown/commit

  T->>VM: open overlay for this place
  VM->>Repo: snapshot
  Repo-->>VM: inTownWindows() host ids + last-good options
  Note over VM: paint last-good this frame; idle TP_URL does not read disk
  VM->>Repo: refresh async
  alt network
    Repo->>Host: GET intown_options by window
    Host-->>Repo: 8 to 18 cards
    Repo->>Disk: write last-good
  else miss
    Note over VM: keep last-good; empty plate if none
  end
  VM->>VM: K41 upsert local hard_* hits as T2 cant
  T->>VM: unique ranks 1..3, Can't, Skip
  VM->>TravelerCh: PATCH intown_votes.marks for this window
  VM->>A: votes + options + PlaceWindow (InTownDay, host id)
  A->>Fit: per day lastEnd, coords, deadlineMin
  Fit-->>A: fits / too far that day
  A-->>VM: together proposal + optional split, stops tagged by date
  Ed->>VM: Accept together or split, never auto 2-2
  Note over VM: proposal is ViewModel state, no T1 id
  VM->>Route: traveler editor token, payload {window, split, days[]}
  Route-->>VM: itinerary receipt + per-day occasions + activities
```

`computeLeaveBy` is not in this sequence.

### Deadline miniature (Halifax, one-day window, K19)

Seed `all_aboard = 16:30` (990 min). Buffer 15. Margin 20. Tender false. Queue 0.

- Last stop **town centre**, pack `walk_min` 17 (0.98 km × 1.3 = 1.27 km at 4.5 km/h): `back = lastEnd + 17 + 0 + 0 + 15 + 20 = lastEnd + 52`. Fits iff `lastEnd ≤ 15:38`.
- Last stop **closer than town centre**, **route** walk 8 min: `lastEnd ≤ 15:47`. Must not use 17.
- **Motril** inland 6 h + pack `walk_min` 59: fails this port-call window; legal on a stay day with 12 h.

### Three-day stay miniature (K17, K23, K45, S3)

Window: Tue–Thu, pack `town` origin, back-by 21:00 each day. One ballot. **Three `up` outings** (Old town, Museum, Beach). Market is unmarked and stays unplaced. Scorer (S3):

```
Tue  morning    Old town walk
Tue  lunch      Cafe     12/8 from Old town (morning), not from Museum
Tue  afternoon  Museum
Tue  dinner     from Museum (afternoon outing), else lunch, else town
Wed  morning    Beach
Wed  lunch      from Beach
Wed  afternoon  —        leftover outing slot empty
Thu  (no outing)
Thu  lunch      from pack town
```

No option id repeats. Lunch on a two-outing day uses **morning** coords. Wednesday first stop uses pack `town`, not Tuesday dinner.

### Four surfaces

**1. About you** — one question per plate. **Share interests** copies `interest_tags` + `split_ok` to T2. Copy lists what the trip will learn. No stairs, no shellfish.

**2. Shortlist (the place)** — hero: Halifax **7 h 41 m**; Barcelona one-day **12 h**; a 3-day stay **3 days**. Cards: drawn plate, name ≤ 3 words, duration, cost, fits/too-far. Port-call ~8–12 cards; 3-day stay ~12–18. Tap rank (K24). Long-press Can't / Skip. Paint runs **K41**.

**3. Your days** — the assignment, grouped by calendar day, slots in order, one reason line per day, `back` vs that day's deadline. Split alternative is a second card, equal weight to Stay together. Split may name different pairs on different days. Accept is two words and **editor-only**.

**4. Honest empties** — K25.

### Quantities

| Quantity | v1 |
|---|---|
| Interview | 14 questions, ~10 min |
| Escape windows | 9 port calls + Barcelona disembark = 10. Embark out. Sea days break runs. |
| Shortlist, port-call window | 8–12 cards, 2–4 dining |
| Shortlist, 3-day stay | 12–18 cards for the place (not 8–12 × 3) |
| Ballots | 1 per traveler per window |
| Ranks | 3 unique |
| Itineraries shown | 1 together + at most 1 split |
| Duration pad | +20 min or +20% |
| Planning margin | 20 deadline-day / 30 stay-day |
| Meal cap | ≤ 12 min walk or ≤ 8 min taxi from prior stop that day |
| Route factor | 1.3 |
| Buffer | walk pack 15, once, in K19 |
| Ashore numeral (Halifax) | **7 h 41 m** |
| Stay numeral (1-day) | **12 h** |
| Stay numeral (3-day) | **3 days** |

### Relationship to existing screens

| Screen | Relationship |
|---|---|
| Ports | Unchanged tap-to-Today. Second control opens the place window. |
| Today | Chip **In town** on a qualifying day opens that day's window. After Accept, the diary is source of truth **that calendar day**. |
| Leave-by | Unchanged paint. In Town does not call it. |
| PlanViewModel | Counts only (`D:\projects\tripplanner\client\PlanViewModel.h`). |
| Pack / cash | See `planned` activities after Accept. |

---

## API / interface changes

No Client HTTP.

**Options GET** may use `ITripRepository` / artwork-client.

**Traveler login** (same refuse list as `checkinActorAllowed`; not `DayTripRepository`; not `AssetGroupOps.createBody`):

- `kInTownVoteDescriptor` — T2 unique `(window, created_by)`, GET / POST-if-missing / PATCH `marks`.
- `kTasteProfileDescriptor` — T4 personal profile.
- `kInTownInterestDescriptor` — T2 interests.

**Commit** is not a descriptor POST:

- `POST /api/tp/intown/commit` — named in `D:\projects\tripplanner\docs\access-control-contract.md` **§7.5**. Traveler token. Refuse artwork-client. Gate **`intown_lib.mayCommit(auth, windowScope)`**. **Not** `mayPush(..., "create")`. Not `_superusers`. Body `{ window, split, days[] }`. Route creates `intown_itineraries` then per-day occasions then activities.

**Host worker:**

- `INTOWN_DESCRIPTOR` — generate `intown_options` per window.

**Kit** (`D:\projects\tripplanner\kit\InTownFit.h` — no QObject, does not include `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h` or `D:\projects\tripplanner\client\ITripRepository.h`):

```cpp
struct InTownDay {
    QString id;
    QDate date;
    QString placeName;
    QString country;
    QString scope;
    bool isMoving{false};
    bool spendsLocalCash{false};
    bool hasDepartureDeadline{false};
    std::optional<int> allAboardMin;
    std::optional<int> arrivalMin;
    bool tender{false};
    int tenderOutMin{0};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    std::optional<int> segmentTimeOffsetMin;
};

struct PlaceWindow {
    QString id; // host GET; empty only in kit grouping tests of the natural key
    QString placeName;
    QString country;
    QVector<InTownDay> days; // ordered
};

struct InTownFitInput {
    std::optional<int> deadlineMin;
    bool tender{false};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    int bufferMin{15};
    int planningMarginMin{20};
    int lastEndMin{0};
    double fromLat{0};
    double fromLon{0};
    double originLat{0}; // berth walk pair or pack town pair, never mixed
    double originLon{0};
};

InTownFitResult inTownFitsDeadline(const InTownFitInput &in);
int inTownTravelMin(double fromLat, double fromLon, double toLat, double toLon);
bool inTownMealEligible(int walkMin, int taxiMin); // ≤12 walk or ≤8 taxi
QString inTownAshore(const PlaceWindow &w, std::optional<int> townWalkMin, int bufferMin);

// Natural-key grouping for tests and for the host upsert. Does not mint PocketBase ids.
QVector<PlaceWindow> groupInTownWindows(const QVector<InTownDay> &days);

struct InTownMark {
    QString optionId;
    int rank{0};
    QString mark; // "up" | "skip" | "cant"
};

struct InTownStop {
    QDate date;
    QString slot; // morning | lunch | afternoon | dinner
    QString optionId;
    int startMin{0};
    int endMin{0};
    QStringList party;
};

InTownItinerary assembleInTown(
    const PlaceWindow &window,
    const QVector<InTownOption> &options,
    const QHash<QString, QVector<InTownMark>> &marks,
    const QHash<QString, bool> &splitOk);
```

Kit tests construct `InTownDay` / `InTownFitInput` directly. They do not call `computeLeaveBy`. Host `intown_lib.fitsDeadline` shares the golden rows with `D:\projects\tripplanner\kit\tests\tst_intown_fit.cpp`. `ITripRepository::inTownWindows()` returns host ids; ViewModel maps `DayRow` → `InTownDay` once.

Env: `TP_INTOWN_PROVIDER` default `spacexai`. Tests set `fake`.

---

## Data model changes

### Existing rows

| Collection | Change |
|---|---|
| `occasions` T1 | No new column. Written only on editor Accept, **one row per stop per calendar day**. |
| `activities` T1 | Optional JSON `party`. `status: planned`. No `who_fits`. |
| `days` T1 | Unchanged. Window derivation reads flags + `place_name` + `country`. |
| `travelers` T1 | Unchanged. `dietary` unused by this brief. |

### New collections (`D:\projects\tripplanner\host\pb_migrations\022_intown.js`, tree-only, **K40**)

| Collection | Template | Scope | Purpose |
|---|---|---|---|
| `taste_profiles` | T4 | Personal | Interview, hard/soft tags, mobility, max_walk_min. |
| `intown_interests` | T2 | Trip | `interest_tags[]`, `split_ok`. |
| `intown_windows` | T1 | Trip | Host-upserted place window: natural key `(trip, place_name, country, first_date, last_date)`, `day_ids[]`. Client GET; not traveler-created. |
| `intown_options` | T1 | Trip | Generated shortlist **per window**. Coords, local hours, tags, `verified`, reason, facts_hash. |
| `intown_votes` | T2 | Trip | One row per traveler **per window**. Unique `(window, created_by)`. PATCH `marks`. |
| `intown_itineraries` | T1 | Trip | Receipt created **by the commit route**. `accepted_at`. Stops carry `date` + `slot`. Contributors never POST this collection. |

`PARENT_OF` copies scope from `trip` onto windows. Options and itineraries copy from the window. Votes and interests take `scope` from the client (check-ins pattern). Escape v1 writes Scope A.

### Option pack

`D:\projects\tripplanner\kit\data\intown\packs\2026.08.1.json`, twin `D:\projects\tripplanner\host\pb_hooks\intown_pack.js`. Per place key **`country` + `place_name`**, same as `D:\projects\tripplanner\kit\data\walk_methods\packs\2026.08.1.json` berths. Each place row carries a **`town` coordinate pair** (`lat`, `lon`) used as stay-day origin (**K18**). Barcelona is in this pack (town pair + activity rows) even though walk berths have no Barcelona row. 8–16 catalog activity/meal rows per place. Each tag declares `veto_on_cant` (**K44**). No prose blurbs. No stay-segment lat/lon on `days` in v1.

---

## Alternatives considered

### A1 — Name

| Candidate | Why it works | Why not |
|---|---|---|
| **In Town** (chosen) | Names the place. Port call and 3-day stay both fit | Mildly British |
| Around Town | Same idea | Longer; “around” undersells a sit-down dinner |
| On Land | Opposite of at sea | A hotel city stay is not “land” in the cruise sense |

Rejected as live names: **Day Out** (calendar-day unit; Kelby, 2026-09-10), Shall We, Show of Hands, The Shortlist (they name a vote; voting may appear elsewhere).

### A2 — All-must-love vs mix

Mix (K7) plus integer `split * 4 >= together * 5` (K17).

### A3 — Interview now vs per-place quiz

Once, generic, refreshable.

### A4 — Host AI vs on-device model

Interview on-device. Options generate ahead on the host. Fit and assemble on-device in kit.

### A5 — Calendar day vs place window

A calendar-day planner votes three times in Barcelona and never sees Tuesday's museum next to Wednesday. **K23** is the place window. The diary remains per day so Today still paints one date.

### A6 — JS twin of LeaveByEngine

Forbidden. Kit inequality + golden vectors.

### A7 — `mayPush(..., "create")` as the commit gate

`pushConjuncts` returns null unless action is update or delete. Gate is `intown_lib.mayCommit`.

---

## Security and privacy

Accidents, not adversaries.

| Surface | Control |
|---|---|
| Raw interview, hard_*, mobility | T4 personal. Isolation test. |
| Trip interests | T2 tags + `split_ok` only. |
| Votes | T2 `cant` on an option id, no reason. One row per window. |
| Options / itineraries / activities | No `who_fits`. `party` only after editor Accept. |
| `travelers.dietary` | Unused; assert refuses diet keys. |
| Service account | Refused on vote, profile, interests, and `POST /api/tp/intown/commit`. |
| Hard rules on other phones | K41 T2 `cant` only. |
| Commit | `intown_lib.mayCommit` trip-scope editor. Contributor 403. Not `mayPush`. Named in §7.5. |

---

## Observability

- Worker queue line: window subject_key, provider, status, facts_hash. No interview text.
- Client pipeline log: `intown` on refresh.
- Sync chip already paints offline/failed.
- Provider 3-fail → `failed`, last-good kept.

---

## Rollout plan

**Proposed. Not locked for execution.**

1. Spec accepted.
2. Paper PRs below, test-first, one step one PR.
3. Interview ships with no worker.
4. Kit Fit ships with no PocketBase.
5. Generate windows on dad2023 when the pack exists.
6. `022_intown.js` waits on Kelby's apply window through any unapplied `017`–`022` (**K40**).
7. Rollback: last-good; restore `pb_data`.

`--page intown` always loads the screen and may paint **No plan for this place yet.**

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| All-aboard miss | **Critical** | K19 per member day + Halifax / Motril golden vectors. |
| Double-count walk/buffer | **Critical** | Do not compare to `leaveByMin`. |
| 3-day stay treated as three votes | **High** | K23 one window, K22 one ballot. Test S3. |
| Sea day silently joins two towns | **High** | K47: moving day breaks the run. Test W. |
| Dietary / stairs accident | **High** | K41 projects local `hard_*` to T2 `cant`. |
| Lunch 40 min from the museum | **High** | K42 caps 12/8 from the K9 prior-stop (lunch ← morning, not afternoon). |
| Contributor Accept 403 | **High** | `intown_lib.mayCommit`. Not `mayPush("occasions", "create")`. |
| Unnamed `/api/tp/` bypass | **High** | PR 8 amends §7.5. |
| `022` serve-guard outage | **High** | Tree-only until the unapplied stack is scheduled. |

---

## Open questions

| # | Question | Default if unanswered | Why it is his |
|---|---|---|---|
| **Q2** | After the generic interview, a one-line "anything special for this place?" — in v1? | Out. | Chrome vs one profile. |
| **Q4** | Unverified LLM extras in Kelby's review tool before sailing, or pack-only on phones? | Pack on phones; extras in the review tool only. | Curator time. |
| **Q5** | Today chip copy? | **In town**. | Today chrome is tight. |
| **Q6** | SpaceXAI vendor account, base URL, and model id for the `spacexai` slot? | Tests stay on `fake`. Worker log records spend. | Not in the tree. |

Disembark is **in**. Embark is **out**. Named editor is any trip-scope editor.

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\docs\product-spec.md` §3.1 flags, §6.1–§6.2, §9.3 | Product |
| `D:\projects\tripplanner\docs\app-spec.md` §2.8, §4.1, §7.3, §12 | UI |
| `D:\projects\tripplanner\docs\access-control-contract.md` T1/T2/T4, §7.5 | Access |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` I2 I3 I6, Phase G | Architecture |
| `D:\projects\tripplanner\docs\design-brief-07-packing-recommender.md` | Climate |
| `D:\projects\tripplanner\docs\design-brief-12-ashore-window.md` | Clocks |
| `D:\projects\tripplanner\docs\design-brief-13-leave-by.md` | Paint engine, walk pack |
| `D:\projects\tripplanner\docs\design-brief-14-group-positions.md` | Check-in actor refuse |
| `D:\projects\tripplanner\docs\design-brief-16-ports.md` | Overlay tab, K15 tap |
| `D:\projects\tripplanner\kit\LeaveByTypes.h` | Client must not include the engine header |
| `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h` | No server twin |
| `D:\projects\tripplanner\host\CheckinDescriptor.cpp` | Actor refuse list to copy |
| `D:\projects\tripplanner\host\pb_hooks\sync_lib.js` | `pushConjuncts` is not the create gate |
| `D:\projects\tripplanner\kit\data\walk_methods\packs\2026.08.1.json` | `place_name`, `route_factor` 1.3 |
| `D:\projects\tripplanner\kit\data\vocabulary\packs\2026.09.1.json` | Day-kind flags |
| `D:\projects\tripplanner\client\PlanViewModel.h` | Counts only |
| `D:\projects\tripplanner\host\OccasionMapper.h` | `OccasionDraft` DTO; no `draft` field |

---

## PR Plan

**Proposed. Not locked for execution.** One step, one PR. Tests first. Do not start these from this spec.

Ordering rule: no split UI without kit Fit; no descriptor `.pb.js` before `022_intown.js` is in the tree; interview is useful with no AI; Fit does not wait on schema.

### PR 1 — Overlay honesty

- **Title:** `brief-20/in-town PR 1 - overlay and empty plate`
- **Files:** `D:\projects\tripplanner\kit\DestinationCatalogue.cpp` overlay `intown`, `D:\projects\tripplanner\client\qml\InTownScreen.qml`, `D:\projects\tripplanner\client\intown\InTownViewModel.*`, `CHROME` + `InTown.emptyLine`, `D:\projects\tripplanner\client\tests\tst_intown_chrome.cpp`, `--page intown`.
- **Depends on:** none.
- **Changes:** Empty **No plan for this place yet.** Never StubScreen.

### PR 2 — Interview pack, on-device only

- **Title:** `brief-20/in-town PR 2 - interview on device`
- **Files:** pack `interview` + `tags_from_answer` + `veto_on_cant` under `D:\projects\tripplanner\kit\data\intown\`, `JsonFileStore` session. No `022`, no descriptor.
- **Depends on:** PR 1.
- **Changes:** 14 questions. Useful with no server.

### PR 3 — Kit InTownFit

- **Title:** `brief-20/in-town PR 3 - kit deadline fit and place window`
- **Files:** `D:\projects\tripplanner\kit\InTownFit.h` / `.cpp` (`InTownDay`, `inTownFitsDeadline`, `inTownTravelMin`, `inTownMealEligible`, `inTownAshore`, `groupInTownWindows` natural key only), `D:\projects\tripplanner\kit\tests\tst_intown_fit.cpp`. No PocketBase. No `D:\projects\tripplanner\features\leave-by\LeaveByEngine.h`. No `D:\projects\tripplanner\client\ITripRepository.h`.
- **Depends on:** PR 1 only (parallel with PR 2).
- **Changes:** K19, K18 × 1.3, K42, K43, K48. Grouping tests compare natural keys, not server ids. Golden: H1/H2, Motril inland vs stay day, sea-day split (W), Halifax **7 h 41 m**, 3-day **3 days**, meal threshold (13m walk/9m taxi ineligible, 11m walk eligible, 8m taxi eligible).

### PR 4 — Schema, option pack, descriptor (no LLM)

- **Title:** `brief-20/in-town PR 4 - windows schema and pack`
- **Files:** `D:\projects\tripplanner\host\pb_migrations\022_intown.js` (six collections), unique `(window, created_by)` on votes, `INTOWN_OF`, `INTOWN_DESCRIPTOR` requiredValues trip/place_name/country/first_date/last_date, option pack keyed `country`+`place_name` with `town` pair, `AFTER_WRITE.days: ["assertDayAshore", "rebuildInTownWindows"]` in `D:\projects\tripplanner\host\pb_hooks\catalog.js` (ashore first; rebuild registered in `D:\projects\tripplanner\host\pb_hooks\dispatch\after_write.js` `AFTER_WRITE_IMPL` and `D:\projects\tripplanner\host\pb_hooks\after_write_lib.js`, body `D:\projects\tripplanner\host\pb_hooks\intown_lib.js`; rebuild does not throw on a legal ashore save and does not write `days`), `ITripRepository::inTownWindows()`, `kTasteProfileDescriptor`, `assertInTownTags`, fake fill, last-good keyed by window id, `dirtySignals` tests.
- **Depends on:** none of PRs 1–3 for server.
- **Changes:** Pack universe and T4/T2/window schema. `022` tree-only (**K40**).

### PR 5 — Vote upsert and shortlist

- **Title:** `brief-20/in-town PR 5 - vote upsert and shortlist`
- **Files:** vote ops (GET / POST-if-missing / PATCH `marks`), `inTownVoteActorAllowed`, shortlist QML, unique ranks, Can't/Skip, K41, drawn plates, T2 interests, chrome pins.
- **Depends on:** PR 4, PR 2, PR 3.
- **Changes:** One row per traveler per window. Traveler login, not `DayTripRepository`. Local T4 `hard_*` tags project against window candidate cards and upsert `cant` marks into `intown_votes` (T2) so `assembleInTown` on any device enforces the veto without exposing reasons.

### PR 6 — SpaceXAI reasons

- **Title:** `brief-20/in-town PR 6 - SpaceXAI reasons on the pack`
- **Files:** `D:\projects\tripplanner\host\tools\intown-providers\spacexai.mjs`, `fake.mjs`, worker adapter, `--hold` for unverified.
- **Depends on:** PR 4.
- **Changes:** Registry id `spacexai` is a slot; tests green with `fake`. **Q6**.

### PR 7 — assembleInTown, meals, energy

- **Title:** `brief-20/in-town PR 7 - assemble across the window`
- **Files:** kit `assembleInTown` (**K17** fill: ranked outings first, meals auto-chain excluding `cant` cards, no unmarked fill, two window itineraries, split on window totals), dining-chain per day (K42), energy spread (K46), slot grid (K45), host `fitsDeadline` golden-vector agreement. S3 pins three `up`s, two outings on one stay day, lunch 12/8 to morning coords not afternoon. Test vectors: top dining card `cant` veto passed over for legal card; degenerate zero-ups, all-skips, deterministic tie-break by option id, zero score tie.
- **Depends on:** PR 3, PR 5. Pure function does not depend on PocketBase fields.
- **Changes:** Scorer lays a 3-day stay. No split UI without Fit.

### PR 8 — Editor commit route and diary

- **Title:** `brief-20/in-town PR 8 - editor commit into the diary`
- **Files:** `D:\projects\tripplanner\host\pb_hooks\routes.pb.js` `POST /api/tp/intown/commit`, `D:\projects\tripplanner\host\pb_hooks\intown_lib.js` `mayCommit`, `D:\projects\tripplanner\docs\access-control-contract.md` §7.5, per-day occasions/activities, `activities.party`.
- **Depends on:** PR 7.
- **Changes:** §7.5 and `routerAdd` stay in lockstep. Gate is `mayCommit`. Tests must not pass `mayPush("occasions", "create")`. Body `{ window, split, days[] }`. Diary remains per calendar day.

### PR 9 — Look-lock in-memory set and honesty pin

- **Title:** `brief-20/in-town PR 9 - look-lock and honesty pin`
- **Files:** `--look-lock` in-memory Halifax window, five skins, waiting/offline copy, optional Today chip (**Q5** default **In town**).
- **Depends on:** PR 5 for a list to pin.
- **Changes:** Idle `--page intown` stays empty.

**Out of this brief's PRs:** live Open-Meteo fetch, maps, booking, per-place one-liner (**Q2**).

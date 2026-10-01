# 00-survey — wave-escape-today-cards

Status: DRAFT

Survey for the goal: every Escape day should have filled Today cards (occasions + ashore windows) available offline after first sync; the `escape_day6` fixture appears insufficient. This report will cover (1) relevant design briefs on identity, occasions, day structure, and ashore windows, (2) seed/prod readiness constraints, (3) the escape_day6 fixture state, (4) related prior waves, and end with a continue-existing-wave vs new-01-spec recommendation.

## Sections
1. Design brief findings (10-day identity, 11 occasion-diary, 05 trip-day-occasion, 12 ashore-window)
2. escape_day6 fixture inspection
3. Server prod readiness (brief 26) — seed/prod implications
4. Offline stores in the tree (verification)
5. Related waves / PRs / branches
6. Recommendation: continue existing wave vs new 01 spec

## 1. Design brief findings

### Brief 05 — trip/day/occasion (Shipped)
- Complete Escape calendar locked: one `days` row per date 2026-09-26…2026-10-12 (17 rows), K6/K7.
- Occasion templates per day.kind in `host/pb_hooks/timeline_lib.js` (`defaultOccasionsForDayKind`): port=6 rows, sea=3, embark=2, disembark=1 → ~70 occasion rows seeded via `host/tools/seed-escape-timeline.mjs` (idempotent natural-key upsert, K21).
- Offline contract (K20): after pre-departure sync the device holds scoped `trips`/`segments`/`days`/`occasions`/`activities` — i.e. the full day+occasion graph is *server-side and synced*, guaranteed offline.
- Acceptance: every calendar day has ≥1 occasion; port days have outdoor + dinner coverage.

### Brief 10 — day identity (Shipped, PR #56, branch `brief-10/day-identity`, wave 5)
- `ITripRepository` exposes `visibleDay()`, `days()` (full calendar), `trip()`, `visibleSource()`; last-good cache holds the **full trip calendar** (K26) — initially `days/last-good.json`, since folded into `days/trip_calendar.json` by TDD 01 Phase 3 step 3.5.
- K14: pager `selectDate` miss → Today occasions become empty; never wrong-day events.
- K5 source order: last-good → fixture → empty; stale paints carry the sync chip.

### Brief 11 — occasion diary (Shipped, PR #57, branch `brief-11/occasion-diary`, wave 6)
- Occasion list is a descriptor on `AssetChannel`: `GET occasions?filter=day="<id>"&perPage=50`; per-date last-good under `occasions/last-good.json` (interim; folded into `LocalStoreRepository` by TDD 3.5).
- K23: the **repository prefetches occasions for all other dates** (cap 17, async) after the visible day resolves — the mechanism that is supposed to make every Escape day's Today cards available offline.
- K4: 200-with-zero-items is state `empty` (honest empty day), transport failure keeps last-good. K5: fixture rows paint only when fixture page date == visible date (only Halifax in fixture).
- K21: idle Halifax keeps 5 fixture rows; configured/last-good Halifax shows 6 seed template rows.

### Brief 12 — ashore window (Built, 7 PRs, 2026-08-23, branch `brief-12/ashore-window`)
- Migration `013_day_ashore_window.js` adds 7 call-time columns to `days` (`arrival`, `gangway_open`, `all_aboard`, `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min`); seed writes them on **every** row incl. sea days (empty on non-ports).
- Client: fields ride the Brief 10 day-identity row/last-good (`DayIdentityRow` extended, K9); `Today.ashoreRange` paints from `AshoreWindow::format(gangway_open, all_aboard)` when source is live/lastGood; fixture `ashoreRange` only on the fixture miss path (only Halifax has it).
- So "ashore windows available offline after first sync" is the *designed* behavior of the shipped tree: windows persist in the day-identity last-good for all 17 days.

## 2. escape_day6 fixture inspection (`client/fixtures/escape_day6.json`)

- All 17 days present with `occasions` arrays; `liveDate` pins Halifax `2026-09-28`.
- Only Halifax (dayNumber 3) is "thick": 5 authored occasion rows (incl. red `Back aboard` critical row), plus `gangwayOpen`/`allAboardHhmm`/`ashoreRange`/`leaveBy`/`groupRows`/slack metadata.
- The other 16 days carry thin templates only — port days: Breakfast/Ashore/Dinner onboard (3 rows); sea days: Pool/Dinner (2 rows). **No `ashoreRange`, no structured call times on any non-Halifax day.**
- This is by design (Brief 11 K21: "Do not rewrite `escape_day6.json` to match seed"; Brief 10 K24 look-lock stays Halifax). The fixture is the idle miss path only; per Brief 11 K5 fixture rows paint only when fixture page date == visible date, so in practice the fixture ever serves Halifax only.
- Consequence: "escape_day6 is insufficient" is true on the *idle/look-lock* path by intent — but the goal (every Escape day has filled Today cards offline after first sync) is supposed to be met by the server seed + last-good caches, not by the fixture. The gap to investigate is whether that offline path actually works end-to-end (seed completeness on prod + prefetch/cache behavior).

## 3. Brief 26 — server prod readiness (Draft)

- Production = SERVER-2019 `100.102.12.105:8091` (PocketBase 0.39.5, 43 ruled collections after migrations 017–021). Status: **Draft** brief.
- K6: full 17-day timeline seed with explicit call windows (`arrival=08:00`, `gangway_open=08:00`, `all_aboard=16:30`) on the 9 port days; sea/embark/disembark call columns empty.
- K7: sailing segment seeded via `escapeSegmentBodies` (`vehicle_name="Norwegian Escape"`) — day identity resolves the ship name from segments since migration 021 dropped `trips.ship`.
- Phase 5 runbook seeds timeline + deadlines + cash + packing; Phase 6 provisions 4 travelers + Scope A invites. Relevant: the "available offline after first sync" goal presumes Phase 5/6 ran on prod — the occasions/call-window rows must exist on `:8091` before first device sync.

## 4. Offline stores in the tree (verification)

- `client/store/DeviceSchema.cpp` declares `trip_calendar` (Brief 10 full calendar, incl. Brief 12 call-time fields) and `occasion_days` (Brief 11 per-date occasions) — both offline stores exist; TDD 01 Phase 3 step 3.5 folded the interim JSON files into this store.
- Prefetch machinery exists as built: `DayTripRepository::prefetchOtherDays` (`host/DayTripRepository.cpp:616`) walks `days()` and calls `AssetChannel::prefetchOccasions(date, dayId)` per non-visible date (Brief 11 K23); day-flip tests (`tst_occasion_repository.cpp`) pin "flip paints from the store the prefetch filled".
- Seed call windows flow through `host/tools/escape-timeline-drafts.mjs:145-147` (`arrival` / `gangway_open` / `all_aboard` copied into every day body); Brief 26 K6 and `host/tests/timeline/ship_time_offset.test.js` pin the 9-port window coverage. (Note: `node` is unavailable in this environment, so the drafts module was not executed; evidence is the briefs' locked pins plus the static grep.)

## 5. Related waves / PRs / branches (observed, not invented)

- Shipped brief branches referenced by the briefs: `brief-10/day-identity` (GitHub PR #56, wave 5), `brief-11/occasion-diary` (GitHub PR #57, wave 6), `brief-12/ashore-window` (7 PRs, 2026-08-23). These are not current local branches.
- Local branches are `master` + `tp-N` feature branches and `docs/*` doc branches; no branch named for today-cards/escape-days exists.
- `docs/reviews/` wave folders relevant by name: `wave-leave-by-ashore`, `wave-embark-pack-money`, `wave-in-town-escape-ports`, `wave-remaining-drain`, `wave-escape-today-cards` (this one). 
- `docs/reviews/wave-remaining-drain/` (00-inventory + tp-2/3/5/8/10/20): grep for occasion / today card / escape day / ashore finds nothing — it did **not** touch day/occasion work; out of scope here.
- This folder contains only this `00-survey.md` plus a `00-survey.md.zombie-*-bak` quarantine file left from the failed predecessor run; the stub was discarded, not extended.

## 6. Recommendation

**Continue the existing wave-architecture surface; write a new 01 spec only for the verification/fixture gap — do not re-spec Briefs 10/11/12.**

Rationale:
1. The goal (every Escape day has filled Today cards — occasions + ashore windows — offline after first sync) is already the designed and *built* behavior: Brief 05 seeds ~70 occasions over 17 days; Brief 11's repository prefetch fills `occasion_days` for all dates; Brief 12's call-time fields ride `trip_calendar`; seed drafts write windows on all 9 port days. The mechanism for offline-after-first-sync exists end to end in the tree.
2. The `escape_day6` "insufficiency" is the intended idle/look-lock state (Brief 10 K24, Brief 11 K21) — fixing the fixture would violate locked decisions and help nothing on the live path. A wave spec that rewrites the fixture would be a defect, not a fix.
3. The plausible real gaps for a new 01 spec are narrow and testable: (a) **verify prod is actually seeded** per Brief 26 Phase 5 (occasions + call windows + segment) and that travelers' first sync fills both stores — Brief 26 is still **Draft**; (b) pin an end-to-end acceptance test: after one configured sync with the transport cut, pager swipes to each of the 17 dates paint non-empty diary rows and port-day ashore windows from the local store (sea days legitimately hide the window but still paint their 2–3 occasions); (c) confirm the empty-day (`K4`) state can't masquerade as a fill failure.
4. Recommendation detail: 01 spec should be a *verification + acceptance-test wave* over the existing briefs (targeting Brief 26's seed/prod checklist and an offline-loop integration test), explicitly forbidden from changing `escape_day6.json`, QML, or the store schemas.

Status: COMPLETE

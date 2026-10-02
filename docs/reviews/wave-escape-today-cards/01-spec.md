# 01-spec — wave-escape-today-cards

Status: COMPLETE

This spec is a verification + acceptance-test wave over the already-shipped day-identity (Brief 10), occasion-diary (Brief 11), ashore-window (Brief 12), and trip/day/occasion seed (Brief 05) surfaces, gated on Draft Brief 26's server prod readiness. It does not re-spec those briefs and does not touch `escape_day6.json`, QML, or store schemas. Goal under verification: every Escape day (all 17 dates 2026-09-26…2026-10-12) has filled Today cards — occasions plus port-day ashore windows — available offline after first sync; the `escape_day6` fixture "insufficiency" is the intended idle/look-lock state (Brief 10 K24, Brief 11 K21) and is explicitly out of scope. The spec pins three verification items: (V1) prod seed verification per Brief 26 Phase 5 (occasions, call windows, sailing segment), (V2) an end-to-end offline acceptance test (one configured sync, transport cut, pager swipes across all 17 dates painting non-empty diary rows and port-day ashore windows from the local store, with sea days legitimately hiding the window but painting 2–3 occasions), and (V3) a guard that the K4 honest-empty state cannot masquerade as a fill failure.

## 0. Why this wave exists (survey delta, one paragraph)

The offline mechanism is built end to end: Brief 05 seeds the 17-day calendar and its occasions server-side; Brief 10's full-calendar last-good (now the `trip_calendar` store record, `client/store/DeviceSchema.cpp:41`) carries the Brief 12 call-time fields on every day row (`kit/DayIdentity.h:16`); Brief 11's repository prefetch (`host/DayTripRepository.cpp:616`) fills the `occasion_days` store per date (`host/OccasionDescriptor.cpp:96`). Nothing in the tree proves the whole loop end to end against the *real seed shape* (17 days, 9 ports, per-kind occasion minimums), and nothing proves the prod server Brief 26 Phase 5 describes is actually seeded. This wave adds only evidence: one read-only prod probe, one 17-date offline acceptance test, one honest-empty guard.

## 1. Verification baseline (what exists; evidence only, no re-spec)

| Surface | Built by | Tree anchor |
|---|---|---|
| 17-day calendar + per-kind occasion templates | Brief 05 | `host/pb_hooks/timeline_pack.js` (`occasion_templates`: port 6, sea 3, embark 2, disembark 1), `host/tools/seed-escape-timeline.mjs` (idempotent natural-key upsert), `host/tools/escape-timeline-drafts.mjs:145-147` (call windows copied into every day body) |
| Full-calendar last-good incl. call times | Brief 10 + 12 | `kit/DayIdentity.h:16-45` (`DayIdentityRow`: `arrival`, `gangwayOpen`, `allAboardHhmm`, tender fields), `client/DayIdentityCache.cpp:121` (writes `trip_calendar`) |
| Per-date occasion last-good + K4 honest empty | Brief 11 | `host/OccasionDescriptor.cpp:72-77` (empty `items` array is a HIT, K4 case 2), `host/DayTripRepository.cpp:616-635` (`prefetchOtherDays`, cap 17, K23) |
| Ashore window paint | Brief 12 | `kit/TripData.h:71` (`ashoreRange`), `client/PortsViewModel.cpp:218` (`AshoreWindow::format(gangwayOpenMin, allAboardMin)`) |
| Fake-transport harness | Brief 10/11 tests | `host/tests/fake/FakeArtworkTransport.h` (scripted by method+path; `scriptOnce` ordering), pattern: `host/tests/tst_occasion_repository.cpp:781-825` (day-flip paints from store, zero new GETs), `host/tests/tst_day_trip_repository.cpp:170-203` (calendar scripting + ashore sentence) |
| Prod probe precedent | Brief 26 | `host/tools/verify-prod.mjs` / `verify-prod.ps1` (read-only, admin GET, refuses port 8090 at `verify-prod.mjs:138`, `verify-prod.ps1:50`) |

Authoritative Escape calendar (`host/tests/fixtures/reference-trip-data.js:41-57`): embark 2026-09-26; sea 09-27, 09-30, 10-01, 10-02, 10-03, 10-05 (6 sea days); **9 port days** 09-28, 09-29, 10-04, 10-06, 10-07, 10-08, 10-09, 10-10, 10-11; disembark 10-12. Occasion minimums per kind: port ≥6, sea ≥3, embark ≥2, disembark ≥1 → ≥75 seeded rows.

## 2. Guardrails (FORBIDDEN — a violation is a failed wave)

1. **No change to `client/fixtures/escape_day6.json`.** The thin non-Halifax days are the intended idle/look-lock state (Brief 11 K21: "Do not rewrite `escape_day6.json` to match seed"; Brief 10 K24 look-lock stays Halifax — idle chrome and the 5-word fixture banner, with Brief 11 K21 keeping the 5 authored Halifax fixture rows).
2. **No QML changes.** This wave's tests run at the repository/store seam (`ITripRepository`, `AssetChannel`, `DeviceStore`), the same level as `tst_occasion_repository.cpp`, which deliberately links no Network/QML.
3. **No store schema changes.** `client/store/DeviceSchema.cpp` (`trip_calendar`, `occasion_days`) is read as-is; a new day field would be a Brief-12-style amendment, not this wave.
4. **No product code changes.** No changes under `host/` outside `host/tools/` + `host/tests/` new files; no changes to existing pinned tests (`tst_occasion_repository.cpp`, `tst_day_trip_repository.cpp`, `tst_day_identity_cache.cpp`); no Spark model/want-*/compose/reload churn; no PRs from this spec job.
5. **Port 8090 stays untouched** (Brief 26 K5). Every probe aborts on a URL matching `:8090`.

## 3. V1 — verify prod is seeded per Brief 26 Phase 5

**Question:** does `100.102.12.105:8091` actually hold the timeline a traveler's first sync would pull?

**Done-when:** a read-only probe has run against `:8091` and either printed PASS on every check below, or printed a per-check FAIL list that is recorded verbatim in this wave's evidence file.

Checks (all admin GETs, read-only, idempotent):

1. **Days (Brief 26 K6):** exactly 17 `days` rows for the Scope A Escape trip, one per date 2026-09-26…2026-10-12. Each of the 9 port dates carries `arrival="08:00"`, `gangway_open="08:00"`, `all_aboard="16:30"`; each of the 8 non-port rows (6 sea + embark + disembark) carries all three call columns empty.
2. **Occasions (Brief 05 acceptance):** listing `occasions` grouped by `day` covers all 17 day ids with the per-kind minimums — every port day ≥6 rows, every sea day ≥3, embark ≥2, disembark ≥1 (≥75 rows total). Zero day ids with no group.
3. **Segment (Brief 26 K7):** exactly one sailing segment with `vehicle_name="Norwegian Escape"` spanning `start=2026-09-26` `end=2026-10-12` (the `021` shape day identity resolves the ship name from).
4. **First-sync preconditions (Brief 26 Phase 6):** the 4 traveler accounts exist and all 4 appear in Scope A `scopes.members`; 4 `invites` rows with `redeemed=false`. (These gate "travelers' first sync"; the sync itself is proven by V2/V4.)

**Work item W1 — seed probe tool.** New `host/tools/verify-escape-seed.mjs`, modeled on `verify-prod.mjs`: reuse `connectAdmin` (`host/tools/artwork-cli-bootstrap.mjs`), copy the 8090 refusal guard, take `--url` (default `TP_URL`) and `TP_ADMIN_EMAIL`/`TP_ADMIN_PASSWORD`. Picks the single Scope A trip (Brief 10 K9 order: `TP_TRIP_ID`, reservation, only row). Prints one PASS/FAIL line per check and exits non-zero on any FAIL. No writes, no upserts — if a check fails, the operator re-runs the Brief 26 Phase 5 seed commands; this tool never repairs.
**Work item W2 — probe unit test.** `host/tests/tools/verify_escape_seed.test.js` in the existing node-test style (`host/tests/tools/`, cf. `ops_file_list.test.js`): feed the checker a fixture JSON shaped like prod replies (good calendar, and one mutation per check — missing port window, sea day with a window, 16 days, day id with no occasions, wrong segment) and pin PASS/FAIL per case.

Note: Brief 26's own Phase 7 gate (`verify-prod.ps1` against `docs/phase-a-depth6-2026-09-10.md`) cannot run yet — that manifest does not exist in the tree (`docs/` holds only depth1–depth5 baselines). Authoring it is Brief 26 PR 1's job, not this wave's; V1's probe is deliberately manifest-independent. Record that dependency in the evidence file.

## 4. V2 — end-to-end offline acceptance test (the goal, pinned)

**Question:** after one configured sync with the transport then cut, does a pager walk across all 17 dates paint non-empty diary rows — and port-day ashore windows — from the local store alone?

**Done-when:** an automated acceptance test in `host/tests/` passes with these pins, and no GET is issued after the transport cut.

**Work item W3 — acceptance test** `host/tests/tst_escape_today_cards.cpp` (registered via `tp_add_cpp_test` in `host/tests/CMakeLists.txt`, no Network module, same seam as `tst_occasion_repository.cpp`). Setup: `FakeArtworkTransport` scripting the real seed shape — 1 trip, 17 `days` rows carrying the Brief 26 call windows on exactly the 9 port dates, and per-day `occasions` replies at the template minimums (scriptOnce sequence in issue order, or an additive filter-aware script helper in the fake if order proves brittle — fake/test-only change, allowed). Identity + occasion channels configured against one `QTemporaryDir` store root (store-root layout per `tst_occasion_repository.cpp`'s `daysRoot`/`diaryRoot` helpers), `FixtureRepository` as usual, `TP_LIVE_DATE`-equivalent override pinning the visible start day.

Pins:

1. **First sync fills both stores.** Once `occasionState()` reaches `ready` and the prefetch walk settles: the `trip_calendar` store record exists and holds all 17 day rows, 9 of them with the three call-time fields (read back through `DeviceStore`, cf. `client/DayIdentityCache.cpp:121`); `occasion_days` holds one record per date with the expected item counts (≥6 port / ≥3 sea / 2 embark / 1 disembark). **V4 rung:** this is the automatable form of "travelers' first sync fills both stores"; the human rung is the traveler-device checklist in §8.
2. **Offline walk.** Cut the transport (script status-0 `host unreachable` replies for every scripted path), `repo.refresh()` → identity source `LastGood` (Brief 10 K5). Then `selectDate` through all 17 dates and assert, per date: `occasions()` non-empty at the seeded count, `occasionState()=="ready"`, and zero new `GET`s (`fake.count` unchanged — every paint comes from `occasion_days`, Brief 11 K13/K23). On the 9 port dates `days()`/`snapshot()` shows a non-empty `ashoreRange` composed from the seeded `gangway_open`/`all_aboard` (Brief 12 `AshoreWindow::format`, `kit/TripData.h:71`); on the 8 non-port dates (6 sea + embark + disembark) `ashoreRange` is empty (K6: no call columns seeded — the window is *hidden*, not failed) while occasions still paint 2–3 rows.
3. **Wrong-day safety rides along.** Each date's painted rows carry that date's `dayId` (K14 — never the wrong day's events), and the sync-state chip inputs (`state()`/`occasionSource()`) name the offline/last-good truth per Brief 10 K5.

## 5. V3 — the K4 empty day cannot masquerade as a fill failure

**Question:** when a date legitimately has zero occasions (server answers `200` with zero items), does the pipeline report *honest empty* rather than *fill failure* — and would a real fill failure be distinguishable?

**Done-when:** an acceptance test pins both directions, at the store seam.

1. **Honest empty (K4 case 2).** Script one non-visible date's occasions GET to return `200` with an empty `items` array before the transport cut. After sync, that date has an `occasion_days` record whose `items` array is empty and which reads back as a **HIT** (`host/OccasionDescriptor.cpp:72-77`); flipping to it paints 0 rows with state `empty` (tokens per `host/AssetChannel.cpp:22-30`) — never `failed`, never a fixture refill, and never counted as a fill failure by the V2 walker.
2. **A real fill failure looks different.** A date with **no** `occasion_days` record at all after the settled first sync (simulate by pointing one prefetch reply at a transport error, per the existing `aFailedPrefetchStoresNothingAndLeavesTheDiaryAlone` pin) is a fill failure: no store record, and the V2 walker's invariant "every one of the 17 dates has a store record; `empty` records are allowed exactly where the server said empty" fails loudly. The distinction the wave pins: **record-with-empty-items = K4 honest empty; record-absent = fill failure.**

This guard lives in the same new test binary (a third test function) so the walker, the cut, and the empty-day case stay one readable story.

## 6. Work items (complete list)

| # | Item | Files | Verifies |
|---|---|---|---|
| W1 | `host/tools/verify-escape-seed.mjs` — read-only prod seed probe (§3 checks 1–4) | new tool, reuses `connectAdmin` + 8090 guard | V1 |
| W2 | `host/tests/tools/verify_escape_seed.test.js` — checker unit tests | new node test | V1 |
| W3 | `host/tests/tst_escape_today_cards.cpp` + `CMakeLists.txt` registration — first-sync-fills-both-stores pin, 17-date offline walk, port-window paint, sea-day hide, K14 dayId pin (§4) | new test binary only | V2/V4 |
| W4 | K4 honest-empty vs fill-failure guard test in the same binary (§5) | same new binary | V3 |
| W5 | Evidence record appended to this folder (`02-evidence.md`): probe PASS/FAIL output verbatim, test run output, and the depth-6-manifest dependency note | docs only | all |

## 7. Wave Done-when

1. W1–W4 exist; the acceptance test passes with zero GETs after the transport cut, and the probe's checker unit tests pass. (`node` is unavailable in this Linux environment — node-side tests run where node exists, e.g. dad2023/CI; the C++ suite builds and runs here.)
2. V1 evidence recorded: either a full PASS against `:8091`, or the verbatim FAIL list with the remediation pointer to Brief 26 Phase 5. The goal is **not** declared met unless a PASS line exists.
3. `git diff` shows no file from §2's forbidden list touched; existing pinned tests untouched.
4. A traveler-device runbook paragraph (§8) exists so the human first-sync rung (V4) is repeatable on a real phone.

## 8. Traveler first-sync rung (manual, documented)

Automated tests cannot prove a real traveler's phone. The runbook records: redeem invite → configure `TP_URL` (+ device login) → first sync while online → verify Today paints occasions + (port) ashore window per date by paging → airplane mode → repeat the walk → every date still paints from the store and the chip reads offline. Any date that blanks offline is a fill failure for that device; record the date and the store state, do not "fix" the fixture.

## 9. Non-goals

- No re-spec of Briefs 05/10/11/12; no changes to their shipped behavior, QML, or schemas.
- No `escape_day6.json` rewrite (§2.1) — the idle/look-lock "insufficiency" is intended.
- No Brief 26 deployment work (Phases 1–4), no Depth 6 manifest authoring (Brief 26 PR 1), no traveler provisioning changes (Phase 6 tooling).
- No walks/leave-by, artwork, caption, or cash/packing verification — other waves own those.
- No repair logic in the probe: observe and report; re-seeding stays a human running Brief 26 Phase 5 commands.

## 10. Dependencies & references

- **Depends on:** Brief 26 Phase 5/6 having been (or being) executed for V1's PASS; Brief 10/11/12 pinned behavior (K5, K13, K23, K14, K24, K21) as the tested contract; `host/tests/fake/FakeArtworkTransport.h`.
- **Related docs:** `docs/reviews/wave-escape-today-cards/00-survey.md` (COMPLETE), Briefs 05, 10, 11, 12, 26.

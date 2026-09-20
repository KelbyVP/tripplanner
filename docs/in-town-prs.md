# Brief 20 — In Town: Activity Voting & Activity Suggestion PR Specifications

**Document:** Engineering PR Specifications for Build Brief 20 — In Town
**Repository:** `D:\projects\TripPlanner`
**Normative spec:** `docs/design-brief-20-in-town.md`
**Architectural invariants:**
1. Offline-first: local database and cache paint first. Interface never waits on network.
2. Layer boundaries: Client does not link `Qt6::Network` (TDD I2). Kit never includes Client headers (`ITripRepository.h`, `DayRow.h`, etc.) and never includes `LeaveByEngine.h` (K16, K48).
3. QML computes nothing (K26): UI binds `InTown.*` properties exposed by `InTownViewModel`. Chrome word budget (`CHROME_BUDGET = 23`) and contrast remain strictly enforced.
4. Access control: Taste profile and raw answers are T4 personal on traveler scope (K4). Trip-visible profile is T2 `intown_interests` (tags only, no health/mobility/hard restrictions) on Scope A (K5). Votes are T2 `intown_votes` (K22). Acceptance/commit is restricted to trip-scope editors via `POST /api/tp/intown/commit` (K33).
5. Honesty: Idle empty `TP_URL` paints no windows (Brief 10 K6). Empty copy is strictly **No plan for this place yet.** (K15, K25). A miss never invents a venue.

---

## PR 1: Overlay Honesty & Empty Plate

- **Branch:** `brief-20/pr1-overlay-honesty`
- **Title:** `brief-20/in-town PR 1 - overlay and empty plate`
- **Scope & Objectives:**
  - Register overlay `intown` over tab `ports` in `kit/DestinationCatalogue.cpp` and `kit/DestinationCatalogue.h`.
  - Wire `--page intown` CLI navigation in `app/main.cpp` and `client/DestinationModel.cpp` so it loads `InTownScreen.qml` (never `StubScreen.qml`).
  - Create `client/intown/InTownViewModel.h` and `client/intown/InTownViewModel.cpp`.
  - Create `client/qml/InTownScreen.qml` adhering to `Skin.*` tokens and zero `Qt.rgba`.
  - Add at-rest text binds to `client/tools/word_budget_check.py`.
  - Implement unit test `client/tests/tst_intown_chrome.cpp` proving `--page intown` renders the empty plate with exact text: **No plan for this place yet.**
- **Files Touched/Created:**
  - `[MODIFY] kit/DestinationCatalogue.cpp` (add overlay row `intown` with `overTab: "ports"`)
  - `[MODIFY] client/CMakeLists.txt` (register `InTownViewModel` in `TripPlannerClient` and export QML module `TripPlanner.InTown`)
  - `[NEW] client/intown/InTownViewModel.h`
  - `[NEW] client/intown/InTownViewModel.cpp`
  - `[NEW] client/qml/InTownScreen.qml`
  - `[MODIFY] client/tools/word_budget_check.py` (add `InTown.emptyLine`)
  - `[NEW] client/tests/tst_intown_chrome.cpp`
  - `[MODIFY] client/tests/CMakeLists.txt` (register `tst_intown_chrome`)
- **Key Decisions Enforced:** K1, K2, K15, K25, K26.
- **Verification Command:** `ctest -R tst_intown_chrome --output-on-failure`

---

## PR 2: Interview Pack & On-Device Profile Storage

- **Branch:** `brief-20/pr2-interview-on-device`
- **Title:** `brief-20/in-town PR 2 - interview on device`
- **Scope & Objectives:**
  - Add `kit/data/intown/packs/2026.08.1.json` containing the 14-question Socratic interview vocabulary, `tags_from_answer`, and `veto_on_cant` flag definitions.
  - Implement `TasteProfile` local storage via `JsonFileStore` (author-only personal scope T4).
  - Implement answer-to-tag projection mapping in `TasteProfileService` on-device:
    - Q1-Q2 -> `interest_tags` (closed set: `town`, `museum`, `market`, `beach`, `cafe`, `hike`, `sit`, `lively`, `quiet`, `sitdown_lunch`, `quick_lunch`)
    - Q3 -> `mobility` (`high` | `moderate` | `low`)
    - Q4 -> `lively` / `quiet`
    - Q5-Q7 -> `cuisine_tags` (likes -> soft; hard restrictions -> `hard_food`)
    - Q8 -> `sitdown_lunch` / `quick_lunch`
    - Q9-Q11 -> `activity_tags` (soft/hard activity vetoes)
    - Q12 -> `split_ok` boolean
  - Guarantee that `hard_*` tags, mobility, and raw text answers NEVER leak to trip-scope `travelers.preferences` or `travelers.dietary`.
  - Add unit tests in `client/tests/tst_taste_profile.cpp`.
- **Files Touched/Created:**
  - `[NEW] kit/data/intown/packs/2026.08.1.json`
  - `[NEW] client/intown/TasteProfile.h`
  - `[NEW] client/intown/TasteProfileService.h`
  - `[NEW] client/intown/TasteProfileService.cpp`
  - `[NEW] client/tests/tst_taste_profile.cpp`
- **Key Decisions Enforced:** K3, K4, K5, K8, K34, K44.
- **Verification Command:** `ctest -R tst_taste_profile --output-on-failure`

---

## PR 3: Kit InTownFit & PlaceWindow Grouping

- **Branch:** `brief-20/pr3-kit-intown-fit`
- **Title:** `brief-20/in-town PR 3 - kit deadline fit and place window`
- **Scope & Objectives:**
  - Pure kit library in `kit/InTownFit.h` and `kit/InTownFit.cpp` with zero QObject, zero Qt6::Network, zero PocketBase dependencies.
  - Define data structures:
    - `InTownDay`: `id`, `date`, `placeName`, `country`, `scope`, `isMoving`, `spendsLocalCash`, `hasDepartureDeadline`, `allAboardMin`, `arrivalMin`, `tender`, `tenderOutMin`, `tenderBackMin`, `gangwayQueueMin`, `segmentTimeOffsetMin`.
    - `PlaceWindow`: `id` (host GET or natural key in tests), `placeName`, `country`, `QVector<InTownDay> days`.
    - `InTownFitInput`: `deadlineMin`, `tender`, `tenderBackMin`, `gangwayQueueMin`, `bufferMin` (default 15), `planningMarginMin` (default 20 for port call, 30 for stay day), `lastEndMin`, `fromLat`, `fromLon`, `originLat`, `originLon`.
    - `InTownFitResult`: `bool fits`, `int returnTravelMin`, `int backMin`, `int slackMin`.
  - Implement pure algorithms:
    - `groupInTownWindows(const QVector<InTownDay>&)`: longest consecutive run of days sharing non-empty `placeName` + `country` with `isMoving == false` and `spendsLocalCash == true`. Sea/drive days break the run.
    - `inTownTravelMin(fromLat, fromLon, toLat, toLon)`: Great circle * 1.3 `route_factor`. Walk speed 4.5 km/h, taxi speed 25 km/h + 4 min overhead. Mode switch: walk if <= 15 min, else taxi. (Derives 17 min for Halifax Pier 22 -> Barrington, 59 min for Motril breakwater -> Plaza de Espana).
    - `inTownFitsDeadline(const InTownFitInput&)`: Evaluates `back = lastEnd + returnTravel + (tender ? tenderBackMin : 0) + gangwayQueueMin + bufferMin + planningMargin`. Fits iff `back <= deadlineMin`.
    - `inTownMealEligible(int walkMin, int taxiMin)`: returns `(walkMin <= 12) || (taxiMin <= 8)` (resolving review Finding 4).
    - `inTownAshore(const PlaceWindow&, std::optional<int> townWalkMin, int bufferMin)`: returns formatted ashore duration numeral:
      - Port-call: `allAboard - arrival - 2 * townWalkMin - 2 * bufferMin` (e.g. Halifax 16:30 - 08:00 - 34m - 15m = **7 h 41 m**). If `townWalkMin` has no value (missing coords in pack), returns empty string (K43a).
      - 1-day stay: `stayEndMin - stayStartMin` (default 12 h).
      - Multi-day stay: **N days** (e.g. **3 days**).
  - Implement golden vector test suite in `kit/tests/tst_intown_fit.cpp`:
    - (H1) Halifax one-day window, town centre walk 17 min vs 16:30 -> lastEnd <= 15:38, ashore 7 h 41 m.
    - (H2) Halifax route walk 8 min -> lastEnd <= 15:47.
    - (M) Motril 59 min walk fails port-call window, passes stay day with 12 h.
    - (W) Sea-day break: 2 land days separated by 1 sea day produce 2 distinct windows.
    - (Meal threshold) 13 min walk with 9 min taxi returns false; 11 min walk returns true; 8 min taxi returns true.
- **Files Touched/Created:**
  - `[NEW] kit/InTownFit.h`
  - `[NEW] kit/InTownFit.cpp`
  - `[MODIFY] kit/CMakeLists.txt` (add `InTownFit.cpp`)
  - `[NEW] kit/tests/tst_intown_fit.cpp`
  - `[MODIFY] kit/tests/CMakeLists.txt` (add `tst_intown_fit`)
- **Key Decisions Enforced:** K16, K18, K19, K21, K23, K31, K42, K43, K48.
- **Verification Command:** `ctest -R tst_intown_fit --output-on-failure`

---

## PR 4: Schema, Option Pack & Host Window Rebuild

- **Branch:** `brief-20/pr4-windows-schema-pack`
- **Title:** `brief-20/in-town PR 4 - windows schema and pack`
- **Scope & Objectives:**
  - Create PocketBase migration `host/pb_migrations/022_intown.js` (tree-only, scheduled apply window per K40):
    - `taste_profiles` (T4 personal scope)
    - `intown_interests` (T2 trip scope, `interest_tags[]`, `split_ok`)
    - `intown_windows` (T1 trip scope, natural key `(trip, place_name, country, first_date, last_date)`, `day_ids[]`)
    - `intown_options` (T1 trip scope, shortlisted cards per window)
    - `intown_votes` (T2 trip scope, unique index `(window, created_by)`, `marks` JSON)
    - `intown_itineraries` (T1 trip scope, accepted commit receipts)
  - Create host twin option pack in `host/pb_hooks/intown_pack.js` keyed by `country` + `place_name`, including `town` coordinates pair (Barcelona included).
  - Register `AFTER_WRITE.days` in `host/pb_hooks/catalog.js` as `["assertDayAshore", "rebuildInTownWindows"]`.
  - Implement `rebuildInTownWindows` in `host/pb_hooks/dispatch/after_write.js` and `host/pb_hooks/after_write_lib.js`, calling `intown_lib.js`. Rebuild must never throw on legal ashore saves and must not recurse into `days`.
  - Add `INTOWN_DESCRIPTOR` in `host/pb_hooks/pipeline/descriptors.js` with required values: `trip`, `place_name`, `country`, `first_date`, `last_date`.
  - Add `ITripRepository::inTownWindows()` returning host-GET / last-good window rows.
  - Implement host test suites verifying window rebuild and migration integrity.
- **Files Touched/Created:**
  - `[NEW] host/pb_migrations/022_intown.js`
  - `[NEW] host/pb_hooks/intown_pack.js`
  - `[NEW] host/pb_hooks/intown_lib.js`
  - `[MODIFY] host/pb_hooks/catalog.js`
  - `[MODIFY] host/pb_hooks/dispatch/after_write.js`
  - `[MODIFY] host/pb_hooks/after_write_lib.js`
  - `[MODIFY] host/pb_hooks/pipeline/descriptors.js`
  - `[MODIFY] client/ITripRepository.h`
  - `[NEW] host/tests/schema/intown_schema.test.js`
- **Key Decisions Enforced:** K12, K22, K23, K27, K30, K40, K47.
- **Verification Command:** `npm test -- prefix=intown` in `host/`

---

## PR 5: Vote Upsert, Local Hard-Tag Projection & Shortlist UI

- **Branch:** `brief-20/pr5-vote-upsert-shortlist`
- **Title:** `brief-20/in-town PR 5 - vote upsert and shortlist`
- **Scope & Objectives:**
  - Implement client vote operations (GET by window + author, POST-if-missing, PATCH `marks`).
  - Wire authentication so votes use the authenticated traveler token (not service account / `DayTripRepository`).
  - Projection mechanism (resolving review Finding 1):
    - On the traveler's phone, candidate cards for the window are tested against local T4 `hard_*` tags using `TasteProfileService::hasHardConflict()`.
    - For any matching card, a `cant` mark is automatically upserted into the traveler's local vote record.
    - When `saveVotes()` syncs to PocketBase `intown_votes` (T2), the mark is stored as `marks: { "<card_id>": "cant" }`.
    - Cross-device safety: `assembleInTown` on any device reads all travelers' `intown_votes` from PocketBase and enforces the `cant` veto without needing to access any private T4 health/dietary tags.
  - Shortlist Card UI (`client/qml/intown/InTownCard.qml`): interaction:
    - Tap cycles rank: `unmarked -> 1 -> 2 -> 3 -> unmarked`. Setting rank 1 demotes existing 1 (unique ranks per voter per window).
    - Long-press / button action toggles **Can't** vs **Skip**.
    - If user marks Can't, tag writes only occur if tag has `veto_on_cant: true` in pack (K8, K44).
  - Render drawn plate cards with glyphs for independence class (ship / local / self), duration, cost, and fit/too-far indicator.
  - Update `InTownViewModel` with shortlist models and properties.
- **Files Touched/Created:**
  - `[NEW] client/intown/InTownVoteService.h`
  - `[NEW] client/intown/InTownVoteService.cpp`
  - `[MODIFY] client/intown/InTownViewModel.h`
  - `[MODIFY] client/intown/InTownViewModel.cpp`
  - `[MODIFY] client/qml/InTownScreen.qml`
  - `[NEW] client/qml/intown/InTownCard.qml`
  - `[NEW] client/tests/tst_intown_vote.cpp`
- **Key Decisions Enforced:** K6, K8, K22, K24, K35, K39, K41, K44.
- **Verification Command:** `ctest -R tst_intown_vote --output-on-failure`

---

## PR 6: Host Provider Reasons Generation (SpaceXAI / Fake)

- **Branch:** `brief-20/pr6-spacexai-reasons`
- **Title:** `brief-20/in-town PR 6 - SpaceXAI reasons on the pack`
- **Scope & Objectives:**
  - Implement `host/tools/intown-providers/spacexai.mjs` and `host/tools/intown-providers/fake.mjs`.
  - Provider registry integration under `host/tools/provider-registry.mjs` for provider id `spacexai`.
  - Worker reads pack facts and traveler `interest_tags`, synthesizing short reason lines (<= 15 words) for each option.
  - LLM never authors facts, hours, coords, or costs; it only authors contextual reasons based on pack facts.
  - Unverified extras placed on `--hold` until curator review.
  - Unit tests in `host/tests/pipeline/intown_provider.test.js`.
- **Files Touched/Created:**
  - `[NEW] host/tools/intown-providers/spacexai.mjs`
  - `[NEW] host/tools/intown-providers/fake.mjs`
  - `[MODIFY] host/tools/provider-registry.mjs`
  - `[NEW] host/tests/pipeline/intown_provider.test.js`
- **Key Decisions Enforced:** K11, K13, K32.
- **Verification Command:** `npm test -- prefix=intown_provider` in `host/`

---

## PR 7: Window Assembly, Meal Chaining & Energy Distribution

- **Branch:** `brief-20/pr7-assemble-window`
- **Title:** `brief-20/in-town PR 7 - assemble across the window`
- **Scope & Objectives:**
  - Implement pure assembly engine `assembleInTown(...)` in `kit/InTownFit.h` / `kit/InTownFit.cpp`:
    1. Score each option across travelers: Rank 1 -> 5 pts, Rank 2 -> 3 pts, Rank 3 -> 1 pt, unmarked -> 0 pts, Skip -> -2 pts, Can't -> disqualified for any group containing that voter.
    2. Outing placement: Outing cards with at least one `up` sorted by score descending. Place in earliest fitting slot (date ascending, morning before afternoon) satisfying deadline K19 and energy spread K46. Leftover outing slots remain empty (no unmarked fill).
    3. Dining placement (resolving review Finding 2): Auto-pick highest score dining card satisfying meal distance cap (K42: <= 12 min walk or <= 8 min taxi from K9 prior-stop) AND excluding any dining card carrying `cant` mark for ANY traveler in the candidate party subset. If every legal dining card carries `cant` or exceeds distance cap, leave the meal slot empty.
       - Lunch prior-stop is MORNING outing if placed, else pack `town` coordinates. (Never afternoon coords).
       - Dinner prior-stop is AFTERNOON outing if placed, else lunch, else `town`.
    4. Propose exactly two window itineraries: Together (all 4 travelers in every party) and Split (one 2-2 or 1-3 partition). Split evaluated using window score totals (resolving review Finding 5): sum of per-day, per-placed-outing group scores over each subset's actual assigned outings. Preferred over together iff `split * 4 >= together * 5`. If `split == together == 0` or scores tie below ratio, together wins.
  - Golden test suite in `kit/tests/tst_intown_assemble.cpp`:
    - (S3) 3 `up` outings + dining cards across 3-day stay window, verifying outing distribution, lunch chaining to morning coords, empty leftover slot, and next-day origin resetting to pack `town`.
    - (Can't Meal Veto - Finding 2) Top dining card has `cant` by one member of the party; second-choice legal dining card is picked instead; if all dining cards have `cant` for that subset, meal slot stays empty without crash.
    - (Degenerate Cases - Finding 8):
      - No `up` outings: all outing slots empty, meals auto-pick without crashing.
      - All dining skips: all meal slots remain empty.
      - Group-score ties: deterministic tie-break by option id.
      - Zero score tie: together plan wins.
- **Files Touched/Created:**
  - `[MODIFY] kit/InTownFit.h`
  - `[MODIFY] kit/InTownFit.cpp`
  - `[NEW] kit/tests/tst_intown_assemble.cpp`
  - `[MODIFY] kit/tests/CMakeLists.txt`
- **Key Decisions Enforced:** K9, K17, K42, K45, K46.
- **Verification Command:** `ctest -R tst_intown_assemble --output-on-failure`

---

## PR 8: Editor Commit Route & Per-Day Diary Persistence

- **Branch:** `brief-20/pr8-editor-commit-diary`
- **Title:** `brief-20/in-town PR 8 - editor commit into the diary`
- **Scope & Objectives:**
  - Add `POST /api/tp/intown/commit` route in `host/pb_hooks/routes.pb.js`.
  - Amend `docs/access-control-contract.md` §7.5 registering `/api/tp/intown/commit` as the fifth permitted bypass.
  - Implement handler in `host/pb_hooks/intown_lib.js`:
    - Require valid traveler authentication. Refuse service accounts and anonymous requests.
    - Check authorization: `intown_lib.mayCommit(auth, windowScope)` returns true iff author is trip-scope **editor**. Contributor requests receive 403 Forbidden.
    - Do NOT call `sync_lib.pushConjuncts` or `routes_lib.mayPush` (which reject creates).
    - Parse proposal payload: `{ window, split, days: [{ date, stops: [{ optionId, slot, startMin, endMin, party[] }] }] }`.
    - Create receipt row in `intown_itineraries`.
    - Commit per-day `occasions` and `activities` with `status: "planned"` and `activities.party`.
  - Add comprehensive host tests in `host/tests/routes/intown_commit.test.js` verifying editor 200, contributor 403, and atomic rollback on invalid payload.
- **Files Touched/Created:**
  - `[MODIFY] host/pb_hooks/routes.pb.js`
  - `[MODIFY] host/pb_hooks/intown_lib.js`
  - `[MODIFY] docs/access-control-contract.md`
  - `[NEW] host/tests/routes/intown_commit.test.js`
  - `[MODIFY] client/intown/InTownViewModel.cpp` (wire commit trigger for editor)
- **Key Decisions Enforced:** K10, K33, K38.
- **Verification Command:** `npm test -- prefix=intown_commit` in `host/`

---

## PR 9: Look-Lock In-Memory Halifax Set & Honest Chrome Pin

- **Branch:** `brief-20/pr9-look-lock-chrome-pin`
- **Title:** `brief-20/in-town PR 9 - look-lock and honesty pin`
- **Scope & Objectives:**
  - Wire `--look-lock` flag to inject an in-memory Halifax PlaceWindow into `InTownViewModel` with 5 skins and realistic candidate cards.
  - Idle `--page intown` without `--look-lock` remains the clean empty plate.
  - Add "In town" chip on Today tab for qualifying days (pointing to the day's window overlay).
  - Pin ViewModel strings and word budgets in `client/tests/tst_intown_chrome.cpp`.
  - Manual verification on Android and Windows displaying all 5 skins.
- **Files Touched/Created:**
  - `[MODIFY] client/intown/InTownViewModel.h`
  - `[MODIFY] client/intown/InTownViewModel.cpp`
  - `[MODIFY] features/today/qml/TodayScreen.qml` (add In Town chip)
  - `[MODIFY] client/tests/tst_intown_chrome.cpp`
- **Key Decisions Enforced:** K15, K25, K36, Q5.
- **Verification Command:** `ctest -R tst_intown_chrome --output-on-failure`

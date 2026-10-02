# Wave: skin-category map settings spec

Kelby asked for a settings menu that chooses which skin goes with which category of times and events. This wave specifies a device-local category-to-skin map built from the app-spec §2.7 "Automatic switching" proposal table: no new skins, no sensors, no proposal banner — K14 stays deferred. A reader can implement from this file without guessing a category.

## What this wave adds

A settings menu with exactly one control: which skin goes with which category of times and events. The categories are the eight rows of the §2.7 proposal table — no invented occasions. There is no Settings screen in the tree (app-spec records that Briefs 10–18 built none, and that the 4K, storage, and media-budget rows wait for a later Settings brief), so this wave builds the smallest surface that hosts this one control and nothing else.

Sources read: `docs/app-spec.md` §2.7 (proposal table and rules, lines 264–318) and §2.8 word budget; `docs/design-brief-06-ui-appearance.md` decision K14; `client/SkinController.h` / `.cpp`; `kit/SkinCatalogue.cpp`; `client/tools/word_budget_check.py`; `kit/DestinationCatalogue.cpp`; `client/JsonFileStore.h`; `docs/keel-layer3-review.md` (empty root does no I/O, every byte through JsonFileStore).

## The category list

One row of the §2.7 proposal table is one category. Eight categories, in table order:

| # | Stable id | Light | Time | Place | Default skin | Label (chip) |
|---|---|---|---|---|---|---|
| 1 | `sun_day_atplace` | Sun | Day | AtPlace | `port` | Sun ashore |
| 2 | `sun_day_intransit` | Sun | Day | InTransit | `port` | Sun transit |
| 3 | `bright_day_intransit` | Bright | Day | InTransit | none | Bright cabin |
| 4 | `indoor_day_dusk_any` | Indoor | Day or Dusk | Any | none | Indoor day |
| 5 | `indoor_night_intransit` | Indoor | Night | InTransit | `deck` | Night aboard |
| 6 | `dark_night_atplace` | Dark | Night | AtPlace | `night` | Dark pier |
| 7 | `dark_night_intransit` | Dark | Night | InTransit | `deck` | Dark transit |
| 8 | `leaveby_sun` | Sun required | Any | Any, leave-by screen open | `port` | Leave-by sun |

- Rows 3 and 4 propose nothing today; the screen still shows them, with None as their current choice. Every row the table has is one row the screen shows.
- Row 8 is the leave-by row: Light must be Sun, Time and Place are Any, and it is the one category that applies at once without asking (§2.7 rule 5).
- Skin ids and display names come from `kit/SkinCatalogue.cpp` and nowhere else: `programme` "Journal", `port` "Port", `deck` "Deck", `night` "Night ashore", `chartroom` "Chartroom". The app-spec §2.6 word **Plain is not a catalogue id** — the fifth skin in the catalogue is Chartroom, and that is what the picker names. No Plain row, no new skin.
- Resolution is a pure function `resolve(light, time, place, leaveByOpen)` returning a catalogue id or none, with no sensor read and no network call. Row 8 matches on `leaveByOpen && light == Sun`, whatever Time and Place are.

## Word budget

App-spec §2.8 ceilings, as the task pins them: screen title 3 words, button 2, chip 2.

- Screen title: **"Theme map"** — 2 words, under the 3-word ceiling.
- All eight category labels above are chips and all are ≤ 2 words.
- Buttons: "Back" (1 word), "Reset map" (2 words). Skin choice chips are the catalogue display names — "Journal", "Port", "Deck", "Night ashore", "Chartroom" — all ≤ 2 words.
- Every string paints as a bind through a `Settings.*` name, never a QML literal. `word_budget_check.py`'s BIND_RE accepts any capitalized singleton, so the new names must join CHROME in that script or the gate fails on an unknown bind. Bound chrome adds no literal words, so CHROME_BUDGET does not move.

## Storage and behavior

- The map is **device-local and does not sync** — a skin describes where a device is, not who a user is (§2.7). The manual skin stays where it is today: QSettings `skin/id` inside SkinController, untouched.
- The map is written through **JsonFileStore** (`client/JsonFileStore.h`): `write()` fills `<path>.tmp` then renames it onto the destination; `read()` recovers the scratch file when the destination is absent. Path is the injected store root plus `/skin/category-map.json`. One JSON object: `{"version": 1, "categories": {"sun_day_atplace": "port", ...}}`.
- **An empty store root does no I/O**: with no root injected, the map holds catalogue defaults in memory and neither reads nor writes a file (the keel-layer3-review rule: a Feature may hold a Client cache by value when the root is injected, an empty root does no I/O, every byte goes through JsonFileStore).
- On read, an unknown category id or unknown skin id is dropped and that row falls back to its table default. A corrupt file is a miss, never a crash.
- **A manual skin choice still holds for the rest of the day** (§2.7 rule 2). The map chooses what a category proposes; it never clears a manual hold. This wave ships the map, not the proposer: nothing applies it at runtime except the tests.
- **Row 8 still applies at once**, and the app says it switched (§2.7 rule 5). The user may change which skin that row uses — any of the five catalogue skins — but **may not turn that row into a question**: no toggle, no "ask first", no off switch on that row.
- **Look-lock still forces programme and ignores the map.** `SkinController::setLookLock` / `restore()` are unchanged; the map never applies under look-lock, exactly as the stored skin is ignored there today.
- SkinController's class comment "No automatic proposals (K14)" stays true — this wave adds a data table a later proposer reads, not a proposer. Ctrl+T still cycles.

## Still deferred — K14 holds

This wave adds no ambient-light sensor, no GPS or conveyance place detection, no sunrise/sunset lookup, no proposal banner, no once-per-hour / three-per-day rate limits, and no global "turn automatic switching off" control. `docs/design-brief-06-ui-appearance.md` K14 keeps automatic proposals deferred; sensors and place logic are later A01/A06 territory. The eight-row map is the table a later proposer will read, and the acceptance test resolves a category to a skin with no sensor and no network.

## Implement targets

New files:

- `client/SkinCategoryMap.h` / `client/SkinCategoryMap.cpp` — the eight categories (stable ids, three signals, defaults, labels), `resolve(light, time, place, leaveByOpen)`, and load/save through JsonFileStore with the root injected.
- `client/SettingsModel.h` / `client/SettingsModel.cpp` — QML singleton `Settings`: `mapTitle`, the eight labels, the chosen skin per category, and the five catalogue choices; writes through SkinCategoryMap on change.
- `client/qml/SettingsScreen.qml` — the screen; binds only `Settings.*` names.
- `client/tests/tst_skin_category_map.cpp` — the test below.

Touched files:

- `kit/DestinationCatalogue.cpp` — one OverlayRow, id `settings`, over `today` (the pattern Leave-by and Capture already use), so `--page settings` resolves. The catalogue tests project from the table rather than pin an overlay count.
- `client/CMakeLists.txt` — the new sources into TripPlannerClient.
- `client/tests/CMakeLists.txt` — `tp_add_cpp_test(tst_skin_category_map tst_skin_category_map.cpp LIBRARIES TripPlannerClient)`.
- `client/tools/word_budget_check.py` — the `Settings.*` names join CHROME.

## The test that fails first

`client/tests/tst_skin_category_map.cpp`, and its first case is the resolution table: `resolve(Sun, Day, AtPlace)` → `port`, then the other seven rows in table order, written before SkinCategoryMap exists. It then pins, in order: row 8 resolves `port` with Time and Place set to anything; a stored override round-trips (write, fresh instance reads it back, no `.tmp` left behind); an unknown stored skin id falls back to the row default; an empty root performs no file I/O; and `resolve()` takes no sensor and no network object, so it cannot call either. `tst_skin_controller.cpp` stays green and untouched — Ctrl+T, QSettings `skin/id`, and the look-lock path are not this wave's seams.

## Out of scope

New skins, palette edits, account sync, push notifications, a pull request, 4K or storage settings, the media-budget / storage-line / device-list Settings rows, the ambient-light sensor, GPS place detection, the proposal banner and its rate limits, and the global automatic-switching off switch.

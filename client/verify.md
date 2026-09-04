## Sub-features

Durable device state: fixture trip, JSON last-good stores, artwork cache files. No screen of its own.

## How to get to it (user POV)

Not a screen. `app/tools/launch.ps1 --look-lock` and idle Today paint the design fixture this home loads (`client/fixtures/escape_day6.json`). Last-good files sit under AppDataLocation, in the shared store since TDD step 3.5: `days/trip_calendar.json`, `leaveby/leave_by_answers.json` (one record per date, where it used to be one file per date), artwork under `artwork/`. Ctrl+T cycles skins when not look-lock.

Good: look-lock stays Programme; last-good still paints after a restart; a missed walk or day file is a miss, not a blank.

## Gotchas

Caches and the Skin singleton compile here. `DayTripRepository` is Host (it includes `AssetChannel`). `tp_forbid_network(TripPlannerClient)` is FATAL_ERROR on a direct `Qt6::Network` link. Theme.qml lives on the `TripPlanner.Skin` module so Feature QML can import it without a cycle against the app URI. Feature sources that name `JsonFileStore`, `QSaveFile`, or `QSettings` fail keel-check `storage_pattern`.

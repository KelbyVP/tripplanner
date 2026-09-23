# Are We There Yet? / Memories / About / Update — before & after

| Field | Value |
|---|---|
| **Date** | 2026-09-23 |
| **Ship** | `0.6.9` (versionCode `609`) |
| **Branch** | `cursor/awt-memories-about-fix-9380` |

## Diagnosis — why the phone showed enroll / nothing captured

1. **Empty state was enroll-first.** `MemoriesScreen.qml` always painted `Enroll` at the top and centered `Nothing captured.` when the ledger was empty. Face enrollment is person search (Brief 18 K27), not the take path. On an empty library that is exactly what Kelby saw: enroll + empty, no clear take picture / take video / talk.
2. **#90 was a thin CaptureBar patch.** It hosted an icon-only `CaptureBar` under Memories, gated on `Platform.hasCamera`. Mic + camera icons at the bottom do not read as “take picture / take video / talk,” and video still lived as press-and-hold inside `CameraView`. The product ask in `docs/memories-capture-spec.md` §5.1–5.6 was not met by that patch alone.
3. **Share and kind filter were not on the Memories page.** Share lived only on the review tray day headers. Kind labels existed on the ViewModel but nothing on the screen filtered by photo / video / voice.
4. **Tap-to-open stills were partial.** `MemoryDetail` already bound Image to `selectedSource` / `selectedPoster` (no Qt Multimedia on this path — Brief 18 K17). Collection via `CaptureIndex` was already wired in `SessionAttach`. Stamp (time + coords) already happens at capture (Brief 15 K7–K9 / K22–K23). Those seams were fine; the UX around them was not.
5. **Not “#90 missing from the build” as the sole cause.** Channel `latest.json` already carried `0.6.8` (sha `d354f909…`, released 2026-09-23T07:42:39Z) which included the CaptureBar patch. Even on that build the empty plate still read enroll-empty.

## Diagnosis — why open did not offer an update

`UpdateService::isUpdateAvailable` prefers the version string and returns false when remote == installed. Channel and the shipped APK were both **0.6.8**, so `AppFrame` → `Update.checkForUpdate()` correctly set `hasUpdate = false` and the `UpdateDialog` Loader stayed inactive. Not a skipped check, not a wrong channel URL (`https://pb.rock-my-retirement.com/updates-tripplanner`), not a suppressed dialog, not a compare bug on unequal versions. **Equal version is “already current.”** Fix: ship **0.6.9** so any installed `≤ 0.6.8` is offered the update on open.

## After

| Area | Change |
|---|---|
| **Brand** | `TripGate.brandLine` → `Are We There Yet?` (empty plate, About, onboarding already matched). |
| **About / Settings** | Frame `About` opens `AboutSheet` with brand + `Version <app version>`. |
| **Memories take** | Labeled **Photo / Video / Voice** on `MemoriesScreen` call `Capture.openCamera` / `startVideo` / `startVoice`. Enroll hidden when empty. |
| **Filter** | Same-page **All / Photo / Video / Voice** via `Memories.setKindFilter`. |
| **Collection / open** | Unchanged ledger; list refreshes on Capture changes; tap opens `MemoryDetail` (photo still / video poster / voice duration). |
| **Share** | Day-header **Share this day with the trip** on the main list; still fail-closed on `ScreeningService::ready()`. |
| **Update** | Project version **0.6.9** / code **609**. Opening the app against channel `0.6.9` prompts when installed is older. |

## Verify / publish

1. Merge this PR to `master`.
2. Dad2023: `git pull --rebase`, then house `publish` from `.cursor/house.json` (with `-NoUsb` / Dad2023 Qt prefixes as required).
3. Confirm `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` shows `0.6.9` / `609`.
4. Open the installed app → update dialog → install → Memories shows Photo / Video / Voice, not enroll-empty.

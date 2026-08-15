# Design: Brief 15 — Capture (fixture item 8)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 15 — on-device capture |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Draft. Rev 5: import reversed into scope. Two media source classes, `app_capture` and `imported`. Full-resolution import through the system photo picker on Android and a chosen folder on Windows (**K37**, **PR 8**). Rev 4: one `media-capture` library and one `MediaSource`; Health Tracker reuse named; enroll once globally, match per scope; Android package proof first; transcription reversed back into scope. |
| **Depends on** | Briefs 01–05, 06, 06b, 07–09 in tree. **Brief 10** for the visible day’s `date`, `id`, and `portName`, **and for `extra.ship_time_offset_min`, which PR 1 requires** (**K9**). **Brief 12** persists the same field. Brief 11 occasion id is optional. **TDD 01 §6.4** owns device identity through `IPlatformServices` (**K21**). |
| **Immediate use** | Today `CaptureBar`. Voice, photo, and video write files on the device. |
| **Generation host** | None. Capture is local sensors plus the filesystem. dad2023 does not see media. |
| **Numbering** | This brief is **15**. Cross-brief references use the full form, for example **Brief 15 K9** or **Brief 06b K1**. |

This document locks what capture **is**. It is detailed enough that a build brief can be written largely by transcription.

**Key Decision numbering:** all **K1–K37** below are **Brief 15** decisions.

**Where this brief and Brief 06 disagree, this brief wins for capture only.** Brief 06 left A05 as a toast. A toast is not a write.

**Where this brief and Brief 18 disagree, Brief 18 wins for review, purge, albums, and share.** This brief owns the disk store. Brief 18 consumes it.

**Seam lock (orchestrator, 2026-08-14):** one `CaptureIndex` at `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`. No second type under `D:\projects\tripplanner\client\src\memories\`.

---

## Overview

`D:\projects\tripplanner\client\qml\components\CaptureBar.qml` flashes three fixture toasts and writes nothing. App-spec **A05** outranks later polish: raw media with correct timestamps can be processed later; media never captured is gone. Product §10.2–10.3 and HANDOFF §5 item 7 require a `DeviceClock` record. Sharing is default-deny. Screening, if it runs at all, runs on the phone in Brief 18.

This brief replaces the toast with real capture. Voice, photo, and video land in app-private files. One `CaptureIndex` records each file, the clock stamp, the visible day, a personal-scope flag, a poster (video), and duration. Radio off is the happy path. There is no T4 upload in this brief: `ArtworkSession` is `artwork-client@tripplanner.local`, which must not author T4. Video stays on the device. Albums, share links, and the Memories tab stay in Brief 18.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| CaptureBar | `D:\projects\tripplanner\client\qml\components\CaptureBar.qml`. Three icon buttons. `onPressed` / `onReleased` / `onClicked` call `flash(Today.toast*)`. No file, no clock, no index. |
| Today toasts | `TodayViewModel::toastVoiceStart()` at `D:\projects\tripplanner\client\src\TodayViewModel.cpp:576–594` returns `"Recording voice (fixture)"`. Saved / photo / video are the same shape. `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp:674–681` pins the four strings. |
| Today layout | `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml:20–27`. `Loader` is `active: Theme.phoneChrome`. Windows Today has no capture row. |
| Theme predicate | `D:\projects\tripplanner\client\qml\theme\Theme.qml:37`. `phoneChrome` is `Qt.platform.os === "android"`. |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py:12–13`. CaptureBar is icon-only at rest. Toast strings are not at-rest chrome. BIND_RE allows only `Today` and `LeaveBy`. |
| Leave-by overlay | `D:\projects\tripplanner\client\qml\AppFrame.qml:14–15`, `81–85`. `leaveByOpen: initialPage === "leaveby"`. Not a Destinations tab. Unknown `--page` ids fall through to Today (`AppFrame.qml:12–14`). |
| `memories` | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:244–275`. T4. Kinds `photo`, `voice`, `note`, `video`. File field `media`, **max 52 428 800 bytes (50 MiB)**, `protected: true`. Seed already writes Scope A/B/C rows (`D:\projects\tripplanner\tests\fixtures\reference-trip.js:568–619`). |
| `device_clocks` | `002_collections.js:317–322`. T4. `device` required. `PARENT_OF.device_clocks` copies from `devices` (`D:\projects\tripplanner\pb\pb_hooks\catalog.js:53`). |
| `devices` | `002_collections.js:16–26`. T4. No client registration flow. |
| Day offset | Server `days.ship_time_offset_min` exists (`002_collections.js:79`). Escape seed writes `0`. Brief 10 last-good stores `id`, `date`, `kind`, `port_name`, `country`, `scope`, and `extra` (**Brief 10 K26**). It does **not** persist `ship_time_offset_min` today. `extra` is `{}` unless Brief 12 / a Brief 10 extra fill writes it. Fixture `escape_day6.json` has no offset field. |
| Session | `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp:33–48` logs in as `artwork-client@tripplanner.local` via `TP_URL`, `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD`. |
| Transport | `ArtworkTransport` is GET + POST JSON. No PATCH. No multipart. Brief 18 K7: do not add `patch` / `del`. |
| Qt Multimedia | Not in `D:\projects\tripplanner\client\CMakeLists.txt`. `DEPENDENCIES` are QtQuick and QtQuick.Controls only. |
| T4 file URL | Isolation test 9 at `D:\projects\tripplanner\tests\access\isolation.test.js:268` already covers the protected-file trap. |
| Memories tab | Brief 18. Consumes this brief’s `CaptureIndex`. |

### Pain this brief closes

1. A press records nothing. Capture must work before the sailing on 2026-09-26. Data never captured is gone.
2. Fixture toasts pretend A05 shipped.
3. No `DeviceClock` observation exists, so later filing cannot interleave four travelers.
4. There is no personal-scope landing place on the device.

### What this is not

- The Memories tab, purge UI, albums, share links, or promotion (**Brief 18**).
- A01 device registration, SQLite store, or full collection sync.
- A T4 create from `artwork-client@tripplanner.local`.
- A catalog AFTER_WRITE that would 400 seed Scope A/B/C memories or §7.4 promotion.
- A drafted journal entry (product §10.5).
- Agent-authored captions.
- Hosted vision.

---

## Goals and non-goals

### Goals

1. **Real writes.** Voice, photo, and video produce files on the device. A process restart still finds them.
2. **Radio off.** Capture does not call the network. Airplane mode is the acceptance path. A take never starts a drain.
3. **DeviceClock observations** on every successful write, stored in the local index.
4. **Default personal scope** as a **client write rule**. Index `scope_kind = "personal"`. Nothing pools.
5. **Stamp at capture.** Wall time, ship time, day date, device id. Omit facts that have no source.
6. **Video as specified.** 1080p 60 default, 3-minute clip cap, audio kept. Write a poster JPEG and `duration_ms` so Brief 18 can paint video without Multimedia.
7. **One `CaptureIndex`.** Disk store here. Brief 18 mutators live on the same type.
8. **Honest idle backup.** Photo/voice upload does not run unless a later session is the traveler. Video stays local (50 MiB cannot hold a 3-minute 1080p60 clip).
9. **Honest screening.** v1 does not screen, and it says so. No promotion path and no share path ships until Screening has an owner (**K10**).
10. **Gate coverage.** Every seam gets expected, edge, and error cases. Qt Multimedia bodies are not on `TripPlannerCore`.
11. **Selective import at full resolution.** The traveler picks a photo the phone's own camera app
    took, and the app copies it whole (**K37**, **PR 8**). The app never imports a camera roll.

### Non-goals

- Albums, `album_media`, `share_proposals`, share links.
- Purge UI (mutators exist on the index so Brief 18 can call them; this brief does not paint them).
- 4K encode. No Settings screen exists in Briefs 10–18.
- Lock-screen start when the app is not open.
- A `devices` or `device_clocks` row on `:8091`.
- Raising `memories.media` maxSize.
- `assertMemoryPersonalScope` or any `AFTER_WRITE` on `memories`.
- `patch` / `postParts` / `del` on `ArtworkTransport`.
- Weather, heading, ship GPS.
- ~~Windows file-import as a substitute for the camera.~~ **Kelby reversed this line on 2026-08-15.
  Import is in scope. It is not a substitute for the camera; it is the only route to a photo the
  phone's own camera app took.** Since 2025-03-31 a third-party application cannot enumerate or
  address such a photo, because the platform withdrew the library scopes. The system photo picker
  is the one route on Android, and a chosen folder is the one route on Windows. **K37** states the
  rule and **PR 8** ships it. Two limits stay: the traveler picks each photo, and the app never
  reads a whole camera roll.
- An automatic import, a background sweep, or a camera-roll mirror. Every import is a pick (**K37**).
- QML Network. QML still computes nothing.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **A toast is not a write.** `CaptureBar.flash` may only report a controller result after a file and an index row exist, or after a named refusal. | Product: capture beats polish. |
| **K2** | **Local files first. Radio off is the happy path.** Capture never blocks on login, sync, or `:8091`. Save never calls transport. | App-spec A05. |
| **K3** | **Smallest JSON index, not A01 SQLite. It is a sanctioned interim store.** Root is `QStandardPaths::AppDataLocation + "/captures/"`. Atomic write (temp + rename). Device id comes from `IPlatformServices` (**K21**), not from a file this brief owns. TDD 01 §9 sanctions `CaptureIndex` and withdraws the claim that capture waits for the local database. Capture runs ahead of TDD 01 Phase 3 steps 3.5 and 3.6. **The migration is a named, owned follow-up, not an open end:** an `index.json` to `store` import is an exit condition of TDD 01 Phase 5 step 5.4. See the import contract below. | After `main.cpp` sets org + app to `TripPlanner`, `AppDataLocation` is `…/TripPlanner/TripPlanner` (see `ArtworkPipelineLog.cpp:18`). A JSON ledger ships this month; a SQLite store does not. An interim store with no named import becomes a second permanent store. |
| **K4** | **In-app sensors. No hand-off to the system Camera or Recorder app.** Qt Multimedia C++ under `D:\projects\tripplanner\client\src\capture\`. One sensor seam, `MediaSource`, serves all three media (**K34**). One wrapper, `QtMediaSource.cpp`, links on TripPlannerApp and on `tst_qt_capture_sources.cpp` (**K20**). | App-spec §6.3. |
| **K5** | **Video default is 1080p 60, 3-minute cap, audio kept.** HEVC (`hvc1`) when `QMediaFormat` supports it; else H.264 (`avc1`). Smooth vs Standard lives on `CameraView` (two-item strip). **No 4K control. No Settings row.** | App-spec §14 / §16. There is no Settings screen in Briefs 10–18. |
| **K6** | **Every capture is personal-scope on the client write.** Index `scope_kind = "personal"`. No setting shares by default. | Product §10.7. |
| **K7** | **`DeviceClock` is local in this brief.** One observation per successful write, in `index.json` `clocks[]`. Do not create `devices` or `device_clocks` on the server. | `device_clocks.device` is required. No registration flow. |
| **K8** | **Stamp at capture, not at review.** Required: `id`, `kind`, `source` (**K37**), `path`, `sha256`, `bytes`, `mime`, `wall_at`, `ship_at`, `device_local_id`, `scope_kind`, `backup`, `review_state`, `poster` (video), `duration_ms` (voice/video). Optional: `day_date`, `day_id`, `occasion_id`, `port_at`, `coords`, `fix_accuracy_m`, `place_name`, `ship_offset_min`, `clock_confidence`, `offset_source`, `transcript` (voice, **K11**), `import_filename`, `import_captured_at`, `import_device` (imported only, **K37**). `coords` is `null` or `{ "lat": n, "lon": n }`. | Product §10.3. Brief 18 needs poster + duration (**Brief 18 K17**). An imported row stamps the import instant and keeps the original instant beside it. |
| **K9** | **Offset read order (locked), and the source field is a hard dependency of PR 1. Severity: Critical.** `setDayStamp` fills `shipOffsetMin` from, in order: (1) `DayIdentityRow.extra["ship_time_offset_min"]` if that key is a number; (2) else the fixture day’s offset if the fixture later exposes one (`escape_day6.json` has none today); (3) else `0`. Source is `day_field` / 0.4 when (1) or (2) hit, including a present `0`. Source is `unknown` / 0 when (3) supplies the default `0`. **Brief 10 and Brief 12 must persist the server field `days.ship_time_offset_min` as the additive extra key `ship_time_offset_min` on each last-good day row before PR 1 merges.** This is a requirement, not a request. Step (3) is a test path and a slipped-dependency path. It is not the production path. Do not invent a per-sea-day advance. Day `date` / `id` / `portName` still come from the visible `DayIdentityRow`. If there is no day, the file still writes; `day_date` is empty. See the severity note below. | TDD 01 gap C13 rates `ship_time_offset_min` **Critical**: the reference trip advances about six hours eastbound, and product-spec §6.4 calls a wrong ship clock the disaster case. The advance happens once. A photograph stamped with the wrong hour cannot be restamped later, because the true offset is gone with the moment. Brief 10 K26 last-good drops unknown siblings, so `extra` is the extension hook. Brief 12 K9 already names the additive. |
| **K10** | **Screening does not run on write, and screening has no owner today.** Index `screened = false`, which means "not classified". It never means "clean". Brief 18 refused the hand-off (**Brief 18 K5**), and no other brief holds it. product-spec §10.7 requires on-device screening, so no brief may decline it. **The rule: no media promotion path and no share path ships until Screening has an owner.** That blocks the promotion step and the share step only. It does not block capture. Raw capture with correct timestamps is the thing nobody can recreate. Video sample rule for the owning brief: every 1 s up to 60 s, every 2 s after, plus first, last, and each scene change. | TDD 01 §6.6 moves Screening from out of scope to a blocking precondition and records the loop: Brief 15 hands it to Brief 18, Brief 18 hands it back, and both hand it to a brief nobody has written. Zero implementations exist. A share path over unscreened media is the highest-risk screen in the product. |
| **K11** | **Transcription ships for this trip. Reversed 2026-08-15 by Kelby.** Rev 0 through rev 3 read "no transcript in v1"; that decision is withdrawn, and product-spec §10.3, §14.4, and §14.5 stand as written. Transcription runs on the device, and it defers when the hardware cannot do it. **The recording is the memory. The transcript is a convenience.** A failed transcription never loses the audio: the file, the index row, and the clock stamp are already written before the recognizer starts. **Two libraries, not one:** `media-capture` produces files, and `speech` produces text. That split does not change **K34**; a medium is still a row in `MediaKindTable()` inside `media-capture`. TripPlanner adopts `D:\Projects\Diet\src\platform\speech\speechcontroller.h` rather than writing a new recognizer, and adds a null back end plus a transcript on the take record. PR 7 ships it. | product-spec §10.3 stamps context at capture, not at transcription. §14.4 lists transcription as on-device, else deferred. §14.5 answers "voice transcription: on trip". §10.3 already carries the reasoning this decision keeps. |
| **K12** | **Agents do not author journal text.** `caption` is empty. No note editor in this brief. `setCaption` exists so Brief 18 can call it. | Brief 09 K17 spirit. |
| **K13** | **No T4 upload in this brief.** `backup = local_only` on every row. Video stays local even later (50 MiB). Do not raise `memories.media` maxSize. | `ArtworkSession` is the artwork mailbox (**K14**, **K15**). Brief 18 K8 already forbids that mailbox on T4. |
| **K14** | **Personal-scope is a client write rule, not a catalog veto.** Do not add `memories` to `PARENT_OF`. Do not add `AFTER_WRITE.memories` or `assertMemoryPersonalScope`. Seed Scope A/B/C rows stay legal. §7.4 promotion stays legal. | `denorm.pb.js` runs AFTER_WRITE on create, including superuser seed. Brief 18 K13. |
| **K15** | **Do not extend `ArtworkTransport`.** No `patch`. No `postParts`. No `del`. No `MemoryChannel` POST. GET/POST stay artwork and caption. | Brief 18 K7. Shared lock: no second Network stack, and no new verbs until traveler auth exists. |
| **K16** | **`CaptureController` is a QML singleton `Capture`.** `Today.toast*` go away. `CaptureBar` binds `Capture.toast` and calls `Q_INVOKABLE` methods. | Brief 06 K7. |
| **K17** | **`--page capture` is a stack overlay, like leave-by.** `AppFrame.captureOpen: initialPage === "capture"`. A `Loader` hosts `CaptureScreen`. **Do not add a Destinations tab.** Unknown ids still fall through to Today. Today capture row stays `Theme.phoneChrome`. | `AppFrame.qml:12–15`. Adding `capture` to `Destinations.tabs` would create a fifth nav item. |
| **K18** | **Two Today controls, not three fixture icons.** Voice is press-and-hold (lock-slide keeps the take). Camera opens a viewfinder: tap shutter = photo, press-and-hold shutter = video. Photo / Video strip plus Smooth / Standard on `CameraView`. | App-spec §6.3. |
| **K19** | **Lock-slide voice is v1. Lock-screen start with the app closed is not.** On Android the session survives screen-off while a take is active. | Product §10.3 wants a tile this brief does not design. |
| **K20** | **Test first. Sensors are one seam.** The abstract `MediaSource` lives in Core and covers voice, photo, and video (**K34**). `QtMediaSource.cpp` stays one thin wrapper. It compiles into TripPlannerApp **and** into `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp`, which calls `probe()` under `QT_QPA_PLATFORM=offscreen` (expected: false, no hardware). `verify-ui.ps1` also skips that one name next to `main.cpp` (lines 425–427) so an untested wrapper line is not “never loaded.” ctest never opens a camera. Encode logic stays in Core behind fakes. | `verify-ui.ps1:420–438` fails any `client\src\**\*.cpp` with no coverage row. App-only is not enough. |
| **K21** | **One device id, sourced from `IPlatformServices`. This brief does not mint a second one.** Do not create `AppDataLocation + "/device_local.json"` as a rival identity. `IPlatformServices` (TDD 01 §6.4) owns device identity and registration, and it is backed by `core-kernel`'s `deviceid.h` (TDD 01 §8, step 5.0). `CaptureController` reads `IPlatformServices::deviceId()` and writes that value into `device_local_id`. The interface is pure at the seam, so tests inject a fake id. `first_use_done` is app state, not identity: keep it in `QSettings` or in a small `app_state.json`, and never beside a device id. If `IPlatformServices` has not landed when PR 1 starts, PR 1 still calls the interface and ships a stub that returns the same id the platform will return; it does not invent a second file. | Two device identities cannot both be the device. The `sync` engine of TDD 01 Phase 5 step 5.5 breaks conflict ties on device id, so a rival id makes two devices out of one and a tie-break silently picks the wrong version. TDD 01 §6.4 names the two rival sources and rules that one id must win before either ships. `device_clocks.device` will point at the registered id, not at a private UUID. |
| **K22** | **Ship time formula.** `ship_at = utc_now + shipOffsetMin` using the **K9** number (always an int). `offset_source` / confidence follow K9. **The in-app camera path must not treat self-written EXIF as a source.** Reserve `exif` for a later import path. GPS-anchor solve is a **later PR, not Brief 18**. | Product §10.2. Brief 10 last-good does not store the field today. |
| **K23** | **Location is optional and never blocks a write.** If the permission is denied or the fix is older than 120 s, omit `coords`. | Mid-ocean GPS may be weak. |
| **K24** | **Storage guard.** Before video, require free bytes ≥ (3-minute budget at the current setting) + 200 MiB. Before any write, refuse if free < 50 MiB. Warn when used / (used + free) on the capture volume ≥ 0.80. | App-spec §14. |
| **K25** | **Crash-safe index.** Write `index.json.tmp`, `flush`, then rename over `index.json`. A load that cannot parse keeps the last good file and logs `index_corrupt`. Never delete media because the index failed. | A mid-write crash must not lose the take. |
| **K26** | **QML still computes nothing.** Timestamps, sha256, day stamp, remaining clip seconds, level, and backup state live in C++. | Brief 06 K7. |
| **K27** | **Qt Multimedia is allowed only under `client/src/capture/` and `client/qml/capture/`.** `find_package` adds `Multimedia`. `qt_add_qml_module` `DEPENDENCIES` adds `QtMultimedia`. `CameraView.qml` is in `QML_FILES`. Network stays forbidden there. | `qmllint` fails without the DEPENDENCIES line (`CMakeLists.txt:53–56`). |
| **K28** | **Occasion stamp is optional.** If Brief 11 exposes a current occasion id, write it. Else empty. Do not infer from clock vs `occasions.start`. | Wrong occasion is worse than empty. |
| **K29** | **Drain is idle.** `CaptureController` has no save-time upload. A named `drain()` exists for a later traveler session (`TP_MEMORIES_EMAIL` / `TP_MEMORIES_PASSWORD`). It no-ops when those are unset, when the email is `artwork-client@tripplanner.local`, or when the session is the artwork editor. Gate: a take with a live fake `ArtworkSession` records **zero** transport calls. | Closes the radio-off hole. Brief 18 K8. |
| **K30** | **Notification text stays generic.** | Existing product law. |
| **K31** | **`memories.caption` is not this pipeline.** Brief 09 separated hero captions. This brief writes empty and exposes `setCaption` for Brief 18. | Confusion risk named in Brief 09. |
| **K32** | **Test first. Both gates stay green on every PR.** | `D:\projects\tripplanner\CLAUDE.md`. |
| **K33** | **One `CaptureIndex` at `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`.** Brief 15 owns the disk store. Brief 18 consumes it. No `client/src/memories/CaptureIndex.h`. Record type is `CaptureRecord`. One remote key: `remote_id` (no `server_id`). `ingestRemote(const CaptureRecord &row, const QByteArray &bytes)`. Review states `kept` \| `trash` only. No `markRejected`. Poster + `duration_ms` stay persisted for Brief 18 paint. Tests inject `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`. | Orchestrator lock. Matches revised Brief 18 consume ABI. |
| **K34** | **One `media-capture` static library, and one `MediaCapture` API for all three media.** Voice, photo, and video share one API and one target. A medium is a row in `MediaKindTable()`. A medium is never a class and never a library. **Reject a separate `voice-capture` library by name.** A per-medium library makes a new media type a new library, and each such library has one consumer, `CaptureController`. The one sensor seam is `MediaSource` (**K20**). | TDD 01 §4 invariant **I3**: a new media type is a table row. A `voice-capture` target turns the fourth medium into a fourth target, a fourth permission path, and a fourth test suite. One consumer does not pay for a library. |
| **K35** | **Enroll once, globally. The face signature is an attribute of the person, not of a scope.** Migration `012_face_enrollment.js` adds three fields to `users`: `enrollment_photos` (file, `maxSelect: 5`, images only), `face_signature` (JSON under 4 KB, up to five L2-normalized 128-float SFace embeddings), and `face_signature_model` (text). **Keep five vectors. Do not average them.** A match scores the best cosine across the five. The only enrollment source is the person's own `enrollment_photos`; **a photograph taken inside a scope is rejected as an enrollment source.** The rule is compiler-enforced: `EnrollmentPhoto` is a distinct C++ type from `CaptureMedia`, and `FaceSignature::compute()` accepts only `EnrollmentPhoto`. | Kelby, 2026-08-15: name Jill once, and the app finds her in the other photographs. The mean of a bearded face and a clean-shaven face matches neither, so five vectors stay. `face_signature_model` makes a model change invalidate the signature instead of mismatching in silence. Invariant **I6** holds by flow direction: the signature travels into a scope and carries nothing out, because nothing from any scope ever entered it. |
| **K36** | **Matches stay per scope, and nothing refines the signature.** One `faces/index.json` per scope, on one device. It never syncs, never exports, never enters a backup, and never merges with another scope's file. A search in one scope reads that scope's matches and that scope's media only. **No self-refinement:** the global signature changes only when a person adds or removes an enrollment photo. Match quality improves through a **local confirmed gallery** inside that scope's `faces/index.json`, and each scope scores against the global signature plus its own local gallery. See "Face data" below. | TDD 01 §4 **I6**: no derived artifact crosses a scope boundary. A merged index reports that a person appears in a scope the searcher cannot open, which leaks membership without a photograph on screen. A vector re-fitted on one scope's pixels is a lossy encoding of that scope's faces on a globally readable row, which is the same breach one layer down. |
| **K37** | **Two media source classes, and the class is a field.** `source` is `app_capture` or `imported`. `app_capture` means the app took the media through `MediaSource` (**K4**, **K20**). `imported` means the traveler picked the file from the device (**PR 8**). **The class is a value on the media row. It is never a branch in code, and never a second type, a second library, a second index, or a second folder.** One `MediaKindTable()` row still names the medium (**K34**); `source` names where the bytes came from. Every later reader treats the two classes alike: the review list, the face index, the trash, the tombstone, and the import to `store`. **Import is selective and full resolution.** The traveler picks each photo. The app copies the whole file and never downscales it. **An imported photo takes the scope of the row it joins, and it never crosses a scope boundary.** | TDD 01 §4 invariant **I3**: a new media type is a table row, not a branch. A branch on origin would fork every reader, and the fourth reader would forget the second class. Three facts force full resolution and the picker. (1) A full-page photo in a Blurb 10 by 8 album needs about 3000 pixels on the long edge for 300 DPI. A 2048-pixel copy gives about 205 DPI and prints soft, and print is the end product of the trip. (2) The application cannot fetch the Google original later: a picked item's URL is documented as active for 60 minutes, the documentation says not to store it, and whether a picked item id stays stable between sessions is undocumented. So the copy the app takes at pick time is the only copy it will ever have. (3) Since 2025-03-31 a third-party application cannot enumerate or address a photo the stock camera app took, because the platform withdrew the library scopes. The picker is the one route. Scope follows invariant **I6**: an imported photo is a derived artifact of nothing outside the row it joins, so it inherits that row's scope and leaves no path across a boundary. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph ui [QML - no Network, no compute]
    Bar[CaptureBar.qml]
    View[qml/capture/CameraView.qml]
    Page[CaptureScreen.qml overlay]
  end

  subgraph core [TripPlannerCore]
    Cap[CaptureController]
    Idx[CaptureIndex]
    Clock[CaptureClock]
    Abs[MediaSource abstract]
    FS[App-private files]
  end

  subgraph appOnly [TripPlannerApp only]
    QtMedia[QtMediaSource]
  end

  subgraph disk [AppDataLocation]
    Files["captures/YYYY-MM-DD/uuid.ext"]
    Poster["captures/YYYY-MM-DD/uuid.poster.jpg"]
    Ledger[captures/index.json]
    AppState[app_state.json first_use_done]
  end

  subgraph plane4 [Plane 4 TDD 01 6.4]
    Plat[IPlatformServices deviceId]
  end

  Bar --> Cap
  View --> Cap
  Page --> Cap
  Cap --> Idx
  Cap --> Clock
  Cap --> Abs
  Cap --> Plat
  Cap --> AppState
  QtMedia -.app wire.-> Abs
  Cap --> FS
  Clock --> Stamp[setDayStamp]
  Stamp --> Brief10[Brief 10 date / id / portName]
  Stamp --> Extra[extra.ship_time_offset_min else fixture else 0]
  Idx --> Ledger
  FS --> Files
  FS --> Poster
```

No edge to `:8091`. Capture does not talk to ComfyUI, Ollama, or dad2023. `ArtworkSession` is not on this path.

### What TripPlanner takes from the Health Tracker

The Health Tracker at `D:\Projects\Diet` already ships photo capture on Android and Windows.
TripPlanner takes four pieces from it. Each piece is named, and each piece has one reason.

| Piece | Source | Why |
|---|---|---|
| `PermissionController`, 41 lines, taken verbatim | `D:\Projects\Diet\src\app\permissioncontroller.h` | It gates `CAMERA` and `RECORD_AUDIO` at runtime, and it resolves `Granted` on the desktop. |
| Three Android camera lifecycle workarounds | `D:\Projects\Diet\qml\addfood\CameraCapture.qml` | Release the camera on pause. Recreate the `ImageCapture` loader, because a reused one hangs the accessibility service. Arm a four-second shutter watchdog. |
| The `QPointer` sink lifetime rule | `D:\Projects\Diet\src\services\barcode\camerascancontroller.h` | It fixed a reproduced crash. A raw sink pointer outlives its owner and the camera writes into freed memory. |
| `SpeechController`, adopted, not rewritten (**K11**) | `D:\Projects\Diet\src\platform\speech\speechcontroller.h` | It already carries owner arbitration with the three states `Free`, `Owned(ownerId)`, and `OwnedListening(ownerId)`. |

Two facts, stated plainly:

1. The Health Tracker ships **no video recorder**. PR 5 inherits nothing. Video is new code here.
2. The Health Tracker's hosted vision path stays where it is. TripPlanner does not take it, because
   **K10** and product-spec §10.7 forbid hosted vision on trip media.

TripPlanner adds two things to the adopted `SpeechController`:

- **A null back end.** A platform with no recognizer returns `available() == false`, and the take
  still saves. The null back end is the default, not an error path.
- **A transcript that attaches to the take record.** The text lands on the `CaptureRecord` of the
  voice take, not in a second store.

### Sequence — local take, radio off

```mermaid
sequenceDiagram
  actor User
  participant Bar as CaptureBar
  participant Cap as CaptureController
  participant Src as MediaSource
  participant Idx as CaptureIndex
  participant Day as setDayStamp

  User->>Bar: press-hold mic / tap shutter
  Bar->>Cap: startVoice / takePhoto / startVideo
  Cap->>Src: start
  Src-->>Cap: bytes
  Cap->>Cap: stop / encode / sha256 / poster
  Cap->>Day: date, optional offset, port_name
  Cap->>Idx: append entry + clock
  Idx->>Idx: write tmp, rename
  Cap-->>Bar: toast
  Note over Cap: transport spy = 0 calls
```

There is no backup sequence in this brief. `drain()` is a no-op.

### File layout

```
<QStandardPaths::AppDataLocation>/
  app_state.json             {"first_use_done":false}   # no device id here (K21)
  captures/
    index.json
    index.json.tmp
    2026-09-27/
      <uuid>.m4a
      <uuid>.jpg
      <uuid>.mp4
      <uuid>.poster.jpg
```

On a configured Windows box that path is `C:\Users\<user>\AppData\Roaming\TripPlanner\TripPlanner\…`.

Day folder uses `day_date` when Brief 10 supplies it, else `wall_at` date in the device zone. A later day correction in Brief 18 moves the index field, not the file, unless the traveler asks.

No per-file sidecar. `index.json` is the only ledger (**K3**).

### `index.json` schema

```json
{
  "version": 1,
  "device_local_id": "8f3c0a1e-...",
  "entries": [
    {
      "id": "c0ffee00-...",
      "kind": "photo",
      "source": "app_capture",
      "import_filename": "",
      "import_captured_at": "",
      "import_device": "",
      "path": "2026-09-27/c0ffee00-....jpg",
      "poster": "",
      "duration_ms": 0,
      "sha256": "64 hex",
      "bytes": 1843200,
      "mime": "image/jpeg",
      "wall_at": "2026-09-27T14:03:11-03:00",
      "ship_at": "2026-09-27T17:03:11+00:00",
      "port_at": "",
      "day_date": "2026-09-27",
      "day_id": "",
      "occasion_id": "",
      "coords": { "lat": 44.65, "lon": -63.57 },
      "fix_accuracy_m": 12.0,
      "place_name": "Halifax",
      "ship_offset_min": 0,
      "clock_confidence": 0.4,
      "offset_source": "day_field",
      "device_local_id": "8f3c0a1e-...",
      "scope_kind": "personal",
      "scope_id": "",
      "caption": "",
      "transcript": "",
      "screened": false,
      "review_state": "kept",
      "trash_after": "",
      "backup": "local_only",
      "remote_id": ""
    }
  ],
  "clocks": [
    {
      "id": "d1-...",
      "entry_id": "c0ffee00-...",
      "device_local_id": "8f3c0a1e-...",
      "segment_id": "",
      "day_date": "2026-09-27",
      "detected_offset_min": -180,
      "confidence": 0.4,
      "source": "day_field",
      "observed_at": "2026-09-27T14:03:11-03:00"
    }
  ]
}
```

`backup` enum: `local_only` | `pending` | `uploaded` | `pending_too_large` | `failed`. This brief writes **`local_only` only**. `pending_too_large` is reserved for a later traveler drain of video. Do not write `pending` here (that would imply a drain).

`kind`: `photo` | `voice` | `video`. Do not write `note`.

`source`: `app_capture` | `imported` (**K37**). The key is required on every row. A reader that
meets an empty `source` treats the row as `app_capture`, because every row written before **PR 8**
came from the app. No reader branches on the class; see "Two media source classes" below.

`import_filename`, `import_captured_at`, `import_device`: empty on an `app_capture` row. On an
`imported` row they carry the original filename, the original capture instant, and the device name
that the file itself reports. **They exist so a person can find the Google Photos copy by hand.
The application cannot fetch it.** A picked item's URL is active for about 60 minutes, the
platform documentation says not to store it, and the stability of a picked item id between
sessions is undocumented. These three fields are a paper trail for a person, never a handle for
code. Never store a picked URL, and never store a picked item id as a fetch key.

`review_state`: `kept` on create, or omitted. Brief 18 may set `trash`. No `rejected` state.

`transcript`: empty on photo and video. PR 7 fills it for a voice take (**K11**). A failed
transcription leaves it empty and never touches the audio file.

One remote key: `remote_id`. Do not persist `server_id`.

`fileUrl` / `posterUrl` that Brief 18 paints are `file://` URLs `CaptureIndex` derives from `path` / `poster` plus the root. They are not stored as remote URLs. **`poster` and `duration_ms` stay persisted** so Brief 18 can paint video without Multimedia.

`device_local_id`, at the top level and on every entry, is the one id from `IPlatformServices`
(**K21**). This brief never generates it.

### The `index.json` to `store` import (**K3**)

`CaptureIndex` is an interim store with a named exit, so it does not become a second permanent
store. TDD 01 Phase 5 step 5.4 carries the exit condition: **step 5.4 is not done until an
`index.json` to `store` import runs and passes.**

Owner: the Phase 5 step 5.4 `store` adoption, not this brief. This brief owes that owner three
things, and PR 1 delivers all three:

1. **A versioned document.** `"version": 1` is already the first key. A reader that meets a
   higher version refuses to import and says so. It never guesses.
2. **A stable row identity.** `id` is a uuid and it never changes. The import maps `id` to the
   local database primary key one to one.
3. **A lossless field list.** Every key in the schema above survives the import, including
   `clocks[]`. A `DeviceClock` observation is the one record nobody can recompute, so the import
   asserts the count of `clocks[]` before and after.

The import is a one-way move. After it passes, `index.json` becomes read-only evidence and the
local database answers. This brief does not write the importer, and it does not defer the
question either.

### Two media source classes (**K37**)

Kelby asked on 2026-08-15 whether the app needs its own copy of a photo. The answer splits by
origin, and the split is a field, not a branch.

| Class | Where the bytes start | Who else holds a copy |
|---|---|---|
| `app_capture` | The app took it through `MediaSource` (**K4**) | Nobody. The photo never enters the phone's camera roll, so Google never holds it. The server copy is the only copy. |
| `imported` | The traveler picked it from the device (**PR 8**) | Google Photos already holds the original. The app holds a full-resolution copy of it. |

**The class is a value on the row, per invariant I3.** `source` is one field. No reader branches on
it: the review list, the face index (**K36**), the trash, the tombstone, and the Phase 5 step 5.4
import to `store` all read the two classes alike. A branch on origin forks every reader, and the
next reader forgets the second class.

**Why the app copies at full resolution.** Two reasons, and both are permanent.

1. **Print.** A full-page photo in the Blurb 10 by 8 album needs about 3000 pixels on the long
   edge for 300 DPI. A 2048-pixel copy gives about 205 DPI, and it prints soft. The album is the
   end product of the trip, so a soft page is a lost page.
2. **No second chance.** The application cannot fetch the Google original later. A picked item's
   URL is documented as active for 60 minutes, and the documentation says not to store it. Whether
   a picked item id stays stable between sessions is undocumented. The copy taken at pick time is
   the only copy the app will ever have.

**Why the picker is the only route.** Since 2025-03-31 a third-party application cannot enumerate
or address a photo that the stock camera app took. The platform withdrew the library scopes. So
the app cannot mirror a camera roll even if it wanted to, and it does not want to: the traveler
picks each photo, and picking is the consent.

**Scope.** An imported photo takes the scope of the row it joins. It never crosses a scope
boundary, per invariant **I6**. A pick made while one scope is open lands in that scope, and no
copy, no derived thumbnail, no face row, and no gallery row from it reaches a second scope. The
default write rule of **K6** still applies: with no row named, an import lands personal.

### Why the offset is Critical (**K9**)

TDD 01 gap C13 rates `ship_time_offset_min` Critical, and this brief carries that rating rather
than softening it.

- The reference sailing advances about six hours eastbound between New York and Barcelona.
- `tools/seed-escape-timeline.mjs:81` and `tests/fixtures/reference-trip.js:163` are the only two
  writers today, and both write literal `0`.
- `pb/pb_migrations/002_collections.js:79` marks the field optional, so an absent value is legal.

Every photograph, voice note, and clip carries `ship_at`. With step (3) in force, `ship_at`
equals UTC on every day of the crossing. The error grows to about six hours by Barcelona and it
is silent: nothing on screen says the clock is wrong. Later filing interleaves four travelers by
`ship_at`, so a six-hour error reorders the whole trip.

PR 1 therefore asserts the production path. A test writes a day row with a numeric
`extra.ship_time_offset_min` and pins `offset_source == "day_field"`. A second test pins that a
missing key gives `unknown` and confidence 0, and the acceptance step for the sailing is that
**no capture on a live phone reports `offset_source == "unknown"`**. Brief 10 and Brief 12 land
the field first.

### CaptureIndex — the one type

```cpp
// D:\projects\tripplanner\client\src\capture\CaptureIndex.h
class CaptureIndex
{
public:
    virtual ~CaptureIndex();
    virtual bool append(const CaptureRecord &row) = 0;
    virtual bool appendClock(const ClockObservation &obs) = 0;
    virtual QVector<CaptureRecord> listVisible() const = 0;
    virtual QVector<CaptureRecord> listTrash() const = 0;
    virtual CaptureRecord get(const QString &id) const = 0;
    virtual bool setCaption(const QString &id, const QString &text) = 0;
    virtual bool confirmTrash(const QString &id) = 0;
    virtual bool restore(const QString &id) = 0;
    virtual int purgeExpired() = 0;
    virtual bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) = 0;
};

class FileCaptureIndex : public CaptureIndex { /* disk store; production */ };
```

`FileCaptureIndex` is in the same header/folder. Brief 18 must not add `D:\projects\tripplanner\client\src\memories\CaptureIndex.h`. `FakeCaptureIndex` lives under `D:\projects\tripplanner\client\tests\fake\`.

Mutator rules (PR 1 implements persist; Brief 18 calls them):

- `setCaption` trims. Empty is legal. `size() > 500` refuses and keeps the old value.
- `confirmTrash` sets `review_state = trash`, `trash_after = now + 7d`. `isProtected` (always false in v1) is a no-op false.
- `restore` returns a trash row to `kept` and clears `trash_after`.
- `purgeExpired` deletes expired trash files only. Never PocketBase.
- `ingestRemote(row, bytes)` matches `remote_id` then `id`. Writes `bytes` under `captures/<day or wall date>/<id>.<ext>` and sets `path`. Skips a row that is already trash. Does not overwrite a non-empty local `caption` with empty server text. Drops screening keys. Does not persist `server_id`.
- No `markRejected`.

### Encode targets

| Kind | Container | Codec | Rate | Cap |
|---|---|---|---|---|
| Voice | `.m4a` | AAC LC, 48 kHz, mono, 64 kbps | n/a | storage guard only |
| Photo | `.jpg` | JPEG quality 92, EXIF orientation written | native sensor | none |
| Video Smooth (default) | `.mp4` + `.poster.jpg` | HEVC or H.264, 1920×1080, 60 fps, AAC stereo | ~16 Mbps | 180 s |
| Video Standard | `.mp4` + `.poster.jpg` | same, 30 fps | ~9 Mbps | 180 s |

Clip cap: controller stops the encoder at 180 s and toasts `Clip limit 3 min`. No raise control.

MIME values must be in the server allow list (`image/jpeg`, `audio/mp4`, `video/mp4`) so a later traveler drain can send them. Do not write `audio/mpeg` or `image/png` from the camera path.

EXIF: write orientation so a viewer displays upright. **Do not write `OffsetTimeOriginal` as a DeviceClock source, and do not read it back on this path (K22).**

### Clock

`CaptureClock` is a pure function over `ClockInput`:

```
utc            QDateTime (injected in tests)
wall           QDateTime (device local, injected)
dayOffsetMin   int from setDayStamp (K9 order)
offsetSource   day_field | unknown
```

No `exifOffsetMin` on the in-app path.

Output: `ship_at`, `wall_at`, `detected_offset_min`, `confidence`, `source`.

`detected_offset_min` = device-local-offset-from-UTC − `dayOffsetMin` when `offsetSource == day_field`. Else 0.

`port_at` is empty in v1 unless a later brief publishes a port offset distinct from ship offset. Do not copy `wall_at` into `port_at`.

### Day and occasion bind

```
struct DayStamp {
    QString date;                 // yyyy-MM-dd or empty
    QString dayId;
    QString portName;
    int shipOffsetMin{0};         // K9 order; always filled
    QString offsetSource;         // day_field | unknown
    QString occasionId;
};
```

Today pushes `DayStamp` when the visible day changes.

Offset mapper (pure, tested in `tst_capture_clock.cpp`):

1. If `visible.extra` contains numeric `ship_time_offset_min`, use it (`day_field`).
2. Else if the fixture day exposes an offset field, use it (`day_field`). `escape_day6.json` has none today.
3. Else `0` (`unknown`).

**Required of Brief 10 and Brief 12, before PR 1 merges:** persist server `days.ship_time_offset_min`
as `extra.ship_time_offset_min` on each last-good day. The field is additive and it is already on
the server row. Brief 12 K9 names it. This is a hard dependency (**K9**), not a request. Step 3
is the test path and the slipped-dependency path. It is not the production path.

### Capture UI

**Today (`Theme.phoneChrome`).** Two 48 dp buttons. Mic: `onPressed` → `Capture.startVoice()`, `onReleased` → `Capture.stopVoice()` unless locked. A lock-slide calls `Capture.lockVoice()`. A thin meter binds `Capture.level` (0–1) while `state == recording` (app-spec §6.3 waveform). Camera: `onClicked` → `Capture.openCamera()`.

**`qml/capture/CameraView.qml`.** Full-screen over Today (and over the capture overlay). `import QtMultimedia`. `VideoOutput` is paint only. Shutter tap → `takePhoto()`. Shutter press-and-hold → `startVideo()` / `stopVideo()`. Strips: Photo / Video, and Smooth / Standard. Close → `closeCamera()`. No Network imports.

**`CaptureScreen.qml`.** Overlay only. Same `CameraView` plus a reverse-chronological list bound to `Capture.recentModel`. This list is not the Memories tab.

**`AppFrame.qml`.** Copy the leave-by pattern:

```
property bool captureOpen: frame.initialPage === "capture"
Loader { active: frame.captureOpen; sourceComponent: capturePage }
```

Nav click clears `captureOpen` (same as `leaveByOpen`). Do not set `onDarkPage` from capture. Do not add `capture` to `Destinations.tabs`.

**Windows Today.** No bar (**K17**). `--page capture` still opens the overlay so the controller is not Android-only.

### Controller surface

```cpp
class CaptureController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QString quality READ quality WRITE setQuality NOTIFY qualityChanged)
    Q_PROPERTY(bool voiceLocked READ voiceLocked NOTIFY stateChanged)
    Q_PROPERTY(int clipRemainS READ clipRemainS NOTIFY clipRemainSChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(QAbstractItemModel *recentModel READ recentModel CONSTANT)
public:
    Q_INVOKABLE void startVoice();
    Q_INVOKABLE void stopVoice();
    Q_INVOKABLE void lockVoice();
    Q_INVOKABLE void openCamera();
    Q_INVOKABLE void closeCamera();
    Q_INVOKABLE void takePhoto();
    Q_INVOKABLE void startVideo();
    Q_INVOKABLE void stopVideo();
    void drain(); // no-op unless traveler session; never from save
    void setDayStamp(const DayStamp &stamp);
    void setSources(MediaSource *, ClockSource *,
                    LocationSource *, StorageSource *);
    void setIndex(CaptureIndex *); // not owned
};
```

`state`: `idle` | `recording` | `preview` | `saving` | `denied` | `full`.  
`quality`: `smooth` | `standard`.

### Locked strings

| Event | Text | Words |
|---|---|---|
| first successful save | `Saved to you only.` | 4 |
| later voice start | `Recording` | 1 |
| later voice saved | `Voice saved` | 2 |
| later photo saved | `Photo saved` | 2 |
| later video saved | `Video saved` | 2 |
| mic denied | `Need the mic` | 3 |
| camera denied | `Need the camera` | 3 |
| storage | `Storage is low` | 3 |
| clip cap | `Clip limit 3 min` | 4 |

First-use is a **toast**, not standing chrome. Persist `first_use_done` in `app_state.json`. Do not put it beside a device id (**K21**). Do not bind `Capture.firstUseLine` in QML. BIND_RE stays `Today|LeaveBy`. `tst_hero_chrome.cpp` must not count toasts.

Remove `(fixture)`.

### Server

One migration, `012_face_enrollment.js`, and it adds three fields to `users` (**K35**). No new
collection. No `catalog.js` change. No hook. Isolation test 9 already covers the T4 file-URL trap (`D:\projects\tripplanner\tests\access\isolation.test.js:268`). Do not add a second copy of that test as “new work.”

`device_clocks` stays unused on the server in this brief.

### Permissions

Android (when that package is wired): `CAMERA`, `RECORD_AUDIO`. `ACCESS_FINE_LOCATION` optional. Denial → `state = denied` and the matching toast.

### Env names

Live artwork session: `TP_URL`, `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD` (`ArtworkSession.cpp:33–48`). Capture does not send those credentials to T4.

Later drain (idle here): `TP_MEMORIES_EMAIL`, `TP_MEMORIES_PASSWORD` (Brief 18 K8). Unset → `drain()` returns immediately. `artwork-client@tripplanner.local` is a denylist hit.

No `TP_PERSONAL_SCOPE`. No `TP_EMAIL` / `TP_PASSWORD` names.

---

## Face data: one global signature, per-scope matches (**K35**, **K36**)

**Read this before writing one line of PR 6.** Face data has two halves, and they sit on opposite
sides of the scope boundary. Confusing the two halves is the defect this section prevents.

| Half | Where it lives | Scope |
|---|---|---|
| The face **signature** | `users.face_signature` on the server (**K35**) | None. It is an attribute of the person. |
| A face **match** | `faces/index.json` on the device (**K36**) | One file per scope. It never leaves. |

### The signature is an attribute of the person (**K35**)

Kelby named the requirement on 2026-08-15: "If 4 users show up in lots of photos, I should only
have to tell the app which one is Jill once." So enrollment happens once, globally.

Migration `012_face_enrollment.js` adds three fields to `users`:

| Field | Type | Rule |
|---|---|---|
| `enrollment_photos` | file, `maxSelect: 5`, images only | The person's own enrollment photos. Nothing else. |
| `face_signature` | JSON, under 4 KB | Up to five L2-normalized 128-float SFace embeddings. |
| `face_signature_model` | text | The model that produced the vectors. |

**Keep five vectors. Do not average them.** The mean of a bearded face and a clean-shaven face
matches neither. A match scores the **best cosine** across the five vectors.

`face_signature_model` exists so a model change invalidates the signature. Without that field a
new model mismatches in silence, and a silent mismatch reads as "Jill was not there".

### Why invariant I6 permits a global signature

State the argument by **flow direction**:

- The signature travels **into** a scope. It carries nothing **out**.
- It carries nothing out because nothing from any scope ever entered it. The only enrollment source
  is the person's own `enrollment_photos`.
- **A photograph taken from inside a scope is rejected as an enrollment source.** Accepting one
  would make the signature a scope artifact, and invariant **I6** would then forbid it.

**Make the rule compiler-enforced, not a comment.** `EnrollmentPhoto` is a distinct C++ type from
`CaptureMedia`. `FaceSignature::compute()` accepts only `EnrollmentPhoto`. A capture cannot reach
the signature path, because it does not convert.

### Matches stay in the scope that made them (**K36**)

1. **One index per scope, on one device.** `faces/index.json` never syncs. It never exports. It
   never enters a backup. It is not a bundle, not an album, and not a share payload.
2. **A match belongs to the scope it was made in.** A confirmed match is a row in that scope, and
   it stays there.
3. **A search reads one scope.** It reads that scope's matches and that scope's media only. It
   never reads a second scope, and it never merges two indexes.
4. **No cross-scope answer, ever.** The user interface has a scope picker, so the searcher always
   knows which scope answered.

**The reason, stated once:** a merged index would report that a person appears in a scope the
searcher cannot open. The count alone leaks membership, and no photograph has to appear on screen
for the leak to happen. A person cannot unsee that fact.

### No self-refinement (**K36**)

**The global signature changes only when a person adds or removes an enrollment photo.** No scope
re-fits it, and no confirmed match writes back to `users`.

The reason: a vector re-fitted on one scope's pixels is a lossy encoding of that scope's faces,
sitting on a row every traveler can read. That is a derived artifact crossing a scope boundary,
which is exactly what **I6** forbids.

Match quality improves the other way. Each scope keeps a **local confirmed gallery** inside its own
`faces/index.json`. A scope scores a face against the global signature **plus** its own local
gallery. The gallery stays in the scope. Nothing flows back.

Brief 18 paints the enrollment sheet and the search. It cites **K34**, **K35**, and **K36**, so the
two briefs agree.

---

## API / Interface Changes

### Before

`CaptureBar` calls `Today.toastVoiceStart` / `toastVoiceSaved` / `toastPhoto` / `toastVideo`. No invokables. No files.

### After

| Surface | Change |
|---|---|
| `TodayViewModel` | Delete the four toast properties and `tst_today_view_model.cpp:674–681`. |
| `CaptureController` | New singleton `Capture`. |
| `CaptureIndex` | New, `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`. |
| `CaptureBar.qml` | Two buttons. Calls `Capture.*`. Toasts `Capture.toast`. Level meter while recording. |
| `AppFrame.qml` | `captureOpen` overlay + `CaptureScreen` Loader. Not Destinations. |
| `CMakeLists.txt` | `Multimedia` for the **app** target. Core gets capture logic + abstracts only. `DEPENDENCIES` += `QtMultimedia`. `QML_FILES` += `qml/capture/CameraView.qml`, `qml/screens/CaptureScreen.qml`. Include path `src/capture`. |
| `verify-ui.ps1` | Allow Multimedia under `src/capture` and `qml/capture`. Still fail Network there. The coverage skip list next to `main.cpp` gains one name, `QtMediaSource.cpp` (**K20**). |
| `media-capture` | New static library. One `MediaCapture` API for voice, photo, and video (**K34**). No `voice-capture` target. |
| `speech` | New static library. It produces text from an audio file (**K11**). It never produces a file. |
| `MediaImport` + `PhotoPicker` | New, under `D:\projects\tripplanner\client\src\capture\` (**PR 8**). Part of `media-capture`, not a fourth library (**K34**). Two implementations: the Android system photo picker, and a chosen folder on Windows. Tests inject a fake picker. |
| `CaptureRecord` | Gains `source`, `import_filename`, `import_captured_at`, and `import_device` (**K37**). |
| `ArtworkTransport` | **Unchanged.** |
| `catalog.js` | **Unchanged.** |

No PocketBase REST from QML. No `:8091` literal in capture sources.

---

## Data Model Changes

No new collection. No `memories.media` maxSize change. No `scopes.kind`. No AFTER_WRITE.
**One migration: `012_face_enrollment.js`** (**K35**). It adds three fields to `users` and creates
nothing else.

| Store | Change |
|---|---|
| Local `index.json` | New. Schema above. Interim store with a named import (**K3**). |
| Local `app_state.json` | New. Holds `first_use_done` only. **No device id** (**K21**). |
| Local `faces/index.json` | New. Version 1. A sibling of `captures/index.json`, one per scope (**K36**). PR 6 writes it. Matches and the local confirmed gallery only. |
| `users.enrollment_photos` | New. File, `maxSelect: 5`, images only. The person's own enrollment photos (**K35**). |
| `users.face_signature` | New. JSON under 4 KB. Up to five L2-normalized 128-float SFace embeddings. Never averaged. |
| `users.face_signature_model` | New. Text. A model change invalidates the signature. |
| Device id | Not a store. Read from `IPlatformServices` (TDD 01 §6.4). This brief writes no identity file. |

`access-control-contract.md` needs no Brief 15 hook note. §7.4 promotion is unchanged. The three
`users` fields follow the existing `users` rules; the brief adds no rule template and no hook.

### `faces/index.json` (**K36**)

The face index is a second document, not a second column. **Do not extend `captures/index.json`.**
A capture row is evidence of a take. A match row is a derived artifact, and invariant **I6** governs
it. One file per scope keeps the scope boundary visible on disk. The global signature is not in
this file; it lives on the `users` row (**K35**).

```
<QStandardPaths::AppDataLocation>/
  captures/
    index.json
  faces/
    index.json
```

`faces/index.json` carries the same three import obligations that **K3** states for
`captures/index.json`:

1. **A versioned document.** `"version": 1` is the first key. A reader that meets a higher version
   refuses to import and says so.
2. **A stable row identity.** Every face row, every match row, and every gallery row carries a uuid,
   and that uuid never changes.
3. **A lossless field list.** Every key survives the import to `store`, and the import asserts the
   row count before and after.

The owner of the import is the same owner: TDD 01 Phase 5 step 5.4.

The file holds three arrays: `faces[]` (a detected face box plus its embedding), `matches[]` (a
face bound to a `users` id), and `gallery[]` (the local confirmed gallery of **K36**). The file
holds no `face_signature`, because the signature is global.

---

## Alternatives considered

### A1. Full A01 SQLite store and collection sync

| | |
|---|---|
| **Claim** | App-spec §13 already named SQLite as the store. |
| **Cost** | Device registration, replica, conflicts. Channel-pr-tracker forbids that in Briefs 10–18. |
| **Verdict** | **Reject.** JSON index (**K3**). |

### A2. Upload photo/voice through ArtworkSession

| | |
|---|---|
| **Claim** | Smallest backup. Reuse transport. |
| **Cost** | Session identity is `artwork-client@tripplanner.local`. T4 `created_by` would be the bot. Membership would 403. Brief 18 K8 forbids that mailbox. `postParts`/`patch` collide with Brief 18 K7. |
| **Verdict** | **Reject (K13, K15).** Idle until a traveler session exists. |

### A3. Keep three fixture buttons and toast “saved” after a fake file

| | |
|---|---|
| **Claim** | Smallest Today change. |
| **Cost** | App-spec wants two controls. A zero-byte placeholder is not capture. |
| **Verdict** | **Reject (K1, K18).** |

### A4. `assertMemoryPersonalScope` AFTER_WRITE

| | |
|---|---|
| **Claim** | Enforce personal scope on the server. |
| **Cost** | Seed Scope A/B/C 400. §7.4 promotion 400 forever. `denorm.pb.js` runs the check on superuser create. |
| **Verdict** | **Reject (K14).** Client write rule only. |

### A5. Second `CaptureIndex` under `client/src/memories/`

| | |
|---|---|
| **Claim** | Brief 18 owns the abstract; Brief 15 owns the file. |
| **Cost** | Two headers, two schemas, merge fights on mutators and poster/duration. |
| **Verdict** | **Reject (K33).** One type under `capture/`. |

### A6. Destinations tab for `--page capture`

| | |
|---|---|
| **Claim** | `initialPage` already maps through `Destinations.has`. |
| **Cost** | Fifth nav item, or a silent fall-through to Today. |
| **Verdict** | **Reject (K17).** Leave-by overlay. |

### A7. A separate static library per medium

| | |
|---|---|
| **Claim** | A `voice-capture` library, a `photo-capture` library, and a `video-capture` library keep each medium apart. Voice then ships without the camera. |
| **Cost** | Three CMake targets, three permission paths, and three test suites. Each library has one consumer, `CaptureController`. The fourth medium becomes a fourth library, which breaches invariant **I3**. |
| **Verdict** | **Reject (K34).** One `media-capture` library and one `MediaCapture` API. A medium is a row in `MediaKindTable()`. |

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| Media lands in a shared scope | **High** | **K6.** Client stamps `scope_kind = personal`. No T4 write here, so no shared-scope create. |
| Artwork mailbox authors T4 | **High** | **K13, K15, K29.** Drain denylists `artwork-client@tripplanner.local`. Save never calls transport. |
| Hosted vision sees a frame | **High** | **K10.** |
| Unscreened media reaches a promotion or a share | **High** | **K10.** No promotion path and no share path ships until Screening has an owner. TDD 01 §6.6. |
| Two device identities split one phone in two | **High** | **K21.** One id from `IPlatformServices`. No `device_local.json`. |
| Every capture carries a UTC clock across the crossing | **High** | **K9.** Brief 10 and Brief 12 land `extra.ship_time_offset_min` first. TDD 01 gap C13. |
| Catalog hook blocks seed / promotion | **High** | **K14.** No AFTER_WRITE. |
| Guessable T4 file URL | **High** | Already tested at `isolation.test.js:268`. No new T4 files in this brief. |
| A merged face index reports a person in a scope the searcher cannot open | **High** | **K36.** One index per scope. No sync, no export, no backup, no cross-scope read. Invariant I6. |
| A confirmed match in one scope answers a search in another | **High** | **K36.** A match is a row in the scope that made it. The local gallery never leaves. |
| A scope's pixels reach a globally readable row | **High** | **K35, K36.** Only `enrollment_photos` feed `FaceSignature::compute()`. No self-refinement. |
| A transcript reaches a hosted recognizer | **High** | **K11.** On-device recognizer only. A platform with no recognizer gets the null back end. |
| Location without consent | Medium | **K23.** |
| Agent caption | Medium | **K12.** |
| Push leak | Medium | **K30.** |
| QML Network leak | Medium | **K27.** |

Threat model in one line: the phone holds the only copy; nobody else may read it; no vendor may see the bytes; the artwork editor is not a photographer.

---

## Observability

| Signal | Where |
|---|---|
| Take result | `Capture.toast` + local `CaptureLog` (id, kind, bytes, clock source). No Network. |
| Index corrupt | Named error `index_corrupt`. Last good file kept. |
| Transport | Gate: take + live fake session → **zero** `get`/`post` calls. |
| Storage | `Capture.state = full` and the storage toast. |

No metric backend. No `MemoryChannel` lastError in this brief.

---

## Rollout Plan

| Stage | What ships | Rollback |
|---|---|---|
| PR 0 | Android package plus the `FaceProbe` line | Revert. The Windows build is untouched. |
| PR 1–2 | Index + controller + toasts, fake writer, overlay | Revert. Fixture toasts return. |
| PR 3–5 | Real voice / photo / video on the app target | App falls back to fakes if Multimedia is missing at configure time; do not stub a toast. Files stay. |
| PR 6–7 | Face enrollment plus per-scope matching, then transcription | Revert. Captures, `index.json`, and `faces/index.json` stay on disk. |
| PR 8 | Selective full-resolution import: the system picker on Android, a chosen folder on Windows | Revert. Imported files and their rows stay on disk. `source` stays a field, so a reverted build still lists them. |

No feature flag. No `TP_PERSONAL_SCOPE`. Look-lock `--page capture` opens the overlay. Do not claim “fixed” without a file on disk and an index row.

---

## Open questions

Document defaults below. Reopen one only with a new argument.

| # | Question | Decision |
|---|---|---|
| **Q1** | Ship 4K in v1? | **No (K5).** Out of the tree until a Settings brief exists. |
| **Q2** | Two Today buttons or three fixture icons? | **Two (K18).** |
| **Q3** | How to name a personal scope without A01? | **Client stamp only (K6, K14).** No hook. No `scopes.kind`. |
| **Q4** | Raise `memories.media` to hold video? | **No (K13).** |
| **Q5** | Lock-screen start with the app closed? | **No (K19).** |
| **Q6** | Which on-device transcript engine? | **The adopted `SpeechController` (K11).** Kelby reversed the old "out of scope" answer on 2026-08-15. Android drives the platform recognizer. A platform with no recognizer gets the null back end. PR 7 ships it. |
| **Q7** | GPS-anchor DeviceClock solver? | **Later PR, not Brief 18 (K22).** Stamp only in v1. |

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Qt Multimedia missing on the 6.8.3 kit | **High** | PR 1–2 land with fakes. PR 3 `find_package(Multimedia)` is on the app target; configure fails closed. |
| 1080p60 not available | Medium | Fall back to 1080p30. Log `mode_effective`. Default request is still 60. |
| `extra.ship_time_offset_min` empty when PR 1 merges | **Critical** | **K9** is a hard dependency. Brief 10 and Brief 12 land the extra key first. PR 1 pins `day_field` on the production path and pins `unknown` only as the slipped-dependency path. Acceptance for the sailing: no live capture reports `offset_source == "unknown"`. TDD 01 gap C13. |
| A second device identity in `device_local.json` | **High** | **K21.** One id from `IPlatformServices`. A grep test fails a `device_local.json` write. |
| Screening never gets an owner, and a share path ships anyway | **High** | **K10.** The block is on promotion and share, not on capture. TDD 01 §6.6 records it as a precondition. |
| `index.json` becomes a second permanent store | Medium | **K3.** The import is an exit condition of TDD 01 Phase 5 step 5.4, with a named owner and three obligations. |
| Index write fails mid-take | Medium | **K25.** Next start scans unmatched files. |
| Brief 10 slips | Medium | Capture still writes. `day_date` empty. |
| Brief 18 adds a second header | **High** | **K33.** This path is the lock. |
| Implementer wires save → drain | **High** | **K29** gate. |
| Self-written EXIF used as clock source | Medium | **K22.** Tests refuse `offset_source == exif` on the camera path. |
| The Android package or the native library is unproven until late | **High** | **PR 0** proves both before PR 1. One command prints the ABI, the APK size, that ONNX Runtime loaded, that YuNet found a face, and that SFace returned dimension 128. |
| Face indexing runs on the write path and a take waits on a detector | **High** | **K36** and PR 6. Idle only. A test pins zero detector calls during a take. |
| A confirmed match re-fits the global signature | **High** | **K36.** No self-refinement. The local confirmed gallery stays in the scope. |
| A capture reaches the enrollment path | **High** | **K35.** `EnrollmentPhoto` is a distinct type. `FaceSignature::compute()` takes nothing else. |
| A per-medium library splits capture into three targets | Medium | **K34** and **A7**. One `media-capture` library. |
| A failed transcription loses the audio | **High** | **K11.** The file, the index row, and the clock stamp land before the recognizer starts. |
| An import stores a reduced copy, and the album page prints soft | **High** | **K37.** Copy whole, never downscale, never re-encode. A test pins the imported byte count and the pixel dimensions against the source file. |
| An implementer stores a picked URL or a picked item id and fetches later | **High** | **K37** and **PR 8.** The URL is live about 60 minutes and must not be stored, and item-id stability is undocumented. A test pins that the index holds no URL and no picked item id. |
| A reader branches on `source` and forgets the second class | Medium | **K37.** The class is a field, per invariant **I3**. A test lists one row of each class and expects one list. |
| An import lands in the wrong scope | **High** | **K37** and **K6.** The row takes the scope of the row it joins, personal by default. No control offers a second scope. Invariant **I6**. |

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` | Header shape |
| `D:\projects\tripplanner\docs\product-spec.md` §10.2–10.7 | DeviceClock, voice, default-deny, screening |
| `D:\projects\tripplanner\docs\app-spec.md` A05, §6.3, §14, §16 | Gestures, 1080p60, 3-minute cap |
| `D:\projects\tripplanner\docs\HANDOFF.md` §5 items 7–9 | Clock, default-deny, on-device screening |
| `D:\projects\tripplanner\docs\access-control-contract.md` §5 Journal, §7.4 | T4 memories, promotion copy |
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Transport shape (unchanged) |
| `D:\projects\tripplanner\docs\channel-pr-tracker.md` | Item 8, 15 → 18, shared locks |
| `D:\projects\tripplanner\client\qml\components\CaptureBar.qml` | Fixture toasts to replace |
| `D:\projects\tripplanner\client\src\TodayViewModel.cpp:576–594` | Toast getters |
| `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp:674–681` | Toast pins |
| `D:\projects\tripplanner\client\src\artwork\ArtworkTransport.h` | GET/POST only |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp:33–48` | Artwork mailbox |
| `D:\projects\tripplanner\client\qml\AppFrame.qml:12–15` | Leave-by overlay to copy |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:244` | `memories` |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:317` | `device_clocks` |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | `PARENT_OF`, `AFTER_WRITE` — do not add memories |
| `D:\projects\tripplanner\tests\access\isolation.test.js:268` | T4 file-URL trap (exists) |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | BIND_RE Today\|LeaveBy |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Network allow list; 99% line floor |
| `D:\Projects\Diet\src\app\permissioncontroller.h` | Runtime CAMERA / RECORD_AUDIO gate, taken verbatim |
| `D:\Projects\Diet\qml\addfood\CameraCapture.qml` | Three Android camera lifecycle workarounds |
| `D:\Projects\Diet\src\services\barcode\camerascancontroller.h` | `QPointer` sink lifetime rule |
| `D:\Projects\Diet\src\platform\speech\speechcontroller.h` | Recognizer with owner arbitration, adopted (**K11**) |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` §4 | Invariants **I3** and **I6** |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

### PR 0 — Android package proof

- **Title:** Package the app for Android and prove the native face library in the APK
- **Files:** `D:\projects\tripplanner\client\android\AndroidManifest.xml`; `D:\projects\tripplanner\client\android\build.gradle`; `D:\projects\tripplanner\client\android\gradle.properties`; `D:\projects\tripplanner\client\android\settings.gradle`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tools\build-android.ps1`; `D:\projects\tripplanner\client\src\faces\FaceProbe.cpp`; `D:\projects\tripplanner\client\assets\models\yunet.onnx`; `D:\projects\tripplanner\client\assets\models\sface.onnx`
- **Depends on:** nothing. It runs first, before PR 1. It needs no decision from Kelby.
- **Verification cost:** the pass condition boots an Android emulator, so each run is expensive.
  That cost is the reason to run PR 0 alone and early. No other PR waits on a second emulator boot.
- **Toolchain:** already installed on this machine. The Qt `android_arm64_v8a` kit,
  `androiddeployqt.exe`, NDK 28, NDK 29, the full SDK, and JDK 17.
- **Changes:** Add an `if(ANDROID)` block to `D:\projects\tripplanner\client\CMakeLists.txt`, beside
  the existing `if(WIN32)` block at line 104. Add `build-android.ps1`. Link a `FaceProbe` into the
  APK. `FaceProbe` loads **both** models, runs YuNet on one bundled test image, and runs SFace on
  the face YuNet found.
- **Pass condition:** one command, and it fails closed. It prints one line:

  ```
  PASS  abi arm64-v8a  apk 84.2 MB  onnxruntime loaded  yunet faces 1  sface dim 128
  ```

  The line names the ABI, the APK size, that ONNX Runtime loaded, that YuNet found a face, and that
  SFace returned dimension 128. A missing number fails the command; it never prints a guess.
- **Why the probe is in the package proof:** proving the package without proving the native library
  proves the wrong half. A gradle build that installs is not evidence that `libonnxruntime.so`
  loaded on the device ABI.

### PR 1 — CaptureIndex and clock math

- **Title:** Add the local CaptureIndex store and DeviceClock stamp math
- **Files:** `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`; `D:\projects\tripplanner\client\src\capture\CaptureIndex.cpp`; `D:\projects\tripplanner\client\src\capture\CaptureClock.h`; `D:\projects\tripplanner\client\src\capture\CaptureClock.cpp`; `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`; `D:\projects\tripplanner\client\tests\tst_capture_index.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_clock.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`
- **Depends on:** **Brief 10 and Brief 12** for `extra.ship_time_offset_min` (**K9**, hard). **TDD 01 §6.4 `IPlatformServices`** for the device id (**K21**); PR 1 calls the interface and may ship a stub, but it never writes a second identity file.
- **Changes:** `FileCaptureIndex` under `AppDataLocation` in production tests via `QTemporaryDir`. Atomic write. Unmatched-file recovery. Mutators: `setCaption` 500/501, `confirmTrash` 7d, restore, `purgeExpired`. `ingestRemote(row, bytes)`: writes file, merge on `remote_id`, skip trash, keep local caption, drop screening keys. No `server_id`. No `markRejected`. Clock cases: extra present 0, extra present nonzero, extra absent → `unknown` 0 as the slipped-dependency path. Device id read from `IPlatformServices`; a test fails any write to `device_local.json`. Version-1 document plus the three import obligations of **K3**. **No EXIF input.** No Multimedia. No Network. No QML.

### PR 2 — CaptureController, two-button bar, overlay

- **Title:** Replace fixture capture toasts with a controller and a leave-by-style overlay
- **Files:** `D:\projects\tripplanner\client\src\capture\CaptureController.h`; `D:\projects\tripplanner\client\src\capture\CaptureController.cpp`; `D:\projects\tripplanner\client\src\capture\CaptureSources.h`; `D:\projects\tripplanner\client\src\TodayViewModel.h`; `D:\projects\tripplanner\client\src\TodayViewModel.cpp`; `D:\projects\tripplanner\client\qml\components\CaptureBar.qml`; `D:\projects\tripplanner\client\qml\screens\CaptureScreen.qml`; `D:\projects\tripplanner\client\qml\AppFrame.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_capture_controller.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`
- **Depends on:** PR 1
- **Changes:** Fake sources write fixture bytes. Locked toasts. `Today.toast*` removed. `captureOpen` overlay. **Do not touch `Destinations.qml`.** `setDayStamp` uses the K9 order (`extra` → fixture → 0). `drain()` is a no-op. Gate: take with a live fake `ArtworkSession` records zero transport calls. First-use toast + `app_state.json` flag (**K21**). Level property 0 on fake.

### PR 3 — Voice via Qt Multimedia (app target)

- **Title:** Record voice notes with Qt Multimedia
- **Files:** `D:\projects\tripplanner\client\src\capture\QtMediaSource.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tools\verify-ui.ps1`; `D:\projects\tripplanner\client\tests\tst_capture_voice.cpp`; `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp`
- **Depends on:** PR 2
- **Changes:** `find_package` Multimedia on the **app** target. Core still uses the abstract. `Capture.level` from the source. Lock-slide. Screen-off does not finalize. Deny toast. ctest fake path stays `tst_capture_voice.cpp`. **`tst_qt_capture_sources.cpp` compiles `QtMediaSource.cpp` and calls `probe()` offscreen.** The `verify-ui.ps1` skip list next to `main.cpp` names the single entry `QtMediaSource.cpp`.

### PR 4 — Photo via Qt Multimedia (app target)

- **Title:** Capture still photos and stamp the day, not self-written EXIF
- **Files:** `D:\projects\tripplanner\client\src\capture\QtMediaSource.cpp` (shared with PR 3); `D:\projects\tripplanner\client\qml\capture\CameraView.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_capture_photo.cpp`; `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp` (shared with PR 3)
- **Depends on:** PR 2 (can land with or after PR 3)
- **Changes:** Tap shutter. JPEG 92. Orientation EXIF only. `offset_source` is never `exif` on this path. Location optional. `{lat, lon}`. Camera deny toast. `DEPENDENCIES` += `QtMultimedia`. `QML_FILES` += `CameraView.qml`. Network greps still fail under `qml/capture`.

### PR 5 — Video 1080p 60, cap, poster, storage

- **Title:** Record 1080p 60 video with a 3-minute cap and a poster
- **Files:** `QtMediaSource` plus `D:\projects\tripplanner\client\src\capture\CaptureStorage.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_video.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_storage.cpp`
- **Depends on:** PR 4
- **Changes:** Default 1080p60 + audio. HEVC else H.264. Stop at 180 s. Hold-to-video. Smooth / Standard on `CameraView`. Poster JPEG + `duration_ms`. Storage refuse + 80% warn. `backup = local_only`. Gate inspects a fake encode for 1920×1080, 60 (or documented 30 fallback), duration ≤ 180 s, audio track, poster path. No 4K. No Settings.

### PR 6 — Global enrollment, face detection, embedding, and a per-scope index

- **Title:** Enroll a face once, then index matches at idle, one index per scope
- **Files:** `D:\projects\tripplanner\pb\pb_migrations\012_face_enrollment.js`; `D:\projects\tripplanner\client\src\faces\FaceSignature.h`; `D:\projects\tripplanner\client\src\faces\EnrollmentPhoto.h`; `D:\projects\tripplanner\client\src\faces\FaceIndex.h`; `D:\projects\tripplanner\client\src\faces\FaceIndex.cpp`; `D:\projects\tripplanner\client\src\faces\FaceDetector.h`; `D:\projects\tripplanner\client\src\faces\FaceEmbedder.h`; `D:\projects\tripplanner\client\src\faces\OnnxFaceBackend.cpp`; `D:\projects\tripplanner\client\assets\models\yunet.onnx`; `D:\projects\tripplanner\client\assets\models\sface.onnx`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_face_index.cpp`; `D:\projects\tripplanner\client\tests\tst_face_signature.cpp`; `D:\projects\tripplanner\client\tests\tst_face_backend.cpp`; `D:\projects\tripplanner\tests\access\face_enrollment.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** **PR 0** (the package and the native library are already proven). PR 4 for a photo on disk. PR 5 for a video poster.
- **Runtime and models:** **ONNX Runtime**. **YuNet** detects. **SFace** produces a
  **128-dimension** embedding. Both models ship inside the package. No model downloads at run
  time, and no hosted vision (**K10**).
- **Enrollment (K35):** migration `012_face_enrollment.js` adds `enrollment_photos`,
  `face_signature`, and `face_signature_model` to `users`. `FaceSignature::compute()` accepts only
  `EnrollmentPhoto`, so a `CaptureMedia` does not compile on that path. Keep five vectors. Do not
  average. Match on best cosine. A `face_signature_model` mismatch invalidates the signature.
- **Changes:** **No user interface in this PR.** Brief 18 paints the enrollment sheet and the
  search. The index runs **at idle only**: it never runs on the write path, so a take never waits
  on a detector. One `faces/index.json` per scope, version 1, with the three **K3** import
  obligations, holding `faces[]`, `matches[]`, and the local confirmed `gallery[]`. Invariant
  **I6** rules apply in full (**K36**): no sync, no export, no backup, no merged index, no
  cross-scope read, and no self-refinement of the global signature. Tests inject a fake back end,
  so ctest never loads a model. A coverage test pins the idle rule: a take with the detector wired
  records **zero** detector calls. A server test pins the 4 KB ceiling on `face_signature` and the
  five-file ceiling on `enrollment_photos`. Add the new server test file to the explicit list in
  `D:\projects\tripplanner\tools\verify.ps1`.

### PR 7 — Voice transcription through the adopted `SpeechController`

- **Title:** Transcribe a voice take on the device and attach the text to the take
- **Files:** `D:\projects\tripplanner\client\src\speech\ISpeechController.h`;
  `D:\projects\tripplanner\client\src\speech\SpeechController.h`;
  `D:\projects\tripplanner\client\src\speech\SpeechController.cpp`;
  `D:\projects\tripplanner\client\src\speech\NullSpeechBackend.cpp`;
  `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`;
  `D:\projects\tripplanner\client\CMakeLists.txt`;
  `D:\projects\tripplanner\client\tests\tst_speech_controller.cpp`;
  `D:\projects\tripplanner\client\tests\tst_capture_transcript.cpp`
- **Depends on:** PR 3 (voice capture). It lands beside PR 6; neither one blocks the other.
- **Changes:** Adopt `D:\Projects\Diet\src\platform\speech\speechcontroller.h` (**K11**). Keep its
  owner arbitration with `Free`, `Owned(ownerId)`, and `OwnedListening(ownerId)`. Add the null back
  end, so a platform with no recognizer reports `available() == false` and the take still saves.
  Write the text to the `transcript` field of the voice `CaptureRecord`. `speech` is its own static
  library: `media-capture` produces files, `speech` produces text. Error cases: recognizer absent,
  recognizer denied, watchdog timeout, and empty result. Every one of them keeps the audio and
  leaves `transcript` empty.

### PR 8 — Import a photo the phone's own camera app took

- **Title:** Import full-resolution photos through the system picker on Android and a chosen folder on Windows
- **Files:** `D:\projects\tripplanner\client\src\capture\MediaImport.h`;
  `D:\projects\tripplanner\client\src\capture\MediaImport.cpp`;
  `D:\projects\tripplanner\client\src\capture\AndroidPhotoPicker.cpp`;
  `D:\projects\tripplanner\client\src\capture\FolderPhotoPicker.cpp`;
  `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`;
  `D:\projects\tripplanner\client\src\capture\CaptureController.h`;
  `D:\projects\tripplanner\client\qml\capture\ImportSheet.qml`;
  `D:\projects\tripplanner\client\qml\screens\CaptureScreen.qml`;
  `D:\projects\tripplanner\client\CMakeLists.txt`;
  `D:\projects\tripplanner\client\tests\tst_media_import.cpp`;
  `D:\projects\tripplanner\client\tests\tst_capture_index.cpp`;
  `D:\projects\tripplanner\client\tools\verify-ui.ps1`
- **Depends on:** **PR 1** for the index and the `source` field, and **PR 2** for the overlay that
  hosts the sheet. It does **not** depend on PR 3, PR 4, or PR 5, because it opens no sensor. It
  does not depend on PR 6; the face index reads an imported row like any other row (**K36**).
- **Changes:** One seam, `PhotoPicker`, with two implementations and one fake.
  - **Android:** the **system photo picker**. It needs no library permission, and it returns only
    what the traveler picked. Do not request a library scope; the platform withdrew those on
    2025-03-31 (**K37**).
  - **Windows:** a folder the person chooses, through the native file dialog. Windows has no
    camera roll, so a folder is the equivalent surface.
  - **Copy whole.** Read the picked bytes inside the pick and write them under
    `captures/<day or wall date>/<uuid>.<ext>`. **Never downscale, never re-encode, and never
    strip the original EXIF.** Full resolution is the print requirement of **K37**.
  - **Copy inside the pick.** A picked item's URL is live for about 60 minutes and must not be
    stored, so the copy happens at once. The index stores no picked URL and no picked item id.
  - **Stamp.** Write `source = "imported"`. Fill `import_filename`, `import_captured_at`, and
    `import_device` from the file. `wall_at` is the original instant when the file carries one,
    else the import instant; **K9** still supplies the offset, and `offset_source` is `unknown`
    when the original instant has no offset.
  - **Scope.** The row takes the scope of the row it joins, and personal by default (**K6**,
    **K37**). No control offers a second scope.
  - **Duplicates.** Refuse a second import of the same `sha256`, and toast the existing row.
  - **Radio off.** Import calls no network. Gate: an import with a live fake `ArtworkSession`
    records **zero** transport calls, the same rule as **K29**.
- **Tests:** expected, edge, and error on every seam. Pick one photo. Pick five. Cancel the pick
  (nothing is written). A file with no EXIF instant. A file with a broken EXIF instant. A duplicate
  `sha256`. A picked file the app cannot read. A file larger than the free-space guard (**K24**).
  A pin that no reader branches on `source`: a `listVisible()` over one `app_capture` row and one
  `imported` row returns both, in one list, with no class filter. A pin that the index stores no
  URL and no picked item id.

Traveler-auth drain is a later brief.

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-14 | Initial draft. Local-first capture. JSON index. Local DeviceClock. Photo/voice backup. Screening deferred. |
| 1 | 2026-08-14 | Review. Drop AFTER_WRITE. Drop artwork-client backup and transport verbs. One `CaptureIndex` under `capture/`. Overlay not a tab. Day offset from Brief 10 JSON, not `DayIdentityRow`. No self-written EXIF source. AppDataLocation paths. Smooth/Standard on CameraView. Qt bodies on the app target. Waveform `level`. Coords `{lat,lon}`. Toast cites `TodayViewModel.cpp:576–594`. GPS solver later PR, not Brief 18. |
| 2 | 2026-08-14 | K9 offset order: `extra.ship_time_offset_min` → fixture → 0. Ask Brief 10/12 extra. `tst_qt_capture_sources.cpp` plus verify-ui skip. `ingestRemote(row, bytes)`. `remote_id` only. Drop `server_id` and `markRejected`. Poster + `duration_ms` stay. |
| 3 | 2026-08-14 | Architecture pass against TDD 01. **K9** raised to Critical and made a hard dependency of PR 1: Brief 10 and Brief 12 land `extra.ship_time_offset_min` first, and step 3 is no longer the production path (gap C13). **K21** drops `device_local.json`; the one device id comes from `IPlatformServices` and `core-kernel` `deviceid.h`, because `sync` breaks conflict ties on device id. `first_use_done` moves to `app_state.json`. **K3** names `CaptureIndex` a sanctioned interim store and adds the `index.json` to `store` import as an owned exit condition of Phase 5 step 5.4. **K10** states the block: no media promotion path and no share path ships until Screening has an owner. |
| 5 | 2026-08-15 | Kelby's import ruling. **The non-goal "Windows file-import as a substitute for the camera" is reversed.** Import is in scope, and it is the only route to a photo the phone's own camera app took, because the platform withdrew the library scopes on 2025-03-31. **K37** adds two media source classes, `app_capture` and `imported`, as one `source` field on the media row, never a branch in code (invariant **I3**). The index gains `source`, `import_filename`, `import_captured_at`, and `import_device`; the last three let a person find the Google Photos copy by hand, and the application cannot fetch it. Import is selective and full resolution: a Blurb 10 by 8 page needs about 3000 pixels on the long edge for 300 DPI, and the picked URL lives about 60 minutes and must not be stored. An imported photo takes the scope of the row it joins and never crosses a scope boundary (invariant **I6**). **PR 8** ships the import path: the system photo picker on Android, and a chosen folder on Windows, which has no camera roll. |
| 4 | 2026-08-15 | Kelby's media pass. **K34**: one `media-capture` static library and one `MediaCapture` API for all three media; a medium is a row in `MediaKindTable()`; a `voice-capture` library is rejected by name (**A7**). The sensor seam is one `MediaSource`, and one wrapper `QtMediaSource.cpp` replaces `QtMicSource.cpp` and `QtCameraSource.cpp` in **K4**, **K20**, the diagrams, the controller surface, and the PR plan. New section names what TripPlanner takes from the Health Tracker at `D:\Projects\Diet`. **K35**: enroll once, globally; the face signature is an attribute of the person, so migration `012_face_enrollment.js` adds `enrollment_photos`, `face_signature`, and `face_signature_model` to `users`; five vectors, never averaged, best cosine; `EnrollmentPhoto` is a distinct C++ type and `FaceSignature::compute()` takes nothing else. **K36**: matches stay per scope in `faces/index.json`, under invariant **I6**, with no self-refinement and a local confirmed gallery. **PR 0** proves the Android package and the native face library in one command. **PR 6** adds enrollment, detection, embedding, and per-scope matching at idle only, with ONNX Runtime, YuNet, and SFace. **K11 is reversed:** transcription ships for this trip, `speech` is a second static library beside `media-capture`, TripPlanner adopts the Health Tracker `SpeechController`, and **PR 7** ships it. |

---

*End of Design Brief 15.*

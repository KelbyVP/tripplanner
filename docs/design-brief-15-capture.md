# Design: Brief 15 — Capture (fixture item 8)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 15 — on-device capture |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Locked. **Built, 2026-09-02.** All PRs 1–10 built on `brief-14/group-positions`, plus the `36b0bb76` capture review-fix stack (8 PRs), on origin. Lives in `client/capture/`, `client/faces/`, `client/speech/`, `client/qml/capture/`. Ignore draft GitHub PRs 25–33. Wave 1 Phase P shipped YuNet/SFace/OCEC models. Waves 3–4 done; `ITripRepository` is on master. |
| **Depends on** | Briefs 01–05, 06, 06b, 07–09 in tree. **Brief 10** for the visible day’s `date`, `id`, and `portName`, **and for `extra.ship_time_offset_min`, which PR 1 requires** (**K9**). **Brief 12** persists the same field. Brief 11 occasion id is optional for a live capture stamp (**K28**). **PR 9** additionally reads Brief 11 **occasion windows** for correlation Step C; with no windows the scan keeps the day and leaves the occasion null, which is a supported path, not a failure (**K38**). **PR 9** also needs the **K9** offset for **two** days, `D` and `D+1`, because Step B binds a half-open interval. **TDD 01 §6.4** owns device identity through `IPlatformServices` (**K21**). |
| **Immediate use** | Today `CaptureBar`. Voice, photo, and video write files on the device. |
| **Generation host** | None. Capture is local sensors plus the filesystem. dad2023 does not see media. |
| **Numbering** | This brief is **15**. Cross-brief references use the full form, for example **Brief 15 K9** or **Brief 06b K1**. |

This document locks capture. K table and PR Plan are the contract. Phase P (wave 1) owns Android package proof and the three ONNX models. PR 0 is struck. Migration is `015_face_enrollment.js`. **K38**/**K39** ladder is R0–R6; Windows keeps R1/R2/R5 disabled until the app records a discriminating W4 reading, which **W4 closed 2026-09-06** made it able to do for itself. **W1 closed 2026-09-03**: sections 4 and 6 carry measured numbers, and the grouping limit and the eye-stage polarity changed with them.

**Key Decision numbering:** all **K1–K41** below are **Brief 15** decisions.

**Where this brief and Brief 06 disagree, this brief wins for capture only.** Brief 06 left A05 as a toast. A toast is not a write.

**Where this brief and Brief 18 disagree, Brief 18 wins for review, purge, albums, and share.** This brief owns the disk store. Brief 18 consumes it.

**Seam lock (orchestrator, 2026-08-14):** one `CaptureIndex` at `D:\projects\tripplanner\client\capture\CaptureIndex.h`. No second type under `D:\projects\tripplanner\client\memories\`.

---

## Overview

`D:\projects\tripplanner\features\today\qml\CaptureBar.qml` flashes three fixture toasts and writes nothing. App-spec **A05** outranks later polish: raw media with correct timestamps can be processed later; media never captured is gone. Product §10.2–10.3 and HANDOFF §5 item 7 require a `DeviceClock` record. Sharing is default-deny. Screening, if it runs at all, runs on the phone in Brief 18.

This brief replaces the toast with real capture. It also stops the traveler from having to remember
to import: on every app open the app scans the device library, proposes what is relevant, and
imports what the traveler approves (**K38**, **PR 9**). Voice, photo, and video land in app-private
files. One `CaptureIndex` records each file, the clock stamp, the visible day, a personal-scope flag, a poster (video), and duration. Radio off is the happy path. There is no T4 upload in this brief: `ArtworkSession` is `artwork-client@tripplanner.local`, which must not author T4. Video stays on the device. Albums, share links, and the Memories tab stay in Brief 18.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| CaptureBar | `D:\projects\tripplanner\features\today\qml\CaptureBar.qml`. Three icon buttons. `onPressed` / `onReleased` / `onClicked` call `flash(Today.toast*)`. No file, no clock, no index. |
| Today toasts | `TodayViewModel::toastVoiceStart()` at `D:\projects\tripplanner\features\today\TodayViewModel.cpp:576–594` returns `"Recording voice (fixture)"`. Saved / photo / video are the same shape. `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp:674–681` pins the four strings. |
| Today layout | `D:\projects\tripplanner\features\today\qml\TodayScreen.qml:20–27`. `Loader` is `active: Theme.phoneChrome`. Windows Today has no capture row. |
| Theme predicate | `D:\projects\tripplanner\client\qml\Theme.qml:37`. `phoneChrome` is `Qt.platform.os === "android"`. |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py:12–13`. CaptureBar is icon-only at rest. Toast strings are not at-rest chrome. BIND_RE allows only `Today` and `LeaveBy`. |
| Leave-by overlay | `D:\projects\tripplanner\app\qml\AppFrame.qml:14–15`, `81–85`. `leaveByOpen: initialPage === "leaveby"`. Not a Destinations tab. Unknown `--page` ids fall through to Today (`AppFrame.qml:12–14`). |
| `memories` | `D:\projects\tripplanner\host\pb_migrations\002_collections.js:244–275`. T4. Kinds `photo`, `voice`, `note`, `video`. File field `media`, **max 52 428 800 bytes (50 MiB)**, `protected: true`. Seed already writes Scope A/B/C rows (`D:\projects\tripplanner\host\tests\fixtures\reference-trip.js:568–619`). |
| `device_clocks` | `002_collections.js:317–322`. T4. `device` required. `PARENT_OF.device_clocks` copies from `devices` (`D:\projects\tripplanner\host\pb_hooks\catalog.js:53`). |
| `devices` | `002_collections.js:16–26`. T4. No client registration flow. |
| Day offset | Server `days.ship_time_offset_min` exists (`002_collections.js:79`). Escape seed writes `0`. Brief 10 last-good stores `id`, `date`, `kind`, `port_name`, `country`, `scope`, and `extra` (**Brief 10 K26**). It does **not** persist `ship_time_offset_min` today. `extra` is `{}` unless Brief 12 / a Brief 10 extra fill writes it. Fixture `escape_day6.json` has no offset field. |
| Session | `D:\projects\tripplanner\host\ArtworkSession.cpp:33–48` logs in as `artwork-client@tripplanner.local` via `TP_URL`, `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD`. |
| Transport | `ArtworkTransport` is GET + POST JSON. No PATCH. No multipart. Brief 18 K7: do not add `patch` / `del`. |
| Qt Multimedia | Not in `D:\projects\tripplanner\client\CMakeLists.txt`. `DEPENDENCIES` are QtQuick and QtQuick.Controls only. |
| T4 file URL | Isolation test 9 at `D:\projects\tripplanner\host\tests\access\isolation.test.js:268` already covers the protected-file trap. |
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
12. **An automatic scan that ends in a human approval.** On every app open the app examines the
    device library for new photos and video, shows what is relevant to the trip, suggests one
    frame per near-duplicate group, and imports only what the traveler approves (**K38**,
    **PR 9**). The scan proposes. The traveler disposes. Nothing lands unapproved.
13. **A useful "Needs a day" chooser.** When the clock cannot settle a day, the app ranks the
    realistic days from anchors it already holds and shows the top three, with one word of
    confidence and one falsifiable reason (**K39**, **PR 10**). It narrows; it never decides.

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
- ~~An automatic import, a background sweep, or a camera-roll mirror. Every import is a pick
  (**K37**).~~ **Kelby reversed the "no automatic sweep" half of this line on 2026-08-15.** An
  automatic **scan** is in scope (**K38**, **PR 9**). An automatic **import** is still out of
  scope, and so is a camera-roll mirror. The scan reads and proposes; a traveler approval is the
  only thing that writes a row. **K37** still holds, because an approval is a pick.
- QML Network. QML still computes nothing.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **A toast is not a write.** `CaptureBar.flash` may only report a controller result after a file and an index row exist, or after a named refusal. | Product: capture beats polish. |
| **K2** | **Local files first. Radio off is the happy path.** Capture never blocks on login, sync, or `:8091`. Save never calls transport. | App-spec A05. |
| **K3** | **Smallest JSON index, not A01 SQLite. It is a sanctioned interim store.** Root is `QStandardPaths::AppDataLocation + "/captures/"`. Atomic write (temp + rename). Device id comes from `IPlatformServices` (**K21**), not from a file this brief owns. TDD 01 §9 sanctions `CaptureIndex` and withdraws the claim that capture waits for the local database. Capture runs ahead of TDD 01 Phase 3 steps 3.5 and 3.6. **The migration is a named, owned follow-up, not an open end:** an `index.json` to `store` import is an exit condition of TDD 01 Phase 5 step 5.4. See the import contract below. | After `main.cpp` sets org + app to `TripPlanner`, `AppDataLocation` is `…/TripPlanner/TripPlanner` (see `ArtworkPipelineLog.cpp:18`). A JSON ledger ships this month; a SQLite store does not. An interim store with no named import becomes a second permanent store. |
| **K4** | **In-app sensors. No hand-off to the system Camera or Recorder app.** Qt Multimedia C++ under `D:\projects\tripplanner\client\capture\`. One sensor seam, `MediaSource`, serves all three media (**K34**). One wrapper, `QtMediaSource.cpp`, links on TripPlannerApp and on `tst_qt_capture_sources.cpp` (**K20**). | App-spec §6.3. |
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
| **K18** | **Two Today controls, not three fixture icons.** Voice is press-and-hold (lock-slide keeps the take). Camera opens a viewfinder: tap shutter = photo, press-and-hold shutter = video. Photo / Video strip plus Smooth / Standard on `CameraView`. | App-spec §6.3. **Superseded in part 2026-06-27 by the memories-ux wave (`fix/memories-ux-0627`).** On the Memories take row the review wins over the parts this row states: a long press does not start video; take photo and take video each force their mode; Smooth / Standard are hidden or renamed and shown only while recording video; there is no second voice gesture (a take button says **Talk**→**Stop**, not hold-to-talk, and the row does not re-add the hold-to-talk mic). Flip is drawing only — never Rear / Front. Camera exit stays **Close**, photo exit stays **Back**. Full text and the implement-step mapping in `docs/awt-memories-capture-v2-spec.md`. |
| **K19** | **Lock-slide voice is v1. Lock-screen start with the app closed is not.** On Android the session survives screen-off while a take is active. | Product §10.3 wants a tile this brief does not design. |
| **K20** | **Test first. Sensors are one seam.** The abstract `MediaSource` lives in Core and covers voice, photo, and video (**K34**). `QtMediaSource.cpp` stays one thin wrapper. It compiles into TripPlannerApp **and** into `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp`, which calls `probe()` under `QT_QPA_PLATFORM=offscreen` (expected: false, no hardware). `verify-ui.ps1` also skips that one name next to `main.cpp` (lines 425–427) so an untested wrapper line is not “never loaded.” ctest never opens a camera. Encode logic stays in Core behind fakes. | `verify-ui.ps1:420–438` fails any `client\**\*.cpp` with no coverage row. App-only is not enough. |
| **K21** | **One device id, sourced from `IPlatformServices`. This brief does not mint a second one.** Do not create `AppDataLocation + "/device_local.json"` as a rival identity. `IPlatformServices` (TDD 01 §6.4) owns device identity and registration, and it is backed by `core-kernel`'s `deviceid.h` (TDD 01 §8, step 5.0). `CaptureController` reads `IPlatformServices::deviceId()` and writes that value into `device_local_id`. The interface is pure at the seam, so tests inject a fake id. `first_use_done` is app state, not identity: keep it in `QSettings` or in a small `app_state.json`, and never beside a device id. If `IPlatformServices` has not landed when PR 1 starts, PR 1 still calls the interface and ships a stub that returns the same id the platform will return; it does not invent a second file. | Two device identities cannot both be the device. The `sync` engine of TDD 01 Phase 5 step 5.5 breaks conflict ties on device id, so a rival id makes two devices out of one and a tie-break silently picks the wrong version. TDD 01 §6.4 names the two rival sources and rules that one id must win before either ships. `device_clocks.device` will point at the registered id, not at a private UUID. |
| **K22** | **Ship time formula.** `ship_at = utc_now + shipOffsetMin` using the **K9** number (always an int). `offset_source` / confidence follow K9. **The in-app camera path must not treat self-written EXIF as a source.** Reserve `exif` for a later import path. GPS-anchor solve is a **later PR, not Brief 18**. | Product §10.2. Brief 10 last-good does not store the field today. |
| **K23** | **Location is optional and never blocks a write.** If the permission is denied or the fix is older than 120 s, omit `coords`. | Mid-ocean GPS may be weak. |
| **K24** | **Storage guard.** Before video, require free bytes ≥ (3-minute budget at the current setting) + 200 MiB. Before any write, refuse if free < 50 MiB. Warn when used / (used + free) on the capture volume ≥ 0.80. | App-spec §14. |
| **K25** | **Crash-safe index.** Write `index.json.tmp`, `flush`, then rename over `index.json`. A load that cannot parse keeps the last good file and logs `index_corrupt`. Never delete media because the index failed. | A mid-write crash must not lose the take. |
| **K26** | **QML still computes nothing.** Timestamps, sha256, day stamp, remaining clip seconds, level, and backup state live in C++. | Brief 06 K7. |
| **K27** | **Qt Multimedia is allowed only under `client/capture/` and `client/qml/capture/`.** `find_package` adds `Multimedia`. `qt_add_qml_module` `DEPENDENCIES` adds `QtMultimedia`. `CameraView.qml` is in `QML_FILES`. Network stays forbidden there. | `qmllint` fails without the DEPENDENCIES line (`CMakeLists.txt:53–56`). |
| **K28** | **Occasion stamp is optional.** If Brief 11 exposes a current occasion id, write it. Else empty. Do not infer from clock vs `occasions.start`. | Wrong occasion is worse than empty. |
| **K29** | **Drain is idle.** `CaptureController` has no save-time upload. A named `drain()` exists for a later traveler session (`TP_MEMORIES_EMAIL` / `TP_MEMORIES_PASSWORD`). It no-ops when those are unset, when the email is `artwork-client@tripplanner.local`, or when the session is the artwork editor. Gate: a take with a live fake `ArtworkSession` records **zero** transport calls. | Closes the radio-off hole. Brief 18 K8. |
| **K30** | **Notification text stays generic.** | Existing product law. |
| **K31** | **`memories.caption` is not this pipeline.** Brief 09 separated hero captions. This brief writes empty and exposes `setCaption` for Brief 18. | Confusion risk named in Brief 09. |
| **K32** | **Test first. Both gates stay green on every PR.** | `D:\projects\tripplanner\CLAUDE.md`. |
| **K33** | **One `CaptureIndex` at `D:\projects\tripplanner\client\capture\CaptureIndex.h`.** Brief 15 owns the disk store. Brief 18 consumes it. No `client/memories/CaptureIndex.h`. Record type is `CaptureRecord`. One remote key: `remote_id` (no `server_id`). `ingestRemote(const CaptureRecord &row, const QByteArray &bytes)`. Review states `kept` \| `trash` only. No `markRejected`. Poster + `duration_ms` stay persisted for Brief 18 paint. Tests inject `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`. | Orchestrator lock. Matches revised Brief 18 consume ABI. |
| **K34** | **One `media-capture` static library, and one `MediaCapture` API for all three media.** Voice, photo, and video share one API and one target. A medium is a row in `MediaKindTable()`. A medium is never a class and never a library. **Reject a separate `voice-capture` library by name.** A per-medium library makes a new media type a new library, and each such library has one consumer, `CaptureController`. The one sensor seam is `MediaSource` (**K20**). | TDD 01 §4 invariant **I3**: a new media type is a table row. A `voice-capture` target turns the fourth medium into a fourth target, a fourth permission path, and a fourth test suite. One consumer does not pay for a library. |
| **K35** | **Enroll once, globally. The face signature is an attribute of the person, not of a scope.** Migration `015_face_enrollment.js` adds three fields to `users`. **The number is 015, not 012.** Phase 1 of the access wave holds `012`, Brief 12 holds `013`, and Brief 11 holds `014`, so `015` is the first free number; do not renumber it back. It adds: `enrollment_photos` (file, `maxSelect: 5`, images only), `face_signature` (JSON under 4 KB, up to five L2-normalized 128-float SFace embeddings), and `face_signature_model` (text). **Keep five vectors. Do not average them.** A match scores the best cosine across the five. The only enrollment source is the person's own `enrollment_photos`; **a photograph taken inside a scope is rejected as an enrollment source.** The rule is compiler-enforced: `EnrollmentPhoto` is a distinct C++ type from `CaptureMedia`, and `FaceSignature::compute()` accepts only `EnrollmentPhoto`. | Kelby, 2026-08-15: name Jill once, and the app finds her in the other photographs. The mean of a bearded face and a clean-shaven face matches neither, so five vectors stay. `face_signature_model` makes a model change invalidate the signature instead of mismatching in silence. Invariant **I6** holds by flow direction: the signature travels into a scope and carries nothing out, because nothing from any scope ever entered it. |
| **K36** | **Matches stay per scope, and nothing refines the signature.** One `faces/index.json` per scope, on one device. It never syncs, never exports, never enters a backup, and never merges with another scope's file. A search in one scope reads that scope's matches and that scope's media only. **No self-refinement:** the global signature changes only when a person adds or removes an enrollment photo. Match quality improves through a **local confirmed gallery** inside that scope's `faces/index.json`, and each scope scores against the global signature plus its own local gallery. See "Face data" below. | TDD 01 §4 **I6**: no derived artifact crosses a scope boundary. A merged index reports that a person appears in a scope the searcher cannot open, which leaks membership without a photograph on screen. A vector re-fitted on one scope's pixels is a lossy encoding of that scope's faces on a globally readable row, which is the same breach one layer down. |
| **K37** | **Two media source classes, and the class is a field.** `source` is `app_capture` or `imported`. `app_capture` means the app took the media through `MediaSource` (**K4**, **K20**). `imported` means the traveler picked the file from the device (**PR 8**). **The class is a value on the media row. It is never a branch in code, and never a second type, a second library, a second index, or a second folder.** One `MediaKindTable()` row still names the medium (**K34**); `source` names where the bytes came from. Every later reader treats the two classes alike: the review list, the face index, the trash, the tombstone, and the import to `store`. **Import is selective and full resolution.** The traveler picks each photo. The app copies the whole file and never downscales it. **An imported photo takes the scope of the row it joins, and it never crosses a scope boundary.** | TDD 01 §4 invariant **I3**: a new media type is a table row, not a branch. A branch on origin would fork every reader, and the fourth reader would forget the second class. Three facts force full resolution and the picker. (1) A full-page photo in a Blurb 10 by 8 album needs about 3000 pixels on the long edge for 300 DPI. A 2048-pixel copy gives about 205 DPI and prints soft, and print is the end product of the trip. (2) The application cannot fetch the Google original later: a picked item's URL is documented as active for 60 minutes, the documentation says not to store it, and whether a picked item id stays stable between sessions is undocumented. So the copy the app takes at pick time is the only copy it will ever have. (3) Since 2025-03-31 a third-party application cannot enumerate or address a photo the stock camera app took, because the platform withdrew the library scopes. The picker is the one route. Scope follows invariant **I6**: an imported photo is a derived artifact of nothing outside the row it joins, so it inherits that row's scope and leaves no path across a boundary. |
| **K38** | **The app scans the device library on every open, and a human approves every import. Ruled by Kelby on 2026-08-15.** On each app open the app examines the device library for photos and video added since the last scan, keeps what is relevant to the trip, groups near-duplicate photos, suggests one frame per group, and shows the result in a review tray. **The scan writes nothing to the index and copies no bytes.** An approval writes the row, copies the bytes whole, and advances the watermark. **This extends PR 8; it does not replace it.** The **PR 8** picker stays as the manual route and as the fallback when the gate denies a scan. Eight rules bind the scan, and each has its own section below: the **access gate**, the **generation watermark**, **relevance**, **near-duplicate grouping** (photos only), the **suggested frame**, **approval**, the **correlation rule** (day and occasion), and the **Windows identity watermark**. The scan is read-only. It holds no lock on the library, and it never deletes, moves, or edits a device file. An `imported` row from the scan is the same `source = "imported"` row **PR 8** writes. The scan is a second route to one field, never a third class (**K37**, invariant **I3**). | Kelby, 2026-08-15: the traveler must not have to remember to import. A picker that a person opens by hand is a picker a person forgets, and the memory then lives only in Google Photos, where the album pipeline cannot reach it. A scan is cheap and reversible. An import is neither, because bytes cost storage and a wrong day survives every later copy. So the machine reads and proposes, and the person writes. That split keeps consent where **K37** put it. A scan that imported on its own is a camera-roll mirror under a new name, and it fills a phone with frames nobody chose. |
| **K39** | **A "Needs a day" item gets a ranked shortlist, not a bare list of sixteen days. Ruled by Kelby on 2026-08-15, and corrected on 2026-08-15 against the Android source.** The app measures the real time that passed after a known-good moment, then reads the itinerary to name the zone. **The elapsed span comes from the monotonic counter. It never comes from two displayed times.** That sentence stands first, because it is the trap. A subtraction of two wall-clock readings restates the problem instead of solving it: if a person set the clock between the two readings, that subtraction is wrong by exactly the amount the app wants to detect. Only the suspend-aware counter measures the span. The app then narrows the day to one or two. **The mechanism extends the `clocks[]` array of K7; it adds no new store.** An anchor row carries `boot_id`, `mono_ms`, `wall_ms`, `trusted_ms`, `trusted_source`, `uncertainty_ms`, `tz_offset_min`, and `ship_offset_min`. The app writes an anchor on every app open, every capture, and every position fix, and it **never turns on a radio** for one. **`mono_ms` must count time while the device sleeps:** `SystemClock.elapsedRealtimeNanos()` on Android and `QueryInterruptTime()` on Windows, both through `IPlatformServices`. **`QElapsedTimer`, `uptimeMillis()`, `GetTickCount64`, and `QueryUnbiasedInterruptTime()` are forbidden here.** **`QueryUnbiasedInterruptTime()` is the one that matters, and W4 added it to this list on 2026-09-03.** It is one word from the correct call and it reads like the more neutral of the two, and "unbiased" names the bias exactly: Microsoft documents it as counting *"only time that the system is in the working state — therefore, the interrupt-time count is not 'biased' by time the system spends in sleep or hibernation"*. That is precisely the counter K39 must not use. `QElapsedTimer` and `uptimeMillis()` stop during sleep and would manufacture a phantom clock jump out of an ordinary night. **`GetTickCount64` does not stop during sleep on Windows** — the same Microsoft page says *"To retrieve elapsed time that accounts for sleep or hibernation, use the `GetTickCount` or `GetTickCount64` function"* — so it is refused for its 0.5–15.625 ms tick resolution and to keep one named call per platform, **not** because it stalls. The earlier reason given here for banning it was factually wrong on Windows; do not restore it. **The arithmetic is `boot_wall = wall_ms − mono_ms`**, which stays constant inside one boot session while nobody changes the clock, so **any change in it is the jump, exactly**. **A jump is a step, so the app never interpolates across one:** it brackets the item between the two nearest anchors, takes the skew at each end, and produces one candidate when the skews match and two when a jump lies inside. It collapses duplicates, orders by weight, and keeps the top three. **One ladder, seven rungs, and the app takes the first rung that answers:** **R0** a self-dating file, **R1** an epoch timestamp inside a trusted no-jump bracket, **R2** the same inside an untrusted bracket, **R3** the invariant-day test, **R4** the anchor-recorded zone, **R5** the jump bracket, **R6** fail closed. **Every rung below R0 emits an estimate marker.** **Build the candidate offsets from the zones the bracketing anchors recorded. Never build them from the itinerary alone.** **The itinerary has two roles and no third:** it never adjusts a displayed time, and it corroborates a measured jump. **`DATE_TAKEN` is weaker than the old rung A3 assumed:** when it answers and the EXIF offset did not, Android derived the offset from the file modification time, so the row records `offset_source = mtime_derived`. **Rev 10 settled the vendor question: both traveler phone families write the offset tag. Rev 11 closed W2, so no handset test runs at all; the GPS rung and the estimate rungs carry the unknown handsets.** **On Windows, rungs R1, R2, and R5 stay disabled until W4 measures that `QueryInterruptTime()` includes suspend time.** **That sentence read "excludes" until 2026-09-03, and it was inverted**: a counter that excludes suspend is the failure this rung guard exists to prevent, so as written it made the passing condition the bug. Microsoft's documented behaviour settles the direction — `QueryInterruptTime` includes sleep, `QueryUnbiasedInterruptTime` excludes it — and the tree already calls the right one. **What W4 still owes is the measurement, and it is not yet paid: see section 9.** **Gap C45 is closed: the offset row for 2026-10-13 landed on 2026-08-15, so the photographs of 2026-10-12 take a day.** 2026-10-12 is the disembarkation day and the last trip day. Do not delete that row. **Cheaper evidence still runs first:** library order by `GENERATION_ADDED` over camera-written items on one device, one GPS photograph that anchors its whole boot session retroactively, and a traveler confirmation that pins the skew and re-ranks the bracket. **The traveler sees three words only — `Probably`, `Maybe`, `Cannot tell` — never a percentage**, plus one reason line so a wrong suggestion is falsifiable on sight, plus a "Use for the next 7 items" offer. **Preselection buys a tap, never consent.** **Fail closed:** an empty shortlist, a span over three days, or a missing offset at either day boundary shows `Cannot tell` and the plain day list with no chips. **Never truncate a wide shortlist and paint it as a narrow one.** Drift gets no correction. **PR 10** ships it. | Kelby, 2026-08-15: *"The needs a day is fine, but it should suggest the realistic alternatives."* **K38** Step B fails closed correctly and unhelpfully — sixteen days is a long list, and a traveler who taps through it learns nothing. The evidence to narrow it already sits on the device, and it costs no radio and no network. The bound is a property of the trip: the sailing spans six hours of zone change, and six hours crosses one day boundary, never two, so a shortlist of two is the normal answer. The forbidden monotonic calls are the trap that would break it: a clock that stops during sleep reports every night as an eight-hour jump, and the shortlist would widen to nonsense on the sea days that need it most. Drift is ignored because a crystal runs about 1.7 seconds a day, about 28 seconds across the crossing, and 28 seconds cannot move a photograph across a day boundary; the real error is always a deliberate change, a network re-latch in port, or the ship advancing the clock. The truncation ban is TDD 01 gap C13 restated: a wide shortlist painted narrow is an assumption printed as an answer, and a confident wrong chip gets tapped. **Kelby challenged the first draft of this decision on 2026-08-15, and verification against the Android source upheld him and corrected three things.** (1) The span must come from the counter, because two displayed times cannot measure a change to the display. (2) `DATE_TAKEN` is not an independent medium-confidence source; `ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java` show it falling back to the file modification time, rounded to 15 minutes and refused past 24 hours, and to null after that. (3) Library order must use `GENERATION_ADDED`, because Android documents that counter as more robust than a date when the system clock is set incorrectly, and an incorrect system clock is the condition this whole decision reasons about. |
| **K40** | **Near-duplicate grouping stays hand-rolled, and the hash swaps to `blockhash.c`. Settled 2026-08-15.** Kelby asked whether the duplicate picker reinvents the wheel, and whether a library already does it. The answer is no on both counts. **A perceptual hash on a thumbnail is the standard technique for this problem. It is not a shortcut around a library.** The app keeps one hash, computed in this repository, and it adds no image-processing framework beside Qt. **One swap:** drop the 64-bit dHash and take **`blockhash.c`** from `https://github.com/commonsmachinery/blockhash`. It is MIT licensed, it is one C file with no dependency, and it gives a stronger hash at near-zero build cost. Section 4 below states the new thresholds and lists every rejected library with its reason. | A library must earn its place against a hash that already works. `blockhash.c` earns it, because a single MIT-licensed C file costs one build rule. The four rejected libraries cost a framework, a licence breach, the wrong tuning, or a runtime the Android package cannot hold. The question will recur, so the table records the answer instead of the conclusion alone. |
| **K41** | **The best-frame choice gains an eye-state model. Settled 2026-08-15.** Sharpness cannot see a blink, and a blink is the failure a traveler notices first. Adopt **OCEC** from `https://github.com/PINTO0309/OCEC`: MIT licensed, **112 KB** in its smallest form, **0.16 to 0.41 ms** per face crop on a processor, and **F1 about 0.992**. It runs on the **ONNX Runtime Phase P shipped** (pin 1.21.0), so it adds one file and no framework. **Wave 1 Phase P shipped the runtime and models** under `app/assets/models/` (`yunet`, `sface`, `ocec`, `probe_face.jpg`). **PR 6 consumes YuNet and SFace. PR 9 consumes OCEC.** **The order:** YuNet already returns eye positions, so crop each face YuNet found, run OCEC on each crop, demote any frame that holds a closed eye, then let the sharpness score break the remaining tie. **The model never removes a frame. It only reorders the suggestion.** Section 6 below states the order in full and lists every rejected model. | Variance of the Laplacian scores one number for the whole frame, and a sharp photograph of a blink scores well. A traveler forgives a soft frame and does not forgive a closed eye. OCEC costs 112 KB and a fraction of a millisecond on a runtime person search already requires, so the cheapest fix closes the most visible failure. Phase P paid for the runtime; OCEC rides along. The **K38** section 6 rules still bind it: nothing is hidden, and nothing is discarded. |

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
    scan_state.json            # library scan cursor (K38); not a media ledger
    2026-09-27/
      <uuid>.m4a
      <uuid>.jpg
      <uuid>.mp4
      <uuid>.poster.jpg
```

On a configured Windows box that path is `C:\Users\<user>\AppData\Roaming\TripPlanner\TripPlanner\…`.

Day folder uses `day_date` when Brief 10 supplies it, else `wall_at` date in the device zone. A later day correction in Brief 18 moves the index field, not the file, unless the traveler asks.

No per-file sidecar. `index.json` is the only ledger (**K3**).

`scan_state.json` is a **cursor, not a ledger**, so it does not breach **K3**. It holds no media
row and no clock observation. It records where the last scan stopped and what the traveler already
answered about permission. The Phase 5 step 5.4 import to `store` **ignores it**: a cursor is
rebuildable from the library and the index, and a ledger is not. Delete it and the next scan makes
one full pass over the trip window, which is the same recovery a `getVersion()` change triggers.

```json
{
  "version": 1,
  "access_level": "full",
  "prompt_refused_at": "",
  "watermark_kind": "generation",
  "media_store_version": "abc123...",
  "generation_added": 48213,
  "generation_seen": 48297,
  "date_added_mark": 0,
  "windows_folders": [
    {
      "root": "C:/Users/kelby/Pictures/Escape",
      "seen": {
        "2026-09-27/DSC_0041.JPG": { "bytes": 8412160, "mtime": 1790000000, "sha256": "64 hex" }
      }
    }
  ]
}
```

`access_level`: `full` | `partial` | `denied` (**K38** section 1). `prompt_refused_at` stops the
re-ask on every open; an empty string means the app has not asked yet. `watermark_kind` is
`generation` on API 30 and later, else `date_added`. `windows_folders` is empty on Android, and
`generation_added` / `generation_seen` / `media_store_version` are empty on Windows. Neither
platform reads the other's keys. `generation_added` is the **import** watermark and only an
approval advances it; `generation_seen` is the highest `GENERATION_ADDED` any **pass** enumerated,
approved or not, and it is the second guard of section 2. The two are separate on purpose: an
approval and an enumeration are different events, and conflating them would fire the guard on
every row the traveler declined.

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
      "screen_state": "unscreened",
      "import_route": "picker",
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
    },
    {
      "id": "a9-...",
      "row_kind": "anchor",
      "boot_id": "b7f2c1d0-...",
      "mono_ms": 51240000,
      "wall_ms": 1791668400000,
      "trusted_ms": 0,
      "trusted_source": "none",
      "uncertainty_ms": 0,
      "tz_offset_min": -180,
      "ship_offset_min": -180
    }
  ]
}
```

`clocks[]` holds two row kinds (**K39**). An **observation** row is the one capture already writes,
and it omits `row_kind` or sets it to `observation`. An **anchor** row sets `row_kind: "anchor"`
and carries the eight fields above. **This is the same array and the same ledger. K39 adds no
store**, so the Phase 5 step 5.4 import still asserts one `clocks[]` count before and after.

`trusted_source`: `gnss` | `network_time` | `user_confirmed` | `none`. **The app writes only `none`**
— W5 struck `gnss` on 2026-09-06 and the other two have no producer — so the anchor above shows what
a real row looks like. The full set stays in the reader, because a row an earlier build wrote may
say `gnss` and the ranking of section 3 still has to order it. `mono_ms` counts time while the
device sleeps; the forbidden calls are named in **K39** section 1.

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

`screen_state`: `unscreened` | `screened` | `held` (**K38** section 11). Every row starts
`unscreened`, and **`unscreened` never means "clean"**. The promotion gate refuses a row that is
not `screened`. This key supersedes the boolean `screened`, which stays only so a row written
before PR 9 still parses. A reader that meets a row with no `screen_state` treats it as
`unscreened`. **Brief 18 K5** drops this key on ingest, exactly as it drops `screened`: a
screening label never syncs.

`import_route`: `picker` | `scan` on an `imported` row, and empty on an `app_capture` row. It
records which route the traveler used, for the W1 measurement and for a later question about
whether the scan earns its place. **No reader branches on it**, the same rule `source` obeys
(**K37**, invariant **I3**). It is evidence, never control flow.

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

### The automatic library scan (**K38**, **PR 9**)

**Read this section before you write one line of PR 9.** The scan touches the device library, the
clock, and the scope boundary. Each of those three has a rule that a reasonable implementer would
otherwise get wrong.

The shape is one sentence. **On every app open the app examines the device library for new photos
and video, shows the traveler what is relevant, suggests which frame of a near-duplicate group to
keep, takes their approval, and imports the approved items correlated to a trip day and an event.**

```mermaid
flowchart TB
    Open[App open] --> Gate{Access gate}
    Gate -->|denied or partial| Fallback[PR 8 picker only<br/>say it once, never re-ask]
    Gate -->|full| Water[Read the watermark]
    Water --> Enum[Enumerate new items]
    Enum --> Rel{In the widened trip window?}
    Rel -->|no| Drop[Never shown, never imported]
    Rel -->|yes| Group[Group near-duplicate photos<br/>video never groups]
    Group --> Pick[Suggest one frame per group]
    Pick --> Tray[Review tray, Brief 18]
    Tray --> Approve{Traveler approves}
    Approve -->|no| Tray
    Approve -->|yes| Copy[Copy whole bytes]
    Copy --> Correlate[Correlate day, then occasion]
    Correlate --> Row[Write the index row]
    Row --> Advance[Advance the watermark]
    Row --> Screen[screen_state = unscreened]
```

The tray itself is **Brief 18**. This brief owns the scan, the grouping, the frame suggestion, the
copy, and the correlation. Brief 18 owns the surface that shows them.

#### 1. The access gate

Check access in this order, and stop at the first hit.

| Order | Condition | Result | Platform |
|---|---|---|---|
| 1 | `READ_MEDIA_IMAGES` **and** `READ_MEDIA_VIDEO` granted | **Full access.** Scan runs. | API 33 and later |
| 2 | `READ_MEDIA_VISUAL_USER_SELECTED` granted | **Partial access.** Scan is impossible. | API 34 and later |
| 3 | `READ_EXTERNAL_STORAGE` granted | **Full access.** Scan runs. | API 32 and lower |
| 4 | none of the above | **Denied.** Scan is impossible. | any |

**Under partial access a scan returns only the items the traveler already selected.** So a scan
finds nothing new, by construction. It is not a degraded scan. It is not a scan at all. Treat
partial access and denial as one outcome.

On that outcome the app does three things:

1. **Degrade to the PR 8 picker.** The manual route is the whole feature under partial access.
2. **Say so once, plainly.** One line, one time: `Pick photos yourself.` (3 words). Bind it, do
   not write a QML literal.
3. **Never re-ask on every open.** Persist the refusal in `scan_state.json`. The app asks again
   only when the traveler opens the import control by hand. A permission prompt on every launch
   trains a person to deny it, and a denial is then permanent.

Store the resolved level in `scan_state.json` as `access_level`: `full` | `partial` | `denied`.
Re-read the live permission on each open; never trust the stored value as the answer. The stored
value governs the prompt, not the gate.

#### 2. The generation watermark

Query `MediaStore` for items whose `GENERATION_ADDED` is greater than the stored high-water mark.

**Generation is the watermark, not capture time.** A backdated item and an out-of-order item both
carry an old capture time and a new generation. A capture-time cursor misses both, and the
traveler never learns that it did. `GENERATION_ADDED` rises on every insert, so it catches an item
whatever instant that item claims.

**Two guards void the cursor, and either alone is sufficient.** A void cursor forces **one full
pass over the trip window**. The pass is bounded by the window, not by the library, so it stays
cheap, and the already-imported rows fall out on the `sha256` check.

**A void cursor re-bases `generation_added` to zero.** The import watermark counts on the very
counter the void has just declared untrustworthy, so a full pass that leaves the old number
standing repairs exactly one open and no more: the pass after it hides every row below a mark the
new counter will not reach for as many inserts as the old one took, and hides them in silence --
which is the hole, deferred by one pass, rather than the repair. Re-basing is **not** advancing, so
**K38** is intact: an approval is still the only thing that moves this watermark forward, and until
one arrives the cursor says what is true, which is that nothing has been approved on the counter
now running.

Guard one, `MediaStore.getVersion()`:

- Store `media_store_version` beside `generation_added` in `scan_state.json`.
- On each open, compare the live version with the stored one.
- **A changed version resets generations.** Generation numbers are only meaningful inside one
  version. Treat the whole generation cursor as void.
- Write the new version and the re-based mark together, after the pass ends.

Guard two, **a non-monotonic `GENERATION_ADDED`. Decided 2026-09-06, and decided rather than
measured:**

- Store `generation_seen` beside the two above: the highest `GENERATION_ADDED` any pass has
  **enumerated**, approved or not. An approval advances `generation_added`; a pass advances
  `generation_seen`. They are different marks because they record different events.
- On each open, take the highest `GENERATION_ADDED` the live library reports. **If it is below
  `generation_seen`, the counter moved backwards and the cursor is void**, exactly as a changed
  version voids it.
- Re-baseline `generation_seen` to the live maximum after a void pass, so the guard heals itself
  instead of firing forever. Otherwise it only ever rises.
- An `enumerate()` that returns nothing measures nothing: leave the mark alone, and do not fire.
  A permission race must not be able to retire the guard. **A live maximum of zero measures
  nothing either** -- that is a counter saying nothing, not a counter that fell -- so leave the
  mark alone there too. Writing the zero would leave `generation_seen` at zero, which disarms this
  guard for good, and it would disarm it in exactly the silence the guard exists to break.

**Why this is decided and not measured. W3 asked whether a Google Photos purge can move generation
numbers without moving the version.** The measurement can return one of two answers, and both lead
here. If the hole exists, section 2 needs a second guard. If it does not, the second guard costs
one integer in a cursor file and one comparison on a path that runs once per pass. That asymmetry
decides it without a device, so a later real purge **confirms** this guard rather than unblocking
it.

**Why a falling maximum is the right signature.** A purge deletes and re-inserts rows. Either the
re-inserted rows get fresh generations, in which case they sit above the mark, the existing
watermark already catches them, and there was never a hole; or the purge reset the counter, in
which case every re-inserted row sits below the mark and is skipped in silence. A reset is exactly
what a falling live maximum reports. An insert only raises that maximum. A plain delete of the
newest rows lowers it too, and costs one bounded pass that offers nothing new, which is the cheap
side of the trade.

**The guard is deliberately not "a row below the mark that the index does not already hold".** Two
reasons, and either is enough. **K38** lets `enumerate()` hand back metadata with empty bytes, so
on Android -- the one platform where `GENERATION_ADDED` exists at all -- there is often no `sha256`
to test the index with, and the guard would be inert exactly where it is needed. And a row the
traveler declined, or a row that lies outside the trip window and so can never advance
`generation_added`, sits below the mark and outside the index forever, so that rule would fire on
every open and make the watermark inert.

On API below 30 there is no `GENERATION_ADDED`. Fall back to `DATE_ADDED`, and apply a **48-hour
re-check margin**: query `DATE_ADDED > (mark − 48 h)` and drop what the index already holds by
`sha256`. The margin absorbs a clock adjustment and a delayed insert. Record `watermark_kind` as
`generation` or `date_added` so a later reader knows which cursor produced a row.

**Do not use `GROUP_ID` for burst grouping.** It is annotated removed and it is not public API.
Grouping comes from the rule in section 4, which needs no platform support.

#### 3. Relevance

Keep an item when its resolved instant (section 8, Step A) falls inside the trip window, **widened
one day on each side**.

**Location never filters.** A photo with no position fix is the normal photo on this trip: an
interior cabin has no sky, and a mid-ocean sea day has no cell tower. A location filter would
discard exactly the photographs the crossing produces. **Location is a tie-breaker only**, and
section 8 Step C is the one place it breaks a tie.

The widening is one day on each side because a traveler photographs the drive to the pier and the
morning after the ship docks. One day is enough for both. It is not two, because a second day
starts to pull in ordinary home photographs.

#### 4. Near-duplicate grouping — photos only

Compute a **256-bit blockhash** for each candidate photo with `blockhash.c` (**K40**):

1. Read the **MediaStore thumbnail**. **Never decode the full image.** A full decode of 200 frames
   on a phone is seconds of work and megabytes of peak memory, for a hash that a thumbnail answers
   as well.
2. Pass the thumbnail pixels to `blockhash.c` at **16 by 16 blocks**. Each block yields one bit
   against the median, so the hash is 256 bits.
3. Compare two hashes by **Hamming distance**.

Two photos join a group when **both** conditions hold:

- their resolved instants fall within **3 seconds**, **and**
- the Hamming distance between their hashes is **64 or less** out of 256.

**64 is measured, on 84 pairs.** W1 ran on 2026-09-03 over 413 photographs from Kelby's own
camera roll. Eighty-four pairs fall inside the 3 s window; a reference judgement over a blind
contact sheet of every pair called 74 of them near-duplicates and 10 of them unrelated. The
near-duplicate distances ran from 0 to 145; the closest unrelated pair sat at **68**. So 64 is
the largest limit that grouped nothing unrelated, and the margin above it is four bits — thin,
and stated so a later reader can see it. Section 15 W1 carries the working.

**92 scores higher and was not taken.** It is the accuracy-maximising limit on the same 84 pairs
(0.929 against 0.821 at 64), and it buys those points by grouping two unrelated pairs. Section 6
settles that trade: a wrong grouping demotes a photograph the traveler wanted, a missed grouping
costs one extra row in the tray. The design spends taps, never prominence, so the limit is the
one that groups nothing it should not.

**There is no second, looser threshold, and the filename rule that produced one is struck.** It
read "a matching filename prefix relaxes the distance to 40", on the reasoning that a burst writer
names its frames from one stem. The implementation chopped the trailing digits off the base name,
so `PXL_20220424_010422167` became `PXL_20220424_` — a stem every frame shot on that day shares.
W1 measured it firing on **62 of the 84 pairs**, unrelated ones included, which made 24 dead and 40
the only limit in force. The 22 pairs it did **not** match are the ones a suffix breaks: `.MP`
(Pixel motion photos, the burst-adjacent files it most needed), `.TS-000`, and the `~2` and ` 1`
copies. It fired where it should not and stayed silent where it should have spoken. Any future
filename signal has to key on the numeric tail, not on the stem the tail is chopped off.

**The two retired thresholds carried the proportions the 64-bit dHash used**: 6 of 64 became 24 of
256, and 10 of 64 became 40 of 256. Against the reference judgement that pair missed **26 of the 74
near-duplicate pairs**, 35% of them, for zero wrong groupings. Scaling by proportion across a hash
change is what put them there, and the scaling was wrong by more than a factor of two.

Grouping is transitive through the pair rule: A groups with B, and B with C, so A, B, and C form
one group. Order the group by instant. A singleton is a group of one, and it needs no suggestion.

##### Why the hash is hand-rolled, and which libraries were rejected

Kelby asked on 2026-08-15 whether this reinvents a wheel. It does not. **A perceptual hash on a
thumbnail is the standard technique for near-duplicate grouping.** Every candidate library below
computes the same kind of number. The question is only what each one charges for it, and each
charges more than the answer is worth (**K40**).

| Library | Licence and size | Why it is rejected |
|---|---|---|
| OpenCV `img_hash` | About **8 to 9 MB per processor architecture** | The module sits in `opencv_contrib`, which the official Android package omits, so it needs a from-source build on **Windows and Android both**. **Rejected:** a new image-processing framework beside Qt, for a result the hand-rolled hash already reaches. |
| pHash | **GPLv3** | **Rejected on the licence alone.** It would force source disclosure on a private family application. Size and quality never entered the decision. |
| Meta **PDQ** | BSD or MIT, small, and it carries a quality score | Tuned for **crop and re-encode**, which is the content-matching problem, not for burst frames a fraction of a second apart. **Rejected as the wrong tuning, not as bad work.** Revisit it if the app ever matches a photograph against a re-encoded copy. |
| **imagededup** | Python, desktop only | **Rejected:** it cannot embed in a Qt Android application. |
| **Czkawka** | Rust, desktop only | **Rejected:** same reason. It is a desktop tool, not a library for a phone. |

`blockhash.c` is the one library that charges less than it gives: MIT, one C file, no dependency,
and a slightly stronger hash than the dHash it replaces.

#### 5. Video does not group

**Each video is its own item, always.** State the reason in the code comment as well as here:

1. **Image hashing does not apply.** A block hash describes one still frame. A clip has thousands, and
   two clips of one scene differ frame by frame. There is no cheap answer to "are these the same
   clip" that a thumbnail hash gives.
2. **A burst of video does not occur.** No camera writes ten clips in three seconds. The problem
   near-duplicate grouping solves does not exist for video.

So the grouping stage passes video through untouched, and section 6 never runs on a clip. This is
not a limitation to fix later. It is the correct answer.

#### 6. The suggested frame

For each group of two or more photos, score every frame and preselect the winner.

The score has **two stages**, and the eye stage runs first (**K41**).

**Stage 1 — eye state.** A blink is the failure a traveler notices first, and no sharpness measure
can see one. Run **OCEC** on each face:

1. **YuNet already returns eye positions.** The detector of **PR 6** runs on the frame anyway, so
   the eye coordinates cost nothing extra.
2. **Crop each face YuNet found.** One crop per face, not one per frame.
3. **Run OCEC on each crop.** The model is MIT licensed, **112 KB** in its smallest form, and it
   answers in **0.16 to 0.41 ms** per crop on a processor, at **F1 about 0.992**. It runs on the
   **ONNX Runtime Phase P shipped**, so it adds one file and no framework. **Wave 1 Phase P
   shipped the runtime and `ocec.onnx`.** PR 6 consumes YuNet/SFace. PR 9 consumes OCEC.
4. **Demote any frame that holds a closed eye.** Demoted frames sort below open-eyed frames.
5. **Let stage 2 break the remaining tie.**

**The model never removes a frame. It only reorders the suggestion.** A frame with every eye shut
stays in the group, stays visible, and stays one tap away. If OCEC finds no face, stage 1 is a
no-op and stage 2 decides alone.

**Stage 2 — sharpness.** **Score = variance of the Laplacian** on the thumbnail. That is a
sharpness proxy: a sharp frame has strong second derivatives, and a blurred frame has weak ones.
Break ties in this order:

1. Higher variance of the Laplacian.
2. Then larger byte size.
3. Then later instant.

What the two stages do and do not do:

- **Stage 2 rejects motion blur reliably.** That is the failure it was chosen for, and the common one.
- **Stage 1 catches a closed eye.** A sharp photograph of a blink no longer wins by default.
- **Neither stage can see a better framing two seconds later.** Neither one knows what the
  photograph is of.

##### The rejected eye and quality models

| Model | Licence and size | Why it is rejected |
|---|---|---|
| `open-closed-eye-0001` (OpenVINO model zoo) | Model licence **not stated** | Weaker than OCEC on the same task, and an unstated model licence is a licence the project cannot accept. **Rejected on both counts.** |
| **NIMA** MobileNet | **12.9 MB**, licence **not stated** | It scores the wrong thing. NIMA ranks pictures against each other in general; this problem ranks near-identical frames inside one burst. **Rejected as the wrong question**, before the size and the licence are even weighed. |
| **MUSIQ**, **TOPIQ**, **HyperIQA** | About **27 million parameters**, TensorFlow rather than ONNX | Far too large for a phone package, and a second runtime beside the ONNX Runtime that person search brings in. **Rejected.** |

##### What no method can do

**Read this before you judge the feature by its hit rate.** A purpose-built burst ranker, trained
directly on human preferences, picks the person's own top choice **64.1%** of the time, and holds
it in its top three **86.2%** of the time (arXiv **1803.07212**). So a model built for exactly this
task, with human labels behind it, still misses about **one time in three**.

The conclusion the design already follows: **no scoring method is reliably right, so the rule that
the app preselects but never hides a frame carries the real weight.** The suggestion buys a tap. It
does not buy the decision. **A later session must not read a poor suggestion rate as a reason to
hide frames.** A worse score is an argument for showing more, never for showing less.

**This method disagrees with a person about half the time, measured on 41 groups.** W1 ran the
shipped score over 41 near-duplicate groups drawn from 413 photographs of Kelby's own camera roll
on 2026-09-03. The top-scoring frame matched the reference pick **22 times out of 41 (53.7%)** and
differed **19 times out of 41 (46.3%)**. The one-in-three figure this section used to carry was an
engineering estimate anchored on the 64.1% purpose-built-ranker result; the measurement lands
worse than the estimate, which is what a sharpness proxy against a trained ranker should do.
Nothing in the design changes: the number is an argument for the preselect-but-never-hide rule, not
against it.

**The reference pick is not Kelby's own.** W1 asked for his; his standing 2026-08-15 ruling is that
nobody is asked for a photograph or a judgement beyond what is already on disk. The reference is a
vision-model pass over a blind contact sheet of each group — no filename, no Laplacian, no distance
printed, and the frames shuffled under a fixed seed. The first pass printed the Laplacian under
each tile, which anchored the judgement onto the very number it was meant to grade (it agreed 39
times in 41); that pass was discarded and the sheets re-rendered. A residual remains and is not
removable by one judge: the second pass was made by the same reader who had seen the first sheets.

**Stage 1 contributed nothing to that number, because it could not see. Fixed 2026-09-04
(D-19).** Section 7's scan handed the eye stage the **MediaStore thumbnail**, which this design
caps at 64 px on the long edge — a replica built for the block hash and the chip. The detector
letterboxes its input to **320x320**, so that thumbnail reached YuNet as a 5x upscale. YuNet found
a face on it in **33 of 413 frames (8.0%)**; on the full-resolution frame it found one in **248
(60.0%)**. Across the 41 groups the flag was set on any member of **2**, and the suggested frame
was identical whether stage 1 ran or not.

**Stage 1 now reads the frame.** `eyeStageImage()` decodes it to the detector's own letterbox
edge and no further, because everything past 320 px is detail the letterbox is about to throw
away; a `QImageReader::setScaledSize` decode at that edge is a fraction of a full one. The scan
pays for it **only inside a group of two or more**: `suggestFrames` on a single input returns that
input whatever the flag says, so a lone frame is charged nothing. On W1's own corpus that confines
the second decode to **80 of 413 frames**. Where enumerate left the bytes empty (**K38**) the
frame comes through `LibraryScanner::loadBytes`, the same seam approve opens. **Sharpness stays on
the thumbnail**: it is a comparison inside one group, every member of it measured at the same
scale, and W1's 41-group reading of the ranking was taken there — rescaling it is a change no
measurement covers.

**The eye stage was also inverted, and that is fixed.** `ocec.onnx` has one output tensor and it is
named `prob_open`. `OcecEyeBackend::isClosed` returned that value tested for greater than 0.5, so
it reported an **open** eye as closed: stage 1 demoted the frames where everyone's eyes were open
and promoted the blinks. W1 confirmed the polarity against the shipped `probe_face.jpg`, whose open
eyes score 0.82 and 0.98. The backend now returns the complement, and `tst_eye_state` pins the
tensor name in the vendored model against the comparison in the source, so a model swap that
changed the convention fails the gate rather than silently re-inverting the stage.

**So the score only preselects.** Three rules follow, and none of them is optional:

- Every other frame in the group stays **visible**.
- Every other frame is **one tap away**.
- **The app never hides a frame and never discards a frame.** A group the traveler ignores leaves
  every frame in the library, untouched.

A suggestion the traveler overrides costs one tap. A frame the app discarded costs the memory.
Those two are not comparable, so the design never trades the second for the first.

#### 7. Approval

An approval is the write. It does five things, in this order:

1. **Copy whole bytes.** **Never downscale. Never re-encode. Keep the EXIF intact.** This is the
   **K37** print rule, and the scan does not weaken it. The album page needs about 3000 pixels on
   the long edge.
2. **Refuse a `sha256` already in the index.** Report the existing row; do not write a second one.
   The scan will meet the same file again after a `getVersion()` reset, so this refusal is a
   normal path, not an error path.
3. **Correlate** the day and the occasion, per section 8.
4. **Commit the index row** with `source = "imported"` and `screen_state = "unscreened"`.
5. **Advance the watermark only after the index write commits.** Never before. A crash between the
   two must re-offer the item, not lose it. An item offered twice costs one tap. An item lost is
   lost.

Approval is per item and per day. Brief 18 owns the controls that batch it.

#### 8. The correlation rule

Three steps, in order. **No step may be skipped, and no step may borrow from a later one.**

##### Step A — resolve one UTC instant

Take the first source that answers. Stop there.

| Order | Source | Confidence | Why |
|---|---|---|---|
| A1 | EXIF `DateTimeOriginal` **with** `OffsetTimeOriginal` | **High** | The offset is recorded, so the instant is exact. |
| A2 | EXIF `GPSDateStamp` **with** `GPSTimeStamp` | **High** | Both are UTC by definition. No offset is needed. |
| A3 | `MediaStore` `DATE_TAKEN` | **Low, and re-derivable** | It is milliseconds since the epoch, in UTC, and it is zone-independent. Android populates it **only** from `OffsetTimeOriginal`; failing that from GPS time; failing that from the file modification time, rounded to 15 minutes and refused past 24 hours; failing that it is **null**. Verified in `ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java`. |
| A4 | File mtime | **Low** | It records a filesystem event, not a photograph. |

**Rung A3 is not an independent source, and rev 9 demotes it.** Rungs A1 and A2 already take the
EXIF offset and the GPS stamp. So when A3 answers, the EXIF offset was absent, and Android derived
the offset from the file modification time. **Write `offset_source = mtime_derived` on that row.
Never write `date_taken`.** The value is re-derivable: a re-scan after a file touch can change it,
because the modification time moved. Treat A3 as one rung above a bare mtime, never as a
medium-confidence answer beside A1 and A2.

**The consequence, stated plainly.** The exact path exists only for a photograph whose camera
writes the offset tag or writes GPS time. Every other photograph resolves as an estimate.
**Both traveler phone families write the offset tag.** Research proved that on 2026-08-15, and the
next section records the evidence. So the exact path is the normal path, and the estimate path is
the exception. The estimate rungs stay for the photograph that arrives with neither tag.

**The device's current time zone is never consulted at any step.** Not as a default, not as a
fallback, and not to "fix" a naive timestamp.

This is not caution for its own sake. **TDD 01 gap C13** records how a clock assumption failed
here before: the substitution of a current zone for a recorded one is exactly that failure. The
traveler's phone may sit on ship time, on port time, or on home time, and it may have changed zone
after the photograph. **The true offset is gone with the moment.** A guess written into `wall_at`
is indistinguishable from a fact, and no later pass can tell them apart.

Write the winner into `clock_confidence` and `offset_source` so a later reader knows which rung
answered. Rungs A1 and A2 give `exif`; A3 gives `mtime_derived`; A4 gives `mtime`. **K22** reserved
`exif` for exactly this path, and this is that later import path.

##### Vendor evidence for the offset tag

Rung A1 needs `OffsetTimeOriginal`, and only the phone decides whether that tag exists. Kelby and
Jill carry Pixel phones. Clint and Dawnell carry Samsung phones. Research on 2026-08-15 read real
files and proved both families. **Both families reach rung A1, and therefore rung R0 of K39.**

| Phone family | Standing | Evidence |
|---|---|---|
| **Pixel** | **Proven** | Three photographs straight off Kelby's own **Pixel 10 Pro XL** carry `DateTimeOriginal`, `OffsetTime`, `OffsetTimeOriginal`, `OffsetTimeDigitized`, `SubSecTimeOriginal`, `GPSDateStamp`, and `GPSTimeStamp`. Six further files corroborate across the **Pixel 8 Pro**, **9 Pro**, **9 Pro XL**, and **10 Pro**. The tags also survive a round trip through OneDrive. |
| **Samsung** | **Proven** | An agent read **61** files from Wikimedia Commons, which stores an upload byte for byte. **Sixteen of sixteen** files with an intact Samsung SEF trailer carry the tag. **Zero omit it.** Models covered: **S22, S22 Ultra, S23, S23 Ultra, S23 FE, S24, S24 FE, S25, S25 Ultra, A54, and Z Flip6.** Samsung writes `OffsetTime` beside it. |

**One Pixel file cross-checks end to end.** Its local stamp reads `2026:03:04 20:36:12` at `-08:00`,
which resolves to `2026-03-05 04:36:12` UTC. The GPS stamp on the same file reads `2026:03:05` at
`04:36:00` UTC. Two independent sources agree within **twelve seconds**.

**How the research judged authenticity.** Record this, because it is what makes the result
trustworthy. The agent checked each file for three marks: a Samsung firmware build string, the SEF
trailer, and Google's HDR maker note. A file that a tool re-saved loses the trailer and the tag
together, so a re-saved file says nothing about the camera. **One controlled pair settles the
question.** The same phone on firmware `S711WVLS7EZB6` produced two files: a re-saved one with no
tag and no trailer, and an original with both. **So an absent tag in a processed file proves
nothing about the phone.** Only a file with an intact trailer is evidence.

**The location caveat is dead.** Rev 8 recorded that several Android phones skip the offset tags
when location is off, and the evidence withdraws that line. **Seven** files shot with no GPS at all
kept intact trailers and still carried the offset. One **S24** file wrote a zeroed GPS block and
still carried `-03:00`. **Switching location off does not suppress the tag.**

**One narrow exception.** Three **S24 FE** files on the US firmware `S721U1UES4BYE2` omit both
offset tags with the trailers intact. Four other S24 FE builds write them. Those files still carry
GPS timestamps, so rung A2 recovers the instant and the day still binds.

**A third path, recorded but not built.** Samsung stores `Image_UTC_Data` inside its SEF trailer as
epoch milliseconds. One file verifies it: `1751220195281` is 2025-06-29 18:03:15 UTC, which matches
local 14:03:15 at `-04:00`. **The ruling: TripPlanner does not parse it.** Parsing a proprietary
trailer earns its place only if a traveler's phone turns out to be the one firmware that omits the
offset tags. GPS already covers that case. Record the path as a known fallback, and build nothing.

**The fallback, when the offset tag is absent.** Local time minus the GPS UTC stamp yields the
offset, and every file above carries the GPS fields that method needs. That is rung A2 doing rung
A1's work. One caveat bounds it: **the GPS fields appear only when the photograph got a location
fix.** An interior cabin and a mid-ocean sea day both produce photographs with no fix.

##### What stays unknown, and why no test is needed

**Read this before you conclude that somebody forgot to run a check.** Nobody forgot. Kelby closed
the check on 2026-08-15, and the design carries the uncertainty instead.

**Clint's and Dawnell's exact handsets and firmware builds stay unknown, and the design does not
need them.** The uncertainty is real, and it is bounded. The ladder already answers every case it
can produce, so a test would confirm what the design handles either way.

Three cases exhaust the possibilities, and the ladder covers all three:

1. **The phone writes the offset tag.** This is the proven case for both families. The photograph
   takes rung A1, and rung **R0** of **K39**. The instant is exact.
2. **The phone omits both offset tags.** One narrow US firmware on the **S24 FE** does that. A
   photograph from such a phone still carries `GPSDateStamp` and `GPSTimeStamp`, so **the GPS rung
   resolves it exactly.** That is rung A2, and it still reaches **R0**.
3. **The photograph carries neither the offset tags nor the GPS fields.** It falls to the estimate
   rungs, **R1 through R6**, which exist for that case. An interior cabin and a mid-ocean sea day
   both produce such photographs, whatever handset took them.

**So an unknown handset costs nothing that the ladder does not already handle.** Case 3 arrives
from a proven Pixel as readily as from an untested Samsung, because a missing location fix is a
property of the moment, not of the phone. A handset test could only name which of case 1 and case 2
a traveler sits in. Both cases resolve exactly, so the name changes nothing. **The test could never
remove case 3**, because no handset controls whether a photograph gets a location fix.

**The design guarantee, stated once:** the GPS rung and the estimate rungs stay in the design
whatever the four handsets turn out to be. They are the reason the test could close. **Do not
remove either one, and do not reopen the test.**

##### Step B — resolve the trip day

**Day D covers the half-open UTC interval:**

```
[ D 00:00 − offset(D) ,  (D+1) 00:00 − offset(D+1) )
```

Both ends carry their **own** offset. That is the whole point.

**On an eastbound sea day that interval is 23 hours, not 24.** The ship advances the clock
overnight, so the day loses an hour. The reference sailing does that about six times between New
York and Barcelona.

Two prohibitions follow:

- **Never add 24 hours** to the start to get the end.
- **Never use a fixed offset** for both ends.

**If either offset is missing, fail closed.** Assign no day. Place the item in a **"Needs a day"**
bucket with a one-tap chooser, and let the traveler answer. **Never fall back to zero, to UTC, or
to the device zone.** A wrong day is silent and permanent; an unassigned day is visible and takes
one tap.

**K39** narrows that chooser. The bucket is correct, and a bare list of sixteen days is not
helpful, so **PR 10** ranks the realistic days from the clock ledger and shows the top three. The
plain day list stays as the fail-closed path. See "The day shortlist" below.

The offsets come from the **K9** order, read for day `D` and for day `D+1` independently. A day
row with no numeric `extra.ship_time_offset_min` is a missing offset for this purpose. **K9** step
(3) supplies `0` for a live capture stamp; it does **not** supply an offset here, because here a
wrong day is the failure and `0` would hide it.

##### Step C — resolve the occasion

Convert the instant to ship time:

```
t_ship = t_utc + offset(D)
```

Then compare `t_ship` with the day's occasion windows.

| Case | Result |
|---|---|
| Inside exactly one occasion window | **Suggest that occasion.** |
| Between two windows | **Suggest neither.** Offer both as chips. GPS breaks the tie when a fix is present. |
| Outside every window | **Keep the day. Leave the occasion null.** |

**The app never writes an unconfirmed occasion.** A suggestion is a chip the traveler taps. An
occasion the app assigned on its own is a claim the traveler never made, and **K28** already ruled
that a wrong occasion is worse than an empty one.

This is the one place location is used, per section 3. A fix inside one occasion's place and
outside the other's breaks the tie. No fix means no tie-break, and both chips stay.

##### Step D — outside the widened window

**Never shown, never imported.** No bucket, no chooser, no "other" group. An item outside the
window is not a trip memory, and the tray does not ask the traveler about it. Section 3 defines
the window.

#### 9. Video timestamps — the second ladder

**EXIF does not apply to an MP4.** Steps A1 and A2 have no meaning for a clip, so video needs its
own ordered ladder in the same shape. Steps B, C, and D are unchanged; only Step A is replaced.

**This ladder applies to an imported clip only.** An `app_capture` clip is stamped at capture by
`CaptureClock` (**K22**), and it never reads its own container back.

| Order | Source | Confidence | Note |
|---|---|---|---|
| V1 | `moov/udta/meta/keys` + `ilst` key `com.apple.quicktime.creationdate` | **High** | ISO 8601 **with an explicit offset**. Verified: Apple devices write local time plus the zone in this non-standard key, and readers such as Google Photos use it for that reason. It is not always present. |
| V2 | Any `udta` / `ilst` date string that carries an explicit offset or a trailing `Z` | **High** | Same argument as V1. The offset is recorded, so the instant is exact. |
| V3 | `moov/mvhd` `creation_time` | **Medium** | Seconds since 1904-01-01 00:00:00 **UTC**, per ISO/IEC 14496-12. Verified as UTC by specification, and verified that it carries **no** offset. It is **not** high confidence; see the cross-check below. |
| V4 | `MediaStore.Video.Media.DATE_TAKEN` | **Medium** | Derived from `MediaMetadataRetriever` `METADATA_KEY_DATE`. **Unverified** — see below. |
| V5 | File mtime | **Low** | A filesystem event, not a recording. |

**The device's current time zone is never consulted at any step**, exactly as in Step A.

**Why V3 is medium and not high.** The specification says UTC, but writers disagree in practice. A
device that writes device-local seconds into a field the specification calls UTC produces an
instant that is wrong by the zone offset, and nothing in the file says so. Some Android devices do
follow the specification; a survey found Samsung and Nexus devices writing UTC correctly, and
recording no zone. So the field is right often enough to use and wrong often enough to distrust.

**The V3 cross-check, required.** When V3 answers, compare it with V4:

- The two agree within 60 seconds → keep **medium** confidence and use V3.
- The two differ by a **whole number of minutes that matches a plausible zone offset** → that is
  the local-time-in-a-UTC-field defect. **Drop to low confidence.** If the two candidate instants
  fall on different trip days under Step B, **fail closed** and send the item to the "Needs a day"
  bucket. A day the traveler picks beats a day the app guessed.
- The two differ some other way → keep V3, at low confidence.

**What is verified and what is not.** A session verified V1, V2, and V3 against current
documentation and reader behaviour on 2026-08-15, and the results above carry that verification.
**V4 is not verified.** The exact string format of `METADATA_KEY_DATE`, and whether Android
guarantees it as UTC, were not confirmed from primary documentation.

> **The phone test is CLOSED, dated 2026-08-15.** Kelby ruled that no traveler records a file for
> this brief: *"You don't need any more pictures from me. And I'm not having Clint and Dawnell take
> pictures. use your research."* **Nobody records a clip, and nobody checks a handset.**
>
> **Two questions therefore stay open on V4 permanently.** (a) What exact string does
> `METADATA_KEY_DATE` return? (b) Does `DATE_TAKEN` for a video equal the UTC instant, or the
> device-local instant?
>
> **The design answers them by guarantee instead of by measurement. V4 scores `low` for good, and
> the rung never rises.** A low rung cannot bind a day on its own, so an unverified V4 costs one
> thing only: a clip that reaches V4 lands in the "Needs a day" bucket, where the traveler answers
> in one tap. V1, V2, and V3 are verified against documentation and reader behaviour, and they
> answer for the clips that carry an offset-bearing key. The V3 cross-check still reads V4, and it
> only ever **lowers** confidence, so an untrusted V4 makes that check stricter, never looser.
> **Fail closed rather than guess.** A later session must not raise V4 without a measurement, and
> a measurement must not come from a traveler's phone.

#### 10. Windows: identity, not time

Windows has **no media library and no permission to ask for**. The gate in section 1 is an Android
gate. On Windows the flow is:

1. **The traveler names folders once.** A native folder picker, and the choice persists in
   `scan_state.json`.
2. **The scan walks them recursively** on every app open.
3. **The watermark is identity, not time.** Store a per-folder map of **relative path → { size,
   mtime, `sha256` }**. **An item is new when the tuple is unseen.**

**Why identity beats an mtime cursor here.** A file copied in from a camera card, from a phone, or
from a backup carries its original mtime. An mtime cursor sits past that instant and never sees
the file. The traveler copied it in deliberately, so missing it is the worst possible outcome. A
tuple of path, size, and hash catches a backdated file, a copied-in file, and a file restored from
a backup. It also catches an edit in place, because the hash changes.

Compute the `sha256` lazily: compare relative path, size, and mtime first, and hash only when
those three match a known entry inexactly or not at all. That keeps a rescan of a large folder
cheap while it keeps the identity guarantee.

**Everything after enumeration is shared code.** Relevance, grouping, the suggested frame,
approval, and the correlation rule are one implementation on both platforms. Only the enumerator
differs, and it sits behind one seam, `LibraryScanner`, with two implementations and one fake.
This mirrors the **PR 8** `PhotoPicker` seam and it is the same argument: the platform difference
is where the items come from, never what happens to them.

#### 11. Screening runs after the index row

`screen_state` starts at **`unscreened`**, and the promotion gate refuses until it is screened.
**`unscreened` means "not classified". It never means "clean"**, exactly as **K10** ruled for
`screened`.

**Screening runs after the index row exists, and before any promotion or share is admitted. It
does NOT run before or during import.** State the reason plainly:

**The tray shows the traveler items that are already on their own phone. Screening there protects
nobody.** A screen at import would examine a photograph the traveler took, on the device the
traveler holds, and hide it from the person who already has it. That is friction with no benefit.
The risk **K10** named is a share path over unscreened media — media reaching a person who did not
take it. That risk begins at promotion, so the control belongs at promotion.

So the order is fixed: **import → index row → `screen_state = "unscreened"` → (later brief) screen
→ promotion gate allows a promotion or a share.** **K10** still blocks: no promotion path and no
share path ships until Screening has an owner. PR 9 does not take that work, and it does not
weaken that block.

#### 12. Face index

**An imported item joins the open scope's face index once the bytes are on disk and the row is
committed.** Not before. The order matters for the same reason as section 7: a face row that
points at bytes that failed to land is a dangling row.

The scan changes nothing else about faces. **K35** and **K36** stand as written: one global
signature, per-scope matches, no self-refinement. An imported photograph is the same pixels as a
captured one, and **Brief 18 K28** already rules that the face index branches on no source class.

**Video uses the sample cadence this brief already defines** in **K10**: every 1 s up to 60 s,
every 2 s after, plus the first frame, the last frame, and each scene change. That cadence was
written for the screening owner, and the face index reuses it unchanged. Do not invent a second
cadence.

Face work stays idle-only, per **PR 6**. An approval never waits on a detector.

#### 13. Default scope, ruled by Kelby

**An imported item lands in the traveler's own scope. It is private until they deliberately share
it.** That is **K6** and **K37** applied to the scan, with no exception.

Kelby ruled the friction on 2026-08-15. A private default is right, and it costs something: a
traveler who wants the trip to see a day must act. So **buy the friction back at the day level, not
at the item level**:

**One "Share this day with the trip" control sits on the day header.** Promoting a whole day is
one deliberate tap. The control is deliberate, it names what it shares, and it shares a day, never
a library.

Brief 18 paints that control (**Brief 18 K29**). This brief states the rule the control obeys:

- The default write is the traveler's own scope, always.
- No control on the tray offers a second scope per item.
- The day control is the one promotion affordance, and **K10** still gates it: it does not ship
  until Screening has an owner.

A per-item share control was rejected. It turns one decision into forty, and a person who must
make forty decisions makes them badly.

#### 14. Storage arithmetic, with video

Section 14.6 of `D:\projects\tripplanner\docs\product-spec.md` priced photos alone: about **900 MB
per traveler** and about **3.6 GB for four**. That figure predates video. Recompute it with this
brief's own quality settings.

**Inputs, all from this brief.** Encode targets are the table above: video Smooth is 1080p 60 at
about **16 Mbps**, video Standard is 1080p 30 at about **9 Mbps**, and voice is AAC LC 64 kbps.
The clip cap is 180 s (**K5**). The trip is 16 nights.

**Rates.** 16 Mbps ÷ 8 = **2.0 MB/s**. 9 Mbps ÷ 8 = **1.125 MB/s**. 64 kbps ÷ 8 = **8 kB/s**.

**Volumes, confirmed by Kelby on 2026-08-15.** 200 approved photos (product-spec §10.1). 3 kept
clips per day over 16 days = **48 clips**, average **30 s**. 2 voice notes per day = **32
notes**, average **45 s**. These were a planning guess; Kelby has now confirmed them as
realistic upper bounds, so they rest on the owner's own answer, not on judgment alone.

| Line | Arithmetic | Smooth (default) | Standard |
|---|---|---|---|
| Photos | 200 × 4.5 MB | 900 MB | 900 MB |
| Video | 48 × 30 s × 2.0 MB/s | 2880 MB | — |
| Video | 48 × 30 s × 1.125 MB/s | — | 1620 MB |
| Posters | 48 × 0.3 MB | 14 MB | 14 MB |
| Voice | 32 × 45 s × 8 kB/s | 12 MB | 12 MB |
| Ledger + face index | flat | 5 MB | 5 MB |
| **Per traveler** | sum | **3811 MB ≈ 3.8 GB** | **2551 MB ≈ 2.6 GB** |
| **Four travelers** | × 4 | **15.2 GB** | **10.2 GB** |

**Video is the whole change.** It is about 76% of a traveler's total at the Smooth default, and it
turns 900 MB into 3.8 GB. The old 3.6 GB four-traveler figure was the photo total; the new
four-traveler figure at the default setting is **15.2 GB**, about **4.2 times** larger.

**Three sensitivities, each worth stating.**

1. **The scan raises the approved photo count.** A traveler who sees every frame approves more
   than a traveler who opens a picker. At 250 photos instead of 200, photos add 225 MB, and a
   traveler reaches **4.0 GB**.
2. **Imported video is not bound by this brief's encode targets.** Section 7 copies whole bytes, so
   a clip the phone's own camera app wrote arrives at the phone's bitrate. A 4K 30 clip runs about
   48 Mbps, which is **6.0 MB/s**. Twenty such clips of 30 s add 3600 MB, and a traveler reaches
   **7.4 GB**, so four reach **29.6 GB**. This is the largest single number in the estimate, and
   the app does not control it.
3. **Standard instead of Smooth saves about 1.3 GB per traveler.** That is a real lever, and
   **K5** keeps it on `CameraView` where the traveler can reach it.

**What the arithmetic changes.**

- **Google Drive, the real picture, settled for every traveler (2026-08-15).** product-spec
  §14.6 priced a **5 GB** free account. That is not the common case. Kelby's own account carries
  a 5 TB plan, confirmed. Against 5 TB, the four-traveler total of **15.2 GB** is about 0.3%, so
  capacity is a non-issue for Kelby's scope. Jill is believed to hold a 5 TB plan too, though
  that is not yet confirmed; if so, her scope is likely settled as well. Clint and Dawnell each
  hold 400 GB, confirmed by Kelby on 2026-08-15. Against 400 GB, one traveler's 3.8 GB at the
  Smooth default is under 1%, so capacity is a non-issue for their scopes too. The 5 GB free-tier
  case in §14.6 no longer describes anybody in this party; it stands as a rule for a future
  traveler who joins on the free tier, and photos plus video at the default would not leave room
  on that tier, at 3.8 GB of 5 GB, with mail and a phone backup competing for the rest. Keep the
  quota report ready to report that shortfall for a scope on the free tier, even though no
  current scope is in it. Kelby's 2026-08-15 ruling still governs the outcome for any traveler
  with no room, present or future: they keep their media on the device and on SERVER-2019. The
  app still never requires a paid Google plan, the space report still only informs, and the
  purge guard of section 10.6 rule 7 still withholds a purge suggestion from a scope with no
  offsite backup. None of those rules depended on this party being short of room, and none of
  them lapses now that it is not.
- **SERVER-2019.** 15.2 GB against a 78 TB pool is nothing. Video does not change the server story.
- **The device.** **K24** already guards free space per write. 3.8 GB is comfortable on a modern
  phone, and it is not comfortable on a 128 GB phone that already holds a full Google Photos
  cache. The 80% warning in **K24** is the control, and this arithmetic is why it exists.

These figures rest on two kinds of input. The encode settings are this brief's own design,
stated above. The volumes are Kelby's confirmed upper bounds, dated 2026-08-15. Every input
above is named, so a reader who measures a different figure can find which one moved.

#### 15. One open item, and four closed

**Record the open items as work, not as caveats.** Each one has an owner, an action, and a done
condition. None of them blocks PR 9 from merging, and the remaining one lands before the sailing on
2026-09-26. **W1, W2, W3 and W4 are all closed.** Each row states its result and the reason.

| # | Work | Done when |
|---|---|---|
| **W1** | **CLOSED on 2026-09-03.** Measured on **413 photographs** from Kelby's own camera roll on OneDrive, no new photograph asked of anyone. **Section 6: measured on 41 groups** — the score's frame differs from the reference pick **19 times in 41, 46.3%**, worse than the one-in-three estimate it replaces. **Section 4: both thresholds measured on 84 pairs** — the scaled 24/40 pair missed 26 of 74 near-duplicate pairs, one limit of **64** replaces them, and the filename-prefix relaxation is struck as measured inert. Two shipped defects fell out: the eye stage read `prob_open` as "closed", and it ran on a 64 px thumbnail where YuNet finds a face 8% of the time against 60% at full size (**D-19, fixed 2026-09-04**). | **Closed.** Section 4 and section 6 carry the numbers and the method; `client/capture/DuplicateGrouper.cpp`, `client/capture/OcecEyeBackend.cpp` and — for D-19 —
`client/capture/EyeState.cpp` plus `client/capture/LibraryScanner.cpp` carry the fixes. The reference pick is a blind vision-model pass, not Kelby's hand — section 6 says so, because W1 asked for his and the 2026-08-15 ruling forbids asking. |
| **W2** | **CLOSED on 2026-08-15. Nobody takes a photograph.** Kelby ruled it: *"No, I already told you to just look at one of my photos that's already on my one drive. You don't need any more pictures from me. And I'm not having Clint and Dawnell take pictures. use your research."* **The research already answers the vendor question.** Three of Kelby's own files off a **Pixel 10 Pro XL** carry all seven timing tags, and a GPS cross-check on one file agrees within **twelve seconds**. An agent read **61** Samsung files, and **sixteen of sixteen** with an intact SEF trailer carry the tag, across **eleven** models from the S22 to the S25. See "Vendor evidence for the offset tag" in section 8. | **Closed. No later list carries it, and no item replaces it.** The uncertainty did not vanish; it moved from a test to a design guarantee. Section 8 states that guarantee under "What stays unknown, and why no test is needed". |
| **W3** | **CLOSED on 2026-09-06, by decision rather than by measurement.** The question was whether a Google Photos purge can move generation numbers without moving `MediaStore.getVersion()`. It can return one of two answers, and both end at the same guard: if the hole exists section 2 needs a second guard, and if it does not the second guard costs one integer in `scan_state.json` and one comparison per pass. **Section 2 now states two guards, either alone sufficient** -- a changed `getVersion()`, or a **non-monotonic `GENERATION_ADDED`**, detected as a live maximum below the `generation_seen` high-water mark an earlier pass recorded. | **Closed.** Section 2 carries the rule and the reasoning; `client/capture/LibraryScanner.cpp` (`generationCursorVoid`) and `client/capture/ScanState.cpp` (`generation_seen`) carry it in code, with seven tests in `client/tests/tst_library_scan.cpp`. A void cursor also re-bases `generation_added`, without which the repair lasts exactly one open. A later real purge **confirms** the guard; it no longer unblocks anything. |

**Why W2 could close, in one paragraph.** Rev 9 demoted rung A3, so the exact timestamp path
depends on one condition: the camera writes `OffsetTimeOriginal`, or it writes GPS time. Rev 10
proved that both traveler phone families meet that condition, from real files rather than from a
vendor claim. A handset test would restate a question the research already answered. **The ladder
handles the handsets nobody tested**, and section 8 gives that argument in full. Nothing in the
ladder changed to permit this closure.

**No work item remains. W5 closed on 2026-09-06 by striking its rung**, which is the answer the row
itself predicted: Qt Positioning hands back the platform's system-clock copy and no raw GNSS clock,
so `trusted_source = gnss` leaves the app and **rung A2 is the only GPS route**. W1 closed on
2026-09-03; it tuned a suggestion and found two shipped defects on the way. W3 closed on 2026-09-06
by taking the guard rather than waiting for a purge.

**W4 closed on 2026-09-06, and it closed by mechanism rather than by a lab step.** The documented
half settled on 2026-09-03 — `QueryInterruptTime` includes sleep, which is what K39 needs — and three
sentences that had the question backwards were corrected. The measured half returned a null on a
machine with 96.25 h of uptime and no sleep in it, and no reading was ever going to arrive from a
person with a laptop. **So the app takes the reading.** `SleepProbe` samples both interrupt-time
counters at startup and on every resume, records their difference — which *is* the sleep accumulated
since boot — through the device store, and `clockJumpRungsAvailable()` answers from that recording.
Section 9, "W4, as closed", carries the design; "W4, as measured" keeps the 2026-09-03 numbers.
**The shipped behaviour on a machine that has not slept is unchanged**: no reading, or one below the
60 s floor, and R1, R2 and R5 stay off.

**The V4 phone test of section 9 is closed by the same ruling**, on 2026-08-15. V4 stays **low**
confidence permanently. Section 9 records the closure and the reason.

**W1 also measures the two grouping thresholds** of section 4, because the swap to `blockhash.c`
scaled them by proportion rather than by measurement.

### The day shortlist (**K39**, **PR 10**)

Kelby ruled this on 2026-08-15. His words: *"The needs a day is fine, but it should suggest the
realistic alternatives. We should be able to track the last time the phone knew for sure what time
it was, and how long after that a given photo was taken, and give an estimate that at least
narrows it down to a day or two."*

**K38** Step B fails closed to a "Needs a day" bucket with a plain day list. That is correct and it
is not helpful. Sixteen days is a long list. This section narrows it, and it narrows it with
evidence the app already holds. **It never replaces the traveler's tap.**

#### 1. The mechanism — anchors on the existing `clocks[]`

**Extend the `clocks[]` array of K7. Add no new store.** A clock anchor is a row in that array,
beside the observation rows capture already writes. One array, one ledger, one Phase 5 step 5.4
import.

An anchor row carries eight fields:

| Field | Meaning |
|---|---|
| `boot_id` | Identifies one boot session. It changes on every reboot. |
| `mono_ms` | Monotonic milliseconds since boot. **It must count time while the device sleeps.** |
| `wall_ms` | The device wall clock, in milliseconds since the Unix epoch. |
| `trusted_ms` | The last instant the device knew for certain, or 0. |
| `trusted_source` | `gnss` \| `network_time` \| `user_confirmed` \| `none`. **This app writes `none` and nothing else** (W5, 2026-09-06); the rest is read-side vocabulary. |
| `uncertainty_ms` | The bound on `trusted_ms`. Larger means less trust. |
| `tz_offset_min` | The device zone offset at the moment of the anchor. |
| `ship_offset_min` | The **K9** ship offset for the visible day, or absent. |

**Write an anchor on every app open, on every capture, and on every position fix.** All three are
free: each already happens for another reason. **Never turn on a radio for an anchor.** A position
fix contributes an anchor only when a fix arrived anyway (**K23**). The clock ledger must never
become a reason to drain a battery mid-ocean.

##### `mono_ms` must survive sleep

Read `mono_ms` through `IPlatformServices` (**K21**):

- **Android:** `SystemClock.elapsedRealtimeNanos()`.
- **Windows:** `QueryInterruptTime()`.

**`QElapsedTimer`, `uptimeMillis()`, and `GetTickCount64` are forbidden here.** State the reason in
the code comment as well as here: **each of them stops during sleep.** A phone that sleeps eight
hours overnight reports eight hours less monotonic time than wall time. Section 2 reads exactly
that difference as a clock jump. So a forbidden call would **manufacture a phantom eight-hour jump
out of an ordinary night**, on every night of the crossing, and the shortlist would widen to
nonsense on the days it matters most. A grep test fails all three names under
`D:\projects\tripplanner\client\capture\`.

#### 2. The arithmetic

Define:

```
boot_wall = wall_ms - mono_ms
```

**Within one boot session that value stays constant while nobody changes the clock.** Both terms
advance at the same rate, so the difference does not move. **Any change in `boot_wall` IS the
jump, exactly.** It is not an estimate of the jump and it is not a symptom of the jump. It is the
jump, to the millisecond.

##### A worked example from the Escape

An eastbound sea day. The ship advances the clock one hour overnight, between 2026-10-02 and
2026-10-03. The phone stays on through the night, so both anchors share one `boot_id`.

| Anchor | Event | `mono_ms` | `wall_ms` | `boot_wall = wall_ms − mono_ms` |
|---|---|---|---|---|
| A | App open, evening of 10-02 | 51 240 000 | 1 791 668 400 000 | **1 791 617 160 000** |
| B | App open, morning of 10-03 | 96 840 000 | 1 791 717 600 000 | **1 791 620 760 000** |

Read the two differences:

- Monotonic elapsed: 96 840 000 − 51 240 000 = 45 600 000 ms = **12 h 40 m**. The phone lived
  through 12 h 40 m.
- Wall elapsed: 1 791 717 600 000 − 1 791 668 400 000 = 49 200 000 ms = **13 h 40 m**. The clock
  claims 13 h 40 m.
- `boot_wall` change: 1 791 620 760 000 − 1 791 617 160 000 = 3 600 000 ms = **exactly +1 hour**.

The clock gained an hour that the device did not live. That is the ship's overnight advance,
measured rather than assumed.

##### What the example proves, and what it cannot

**It proves the total signed jump between two samples in one boot session.** Exactly +1 hour here,
with no tolerance and no guess.

**It cannot prove three things, and the design never pretends otherwise:**

1. **When inside the interval the jump happened.** The clock moved somewhere between the two
   anchors. Nothing in the ledger says when.
2. **Whether it was one jump or four.** A single +1 h and a sequence of +2 h then −1 h are
   indistinguishable from the endpoints alone.
3. **Anything across a reboot.** `mono_ms` restarts at zero and `boot_id` changes, so `boot_wall`
   from one session says nothing about another. A bracket that spans a reboot has no arithmetic at
   all.

Those three limits are why the output is a shortlist and not an answer.

#### 3. The resolution ladder

**This ladder replaces the flat ordering of rev 7.** Kelby challenged that ordering on 2026-08-15.
He argued that the app should compute the elapsed real time from a known-good moment, and then
read the itinerary to decide the zone. Verification against the Android source upheld him, so the
rungs below carry his shape.

**The app takes the first rung that answers, and it stops there.** **Every rung below R0 emits an
estimate marker on the row.** An estimate marker is a value the traveler and every later reader can
see. A rung never borrows from a rung below it.

**Both traveler phone families reach R0.** Research on 2026-08-15 proved that Pixel and Samsung
cameras write `OffsetTimeOriginal`; the evidence sits in "Vendor evidence for the offset tag" under
**K38** section 8. **So the exact rung is the expectation, and rungs R1 through R6 are the
exception.** They stay in the design for three reasons. A photograph may still arrive with no
offset and no GPS. One Samsung firmware omits the offset tags. Clint's and Dawnell's exact models
and firmware builds are still unknown, and **no test will resolve them**: Kelby closed that check
on 2026-08-15, and **K38** section 8 carries the risk as a design guarantee instead.

| Rung | What answers | Result |
|---|---|---|
| **R0** | **A self-dating file.** EXIF `DateTimeOriginal` with `OffsetTimeOriginal`; or `GPSDateStamp` with `GPSTimeStamp`; or a container key that carries an explicit offset. | **Exact.** The ledger is never consulted, because the file carries its own offset. |
| **R1** | **An epoch timestamp inside a trusted no-jump bracket.** Two anchors with equal `boot_wall`, and at least one of them with a trusted source. **No producer writes a trusted source today** — W5 struck the only candidate on 2026-09-06 — so a bracket that would reach R1 reaches R2 instead, and this rung waits on a future source. See section 9. | **Exact to the recorded `uncertainty_ms`.** |
| **R2** | **An epoch timestamp inside an untrusted no-jump bracket.** The clock did not move; nothing proves it was right. | **An estimate.** |
| **R3** | **The invariant-day test.** Map the reading under every candidate offset. | When every candidate lands on one trip day, **publish the day as a fact and leave the ship-clock hour blank**. |
| **R4** | **The anchor-recorded zone.** The zones the bracketing anchors recorded. | Agreeing zones give one candidate. Differing zones give two. |
| **R5** | **The jump bracket.** A change in `boot_wall` lies inside the bracket. | Two candidates, plus the itinerary corroboration below. **An estimate.** |
| **R6** | **Nothing answers.** | **Fail closed.** `Cannot tell`, the plain day list, no chips. |

**R3 never interpolates the hour.** A midday photograph collapses this way, because six hours of
candidate offset still land it on one day. A photograph near midnight does not collapse, and the
app then falls to R4. **Publish the day and blank the hour.** The day is what the traveler needs,
and the hour is what the ledger cannot supply.

##### The bracket procedure, for rungs R1, R2, and R5

**A jump is a step, so never interpolate across one.** There is no "half the jump had happened by
then". The instant is on one side of the step or the other, and the ledger does not say which.
Interpolation would invent a third instant that never existed.

1. **Bracket the photo** between the two nearest anchors by wall time.
2. **Take the skew at each end.** Skew is that anchor's `boot_wall`.
   - **Equal skews → one candidate.** No jump lies inside the bracket, so the instant is settled.
     A trusted source at either end gives **R1**; no trusted source gives **R2**.
   - **A jump inside → two candidates**, one per skew. That is **R5**.
3. **Take the zone offsets at each end** (`tz_offset_min`) and the **ship offsets of the days in
   the bracket** (`ship_offset_min`, per **K9**).
4. **For each pair, compute the instant and map it through the day rule** of **K38** Step B. Step B
   is unchanged: half-open interval, each end with its own offset.
5. **Collapse duplicates.** Two pairs that land on one day are one candidate.
6. **Order by weight** and **keep the top three.**

Weight order, applied in sequence:

1. The larger share of the bracket's monotonic span that produces this day.
2. The lower `uncertainty_ms` on the anchor that produced it.
3. `trusted_source` ranked `gnss` > `network_time` > `user_confirmed` > `none`. Read-side only since
   W5 (2026-09-06): this app writes `none`, so today the step is a no-op that a row from an older
   build, or a later trusted source, can still make matter.
4. The earlier day, so a tie resolves the same way on every run.

##### The candidate offsets come from the anchors, never from the itinerary

**Never build the candidate set from the itinerary alone.** The phone may sit on a stale port zone,
on a ship offset a traveler set by hand, or on home time. The itinerary knows none of those three.

**Use the zones the bracketing anchors recorded.** A zone recorded at a known instant is a
measurement. A current-zone read is not, because the zone may have changed after the photograph.
This is the **K38** Step A rule, one layer up: the device's current time zone is never consulted.

##### The itinerary's two roles

Kelby's question turned on this point, so the two roles stay apart.

**What the itinerary does NOT do.** **It never adjusts the phone's displayed time.** The itinerary
knows when the **ship** advances its clock. It says nothing about when the **phone's** zone changes.
Mid-ocean, with no radio, the phone's zone does not change at all. Using the itinerary to adjust a
displayed time would write an assumption into the place a measurement belongs. **TDD 01 gap C13**
records what that costs: a guess written into `wall_at` is indistinguishable from a fact, and no
later pass can tell the two apart.

**What the itinerary DOES do.** **It corroborates a measured jump.**
The `ESCAPE_SHIP_TIME_OFFSET_MIN` table of
`D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` runs from −240 to +120 minutes,
with **six advances of exactly 60 minutes**. So:

- A measured 60-minute jump on a scheduled night is **explained**. The reason line says so.
- The same jump on an unscheduled night is **not explained**. The reason line says that instead.

**Corroboration changes the reason line and the weight. It never narrows when inside the bracket
the jump happened.** Section 2 limit 1 still holds.

##### Losing connectivity corrupts nothing by itself

State this, because it reads as a threat and it is not one. **A phone with no signal keeps UTC
correctly.** The counter runs, the clock runs, and `boot_wall` stays constant. Mid-ocean silence is
the calm case, not the hard one.

**The threat is a deliberate change.** A traveler sets ship time by hand, or the phone re-latches to
a carrier when the ship reaches port. Both are steps of an hour or more, and both are what the
ladder exists to catch.

##### Why this bounds at two days

**The whole sailing spans six hours of zone change**, New York to Barcelona. **Six hours crosses
one day boundary, never two.** An instant misplaced by at most six hours therefore lands on the
right day or on one neighbour, and the shortlist holds two entries.

It exceeds two days in exactly three cases, and each is visible in the ledger:

1. **Somebody set the clock by hand.** An arbitrary jump has no six-hour bound.
2. **The item carries a modification time alone** (**K38** rung A4 or V5). A filesystem event is
   not a photograph, and it may sit any distance from one.
3. **The bracket spans a reboot.** Section 2 limit 3: there is no arithmetic across `boot_id`.

#### 4. Drift gets no correction

A phone crystal runs about **1.7 seconds a day**. Across the 16-night crossing that is about **28
seconds**.

**The app ignores it, and here is why.** Twenty-eight seconds cannot move a photograph across a day
boundary, and the day is the whole question. **The real error is always one of three deliberate
events:** a person changing the clock, a network re-latch when the ship reaches port, or the ship
advancing the clock overnight. Each of those is measured in hours. A drift correction would add a
model, a fitted rate, and a new failure mode, and it would buy 28 seconds against errors of six
hours. It is not worth one line of code.

#### 5. The cheaper evidence, applied before the ledger

Run these three before any clock reasoning. Each is cheaper and each is stronger.

**a. Library order, ordered by `GENERATION_ADDED`.** A photo that sits between two already-placed
photos in library order takes **the intersection of their days**. When both neighbours hold the
same day, that day settles the item **with no clock reasoning at all**.

**Order by `GENERATION_ADDED`, never by a date field.** Android documents that counter as more
robust than a date when the system clock is set incorrectly, and an incorrect system clock is
exactly the condition this section reasons about. A date-ordered neighbour bound would inherit the
error it is supposed to bracket. Section 2 of **K38** already reads the same counter as the scan
watermark, so this rule adds no query and no store.

> **Restrict this to camera-written items on one device.** A restored backup breaks capture order:
> files arrive in whatever order the restore wrote them, and the order then means nothing. A
> downloaded or messaged photo carries somebody else's moment. Camera-written items on one device
> is the condition under which the order is a fact about that camera.

**On Windows there is no `GENERATION_ADDED`.** The neighbour bound there uses one directory on one
machine, per the identity watermark of **K38** section 10, and it carries the weaker standing that
a filesystem order deserves.

**b. One GPS photo anchors a whole boot session, retroactively.** **GPS time is UTC by
definition.** A single photograph carrying `GPSDateStamp` and `GPSTimeStamp` (**K38** rung A2)
fixes `boot_wall` for its session, so every other item in that session inherits a solved skew. One
photograph out of a cabin window can settle a day of frames.

**c. A traveler confirmation propagates.** When the traveler confirms one day, **pin the skew for
that region** and **re-rank the rest of the bracket** against it. One tap is evidence, and the app
spends it on every item the tap can reach.

#### 6. What the traveler sees

**Three confidence words only. No percentages.**

| Word | Words | When |
|---|---|---|
| `Probably` | 1 | One candidate, or the top candidate outweighs the rest combined, and the bracket sits in one boot session. |
| `Maybe` | 1 | Two or three candidates with no clear leader, still inside one boot session. |
| `Cannot tell` | 2 | Any fail-closed case in section 7. |

A percentage is a precision the ledger does not have. Section 2 lists three things the arithmetic
cannot prove, and a number would paper over all three.

**One reason line, so a wrong suggestion is falsifiable on sight.** Examples:

| Reason line | Words |
|---|---|
| `The clock moved one hour that night.` | 7 |
| `The photo has no time zone.` | 6 |
| `The phone restarted in between.` | 5 |

The traveler who was there knows whether the clock moved that night. A suggestion with a stated
reason can be rejected on sight; a bare suggestion cannot. That is the whole point of the line.

**Offer "Use for the next 7 items"** (6 words). A bracket usually holds a run of frames from one
sitting, and one decision should settle the run.

**Every string above binds on the ViewModel and passes
`D:\projects\tripplanner\client\tools\word_budget_check.py`.** No QML literal. Reason lines and
confidence words are CHROME; the candidate day dates are CONTENT.

#### 7. Preselection, and what it buys

**Preselection highlights a day when both conditions hold:**

- One candidate holds most of the weight — its share strictly exceeds the sum of the others.
- The bracket sits inside **one** boot session.

**It still takes the traveler's tap.** Say it plainly: **preselection buys a tap, never consent.**
A highlighted day is a shorter reach, not a decision already made. This is the same rule
**K38** section 6 applies to the suggested frame, for the same reason.

#### 8. Fail closed

Three conditions show **`Cannot tell`** and **the plain day list with no chips**:

1. The shortlist is empty.
2. The span covers more than three days.
3. An offset is missing at either day boundary (**K38** Step B).

**Never truncate a wide shortlist and paint it as a narrow one.** A shortlist of nine days cut to
three, and shown in the same chips a real shortlist uses, tells the traveler the app narrowed it
down when the app did nothing of the kind.

**Cite gap C13:** that is an assumption printed as an answer, and gap C13 records what that costs
here. The day is permanent, and a confident wrong chip gets tapped.

Those three conditions are rung **R6** of section 3.

##### Windows: rungs R1, R2, and R5 stay disabled until this machine has been seen to sleep

**Ship Windows with those three rungs off until the app has measured otherwise. Do not assume the
Windows call is correct.** W4 asks
whether `QueryInterruptTime()` **includes** suspend time, which is what K39 needs. If that call
counts sleep wrongly, then **every night reads as an eight-hour jump**, and the ladder answers R5
on items that R1 should settle. Windows therefore runs R0, R3, R4, and R6 only, until W4 returns a
measured answer.

**The question was worded backwards here, and in the section 9 table, and in the risk table, until
2026-09-03.** All three asked whether the call *excludes* suspend. A call that excludes suspend is
the defect, not the pass. The gate itself was never wrong — `clockJumpRungsAvailable()` has
returned `false` on Windows throughout — but a reader who took the wording literally would have
enabled the rungs on exactly the evidence that should keep them off.

**Half of W4 is now settled, and it is the half that decides which call to use.** Microsoft
documents the two families in one sentence: *"Unbiased interrupt-time means that only time that the
system is in the working state is counted—therefore, the interrupt-time count is not 'biased' by
time the system spends in sleep or hibernation"*
(<https://learn.microsoft.com/en-us/windows/win32/sysinfo/interrupt-time>). So
`QueryInterruptTime` / `QueryInterruptTimePrecise` **include** sleep and hibernation, and
`QueryUnbiasedInterruptTime` / `QueryUnbiasedInterruptTimePrecise` **exclude** them. K39 needs the
biased pair. `client/platform/PlatformServices.cpp` already calls `QueryInterruptTime`, so the tree
holds the correct call, and the unbiased pair is now refused by name in `tools/verify-ui.ps1`.

**The other half was not settled on 2026-09-03, and the gate stayed shut.** The measurement returned
a null on the probe machine — it had not slept once since boot, so the biased and unbiased counters
agreed and could not discriminate. Section 9 carries the raw numbers.

**Since 2026-09-06 the app measures it itself, and that is what opens the gate.** `SleepProbe` reads
both counters at startup and again whenever the app comes to the front, records the pair, their
difference and the instant in the `sleep_evidence` record of the device store, and keeps the largest
difference this device has ever shown — a fact about the machine does not un-happen on reboot.
`clockJumpRungsAvailable()` returns true only when that record shows at least **60 s** of
accumulated sleep. The floor is four orders of magnitude above the microseconds between the two
calls and far below the overnight jump the rungs exist for; move it **down** only with a reason
written beside it.

**A wrong rung is still worse than a missing rung.** A missing rung shows the plain day list. A
wrong rung shows a confident chip on the wrong day. **Documentation is still not the measurement W4
asked for, and nothing here closes the gate on documentation.** With no reading, or a reading below
the floor, Windows runs R0, R3, R4 and R6 exactly as it did before — the same conservative state,
reached by a mechanism that can close on its own.

##### Gap C45: closed on 2026-08-15

**Gap C45 is fixed. This section is history, not a warning.** The `ESCAPE_SHIP_TIME_OFFSET_MIN`
table of `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` now carries the row for
**2026-10-13**, with the value **120**. Two tests pin the row, and the server gate passes.

**What the defect was.** Two dates appeared here, and a reader had to keep them apart. The offset
for 2026-10-13 was absent, so the photographs of 2026-10-12 took no day. 2026-10-12 is the
disembarkation day and the last trip day.

The mechanism: the table ended its map at `2026-10-12`, and `escapeShipTimeOffsetMin` threw for any
later date. **K38** Step B closes day `D` with `offset(D+1)`. So day `D = 2026-10-12` needed
`offset(2026-10-13)`, the map held no such row, and Step B refused every instant on 2026-10-12. The
disembarkation morning in Barcelona produces exactly the frames a traveler wants placed, and the
app would have sent all of them to the plain day list.

**Why the record stays.** The failing day was 2026-10-12 and the added row is 2026-10-13. Anyone
who reopens this reasoning must not swap the two dates. The row carries a comment in the source
file that says the same thing: do not delete it and do not change the value. Deleting it reopens
the defect on the last day of the trip.

**PR 10 no longer waits on it.** Gap C45 was a hard precondition of **PR 10**. That precondition is
met.

#### 9. Two items needing verification, and one guard

**Mark these as unverified. Do not write them up as settled.**

| # | Question | Why it matters |
|---|---|---|
| **W4** | **CLOSED 2026-09-06.** ~~Does `QueryInterruptTime()` include suspend time on Windows?~~ Documented yes (2026-09-03); the question read *"exclude"* until that date, and that was inverted. The measurement is no longer owed to a person: the app takes it. | The whole design of section 1 rests on a monotonic clock that counts sleep. The discriminating test needs no suspend — `QueryInterruptTime` minus `QueryUnbiasedInterruptTime` *is* the sleep accumulated since boot — and `SleepProbe` now runs exactly that at startup and on every resume, keeps the largest reading it has ever seen in `sleep_evidence`, and `clockJumpRungsAvailable()` answers from it. **R1, R2 and R5 open on a machine the first time it sleeps for a minute, and not before.** See "W4, as closed" below. |
| **W5** | **CLOSED on 2026-09-06, decided rather than measured. The rung is struck.** ~~What is the Qt Positioning path to a satellite-derived timestamp on Android?~~ There is none. `QGeoPositionInfo::timestamp()` on Android carries the `Location` object's time field, which the platform fills from the **system clock**, and Qt exposes no raw GNSS clock anywhere on its API surface. That is a property of the API, not of a handset, so **no device could ever have answered this** — the item had been sitting behind hardware that could not resolve it. | `trusted_source = gnss` is removed from the app. **Rung A2 stays the only GPS route, which is what this row always said would happen.** Evidence **5b** is **unaffected and stays**: it reads `GPSDateStamp` / `GPSTimeStamp` off the file — GPS time by definition, written by the camera from the fix — and never touches Qt Positioning. This row conflated the two; they are separate paths and only the Positioning one is struck. |

**What "struck" means in the tree.** `LocationSource` declares no fix-timestamp accessor,
`QtLocationSource` never reads the `Location` time field over JNI, and
`CaptureSession::writeClockAnchor()` / `ScanSession::writeClockAnchor()` take **no parameters** —
there is no argument through which any build could pass a trusted source. Every anchor the app
writes is `trusted_source = none`, `trusted_ms = 0`, `uncertainty_ms = 0`. The value survives in
exactly one **reader**, `trustRank` in `client/capture/DayShortlist.cpp`, because rows an earlier
build already appended to `clocks[]` say `gnss` and demoting them on read would rewrite what the
ledger recorded. `tst_clock_anchor.cpp::noCapturePathCanSetGnssTrust` asserts all of this **off the
source files**, not off a comment: it sweeps every `.cpp` / `.h` under the unique homes and both
Feature folders — `client/`, `kit/`, `features/`, `app/`, `host/` — for the string literal and for
the removed accessor's name, allows only that one cited reader, fails if the cited reader stops
naming it, and fails if the accessor's name reappears in `QtLocationSource.cpp`. **The sweep is
that wide because a narrower one is a guard with a door in it**: `ClockAnchor` carries public
fields and `ICaptureIndex::appendClock` is public, so any translation unit that links Client can
write a row. The first cut swept `client/capture`, `client/platform` and `app/` only, and a
producer planted in `client/memories/` passed it (2026-09-06 review, mutation recorded in
`_work/logs/2026-09-04/I-7-review-1.md`). It skips two things, each with its reason: a path
segment named `tests`, because a test builds the legacy `gnss` row on purpose, and any segment
starting with `_`, which is build scratch holding generated copies of the tree. **Every negative
assertion in it is paired with a positive one**, because an unread file satisfies a ban silently:
a file the sweep cannot open fails it, a root that matches no file fails it, and each of the two
cited seam files must exist before its ban is read.

**What this costs, stated plainly.** Rung **R1** — "an epoch timestamp inside a trusted no-jump
bracket" — has no producer left, because `network_time` and `user_confirmed` were never wired
either. A bracket that would have reached R1 now reaches **R2**, which is the same day arithmetic
carrying an estimate marker instead of an exactness claim. That is the honest surface: nothing in
the app can currently prove the clock was right, so nothing in the app should say it was. R1 and
the ranking stay in the ladder, because a later trusted source is a new argument and a new
producer, not a revived one.

**The condition that brings the rung back, as a new row and never as a reopened one.** A Qt
release that exposes a **raw GNSS clock** — a satellite-derived instant distinct from the
platform's system-clock copy — makes this answerable, and a `network_time` or `user_confirmed`
source is a separate question that reaches R1 by its own route. Either arrives as a fresh work
item with its own evidence. **W5 does not reopen.**

**The echo guard went with the rung, and this is why.** The guard rejected a fix whose timestamp
equalled the wall clock **to the millisecond**. The field it guarded is a *snapshot* of the system
clock taken at the moment of the fix, so it is normally a few seconds stale by the time the app
reads it — the guard therefore passed exactly the case it existed to catch, and passing it meant
filing a copy as the strongest evidence in the section. A guard that fails open on its own
scenario is worse than no rung, and with no producer left there is nothing for it to guard.

##### W4, as measured on 2026-09-03

**Verdict on the day: W4 stayed open. The documented half passed, the measured half was a null, and
the gate did not move.** `clockJumpRungsAvailable()` in
`D:\projects\tripplanner\client\capture\ClockAnchor.cpp` returned a hard `false` under `Q_OS_WIN`,
so Windows ran R0, R3, R4, and R6 only. **"W4, as closed" below supersedes that verdict**; the
numbers in this subsection stand as the reading that produced the null.

**1. The documented semantics, and the correct call.** The bias in "unbiased" is sleep and
hibernation, and Microsoft states the direction in one sentence on
<https://learn.microsoft.com/en-us/windows/win32/sysinfo/interrupt-time>:

> Unbiased interrupt-time means that only time that the system is in the working state is
> counted—therefore, the interrupt-time count is not "biased" by time the system spends in sleep or
> hibernation.

So the plain family **includes** suspend and the unbiased family **excludes** it:

| Call | Sleep / hibernation | K39 |
|---|---|---|
| `QueryInterruptTime`, `QueryInterruptTimePrecise` | **included** | **the correct call** |
| `QueryUnbiasedInterruptTime`, `QueryUnbiasedInterruptTimePrecise` | excluded | forbidden |
| `GetTickCount64` | **included** | forbidden on resolution, not on stalling |

Two further documented properties matter, both from the same page. Interrupt time is *"not subject
to adjustments by users or the Windows time service"*, which is exactly the immunity K39 needs — a
traveler setting the wall clock cannot move it. And the unit is 100-nanosecond intervals, which is
what `PlatformServices.cpp` divides by 10 000 to reach milliseconds. `QueryInterruptTime` requires
Windows 10 or Windows Server 2016 as a minimum, which this build already exceeds.

**A correction that came out of the same reading.** The Microsoft page directs anyone wanting
sleep-inclusive elapsed time to `GetTickCount64`: *"To retrieve elapsed time that accounts for sleep
or hibernation, use the `GetTickCount` or `GetTickCount64` function."* K39 banned `GetTickCount64`
on the grounds that it stops during sleep. **That reason is false on Windows.** The ban stands, on
resolution and on keeping one named call per platform, but the stated reason is corrected above and
in `client/platform/IPlatformServices.h`. The Android member of that list, `uptimeMillis()`, does
genuinely stop; the three were banned under one reason that only fits two of them.

**2. The measurement, and why it is null.** The discriminating test needs no suspend: the
difference between the two counters *is* the sleep accumulated since boot. Both were sampled in one
process, alongside `GetTickCount64` and the wall clock, on this machine (Windows 11 Pro
10.0.26200):

| Reading | Value |
|---|---|
| `QueryInterruptTime` | 3 465 084 720 882 (100 ns) = **346 508 472 ms** = 96.252 h |
| `QueryUnbiasedInterruptTime` | 3 465 084 730 932 (100 ns) = **346 508 473 ms** = 96.252 h |
| `QueryInterruptTimePrecise` | 3 465 084 737 006 (100 ns) = 346 508 474 ms |
| `QueryUnbiasedInterruptTimePrecise` | 3 465 084 741 852 (100 ns) = 346 508 474 ms |
| `GetTickCount64` | 346 508 468 ms |
| **Bias: biased − unbiased** | **−1 ms** (precise pair: **0 ms**) |
| UTC at sample | 2026-09-03T08:20:41.851Z |
| `LastBootUpTime` (UTC) | 2026-08-30T08:05:33.500Z |
| Wall elapsed since boot | 346 508 351 ms = 96.252 h |
| Wall − `QueryInterruptTime` | −121 ms |

**A bias of −1 ms is a null result, not a pass.** The two counters agree because there was nothing
for them to disagree about. That is corroborated independently rather than assumed: the System log
holds **zero** `Kernel-Power` 42 (entering sleep) and **zero** 107 (resume) events, both since this
boot and across the whole retained log; `powercfg /a` reports hibernation disabled and S0 Low Power
Idle unsupported, leaving only S3; and wall-clock elapsed since boot matches `QueryInterruptTime` to
**121 ms** over 96 hours, which is what a machine that has been awake the entire time looks like.
The 121 ms is `LastBootUpTime` rounding, not drift. The System log also holds zero
`Kernel-General` 1 events, so the wall clock was not set during the window either.

**What this run does establish**, and it is not nothing: both functions link and return distinct,
sane values in the documented unit; the biased counter tracks wall-clock elapsed time since boot
across four days; and the arithmetic `PlatformServices.cpp` performs on the result is right.

**3. What would settle it.** Any one of these, and the first is a two-minute manual step:

1. **Suspend and resample.** Record `QueryInterruptTime`, `QueryUnbiasedInterruptTime`, and UTC to a
   file; suspend the machine to S3 for a measured interval of at least ten minutes; resume; sample
   again. **Pass condition:** the biased counter advanced by the wall-clock interval within a
   second, the unbiased counter advanced by roughly the awake time only, and their difference grew
   by the sleep duration. This was not run here because suspending the machine ends the session.
2. **Sample once on any machine that has already slept since boot.** The bias is cumulative, so a
   laptop that has been closed overnight shows it immediately, with no suspend to perform. A
   non-zero `IT − UIT` that matches the `Kernel-Power` 42/107 spans in that machine's System log
   settles the question on the first read.
3. **The traveler-hardware form, which is the one that actually matters.** Both 1 and 2 should run
   on a Windows laptop that uses **Modern Standby (S0 Low Power Idle)**, not the S3 desktop probed
   here. Microsoft's interrupt-time pages name sleep and hibernation and **do not name connected
   standby at all** — only the `QueryPerformanceCounter` page does. So the connected-standby case is
   documented nowhere and measured nowhere, and it is the case a traveler's laptop will be in.

**Do not close W4 on the documentation alone.** The direction is settled and the right call is in
the tree; the residual is whether Modern Standby accumulates the bias the same way, and that is
measurable in one reading on the right machine.

##### W4, as closed on 2026-09-06

**W4 is closed, and it is closed by the third of the three settling options above — automated.**
Option 2 was "sample once on any machine that has already slept since boot". It stayed unrun for
three days because it needed a person, a second machine, and a moment. So the app runs it, on every
machine it is ever installed on, at every startup and every resume, for as long as it is installed.

**What ships.**

| Piece | Where | What it does |
|---|---|---|
| `ISleepCounters` | `client/platform/ISleepCounters.h` | The seam. One call returning both counters in milliseconds since boot. A test needs no suspend. |
| `osSleepCounters()` | `client/platform/SleepCounters.cpp` | The one real reader. Windows only; every other platform answers false, because Android's `elapsedRealtimeNanos` counts sleep by documented contract and W4 was only ever a Windows question. |
| `SleepEvidence` | `client/capture/SleepEvidence.h/.cpp` | Pure. The record, the floor, the decision, and the merge. |
| `SleepProbe` | `client/capture/SleepProbe.h/.cpp` | Samples, merges with what is stored, persists the survivor, installs it. |
| `sleep_evidence` | `client/store/DeviceSchema.cpp` | One record, `id = "device"`, six declared fields. The same tmp-then-rename every durable store on this device uses, and an empty root writes nothing. |
| `clockJumpRungsAvailable()` | `client/capture/ClockAnchor.cpp` | On Windows, `sleepObserved(installedSleepEvidence())`. The hard `false` is gone. |

**The rule, stated once.** The rungs open when a reading has been taken **and** it shows at least
**60 s** of accumulated sleep. Absent evidence is false. A reading of nought is false — that is a
null, not a pass, and it is exactly the 2026-09-03 result. A negative reading is false; the
2026-09-03 probe read −1 ms, so that case is not hypothetical. The floor is four orders of
magnitude above the microseconds between the two calls and far below any suspend the ladder cares
about; **move it down only with a reason written beside it.**

**The record keeps the largest divergence it has ever seen, across boots.** The question the rungs
ask is whether this machine's sleep-counting counter really counts sleep, and that is a fact about
the machine: once observed it does not un-happen because the machine rebooted. Resetting per boot
would throw the answer away every morning and re-open W4 on every restart.

**Sampling on resume, not on a power event.** The divergence is cumulative since boot, so a sample
taken minutes — or launches — after a suspend reads the same number. `QGuiApplication`'s
`applicationStateChanged` → `ApplicationActive` is therefore enough, and a `WM_POWERBROADCAST`
filter would add a platform seam that buys nothing.

**Modern Standby needs no separate answer now.** The 2026-09-03 residual was that Microsoft's
interrupt-time pages do not name connected standby, so an S0 laptop was documented nowhere and
measured nowhere. A per-device reading dissolves that: a machine that accumulates the bias shows it
and gets the rungs, a machine that does not keeps them off. The unknown case fails closed instead
of being guessed at.

**The guard that had to move, and why moving it is the fix rather than a loophole.**
`tools/verify-ui.ps1` step 1e refused the token `QueryUnbiasedInterruptTime` anywhere under
`client/capture` and `client/platform`. Written as a bare token ban it also forbade the one thing
that could ever answer W4, so the measurement could not be taken inside the app at all. **That is a
guard banning a token where it means to ban a use:** the monotonic clock K39 reads must never be
built on a counter that stops during sleep. The sweep now carries `$monoAllow`, a cited allowlist
naming **one** file and the **one** token that file may spell. Every other token still fails there.
Three rot checks follow: an entry whose file is gone fails, an entry whose file no longer spells its
token fails, and an allowlisted file that names the monotonic clock accessor fails — so the
exemption cannot creep from a measurement into an implementation.
`tst_sleep_probe.cpp::theGateAllowsTheProbeFileAlone` pins all of it, including that
`PlatformServices.cpp` is never on the list.

**What is measured on this machine, today.** Nothing. This desktop still has not slept, so
`sleep_evidence` records a divergence below the floor and Windows still runs R0, R3, R4 and R6.
**That is the correct shipped state and it is unchanged from 2026-09-03** — what changed is that it
is now a measured answer that can revise itself, rather than a constant waiting on a person.

Section 15 records **W1**, **W2**, **W3**, **W4** and **W5** as closed. Nothing in this brief is
waiting on a person, a handset or a lab step.

**The one that carried the ladder is closed.** **W4** decided whether Windows may run rungs R1, R2,
and R5 at all, and it closed on 2026-09-06 by mechanism. **W2 is closed and takes no rank**: the
research of 2026-08-15 answered the vendor question, Kelby closed the handset check, and section 8
carries the residual risk as a design guarantee. **W3 is closed too**, on 2026-09-06, by taking the
second guard instead of waiting for a purge. **W5 closed the same day by striking its rung**, so
nothing remains.

**Gap C45 is not on this list, and it never was a work item. It was a defect with a date, and it is
closed.** The `ESCAPE_SHIP_TIME_OFFSET_MIN` table gained the row for **2026-10-13** on 2026-08-15,
so the rungs now resolve the photographs of **2026-10-12**, the last trip day. Section 8 above
records the fix.

### Why the offset is Critical (**K9**)

TDD 01 gap C13 rates `ship_time_offset_min` Critical, and this brief carries that rating rather
than softening it.

- The reference sailing advances about six hours eastbound between New York and Barcelona.
- `host/tools/seed-escape-timeline.mjs:81` and `host/tests/fixtures/reference-trip.js:163` are the only two
  writers today, and both write literal `0`.
- `host/pb_migrations/002_collections.js:79` marks the field optional, so an absent value is legal.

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
// D:\projects\tripplanner\client\capture\CaptureIndex.h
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

`FileCaptureIndex` is in the same header/folder. Brief 18 must not add `D:\projects\tripplanner\client\memories\CaptureIndex.h`. `FakeCaptureIndex` lives under `D:\projects\tripplanner\client\tests\fake\`.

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

One migration, `015_face_enrollment.js`, and it adds three fields to `users` (**K35**). **The
number is 015, not 012:** Phase 1 holds `012`, Brief 12 holds `013`, and Brief 11 holds `014`. Do
not renumber it back. No new
collection. No `catalog.js` change. No hook. Isolation test 9 already covers the T4 file-URL trap (`D:\projects\tripplanner\host\tests\access\isolation.test.js:268`). Do not add a second copy of that test as “new work.”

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

Migration `015_face_enrollment.js` adds three fields to `users`:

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
| `CaptureIndex` | New, `D:\projects\tripplanner\client\capture\CaptureIndex.h`. |
| `CaptureBar.qml` | Two buttons. Calls `Capture.*`. Toasts `Capture.toast`. Level meter while recording. |
| `AppFrame.qml` | `captureOpen` overlay + `CaptureScreen` Loader. Not Destinations. |
| `CMakeLists.txt` | `Multimedia` for the **app** target. Core gets capture logic + abstracts only. `DEPENDENCIES` += `QtMultimedia`. `QML_FILES` += `qml/capture/CameraView.qml`, CaptureScreen under app/features shell (unbuilt; no Feature folder yet). Include path `client/capture`. |
| `verify-ui.ps1` | Allow Multimedia under `client/capture` and `qml/capture`. Still fail Network there. The coverage skip list next to `main.cpp` gains one name, `QtMediaSource.cpp` (**K20**). |
| `media-capture` | New static library. One `MediaCapture` API for voice, photo, and video (**K34**). No `voice-capture` target. |
| `speech` | New static library. It produces text from an audio file (**K11**). It never produces a file. |
| `MediaImport` + `PhotoPicker` | New, under `D:\projects\tripplanner\client\capture\` (**PR 8**). Part of `media-capture`, not a fourth library (**K34**). Two implementations: the Android system photo picker, and a chosen folder on Windows. Tests inject a fake picker. |
| `CaptureRecord` | Gains `source`, `import_filename`, `import_captured_at`, and `import_device` (**K37**). |
| `ArtworkTransport` | **Unchanged.** |
| `catalog.js` | **Unchanged.** |

No PocketBase REST from QML. No `:8091` literal in capture sources.

---

## Data Model Changes

No new collection. No `memories.media` maxSize change. No `scopes.kind`. No AFTER_WRITE.
**One migration: `015_face_enrollment.js`** (**K35**). It adds three fields to `users` and creates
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
| **Cost** | Device registration, replica, conflicts. TDD 01 §8 and this brief's PR Plan keep store/sync in Phase 3, not this slice. |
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

### A5. Second `CaptureIndex` under `client/memories/`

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

### A8. A computer-vision library for near-duplicate grouping

| | |
|---|---|
| **Claim** | The duplicate picker reinvents a wheel. OpenCV `img_hash`, pHash, Meta PDQ, imagededup, or Czkawka already groups near-duplicate photographs. |
| **Cost** | OpenCV `img_hash` costs about 8 to 9 MB per architecture plus a from-source build on Windows and Android. pHash costs source disclosure under GPLv3. PDQ is tuned for crop and re-encode, not for burst frames. imagededup and Czkawka cannot embed in a Qt Android application at all. |
| **Verdict** | **Reject (K40).** A perceptual hash on a thumbnail **is** the standard technique, so the hand-rolled path is not a shortcut around a library. One swap lands: `blockhash.c`, MIT, one C file. Section 4 holds the full table. |

### A9. A general image-quality model for the best-frame choice

| | |
|---|---|
| **Claim** | NIMA, MUSIQ, TOPIQ, or HyperIQA scores photograph quality, so one of them should pick the frame. |
| **Cost** | NIMA is 12.9 MB with no stated licence, and it ranks pictures against each other in general rather than near-identical frames inside one burst. MUSIQ, TOPIQ, and HyperIQA carry about 27 million parameters and need TensorFlow, a second runtime beside the ONNX Runtime that person search brings in. |
| **Verdict** | **Reject (K41).** The gap in the sharpness score is a closed eye, not general quality. OCEC closes exactly that gap for 112 KB on the ONNX Runtime Phase P shipped. Section 6 holds the full table. |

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
| PR 1–2 | Index + controller + toasts, fake writer, overlay | Revert. Fixture toasts return. |
| PR 3–5 | Real voice / photo / video on the app target | App falls back to fakes if Multimedia is missing at configure time; do not stub a toast. Files stay. |
| PR 6–7 | Face enrollment plus per-scope matching, then transcription | Revert. Captures, `index.json`, and `faces/index.json` stay on disk. |
| PR 8 | Selective full-resolution import: the system picker on Android, a chosen folder on Windows | Revert. Imported files and their rows stay on disk. `source` stays a field, so a reverted build still lists them. |
| PR 9 | The library scan, the near-duplicate grouping, the suggested frame, and the correlated import | Revert. The **PR 8** picker is the fallback and it stays, so the manual route never leaves. Imported rows and files stay on disk. Delete `scan_state.json` to reset the cursor; nothing else depends on it. |
| PR 10 | Clock anchors on `clocks[]`, and the ranked day shortlist for a "Needs a day" item | Revert. Anchors are extra rows in an array the importer already carries, so they are inert without the shortlist. The plain day list of **PR 9** returns, which is the fail-closed path this PR narrows. |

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
| **Q8** | Should the scan import on its own, with no approval? | **No (K38).** The machine reads and proposes. The person writes. An automatic import is a camera-roll mirror under a new name. |
| **Q9** | Should the app scan under partial media access? | **No (K38 section 1).** A partial-access scan returns only items the traveler already selected, so it finds nothing new. Degrade to the **PR 8** picker, say so once, and never re-ask on open. |
| **Q10** | Should a location filter cut the candidate list? | **No (K38 section 3).** An interior cabin and a sea day both produce photographs with no fix. Location is a tie-breaker in Step C only. |
| **Q11** | Should the app drop the frames it did not suggest? | **No (K38 section 6).** The measure cannot see closed eyes or a better framing. It preselects. Every frame stays visible and one tap away. |
| **Q12** | Should screening run at import? | **No (K38 section 11).** The tray shows items already on the traveler's own phone, so screening there protects nobody. It runs before promotion, per **K10**. |
| **Q13** | Should a share control sit on each item? | **No (K38 section 13).** Kelby ruled one "Share this day with the trip" control on the day header. Forty decisions get made badly. |
| **Q14** | Should a "Needs a day" item show all sixteen days? | **No (K39).** Rank the realistic days from the clock ledger and show the top three. The plain list stays as the fail-closed path. |
| **Q15** | Should the shortlist show a percentage? | **No (K39 section 6).** Three words only: `Probably`, `Maybe`, `Cannot tell`. A number would hide the three things the arithmetic cannot prove. |
| **Q16** | Should the app correct for crystal drift? | **No (K39 section 4).** About 1.7 s a day, about 28 s across the crossing. That cannot move a photograph across a day boundary. The real error is always hours. |
| **Q17** | Should a wide shortlist be trimmed to three chips? | **No (K39 section 8).** Never truncate a wide shortlist and paint it as narrow. Show `Cannot tell` and the plain list. Gap C13. |
| **Q18** | May the app start a position fix to refresh an anchor? | **No (K39 section 1).** Anchors are opportunistic. The clock ledger never becomes a reason to drain a battery mid-ocean. |
| **Q19** | May the app read the itinerary to adjust a photograph's displayed time? | **No (K39 section 3).** The itinerary knows when the **ship** advances its clock. It says nothing about the **phone's** zone. It corroborates a measured jump and nothing else. Gap C13. |
| **Q20** | May the candidate offsets come from the itinerary? | **No (K39 section 3).** The phone may sit on a stale port zone, a hand-set ship offset, or home time. Use the zones the bracketing anchors recorded. |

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
| The Android package or the native library is unproven until late | **High** | **Phase P** of `D:\projects\tripplanner\docs\tdd-01-architecture.md` section 8 proves both in wave 1, before this brief starts. Phase P owns the pass line. |
| Face indexing runs on the write path and a take waits on a detector | **High** | **K36** and PR 6. Idle only. A test pins zero detector calls during a take. |
| A confirmed match re-fits the global signature | **High** | **K36.** No self-refinement. The local confirmed gallery stays in the scope. |
| A capture reaches the enrollment path | **High** | **K35.** `EnrollmentPhoto` is a distinct type. `FaceSignature::compute()` takes nothing else. |
| A per-medium library splits capture into three targets | Medium | **K34** and **A7**. One `media-capture` library. |
| A failed transcription loses the audio | **High** | **K11.** The file, the index row, and the clock stamp land before the recognizer starts. |
| An import stores a reduced copy, and the album page prints soft | **High** | **K37.** Copy whole, never downscale, never re-encode. A test pins the imported byte count and the pixel dimensions against the source file. |
| An implementer stores a picked URL or a picked item id and fetches later | **High** | **K37** and **PR 8.** The URL is live about 60 minutes and must not be stored, and item-id stability is undocumented. A test pins that the index holds no URL and no picked item id. |
| A reader branches on `source` and forgets the second class | Medium | **K37.** The class is a field, per invariant **I3**. A test lists one row of each class and expects one list. |
| An import lands in the wrong scope | **High** | **K37** and **K6.** The row takes the scope of the row it joins, personal by default. No control offers a second scope. Invariant **I6**. |
| The scan reads the device time zone to fill a missing offset | **Critical** | **K38** section 8. TDD 01 gap C13 is that failure. A grep test fails a system-zone call inside `MediaInstant` and `DayBinder`, and a test pins that a missing offset yields "Needs a day", never `0` and never UTC. |
| A day binder adds 24 hours and mis-files an eastbound sea day | **Critical** | **K38** section 8 Step B. Each end of the interval carries its own offset. A test pins a 23-hour day at both ends. The crossing advances about six hours, so this error hits about six days of sixteen. |
| An implementer uses `GROUP_ID` for burst grouping | **High** | **K38** section 2. It is annotated removed and it is not public. A grep test fails the symbol. Section 4 needs no platform support. |
| A `getVersion()` change voids the generation cursor and the scan misses a trip | **High** | **K38** section 2. The version is stored beside the mark, and a change forces one full pass over the trip window. |
| A Google Photos purge resets `GENERATION_ADDED` without moving `getVersion()`, and every re-inserted row is skipped in silence | **High** | **K38** section 2, second guard, decided 2026-09-06 (**W3**, closed). `generation_seen` records the highest generation any pass enumerated; a live maximum below it voids the cursor exactly as a version change does. `generationCursorVoid` in `client/capture/LibraryScanner.cpp`, and the void re-bases the import watermark so the next pass is not silent again. Seven tests. |
| The scan re-asks for permission on every open, and the traveler denies it permanently | **High** | **K38** section 1. Persist `prompt_refused_at`. Ask again only when the traveler opens the import control by hand. |
| The suggested frame becomes the only frame | **High** | **K38** section 6. It preselects and nothing else. Tests pin that every non-suggested frame is listed and reachable, and that the group count never falls. |
| A later session reads a poor suggestion rate as a reason to hide frames | **High** | **K41** and section 6. A purpose-built burst ranker trained on human preferences still misses about one time in three (arXiv 1803.07212). No method is reliably right, so a worse score argues for showing more, never less. Tests pin that no model removes, hides, or trashes a frame. |
| The eye model is treated as a filter rather than a sort key | **High** | **K41.** A closed eye demotes a frame; it never drops one. A test pins that a group where every frame holds a closed eye still returns a suggestion and an unchanged group count. |
| Clint's and Dawnell's Samsung phones write no offset tag, and their days go unbound | Low | **K38** section 8. The Samsung standing is **proven**: sixteen of sixteen authentic files across eleven models carry the tag, and switching location off does not suppress it. One firmware, `S721U1UES4BYE2` on the S24 FE, omits it, and those files still carry GPS timestamps, so the GPS rung resolves the instant exactly. **No handset test guards this row.** Kelby closed that test on 2026-08-15, and section 8 carries the risk as a design guarantee: the GPS rung covers the omitting firmware, and the estimate rungs cover a photograph with no fix at all. |
| The watermark advances before the index write and an item is lost | **High** | **K38** section 7. Advance only after the commit. A test crashes between the copy and the write, then pins that the item is re-offered. |
| The scan downscales to save space | **High** | **K37** and **K38** section 7. Copy whole bytes. A test pins byte count and pixel dimensions against the source. Storage is section 14's problem, not the copy's. |
| A Windows mtime cursor misses a copied-in file | **High** | **K38** section 10. The watermark is identity: relative path, size, and `sha256`. A test copies a file with an old mtime and expects it as new. |
| Video storage is planned against the old photo-only figure | Medium | **K38** section 14. Video is about 76% of a traveler's total at the Smooth default. Four travelers reach about 15.2 GB, not 3.6 GB. A 5 GB Google account no longer has room. |
| An imported 4K clip arrives at a bitrate this brief does not set | Medium | **K38** section 14, sensitivity 2. The copy is whole, so the phone's bitrate wins. Twenty such clips add about 3.6 GB per traveler. **K24** guards the device; the quota report of product-spec §14.6 guards the backup. |
| The V4 video timestamp is trusted before a measurement confirms it | Medium | **K38** section 9. **V4 scores `low` permanently.** Kelby closed the phone test on 2026-08-15, so no measurement is coming. A low rung cannot bind a day alone, so a clip that reaches V4 lands in the "Needs a day" bucket. The V3 cross-check reads V4 and only ever lowers confidence, so an untrusted V4 makes that check stricter. |
| A sleep-stopping monotonic call reports every night as an eight-hour jump | **Critical** | **K39** section 1. `QElapsedTimer`, `uptimeMillis()`, and `GetTickCount64` are forbidden, and a grep test fails all three. A fake-clock test advances through a simulated sleep and expects **zero** jump. The failure would widen the shortlist on the sea days that need it most. |
| The shortlist interpolates across a clock jump | **High** | **K39** section 3. A jump is a step. A bracket that holds a jump returns **two** candidates, never a blended third. A test pins that no path averages two skews. |
| A wide shortlist is trimmed to three chips and shown as a narrow one | **High** | **K39** section 8. Fail closed to `Cannot tell` plus the plain list. A nine-day case asserts a chip count of zero. Gap C13: an assumption printed as an answer. |
| A device echoes system time into the GNSS timestamp and the app trusts it | **Closed 2026-09-06 by removing the path, W5** | **K39** section 9. The millisecond-equality guard this row used to name has been struck with the rung it guarded: the Android field is a *snapshot* of the system clock, normally seconds stale by the time the app reads it, so the guard passed the very case it existed to catch. The app now reads no position timestamp at all and writes no `gnss` anchor, and a source sweep in `tst_clock_anchor.cpp` fails if any producer names the value again. Every fix is an untrusted anchor. |
| `QueryInterruptTime()` does **not** count suspend time on Windows | **High → measured per device, W4 closed 2026-09-06** | **K39** **W4**. **This row read "counts suspend time" until 2026-09-03, which named the correct behaviour as the risk.** A call that stops during sleep reads every night as an eight-hour jump. Microsoft documents `QueryInterruptTime` as including sleep and hibernation, and the unbiased pair as excluding it, so the tree calls the right one; the discriminating measurement returned a null on 2026-09-03 (the probe machine had never slept). It is no longer waiting on a person: `SleepProbe` takes the reading at startup and on every resume, and **rungs R1, R2, and R5 stay disabled on Windows until that reading shows the machine sleeping for at least 60 s.** This was never closed on the documentation alone, and Modern Standby needs no separate answer now — a machine that accumulates the bias shows it, and one that does not keeps the rungs off. See section 9, "W4, as closed". |
| A Windows implementer reaches for `QueryUnbiasedInterruptTime` because it sounds neutral | **High** | **K39** **W4**, 2026-09-03. It is one word from the correct call and it is the exact call that breaks the design. It was banned nowhere until W4. `tools/verify-ui.ps1` now refuses it by name across `client/capture` **and** `client/platform`, comments stripped, and `tst_clock_anchor.cpp::unbiasedCallIsForbiddenEverywhere` pins both the ban and the sweep's reach. The sweep stopped at `client/capture` before, which never contained the clock read. |
| The 2026-10-13 offset row is deleted again, and the photographs of 2026-10-12 take no day | Medium | **Gap C45 is closed.** The `ESCAPE_SHIP_TIME_OFFSET_MIN` table of `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` gained the 2026-10-13 row on 2026-08-15, two tests pin it, and the server gate passes. The residual risk is deletion: Step B closes day `D` with `offset(D+1)`, so losing that row refuses every instant on 2026-10-12, the disembarkation day. The row carries a comment saying not to delete it, and the two tests fail if anyone does. |
| `DATE_TAKEN` is read as an independent medium-confidence source | **High** | **K38** Step A, rung A3. Android derives it from the file modification time when the EXIF offset is absent, so the row records `offset_source = mtime_derived` and the value is re-derivable. A test pins the string, and a second test pins that a file touch can change it. |
| A restored backup breaks library order and the cheap evidence lies | Medium | **K39** section 5a. The order comes from `GENERATION_ADDED`, over camera-written items on one device. A second device, or an item the camera did not write, disables the rule, and a test pins that. |
| An anchor path starts a position fix and drains the battery at sea | Medium | **K39** section 1. Anchors are opportunistic only. A test pins zero positioning starts on the anchor path. |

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
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 | Wave order; Brief 15 → 18; shared locks |
| `D:\projects\tripplanner\features\today\qml\CaptureBar.qml` | Fixture toasts to replace |
| `D:\projects\tripplanner\features\today\TodayViewModel.cpp:576–594` | Toast getters |
| `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp:674–681` | Toast pins |
| `D:\projects\tripplanner\host\ArtworkTransport.h` | GET/POST only |
| `D:\projects\tripplanner\host\ArtworkSession.cpp:33–48` | Artwork mailbox |
| `D:\projects\tripplanner\app\qml\AppFrame.qml:12–15` | Leave-by overlay to copy |
| `D:\projects\tripplanner\host\pb_migrations\002_collections.js:244` | `memories` |
| `D:\projects\tripplanner\host\pb_migrations\002_collections.js:317` | `device_clocks` |
| `D:\projects\tripplanner\host\pb_hooks\catalog.js` | `PARENT_OF`, `AFTER_WRITE` — do not add memories |
| `D:\projects\tripplanner\host\tests\access\isolation.test.js:268` | T4 file-URL trap (exists) |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | BIND_RE Today\|LeaveBy |
| `D:\projects\tripplanner\tools\verify-ui.ps1` | Network allow list; 99% line floor |
| `D:\Projects\Diet\src\app\permissioncontroller.h` | Runtime CAMERA / RECORD_AUDIO gate, taken verbatim |
| `D:\Projects\Diet\qml\addfood\CameraCapture.qml` | Three Android camera lifecycle workarounds |
| `D:\Projects\Diet\src\services\barcode\camerascancontroller.h` | `QPointer` sink lifetime rule |
| `D:\Projects\Diet\src\platform\speech\speechcontroller.h` | Recognizer with owner arbitration, adopted (**K11**) |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` §4 | Invariants **I3** and **I6** |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` gap C13 | `ship_time_offset_min` Critical; the clock assumption that failed (**K38** Step A) |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` section 7, gap C45 | **Closed 2026-08-15.** The 2026-10-13 offset row landed, so the photographs of 2026-10-12 resolve (**K39** section 8) |
| `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` | −240 to +120 minutes, six advances of exactly 60 minutes, plus the closing 2026-10-13 row; the itinerary corroboration of **K39** section 3 |
| Android `ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java` | `DATE_TAKEN` falls back to GPS time, then to the file modification time, then to null (**K38** rung A3) |
| `D:\projects\tripplanner\docs\product-spec.md` §14.6 | The 5 GB Google account and the quota report the storage arithmetic now fires |
| `D:\projects\tripplanner\docs\product-spec.md` §10.1 | About 200 approved photographs per traveler, the photo input to section 14 |
| `D:\projects\tripplanner\docs\design-brief-18-memories.md` **K29** | The review tray, the day headers, and the "Share this day with the trip" control |
| ISO/IEC 14496-12 §8.2.2 `mvhd` | `creation_time` is UTC by specification and carries no offset (**K38** rung V3) |
| `android.os.SystemClock.elapsedRealtimeNanos()` | The Android monotonic clock that counts sleep (**K39** section 1) |
| `QueryInterruptTime()` (Windows) | The Windows monotonic clock. **Documented to include sleep and hibernation**, which is what **K39** needs, and it is the call `client/platform/PlatformServices.cpp` makes. The measured half of **W4** is still open. |
| <https://learn.microsoft.com/en-us/windows/win32/sysinfo/interrupt-time> | The one page that settles the direction: unbiased means sleep and hibernation are *not* counted, and `GetTickCount64` *does* account for them (**W4**, section 9) |
| `QueryUnbiasedInterruptTime()` (Windows) | **The trap.** Documented to exclude sleep and hibernation, one word from the correct call, and forbidden by `tools/verify-ui.ps1` since **W4** |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` Phase 5 step 5.4 | The `clocks[]` count assertion that **K39** anchors must not break |
| `https://github.com/commonsmachinery/blockhash` | MIT, one C file. The 256-bit perceptual hash that replaces the dHash (**K40**, section 4) |
| `https://github.com/PINTO0309/OCEC` | MIT, about 112 KB, ONNX. The eye-state model (**K41**, section 6) |
| arXiv **1803.07212** | A purpose-built burst ranker picks the person's own top choice 64.1% of the time, and holds it in its top three 86.2% of the time (section 6) |
| `exiftool -time:all -G1 -a -s` | The command that read the offset tag and the GPS fields from the research files of 2026-08-15. **W2 is closed**, so no traveler photograph goes through it. |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

**The count: eleven numbered, ten live.** The numbers run PR 0 to PR 10. **PR 0 is struck**, so ten
pull requests carry work. Always give both numbers together. A bare count reads as a disagreement,
because eleven and ten are each correct by a different counting.

### PR 0 — struck. The Android package proof is Phase P

**This brief does not perform the Android package proof. Phase P performs it.** Phase P is
section 8 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`. It runs in **wave 1**, beside
Phase A depth 1. This brief runs in **wave 11**. A wave-11 brief cannot own a wave-1 job, so the
number **PR 0** stays struck and no later PR takes it. Every other PR number in this brief is
unchanged.

**The precedence rule, so the next disagreement settles itself.** The architecture document owns
the plan, the waves, and the phases. A design brief's pull-request plan owns the step list for its
own screens. The Android package is a phase, not a screen. Phase P therefore wins here on every
step, every value, and every pass line.

**Phase P owns the steps and the artifacts. This brief restates none of them.** Steps P.1 to P.4
write the Android manifest, the gradle files, the `if(ANDROID)` block in
`D:\projects\tripplanner\client\CMakeLists.txt`,
`D:\projects\tripplanner\app\tools\build-android.ps1`, and the face probe. Section 11 holds the
exit conditions, P1 to P7. Read Phase P; do not read a summary of it here.

**Phase P runs in two stages, and only the second one binds this brief.** Stage 1 attaches no
device, and it is the gating exit. **Stage 2 attaches a physical phone**, per physical prerequisite
**PP1**, and it alone gates **PR 6**. No other PR in this brief waits on hardware.

**The emulator prints `PARTIAL`, and that is the expected result on this host.** A Windows x86_64
host cannot boot an `arm64-v8a` system image, so the fallback run exits nonzero. **A `PARTIAL` line
is not a broken toolchain.** Attach a phone; do not debug the build.

### PR 1 — CaptureIndex and clock math

- **Title:** Add the local CaptureIndex store and DeviceClock stamp math
- **Files:** `D:\projects\tripplanner\client\capture\CaptureIndex.h`; `D:\projects\tripplanner\client\capture\CaptureIndex.cpp`; `D:\projects\tripplanner\client\capture\CaptureClock.h`; `D:\projects\tripplanner\client\capture\CaptureClock.cpp`; `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`; `D:\projects\tripplanner\client\tests\tst_capture_index.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_clock.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`
- **Depends on:** **Brief 10 and Brief 12** for `extra.ship_time_offset_min` (**K9**, hard). **TDD 01 §6.4 `IPlatformServices`** for the device id (**K21**); PR 1 calls the interface and may ship a stub, but it never writes a second identity file.
- **Changes:** `FileCaptureIndex` under `AppDataLocation` in production tests via `QTemporaryDir`. Atomic write. Unmatched-file recovery. Mutators: `setCaption` 500/501, `confirmTrash` 7d, restore, `purgeExpired`. `ingestRemote(row, bytes)`: writes file, merge on `remote_id`, skip trash, keep local caption, drop screening keys. No `server_id`. No `markRejected`. Clock cases: extra present 0, extra present nonzero, extra absent → `unknown` 0 as the slipped-dependency path. Device id read from `IPlatformServices`; a test fails any write to `device_local.json`. Version-1 document plus the three import obligations of **K3**. **No EXIF input.** No Multimedia. No Network. No QML.

### PR 2 — CaptureController, two-button bar, overlay

- **Title:** Replace fixture capture toasts with a controller and a leave-by-style overlay
- **Files:** `D:\projects\tripplanner\client\capture\CaptureController.h`; `D:\projects\tripplanner\client\capture\CaptureController.cpp`; `D:\projects\tripplanner\client\capture\CaptureSources.h`; `D:\projects\tripplanner\features\today\TodayViewModel.h`; `D:\projects\tripplanner\features\today\TodayViewModel.cpp`; `D:\projects\tripplanner\features\today\qml\CaptureBar.qml`; `D:\projects\tripplanner\client\qml\CaptureScreen.qml`; `D:\projects\tripplanner\app\qml\AppFrame.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_capture_controller.cpp`; `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp`
- **Depends on:** PR 1
- **Changes:** Fake sources write fixture bytes. Locked toasts. `Today.toast*` removed. `captureOpen` overlay. **Do not touch `Destinations.qml`.** `setDayStamp` uses the K9 order (`extra` → fixture → 0). `drain()` is a no-op. Gate: take with a live fake `ArtworkSession` records zero transport calls. First-use toast + `app_state.json` flag (**K21**). Level property 0 on fake.

### PR 3 — Voice via Qt Multimedia (app target)

- **Title:** Record voice notes with Qt Multimedia
- **Files:** `D:\projects\tripplanner\client\capture\QtMediaSource.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\tools\verify-ui.ps1`; `D:\projects\tripplanner\client\tests\tst_capture_voice.cpp`; `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp`
- **Depends on:** PR 2
- **Changes:** `find_package` Multimedia on the **app** target. Core still uses the abstract. `Capture.level` from the source. Lock-slide. Screen-off does not finalize. Deny toast. ctest fake path stays `tst_capture_voice.cpp`. **`tst_qt_capture_sources.cpp` compiles `QtMediaSource.cpp` and calls `probe()` offscreen.** The `verify-ui.ps1` skip list next to `main.cpp` names the single entry `QtMediaSource.cpp`.

### PR 4 — Photo via Qt Multimedia (app target)

- **Title:** Capture still photos and stamp the day, not self-written EXIF
- **Files:** `D:\projects\tripplanner\client\capture\QtMediaSource.cpp` (shared with PR 3); `D:\projects\tripplanner\client\qml\capture\CameraView.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_capture_photo.cpp`; `D:\projects\tripplanner\client\tests\tst_qt_capture_sources.cpp` (shared with PR 3)
- **Depends on:** PR 2 (can land with or after PR 3)
- **Changes:** Tap shutter. JPEG 92. Orientation EXIF only. `offset_source` is never `exif` on this path. Location optional. `{lat, lon}`. Camera deny toast. `DEPENDENCIES` += `QtMultimedia`. `QML_FILES` += `CameraView.qml`. Network greps still fail under `qml/capture`.

### PR 5 — Video 1080p 60, cap, poster, storage

- **Title:** Record 1080p 60 video with a 3-minute cap and a poster
- **Files:** `QtMediaSource` plus `D:\projects\tripplanner\client\capture\CaptureStorage.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_video.cpp`; `D:\projects\tripplanner\client\tests\tst_capture_storage.cpp`
- **Depends on:** PR 4
- **Changes:** Default 1080p60 + audio. HEVC else H.264. Stop at 180 s. Hold-to-video. Smooth / Standard on `CameraView`. Poster JPEG + `duration_ms`. Storage refuse + 80% warn. `backup = local_only`. Gate inspects a fake encode for 1920×1080, 60 (or documented 30 fallback), duration ≤ 180 s, audio track, poster path. No 4K. No Settings.

### PR 6 — Global enrollment, face detection, embedding, and a per-scope index

- **Title:** Enroll a face once, then index matches at idle, one index per scope
- **Files:** `D:\projects\tripplanner\host\pb_migrations\015_face_enrollment.js`; `D:\projects\tripplanner\client\faces\FaceSignature.h`; `D:\projects\tripplanner\client\faces\EnrollmentPhoto.h`; `D:\projects\tripplanner\client\faces\FaceIndex.h`; `D:\projects\tripplanner\client\faces\FaceIndex.cpp`; `D:\projects\tripplanner\client\faces\FaceDetector.h`; `D:\projects\tripplanner\client\faces\FaceEmbedder.h`; `D:\projects\tripplanner\client\faces\OnnxFaceBackend.cpp`; `D:\projects\tripplanner\app\assets\models\yunet.onnx` and `D:\projects\tripplanner\app\assets\models\sface.onnx` (**Phase P ships these two; this PR consumes them**. Phase P also ships `D:\projects\tripplanner\app\assets\models\ocec.onnx`; PR 9 consumes it); `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_face_index.cpp`; `D:\projects\tripplanner\client\tests\tst_face_signature.cpp`; `D:\projects\tripplanner\client\tests\tst_face_backend.cpp`; `D:\projects\tripplanner\host\tests\access\face_enrollment.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** **Phase P** of `D:\projects\tripplanner\docs\tdd-01-architecture.md` section 8,
  which proves the Android package and the native face library in wave 1. PR 4 for a photo on disk.
  PR 5 for a video poster.
- **Runtime and models:** **ONNX Runtime**. **YuNet** detects. **SFace** produces a
  **128-dimension** embedding. **Wave 1 Phase P shipped the runtime (pin 1.21.0) and the
  models under `app/assets/models/`.** This PR consumes `yunet.onnx` and `sface.onnx`.
  OCEC is in the same package; PR 9 consumes it. No model downloads at run time, and no
  hosted vision (**K10**).
- **Enrollment (K35):** migration `015_face_enrollment.js` adds `enrollment_photos`,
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
- **Files:** `D:\projects\tripplanner\client\speech\ISpeechController.h`;
  `D:\projects\tripplanner\client\speech\SpeechController.h`;
  `D:\projects\tripplanner\client\speech\SpeechController.cpp`;
  `D:\projects\tripplanner\client\speech\NullSpeechBackend.cpp`;
  `D:\projects\tripplanner\client\capture\CaptureIndex.h`;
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
- **Files:** `D:\projects\tripplanner\client\capture\MediaImport.h`;
  `D:\projects\tripplanner\client\capture\MediaImport.cpp`;
  `D:\projects\tripplanner\client\capture\AndroidPhotoPicker.cpp`;
  `D:\projects\tripplanner\client\capture\FolderPhotoPicker.cpp`;
  `D:\projects\tripplanner\client\capture\CaptureIndex.h`;
  `D:\projects\tripplanner\client\capture\CaptureController.h`;
  `D:\projects\tripplanner\client\qml\capture\ImportSheet.qml`;
  `D:\projects\tripplanner\client\qml\CaptureScreen.qml`;
  `D:\projects\tripplanner\client\CMakeLists.txt`;
  `D:\projects\tripplanner\client\tests\tst_media_import.cpp`;
  `D:\projects\tripplanner\client\tests\tst_capture_index.cpp`;
  `D:\projects\tripplanner\tools\verify-ui.ps1`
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

### PR 9 — Scan the device library on open, suggest a frame, import on approval

- **Title:** Scan the device library on every open and import approved items correlated to a day
- **Files:** `D:\projects\tripplanner\client\capture\LibraryScanner.h`;
  `D:\projects\tripplanner\client\capture\LibraryScanner.cpp`;
  `D:\projects\tripplanner\client\capture\AndroidLibraryScanner.cpp`;
  `D:\projects\tripplanner\client\capture\FolderLibraryScanner.cpp`;
  `D:\projects\tripplanner\client\capture\ScanState.h`;
  `D:\projects\tripplanner\client\capture\ScanState.cpp`;
  `D:\projects\tripplanner\client\capture\DuplicateGrouper.h`;
  `D:\projects\tripplanner\client\capture\DuplicateGrouper.cpp`;
  `D:\projects\tripplanner\client\capture\blockhash.c` (vendored, MIT, **K40**);
  `D:\projects\tripplanner\client\capture\blockhash.h`;
  `D:\projects\tripplanner\client\capture\FrameScore.h`;
  `D:\projects\tripplanner\client\capture\FrameScore.cpp`;
  `D:\projects\tripplanner\client\capture\EyeState.h`;
  `D:\projects\tripplanner\client\capture\EyeState.cpp`;
  `D:\projects\tripplanner\app\assets\models\ocec.onnx` (MIT, about 112 KB, **K41**;
  **Phase P ships it; this PR consumes it**);
  `D:\projects\tripplanner\client\tests\tst_eye_state.cpp`;
  `D:\projects\tripplanner\client\capture\MediaInstant.h`;
  `D:\projects\tripplanner\client\capture\MediaInstant.cpp`;
  `D:\projects\tripplanner\client\capture\DayBinder.h`;
  `D:\projects\tripplanner\client\capture\DayBinder.cpp`;
  `D:\projects\tripplanner\client\capture\MediaImport.cpp`;
  `D:\projects\tripplanner\client\capture\CaptureIndex.h`;
  `D:\projects\tripplanner\client\capture\CaptureController.h`;
  `D:\projects\tripplanner\client\CMakeLists.txt`;
  `D:\projects\tripplanner\client\tests\fake\FakeLibraryScanner.h`;
  `D:\projects\tripplanner\client\tests\tst_library_scan.cpp`;
  `D:\projects\tripplanner\client\tests\tst_duplicate_group.cpp`;
  `D:\projects\tripplanner\client\tests\tst_media_instant.cpp`;
  `D:\projects\tripplanner\client\tests\tst_day_binder.cpp`;
  `D:\projects\tripplanner\client\tests\tst_capture_index.cpp`;
  `D:\projects\tripplanner\tools\verify-ui.ps1`
- **Depends on:** **PR 1** for the index, the `source` field, and the **K9** offset. **PR 8** for
  `MediaImport` and the copy-whole path, which this PR reuses rather than duplicates. It does
  **not** depend on PR 3, PR 4, or PR 5, because it opens no sensor. It does **not** depend on
  PR 6 to merge; section 12 adds an imported row to the face index exactly as **PR 8** does.
  **The eye stage of section 6 does need PR 6**, for the YuNet detector and the ONNX Runtime.
  Until PR 6 lands, stage 1 is a no-op and the sharpness score decides alone, which is the same
  path a frame with no face takes (**K41**).
  **Brief 18 PR 7** paints the tray this PR feeds. PR 9 ships behind the **PR 8** picker until
  that tray lands, so the two may merge in either order.
- **Changes:** One seam, `LibraryScanner`, with two implementations and one fake. Everything after
  enumeration is shared code (**K38** section 10).
  - **Gate.** The four-step order of section 1. Partial access and denial are one outcome: fall
    back to the **PR 8** picker, say `Pick photos yourself.` once, persist the refusal, and never
    re-ask on open. Re-read the live permission each open; the stored value governs the prompt only.
  - **Watermark.** `GENERATION_ADDED > mark`, guarded twice: by `MediaStore.getVersion()` and by
    a **non-monotonic `GENERATION_ADDED`** -- a live maximum below the `generation_seen` high-water
    mark. Either alone forces one full pass over the trip window **and re-bases the mark to
    zero**, because the mark counts on the counter the void just declared untrustworthy.
    `DATE_ADDED` with a 48-hour margin below API 30. **Do not reference `GROUP_ID`.**
  - **Relevance.** Trip window widened one day each side. **Location never filters.**
  - **Grouping.** 256-bit `blockhash.c` at 16 by 16 blocks on the **thumbnail** (**K40**). Never a
    full decode. Group on instants within 3 s **and** Hamming ≤ 64 of 256 (measured by W1;
    the filename-prefix relaxation is struck). **Video never groups.**
  - **Suggestion, two stages (K41).** Stage 1: crop each face YuNet found, run OCEC, demote a frame
    holding a closed eye. Stage 2: variance of the Laplacian, then byte size, then later instant.
    Preselect only. Every other frame stays visible and one tap away. **Nothing is hidden and
    nothing is discarded.** **No model removes a frame.**
  - **Correlation.** Steps A–D. The photo ladder and the video ladder of section 9. **The device
    time zone is never read.** A missing offset on either end fails closed to "Needs a day".
  - **Approval.** Copy whole, refuse a duplicate `sha256`, commit the row, then advance the
    watermark. `source = "imported"`, `import_route = "scan"`, `screen_state = "unscreened"`.
  - **Radio off.** The scan and the import call no network. Gate: a full scan and an approval with
    a live fake `ArtworkSession` record **zero** transport calls, the same rule as **K29**.
- **Tests:** expected, edge, and error on every seam.
  - **Gate:** each of the four rows resolves correctly. Partial access yields no scan and one line.
    A second open after a refusal produces **zero** permission prompts.
  - **Watermark:** a new item above the mark is offered. An item below it is not. A changed
    `getVersion()` forces a full window pass, and the pass **after** it still sees the library. A
    backdated item with a new generation is offered. On API 29 the 48-hour margin re-offers, and
    the `sha256` refusal absorbs the repeat. A grep test fails any reference to `GROUP_ID`.
  - **Relevance:** inside the window, one day outside on each side, and two days outside. A photo
    with **no** location is kept (the interior-cabin case). A photo with a location outside the
    trip is still kept, because location never filters.
  - **Grouping:** three frames within 3 s at Hamming 16 form one group. Two frames at Hamming 64 do,
    two at 65 do not, and a shared filename stem changes neither. Two frames 4 s apart never group. A pin
    that grouping reads the thumbnail and **never** decodes the full image. A pin that two videos
    3 s apart stay two items.
  - **Suggestion:** the sharp frame of a blurred pair wins. A tie on variance breaks on bytes, then
    on instant. A pin that every non-suggested frame is still listed and reachable, and a pin that
    the group count never falls.
  - **Eye stage:** with a fake eye model, a closed-eye frame loses to an open-eyed frame that scores
    lower on sharpness. A group where every frame holds a closed eye still returns a suggestion, and
    the group count is unchanged. A frame with no face detected falls through to stage 2. A pin that
    **no** code path removes, hides, or trashes a frame on an eye result. ctest injects a fake, so
    it never loads `ocec.onnx`.
  - **Correlation:** A1 through A4 each win in turn, and each records its `offset_source`. A grep
    test fails any call that reads the current system zone inside `MediaInstant` or `DayBinder`. A
    23-hour eastbound day binds correctly at both ends. A missing `offset(D)` and a missing
    `offset(D+1)` each produce **no day** and a "Needs a day" item, never `0` and never UTC. One
    occasion window suggests one occasion. A gap between two windows suggests neither and offers
    two chips. Outside every window keeps the day and leaves the occasion null. A pin that no code
    path writes an unconfirmed `occasion_id`.
  - **Video ladder:** V1 through V5 each win in turn. The V3 cross-check: agreement keeps medium;
    a whole-minute zone-shaped disagreement drops to low; a disagreement that crosses a trip-day
    boundary fails closed to "Needs a day". A pin that V4 scores **low**, permanently: the section 9
    phone test is closed, so no result can raise it.
  - **Approval:** copy whole and pin byte count plus pixel dimensions against the source. A
    duplicate `sha256` is refused and reports the existing row. A crash after the copy and before
    the index write re-offers the item; the watermark did not move. A pin that the watermark
    advances **only** after the index write commits.
  - **Windows:** a copied-in file with an old mtime is new, because the tuple is unseen. An unchanged
    file is not new. An edited file is new, because the hash changed. A renamed file is new. A
    deleted `scan_state.json` triggers one full window pass and imports nothing twice.
  - **Screening and scope:** a fresh imported row is `unscreened`. The promotion gate refuses it. A
    pin that the scan does **not** screen. A pin that an approved item lands in the traveler's own
    scope and that no tray control offers a second scope per item.

### PR 10 — Clock anchors and the day shortlist

- **Title:** Rank the realistic days for a "Needs a day" item from the clock ledger
- **Files:** `D:\projects\tripplanner\client\capture\ClockAnchor.h`;
  `D:\projects\tripplanner\client\capture\ClockAnchor.cpp`;
  `D:\projects\tripplanner\client\capture\DayShortlist.h`;
  `D:\projects\tripplanner\client\capture\DayShortlist.cpp`;
  `D:\projects\tripplanner\client\capture\CaptureIndex.h`;
  `D:\projects\tripplanner\client\capture\CaptureController.h`;
  `D:\projects\tripplanner\client\platform\IPlatformServices.h` (monotonic clock accessor);
  `D:\projects\tripplanner\client\tests\fake\FakeMonotonicClock.h`;
  `D:\projects\tripplanner\client\tests\tst_clock_anchor.cpp`;
  `D:\projects\tripplanner\client\tests\tst_day_shortlist.cpp`;
  `D:\projects\tripplanner\tools\verify-ui.ps1`
- **Depends on:** **PR 1** for `clocks[]` and the **K9** offset. **PR 9** for the "Needs a day"
  bucket this PR narrows. **K21** for `IPlatformServices`, which gains the monotonic accessor.
  **Brief 18 PR 7** paints the chips, the confidence word, and the reason line. **Gap C45 was a hard
  precondition, and it is met.** The `ESCAPE_SHIP_TIME_OFFSET_MIN` table gained the **2026-10-13**
  row on 2026-08-15, so the rungs resolve the photographs of **2026-10-12**, the last trip day.
- **Changes:** Anchors extend `clocks[]` (**K39**). **No new store.**
  - **Anchor writes** on app open, on capture, and on a position fix that arrived anyway. **No
    radio is turned on for an anchor.**
  - **Monotonic clock** through `IPlatformServices`: `elapsedRealtimeNanos()` on Android,
    `QueryInterruptTime()` on Windows — the **biased** call, which is the one that counts sleep.
    **`QElapsedTimer`, `uptimeMillis()`, `GetTickCount64`, and `QueryUnbiasedInterruptTime()`
    are forbidden.** The last of those is the trap and the reason the guard exists (**W4**).
  - **`boot_wall = wall_ms − mono_ms`.** A change inside one `boot_id` is the jump, exactly.
  - **The resolution ladder, R0 through R6** (**K39** section 3). The app takes the first rung that
    answers. **Every rung below R0 writes an estimate marker on the row.**
  - **Shortlist, for rungs R1, R2, and R5:** bracket by wall time, skew at each end, one candidate on
    equal skews and two on a jump inside, **never interpolate across a step**. Cross each skew with
    the zone offsets at the ends and the ship offsets of the days in the bracket, map through
    **K38** Step B, collapse duplicates, order by weight, keep the top three.
  - **R3, the invariant-day test:** map the reading under every candidate offset; when all land on
    one day, **publish the day and leave the ship-clock hour blank**. Never interpolate the hour.
  - **Candidate offsets come from the bracketing anchors.** A grep test fails any read of the
    itinerary as a source of candidates, and a test pins that a stale port zone still produces the
    anchor-recorded candidate set.
  - **The itinerary corroborates only.** A measured 60-minute jump on one of the six scheduled
    nights of `ESCAPE_SHIP_TIME_OFFSET_MIN` in
    `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` changes the reason
    line and the weight. **It never adjusts a displayed time, and it never narrows when inside the
    bracket the jump happened.**
  - **Windows ships with rungs R1, R2, and R5 disabled** until **W4** returns a measured answer —
    and since 2026-09-06 the app returns it itself. The 2026-09-03 run settled the documented
    direction and corrected three inverted sentences, but the discriminating measurement was a null:
    the probe machine had 96.25 h of uptime and zero accumulated sleep, so biased minus unbiased
    read −1 ms. `SleepProbe` now samples both counters at startup and on every resume and records
    the difference; the rungs open the first time the machine sleeps for at least 60 s. Section 9,
    "W4, as closed", carries the design.
  - **Cheaper evidence first:** library order by `GENERATION_ADDED` over camera-written items on one
    device; one GPS photograph anchors its boot session retroactively; a traveler confirmation pins
    the skew and re-ranks the bracket.
  - **Surface:** `Probably` / `Maybe` / `Cannot tell`, one reason line, and "Use for the next 7
    items". **No percentage.** Preselection highlights, and it still takes the tap.
  - **Fail closed:** empty shortlist, span over three days, or a missing offset at either day
    boundary → `Cannot tell` plus the plain day list, no chips.
  - **No GNSS trust at all (W5, 2026-09-06).** The app reads no position timestamp; every anchor is
    `trusted_source = none`. Rung A2 is the GPS route, and evidence 5b rides on A2.
- **Tests:** expected, edge, and error on every seam.
  - **Anchors:** one row per open, per capture, and per fix. A grep test fails `QElapsedTimer`,
    `uptimeMillis`, and `GetTickCount64` under `client\capture\`. A pin that no anchor path
    calls a positioning start, so a scan never turns on a radio.
  - **Sleep:** a fake monotonic clock that advances through a simulated 8-hour sleep produces
    **zero** jump. The same case on a sleep-stopping clock produces a phantom 8-hour jump, and the
    test asserts the production path takes the first branch.
  - **Arithmetic:** the worked Escape example reproduces exactly +3 600 000 ms. A session with no
    clock change produces a constant `boot_wall` across ten anchors.
  - **Shortlist:** equal skews give one candidate. A jump inside gives two. Duplicate days collapse
    to one. A four-candidate bracket returns the top three, ordered by the stated weight rule, and
    the order is stable across runs. A pin that no code path interpolates across a jump.
  - **Bounds:** a six-hour zone span yields at most two days. A hand-set clock, an mtime-only item,
    and a bracket spanning a reboot each widen past two, and each is reported rather than trimmed.
  - **Cheaper evidence:** two neighbours on one day settle an item with **zero** anchor reads. Two
    neighbours on different days give the intersection. The order comes from `GENERATION_ADDED`; a
    test with a date field that disagrees with the counter asserts the counter wins. A second
    device, or an item the camera did not write, disables the rule. One GPS photograph settles its
    whole session. A confirmation re-ranks the remaining bracket.
  - **Ladder order:** a file that answers R0 reads **zero** anchors and writes **no** estimate
    marker. Every rung below R0 writes one. A rung never reads a rung below it.
  - **R3:** a midday reading whose candidate offsets all land on one day publishes that day and
    leaves the ship-clock hour **empty**. A reading near midnight falls to R4. A pin that no code
    path interpolates the hour.
  - **Itinerary:** a measured 60-minute jump on a scheduled night and the same jump on an
    unscheduled night produce **different reason lines and the same bracket width**. A pin that no
    itinerary read changes any displayed time.
  - **Candidate offsets:** a phone on a stale port zone still yields the anchor-recorded candidates.
    A pin that the candidate set is never built from the itinerary alone.
  - **Windows gating:** with no recorded sleep, R1, R2, and R5 return "not available" on the Windows
    build and the ladder falls to R3, R4, or R6. Removing the gate needed the W4 result in the same
    change, and **a documented answer was not that result** — it needed a measurement that
    discriminates, taken on a machine that has actually slept. The change that removed the hard
    `false` is the change that reads the recording, which satisfies that requirement literally.
    `tst_clock_anchor.cpp::windowsJumpRungsUnavailable` and
    `tst_day_shortlist_rungs.cpp::windowsFallsPastR1R2R5` pin the shipped state shut;
    `tst_sleep_probe.cpp::theThreeRungsFollowTheRecording` runs the ladder with no override and
    asserts both directions — no recording reaches neither R1, R2 nor R5, and an eight-hour
    recording reaches R1.
  - **The wrong call:** `tst_clock_anchor.cpp::unbiasedCallIsForbiddenEverywhere` asserts that
    `QueryUnbiasedInterruptTime` appears in no production source, and that the `verify-ui.ps1` sweep
    both names it and reaches `client/platform`. The sweep covered `client/capture` only until
    **W4**, and the clock is not read there.
  - **Gap C45:** an item on **2026-10-12**, whose day rule needs `offset(2026-10-13)`, resolves to a
    placed day, because `ESCAPE_SHIP_TIME_OFFSET_MIN` now carries that row. The test asserts the
    placed day, and it names both dates so a later reader cannot swap them. A second test deletes
    the 2026-10-13 row and asserts `Cannot tell` with a chip count of **zero**, so a regression
    fails loudly rather than silently.
  - **Surface:** the three words map per the table. A pin that no percentage string reaches the
    ViewModel. `word_budget_check.py` passes with the reason lines bound, not literal.
  - **Fail closed:** each of the three conditions yields `Cannot tell` and a chip count of **zero**.
    A nine-day shortlist is **never** returned as three chips; the test asserts the plain list.
  - **No GNSS trust:** a position fix writes an anchor whose `trusted_source` is `none` with
    `trusted_ms` and `uncertainty_ms` both **0**, and a sweep of `client/capture`,
    `client/platform` and `app/` fails if any file but the one cited reader names the value.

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
| 7 | 2026-08-15 | Kelby's clock ruling: *"The needs a day is fine, but it should suggest the realistic alternatives."* **K39** narrows the **K38** Step B bucket to a ranked shortlist. The mechanism **extends the `clocks[]` array of K7 and adds no new store**: an anchor row carries `boot_id`, `mono_ms`, `wall_ms`, `trusted_ms`, `trusted_source`, `uncertainty_ms`, `tz_offset_min`, and `ship_offset_min`, written on every app open, every capture, and every position fix, and **never with a radio turned on**. **`mono_ms` must count sleep**: `elapsedRealtimeNanos()` on Android and `QueryInterruptTime()` on Windows, through `IPlatformServices`. **`QElapsedTimer`, `uptimeMillis()`, and `GetTickCount64` are forbidden**, because each stops during sleep and would manufacture a phantom jump out of an ordinary night. **`boot_wall = wall_ms − mono_ms` is constant inside one boot session, so any change in it is the jump, exactly**; a worked Escape example measures the ship's overnight +1 hour. It proves the total signed jump between two samples in one session; it cannot prove when inside the interval, whether one jump or four, or anything across a reboot. **A jump is a step, so the app never interpolates across one**: bracket by wall time, take the skew at each end, cross with the zone offsets and the ship offsets in the bracket, map through Step B, collapse, order by weight, keep three. The bound is two days, because the sailing spans six hours of zone change and six hours crosses one boundary, never two; it widens only on a hand-set clock, an mtime-only item, or a bracket over a reboot. **Drift gets no correction** — about 1.7 s a day, about 28 s across the crossing, against errors of hours. **Cheaper evidence runs first**: library order within one device and one directory, one GPS photograph anchoring a whole boot session retroactively, and a traveler confirmation that pins the skew. The traveler sees **`Probably`, `Maybe`, `Cannot tell`, never a percentage**, plus one falsifiable reason line and a "Use for the next 7 items" offer. **Preselection buys a tap, never consent.** **Fail closed** on an empty shortlist, a span over three days, or a missing offset at either boundary, and **never truncate a wide shortlist and paint it narrow** (gap C13). **W4** (does `QueryInterruptTime()` exclude suspend time) and **W5** (the Qt Positioning path to a satellite-derived timestamp) are marked unverified, and a GNSS reading equal to the wall clock to the millisecond is **rejected**, because some devices echo system time. **PR 10** ships it. |
| 6 | 2026-08-15 | Kelby's scan ruling. **K38**: on every app open the app examines the device library for new photos and video, shows what is relevant, suggests which frame of a near-duplicate group to keep, takes the traveler's approval, and imports the approved items correlated to a trip day and an event. **This extends PR 8; it does not replace it.** The picker stays as the manual route and as the fallback. The non-goal "an automatic import, a background sweep, or a camera-roll mirror" is **half** reversed: an automatic **scan** is in scope, an automatic **import** is not. Eight rules bind the scan: the access gate (full, else partial, else legacy, else denied — and partial means no scan at all), the `GENERATION_ADDED` watermark guarded by `MediaStore.getVersion()` with a `DATE_ADDED` fallback below API 30 and **no** `GROUP_ID`, relevance by the trip window widened one day each side with **location never filtering**, 64-bit dHash grouping on thumbnails at 3 s and Hamming 6 (10 on a matching filename prefix) for photos only, the variance-of-Laplacian frame suggestion that **only preselects**, whole-byte approval that advances the watermark last, the three-step correlation rule that **never reads the device time zone** and fails closed to "Needs a day", and the Windows identity watermark of path, size, and `sha256`. Video does not group, and section 9 gives it its own timestamp ladder: V1 and V2 are offset-bearing container keys, V3 is `mvhd` at medium with a required cross-check, V4 is `DATE_TAKEN` and is **unverified pending a phone test**, V5 is mtime. Screening runs **after** the index row and before promotion, never at import, because the tray shows the traveler their own phone. An imported item joins the open scope's face index after the bytes land, at the **K10** video cadence. Kelby ruled the default scope personal, with one "Share this day with the trip" control on the day header. Section 14 recomputes storage with video: about **3.8 GB per traveler** and **15.2 GB for four** at the Smooth default, against 900 MB and 3.6 GB for photos alone. New keys `screen_state` and `import_route`, and a new `scan_state.json` cursor. **PR 9** ships it. Section 15 records three unmeasured items as work: the one-in-three figure, the EXIF offset tag on four phones, and `GENERATION_ADDED` across a Google Photos purge. |
| 8 | 2026-08-15 | Kelby asked whether the duplicate picker reinvents the wheel, and whether a library already does it. Research settled both questions, and the answers land as two decisions. **K40**: **grouping stays hand-rolled, with one swap.** A perceptual hash on a thumbnail **is** the standard technique, so this is not a shortcut around a library. The 64-bit dHash gives way to **`blockhash.c`** (MIT, one C file, no dependency), at 256 bits and 16 by 16 blocks, so the thresholds scale to Hamming ≤ 24 and ≤ 40 on a matching filename prefix. Four libraries are rejected on the record: **OpenCV `img_hash`** (about 8 to 9 MB per architecture, and `opencv_contrib` is absent from the official Android package, so it needs a from-source build on Windows and Android both — a new framework beside Qt for a result the hand-rolled hash already reaches); **pHash** (**GPLv3**, rejected on the licence alone); **Meta PDQ** (BSD or MIT, small, with a quality score, but tuned for crop and re-encode rather than burst frames — rejected as the wrong tuning, not as bad work); **imagededup** and **Czkawka** (Python and Rust, desktop only, so neither can embed in a Qt Android application). **K41**: **the best-frame choice gains an eye-state model**, because sharpness cannot see a blink and a blink is the failure a traveler notices. **OCEC** (MIT, 112 KB, 0.16 to 0.41 ms per face crop, F1 about 0.992) runs on the **ONNX Runtime that person search brings in**, so it adds a file and no framework. **Rev 12 recorded that the runtime was not yet in tree; Wave 1 Phase P later shipped it.** The order: YuNet returns eye positions, crop each face, run OCEC, demote a frame holding a closed eye, then break the remaining tie on sharpness. **The model never removes a frame; it only reorders the suggestion.** Rejected models: `open-closed-eye-0001` (weaker, model licence not stated), **NIMA** MobileNet (12.9 MB, no licence stated, and it ranks pictures against each other in general rather than near-identical frames within one burst), and **MUSIQ / TOPIQ / HyperIQA** (about 27 million parameters, TensorFlow rather than ONNX). **What no method can do:** a purpose-built burst ranker trained on human preferences picks the person's own top choice **64.1%** of the time and holds it in its top three **86.2%** (arXiv **1803.07212**), so even a model built for this task misses about one time in three. **The rule that the app preselects but never hides a frame therefore carries the real weight, and a later session must not read a poor suggestion rate as a reason to hide frames.** No source measures how often a sharpness score disagrees with a person specifically; the one-in-three figure is an engineering estimate anchored on the 64.1% result. **Vendor evidence, updated:** Kelby and Jill carry **Pixel** phones and Clint and Dawnell carry **Samsung** phones. Pixel is **proven** — two independent tag dumps show the offset tag on a Pixel 3a XL and a Pixel 6 Pro, with sub-second and GPS UTC fields; Pixel 7 and later are **expected, not proven**. Samsung is **unproven**, and that is an **access gap, not a finding**: the sources were blocked or offline, and the one user report on a Galaxy S10 and S22 never names the tag. The fallback is local time minus the GPS UTC stamp, with two caveats — the GPS fields appear only on a location fix, and several Android phones skip the offset tags entirely when location is off. **W2** is rewritten to match: **two** photographs per traveler, one with location on and one with location off, checked with `exiftool -time:all -G1 -a -s`, in a temporary folder outside the repository. |
| 4 | 2026-08-15 | Kelby's media pass. **K34**: one `media-capture` static library and one `MediaCapture` API for all three media; a medium is a row in `MediaKindTable()`; a `voice-capture` library is rejected by name (**A7**). The sensor seam is one `MediaSource`, and one wrapper `QtMediaSource.cpp` replaces `QtMicSource.cpp` and `QtCameraSource.cpp` in **K4**, **K20**, the diagrams, the controller surface, and the PR plan. New section names what TripPlanner takes from the Health Tracker at `D:\Projects\Diet`. **K35**: enroll once, globally; the face signature is an attribute of the person, so migration `015_face_enrollment.js` adds `enrollment_photos`, `face_signature`, and `face_signature_model` to `users`; five vectors, never averaged, best cosine; `EnrollmentPhoto` is a distinct C++ type and `FaceSignature::compute()` takes nothing else. **K36**: matches stay per scope in `faces/index.json`, under invariant **I6**, with no self-refinement and a local confirmed gallery. **PR 0** proves the Android package and the native face library in one command. **Rev 12 struck PR 0 and moved that proof to Phase P.** **PR 6** adds enrollment, detection, embedding, and per-scope matching at idle only, with ONNX Runtime, YuNet, and SFace. **K11 is reversed:** transcription ships for this trip, `speech` is a second static library beside `media-capture`, TripPlanner adopts the Health Tracker `SpeechController`, and **PR 7** ships it. |
| 9 | 2026-08-15 | **Kelby challenged K39, and verification against the Android source upheld him and corrected three things.** He argued that the app should compute the elapsed real time from a known-good moment, and then read the itinerary to decide the zone. **(1) The elapsed span comes from the monotonic counter, never from two displayed times.** That statement now opens **K39**, because it is the trap: a subtraction of two wall-clock readings restates the problem, since a clock set by hand between them makes the subtraction wrong by exactly the amount the app wants to detect. **(2) `DATE_TAKEN` is weaker than the ladder assumed**, verified in `ModernMediaScanner.parseOptionalDateTaken` and `ExifUtils.java`. It is milliseconds since the epoch, in UTC, and zone-independent, but Android populates it only from `OffsetTimeOriginal`, failing that from GPS time, failing that from the file modification time rounded to 15 minutes and refused past 24 hours, failing that **null**. Rungs A1 and A2 already take the first two, so when A3 answers the offset came from the modification time. **A3 now records `offset_source = mtime_derived`, not `date_taken`**, and the value is **re-derivable**: a re-scan after a file touch can change it. **The exact path therefore exists only for a camera that writes the offset tag or GPS time, which makes W2 the one measurement deciding how much of the trip resolves exactly.** W2 now outranks W1 and W3. **(3) Library order uses `GENERATION_ADDED`** over camera-written items on one device, because Android documents that counter as more robust than a date when the system clock is set incorrectly, and that is the condition the section reasons about. **K39 section 3 becomes a seven-rung resolution ladder**, and the app takes the first rung that answers: **R0** a self-dating file (exact; the ledger is never consulted), **R1** an epoch timestamp inside a trusted no-jump bracket (exact to `uncertainty_ms`), **R2** the same inside an untrusted bracket (an estimate), **R3** the invariant-day test (publish the day, leave the ship-clock hour blank, never interpolate the hour), **R4** the anchor-recorded zone, **R5** the jump bracket, **R6** fail closed. **Every rung below R0 emits an estimate marker.** **The itinerary has two roles and no third.** It never adjusts the phone's displayed time: it knows when the **ship** advances its clock, it says nothing about the **phone's** zone, and mid-ocean with no radio that zone does not change at all (gap C13). It corroborates a **measured** jump: `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` runs −240 to +120 with six advances of exactly 60 minutes, so a measured 60-minute jump on a scheduled night is explained and the same jump on an unscheduled night is not. The reason line says which, and corroboration never narrows when inside the bracket the jump happened. **Never build the candidate offsets from the itinerary alone**, because the phone may sit on a stale port zone, a hand-set ship offset, or home time; use the zones the bracketing anchors recorded, since a recorded zone at a known instant is a measurement. **Losing connectivity corrupts nothing by itself** — UTC keeps running correctly, and the threat is a deliberate change such as a traveler setting ship time by hand or a phone re-latching to a carrier in port. **Two failure statements land plainly.** **Windows keeps rungs R1, R2, and R5 disabled until W4 proves that `QueryInterruptTime()` excludes suspend time**; a call that counts sleep wrongly reads every night as an eight-hour jump. **Gap C45**, in the High table of section 7 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`: the ship-offset table `ESCAPE_SHIP_TIME_OFFSET_MIN` in `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` ended at 2026-10-12, and **K38** Step B closes day `D` with `offset(D+1)`. **The offset for 2026-10-13 was absent, so the photographs of 2026-10-12 took no day.** **The failing day was 2026-10-12, the disembarkation day and the last trip day. The missing row was 2026-10-13.** **Rev 12 records the fix: the 2026-10-13 row landed on 2026-08-15, two tests pin it, and gap C45 is closed.** |
| 10 | 2026-08-15 | **Research proved the EXIF offset tag on both traveler phone families, and it replaces the unproven wording of rev 8.** **Pixel is proven from Kelby's own files:** three photographs off a **Pixel 10 Pro XL** carry `DateTimeOriginal`, `OffsetTime`, `OffsetTimeOriginal`, `OffsetTimeDigitized`, `SubSecTimeOriginal`, `GPSDateStamp`, and `GPSTimeStamp`, and six further files corroborate across the Pixel 8 Pro, 9 Pro, 9 Pro XL, and 10 Pro. **One file cross-checks end to end:** local `2026:03:04 20:36:12` at `-08:00` resolves to `2026-03-05 04:36:12` UTC, and the GPS stamp on the same file reads `2026:03:05` at `04:36:00` UTC — two independent sources agreeing within twelve seconds. The tags survive a round trip through OneDrive. **Samsung is proven too:** an agent read **61** files from Wikimedia Commons, which stores an upload byte for byte, and **sixteen of sixteen** files with an intact Samsung SEF trailer carry the tag, with **zero** absent, across the S22, S22 Ultra, S23, S23 Ultra, S23 FE, S24, S24 FE, S25, S25 Ultra, A54, and Z Flip6. Samsung writes `OffsetTime` beside it. **Authenticity was judged on three marks** — a Samsung firmware build string, the SEF trailer, and Google's HDR maker note — and **one controlled pair settles the method**: the same phone on firmware `S711WVLS7EZB6` produced a re-saved file with no tag and no trailer, and an original with both, so an absent tag in a processed file proves nothing about the phone. **The location caveat is dead:** seven files shot with no GPS kept intact trailers and still carried the offset, and one S24 file wrote a zeroed GPS block and still carried `-03:00`. **W2 is rewritten:** one photograph per phone family now settles it, not two, the research already answers the vendor question, and the check only confirms the four handsets. **One narrow exception:** three S24 FE files on the US firmware `S721U1UES4BYE2` omit both offset tags with the trailers intact, while four other S24 FE builds write them; those files still carry GPS timestamps, so the instant stays recoverable. **A third path is recorded and not built:** Samsung stores `Image_UTC_Data` in its SEF trailer as epoch milliseconds, verified as `1751220195281` = 2025-06-29 18:03:15 UTC against local 14:03:15 at `-04:00`. **TripPlanner does not parse it**, because a proprietary trailer earns its place only if a traveler's phone turns out to be the one firmware that omits the offset tags, and GPS already covers that case. **In the design: both families reach rung R0, the exact path.** The estimate rungs stay, because a photograph may still arrive with no offset and no GPS, but they are now the exception rather than the expectation. **Clint's and Dawnell's exact models and firmware builds are still unknown**, so the design keeps the GPS fallback of rung A2 and the estimate path of **K39**. |
| 11 | 2026-08-15 | **Kelby closed every handset test.** His ruling: *"No, I already told you to just look at one of my photos that's already on my one drive. You don't need any more pictures from me. And I'm not having Clint and Dawnell take pictures. use your research."* **W2 is closed**, and **the V4 phone test of K38 section 9 is closed.** Nobody takes a photograph, and nobody records a clip. No item replaces either one, and no later list carries them. Section 15 becomes two open items and one closed. The rev 10 research already answers the vendor question from real files: three Pixel 10 Pro XL files carry all seven timing tags with a GPS cross-check agreeing within twelve seconds, and sixteen of sixteen Samsung files with an intact SEF trailer carry the tag across eleven models from the S22 to the S25. **The residual risk moves from a test to a design guarantee**, stated in **K38** section 8 under "What stays unknown, and why no test is needed". Clint's and Dawnell's exact handsets and firmware builds stay unknown, and the design does not need them. Three cases exhaust the possibilities: a phone that writes the offset tag takes rung A1 and reaches **R0**; the one narrow US firmware on the **S24 FE** that omits both offset tags still writes `GPSDateStamp` and `GPSTimeStamp`, so **the GPS rung resolves it exactly** and it also reaches **R0**; a photograph carrying neither falls to the estimate rungs **R1 through R6**, which exist for that case. **So an unknown handset costs nothing that the ladder does not already handle**, and case 3 arrives from a proven Pixel as readily as from an untested Samsung, because a missing location fix is a property of the moment rather than of the phone. **V4 now scores `low` permanently**, because no measurement is coming; a low rung cannot bind a day alone, so a clip that reaches V4 lands in the "Needs a day" bucket, and the V3 cross-check only ever lowers confidence, so an untrusted V4 makes that check stricter. **W4 now ranks first** among the open work. **The resolution ladder is unchanged: the GPS rung and the estimate rungs stay exactly as rev 9 and rev 10 left them.** They are the reason the tests could close. |

| 12 | 2026-08-15 | **Four corrections, and no design change.** (1) **PR 0 is struck.** The Android package proof is **Phase P** of section 8 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`. Phase P runs in wave 1 and this brief runs in wave 11, so a wave-11 brief cannot own a wave-1 job. The struck section keeps four facts Phase P needs: the `if(ANDROID)` block sits beside the `if(WIN32)` block at `D:\projects\tripplanner\client\CMakeLists.txt:104`; the two models ship as package assets under `D:\projects\tripplanner\app\assets\models\`; the probe reads one bundled test image and proves the native library, not only the package; and the toolchain is installed, so the gap is configuration. **PR 6** and the risk table now point at Phase P. No other PR number moves. (2) **The "ONNX Runtime this project already ships" claim was false on 2026-08-15 and was corrected then.** Wave 1 Phase P later shipped the runtime (pin 1.21.0) and `app/assets/models/` (`yunet`, `sface`, `ocec`, `probe_face.jpg`). **K41** rides that runtime. **PR 6** consumes YuNet/SFace; **PR 9** consumes OCEC. (3) **The face-enrollment migration is `015_face_enrollment.js`, not `012`.** Phase 1 holds `012`, Brief 12 holds `013`, and Brief 11 holds `014`. (4) **Gap C45 is closed.** The `ESCAPE_SHIP_TIME_OFFSET_MIN` table of `D:\projects\tripplanner\host\tools\escape-timeline-drafts.mjs` gained the **2026-10-13** row, two tests pin it, and the server gate passes. Every C45 passage now reads as history. Every citation of that table drops the line range and names the constant, because a line span rots each time the file grows. |

| 13 | 2026-08-15 | **The struck PR 0 pointer is corrected, and it now points instead of restating.** Two statements in it had gone stale. It said the pass condition boots an Android emulator, and it said Phase P runs alone in wave 1. **Phase P runs two stages:** stage 1 needs no device and is the gating exit, and stage 2 needs a physical phone, per prerequisite **PP1**, and gates **PR 6** alone. **Phase P runs beside Phase A depth 1 in wave 1, not alone.** **The emulator cannot boot an `arm64-v8a` image on a Windows x86_64 host**, so the fallback prints `PARTIAL` and exits nonzero; **a `PARTIAL` line is not a broken toolchain**. The four facts the struck section carried are removed, because `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 Phase P now carries all four, and a second copy ages the moment Phase P changes. **The precedence rule is recorded in the section:** the architecture owns the plan, the waves, and the phases; a brief's pull-request plan owns the step list for its own screens. **The count is stated as eleven numbered and ten live**, so a bare count no longer reads as a disagreement. No PR number moves and no design changes. |

| 14 | 2026-08-16 | **The model ownership split is corrected per model, and one licence is corrected.** A Grok session opening Phase P step P.0 found four document defects and routed them to the reviewer. Two of the four touch this brief. **(1) Phase P ships three models, not two.** Rev 12 and `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 both read "the two models", a count left over from the design before **K41** adopted OCEC. **PR 9's file list carried `ocec.onnx` with no ownership annotation**, so it read as a file PR 9 creates. It now carries the same annotation PR 6 carries: **Phase P ships it; this PR consumes it.** So PR 6 consumes `yunet.onnx` and `sface.onnx`, PR 9 consumes `ocec.onnx`, and no pull request in this brief creates a model file. **(2) YuNet is MIT, not Apache 2.0.** The OpenCV Zoo **repository** is Apache 2.0; the `models/face_detection_yunet/` directory carries its own MIT licence file, copyright Shiqi Yu. The rule is recorded in the architecture beside both licence tables: **a licence travels with the artifact, not with the repository it was found in.** SFace was checked the same way and stays Apache 2.0 by its own file, and OCEC stays MIT, so the **K41** cost argument is unchanged. **No PR number moves and no design changes.** Change-log rows DE to DH of `D:\projects\tripplanner\docs\tdd-01-architecture.md` record all four defects. |

| 15 | 2026-09-03 | **W1 closed. Section 4 and section 6 carry measured numbers, and two shipped defects fell out of the measurement.** 413 photographs off Kelby's own camera roll, no new photograph asked of anyone. Section 6's one-in-three estimate becomes **19 disagreements in 41 groups, 46.3%**, against a blind vision-model reference pick — the section says whose pick it is and why it is not Kelby's. Section 4's two thresholds, scaled by proportion from the retired dHash, missed **26 of 74** near-duplicate pairs; they become one measured limit of **64**, and the filename-prefix relaxation is struck because chopping trailing digits off `PXL_<date>_<ms>` leaves a stem every frame from that day shares, so it fired on 62 of 84 pairs while missing the `.MP` motion photos it was written for. The defects: `OcecEyeBackend::isClosed` returned the model's `prob_open` tensor tested the wrong way, so stage 1 promoted blinks and demoted open eyes; and the stage runs on a 64 px thumbnail where YuNet finds a face 8.0% of the time against 60.0% at full size, so across the 41 groups it moved no winner at all. The polarity is fixed and gated against the vendored model's tensor name; the thumbnail size was recorded, not changed, and closed the next day as revision 16. |

| 16 | 2026-09-04 | **D-19 closed: stage 1 reads the frame.** Revision 15 recorded the eye stage as structurally blind and left it that way. `LibraryScan::open()` scored it on `offer.item.thumbnail`, 64 px on the long edge and JPEG 70; the detector letterboxes to **320x320**, so the thumbnail reached YuNet as a 5x upscale and it found a face in 8.0% of frames against 60.0% on the frame. `eyeStageImage()` in `client/capture/EyeState.cpp` now decodes the frame at exactly that 320 px edge — no further, because the letterbox discards the rest — and `client/capture/LibraryScanner.cpp` feeds it, through `LibraryScanner::loadBytes` when enumerate left the bytes empty (**K38**). The second decode is charged **only inside a group of two or more**, because `suggestFrames` on a single input returns that input whatever the flag says: 80 of W1's 413 frames, not 413. Sharpness stays on the thumbnail, deliberately — one group is measured at one scale and W1's 41-group reading was taken there. `tst_eye_state` pins the 320 to the detector source, so a model swap that moves the letterbox fails the gate rather than quietly re-blinding the stage. Section 6 rewritten; the W1 row and revision 15 both say the gap is closed. |

---

*End of Design Brief 15.*

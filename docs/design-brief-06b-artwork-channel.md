# Design: Brief 06b — Artwork Channel (Client Request to Live Image)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 06b — artwork channel |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-13 |
| **Status** | Locked by Kelby 2026-08-13. Revised 2026-08-13 after the review. |
| **Depends on** | Briefs 01–05 and 07–08 on production `:8091`. Brief 06 client shell exists. Brief 08 shipped `artworks`, the prompt library, the style pack, and the dad2023 worker. |
| **Immediate use** | The Today postcard. The client asks PocketBase for art. dad2023 renders. The image returns. |
| **Generation host** | dad2023 (RTX 4070). SERVER-2019 (Quadro P2000) never renders an image. |
| **Numbering** | This brief is **06b**. It is not the old “rest of A01” 06b. |

This document locks what the artwork channel **is**. It is detailed enough that
`D:\projects\tripplanner\docs\build-brief-06b-artwork-channel.md` can be written largely by
transcription.

**Key Decision numbering:** all **K1–K21** below are **Brief 06b** decisions. Cross-brief
references always use the full form, for example **Brief 06 K1** or **Brief 08 K11**.

**Where this brief and Brief 06 or Brief 08 disagree, this brief wins for the artwork
channel only.** Two supersessions are explicit:

- **Brief 06 K1 and Brief 06 K20** (no network) do not apply to C++ under
  `D:\projects\tripplanner\client\src\artwork\`.
- **Brief 08 K11** (a human approves every image) does not apply to this channel.

---

## Overview

Brief 06 painted Today from a fixture. Brief 08 rendered a Halifax postcard on dad2023 and
put the file in the client bundle. The phone still cannot ask for a picture. A new stop has
no path from “this port needs art” to a file on the device.

This brief builds that path and nothing else.

A stop needs art. The client requests a row on PocketBase `:8091`. The dad2023 worker
renders. The worker writes `approved` and attaches the file. The client downloads the file
to app data and Today binds it. If live art already exists for that stop, the client
downloads it and does not generate a second image. If the device is offline, Today shows the
**Brief 08 K19** plate and stamp. The frame is never empty. The image is never broken.

**Default stance (locked):** one narrow channel. PocketBase is the bus. dad2023 is the
renderer. One image per stop. Worker success is approval. QML still computes nothing.
Channel logic tests use fake HTTP. The production transport test uses a local `QTcpServer`.
No store. No installer. No device registration. No full collection sync.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Today hero | Brief 08 `heroSource`: bundle key, then plate, then flat tint. Fixture day is Halifax. |
| Client network | Forbidden today. `D:\projects\tripplanner\client\CMakeLists.txt` raises `FATAL_ERROR` on Network, Http, and WebSockets. `D:\projects\tripplanner\client\tools\verify-ui.ps1` lines 41–65 scan `src`, `qml`, and every `CMakeLists.txt`. The C++ pattern is `QNetwork\|QHttp\|PocketBase\|:8091\|http://\|https://`. The QML pattern is `XMLHttpRequest\|WebSocket\|http://\|https://`. The CMake pattern is `find_package(Qt6.*Network\|Qt6::Network\|Qt6::Http\|http://\|https://`. A CMake line that matches `FATAL_ERROR` is skipped. The pass line is `PASS no-network`. |
| Client data | `D:\projects\tripplanner\client\fixtures\escape_day6.json` → `FixtureTrip` → ViewModels → QML. The day field is `portTitle` (example `"Halifax, Canada"`). `D:\projects\tripplanner\client\src\fixture\TripData.h` has no `country` and no `port_name`. |
| Server `artworks` | Live. Migration `D:\projects\tripplanner\pb\pb_migrations\010_artworks.js`. T1. Partial unique index on `(subject_key, role)` for live statuses. |
| Prompt and style | `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` and the 2026.08.1 pack. `LEGAL_TRANSITIONS` already allows `generating → approved`. Do not reopen the table. |
| Worker | `D:\projects\tripplanner\tools\artwork-worker.mjs` on dad2023. Success already writes `approved` (`D:\projects\tripplanner\tools\artwork-worker-lib.mjs`). Review is not required. Do not write `review`. |
| Review CLI | `D:\projects\tripplanner\tools\artwork-review.mjs`. Brief 08 leftover. Not the happy path here. |
| Export bundle | `D:\projects\tripplanner\tools\export-artwork-bundle.mjs` still feeds the QRC fallback. This brief does not remove it. |

### Pain this brief closes

1. **The client cannot ask.** A new stop has no request path.
2. **The no-network rule blocks the only honest delivery.** Brief 08 named this downloader
   as Stage 5 and left it unbuilt. Worker success already writes `approved`. Review is not a step.

### What this brief is not

The 2026-08-12 Brief 06 map reserved the name **06b** for device registration, the SQLite
store, full PocketBase sync, and the Windows installer. **Kelby 2026-08-13 cuts that map.**
This 06b is the artwork channel only. Those other A01 pieces stay later work under a new
name. Do not build them here.

---

## Goals and non-goals

### Goals

1. **A client request path.** A stop that needs art produces one `artworks` row on `:8091`.
2. **A cache hit.** Live art for that stop is a download, never a second generate.
3. **A closed generate loop.** Worker success writes `approved`. No human step.
4. **A local file.** The client writes the image under app data and `heroSource` returns a
   `file://` path.
5. **An honest offline page.** Plate plus stamp. Never a broken `Image`.
6. **A smallest editor login** that can create an `artworks` row and download the file.
7. **Fake HTTP for channel logic.** The production transport test uses a local
   `QTcpServer`. No live `:8091` in the unit suite.
8. **Qt Network unlocked only for the channel and `tst_artwork_channel`.** QML still has no network and computes nothing.
9. **Gate coverage.** Every seam gets expected, edge, and error tests.

### Non-goals

- Device registration, push tokens, or a device row.
- A SQLite store or a general offline replica.
- Sync of trips, days, occasions, tasks, cash, or documents.
- A Windows installer or a store listing.
- Generation on the phone or on SERVER-2019.
- A talk from the client to ComfyUI.
- A reject UI. Reject is a later feature.
- A change to prompt text, style pack, or `ARTWORK_OF` facts.
- Face or likeness generation.
- Occasion cards in this slice. The channel serves the day postcard role first.

---

## Key decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **This 06b is the artwork channel only.** No store, no installer, no device registration, no full sync. | Kelby 2026-08-13. The old 06b map is cut. |
| **K2** | **The client is the primary requester.** PocketBase `:8091` is the channel. The client creates `requested` rows. Server-side enqueue on day create is later, not this brief. | The traveler (and the desktop look-lock) must be able to ask. |
| **K3** | **dad2023 renders. SERVER-2019 never renders.** The client never calls ComfyUI. | `docs\product-spec.md` §14.3. Same host as **Brief 08 K12**. |
| **K4** | **One image per stop.** A stop is `country` + `port_name` after **K21** parses `portTitle`. The subject key is the existing `days` key from **Brief 08 K5**. The fixture has no `country` or `port_name` keys. | Two days in one port share one postcard. |
| **K5** | **Skip generate when live art exists.** Live art is a row in `approved` or `published` with an image file, for that `subject_key` and `role`. | A cache hit. No second generate. |
| **K6** | **Worker success is approval.** The worker writes `approved` and attaches the file. There is no human step on the happy path. This **supersedes Brief 08 K11** for this channel. Reject stays later. | Kelby 2026-08-13. A successful render is done. |
| **K7** | **Unlock Qt Network for `D:\projects\tripplanner\client\src\artwork\` and `tst_artwork_channel` only.** This **supersedes Brief 06 K1 and Brief 06 K20** for that directory and that test. QML stays off the network. Other C++ stays off the network. | The channel cannot exist without HTTP. The rest of the visual core stays fixture-honest. |
| **K8** | **QML computes nothing.** QML binds `Today.heroSource` and `Today.artworkState`. It does not build a URL, pick a fallback, or call HTTP. | **Brief 06 K7** still holds. |
| **K9** | **Offline uses Brief 08 K19.** Plate plus stamp. Never a broken image. Never a stretched image. In-flight request also shows the plate. | A missing file must not produce an empty frame. |
| **K10** | **Auth is the smallest editor login.** Email and password against `users`. Token stays in memory for the process. No keychain and no disk store in this brief. | T1 create needs an editor. File download needs a member. |
| **K11** | **Channel logic tests use fake HTTP.** The production transport test constructs `QNetworkArtworkTransport` and talks to a local `QTcpServer` on `127.0.0.1` (ephemeral port). No test opens `:8091`. | A unit test that needs the production instance is not a unit test. A local loopback socket is not production. |
| **K12** | **The fixture still supplies `portTitle`.** This brief does not add `country` or `port_name` to the fixture or to `TripData`. The channel parses **K21**, then may read one `days` row so it can set `subject_id` and `scope`. | `assertArtworkSubjectScope` needs a real subject. That one read is not full sync. |
| **K13** | **Downloaded files live in app data**, not in the QRC. Name: `<subject-slug>.<hash8>.webp`. | **Brief 08 K16** product rule. The QRC bundle stays as a fallback. |
| **K14** | **`heroSource` order, first match wins:** (1) local cache file for the stop, (2) Brief 08 bundle entry, (3) `dayKind` plate, (4) empty string so QML paints the flat plate. | Live art wins. The bundle keeps look-lock honest when the channel is off. |
| **K15** | **Test first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error or boundary cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K16** | **Do not build reject.** `artwork-review.mjs` may stay on disk. The client does not call it. | Kelby: reject is later. |
| **K17** | **No hardcoded production URL in client source.** `TP_URL`, `TP_ARTWORK_EMAIL`, and `TP_ARTWORK_PASSWORD` come from the environment. Empty URL means the channel stays idle. | Tests and look-lock must not bake `:8091` into the binary. |
| **K18** | **The existing unique index is the race guard.** The client also checks before create. A second live row for one `(subject_key, role)` is a defect. | `idx_artworks_live` from Brief 08. |
| **K19** | **In-flight `heroSource` is the plate.** The property swaps to `file://` only after a successful local write. | Prevents `Image.Error` while the file is absent. |
| **K20** | **WebSockets stay forbidden.** Unlock `Qt6::Network` only. | This channel is request, poll, and file GET. It is not a socket. |
| **K21** | **Parse `portTitle` at the last comma.** Trim both sides. Left is `port_name`. Right is `country`. No comma: `port_name` is the full trimmed title and `country` is empty. Keep original case. Do not send stamp uppercase. Do not rewrite the fixture. | `ARTWORK_OF.days.subjectKey` is `[country, port_name]`. `TripData` has `portTitle` only. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart LR
  subgraph phone [Qt client]
    Fix[FixtureTrip day facts]
    VM[TodayViewModel]
    Ch[ArtworkChannel]
    Cache[app data artwork files]
    QML[JournalPhoto.qml]
  end

  subgraph server [SERVER-2019 :8091]
    Days[days]
    Art[artworks]
    Hook[artwork.pb.js]
  end

  subgraph gen [dad2023]
    Worker[artwork-worker.mjs]
    Comfy[ComfyUI]
  end

  Fix --> VM
  VM --> Ch
  Ch -->|auth create list file GET| Art
  Ch -->|one filtered list| Days
  Hook --> Art
  Worker -->|poll lease upload approved| Art
  Worker --> Comfy
  Ch --> Cache
  Cache --> VM
  VM -->|heroSource artworkState| QML
```

The client talks only to PocketBase. The worker talks to PocketBase and to ComfyUI on
dad2023. QML talks to no host.

### What a stop is

A stop is one pair `(country, port_name)` on a server `days` row.
The fixture does not store those keys. `TripData` has `portTitle` only.
The client parses `portTitle` with **K21**, then filters `days` on the parsed pair.

| `portTitle` | `port_name` | `country` | `subject_key` |
|---|---|---|---|
| `Halifax, Canada` | `Halifax` | `Canada` | `days:canada/halifax` |
| `Sydney NS, Canada` | `Sydney NS` | `Canada` | `days:canada/sydney-ns` |
| `Ponta Delgada, Portugal` | `Ponta Delgada` | `Portugal` | `days:portugal/ponta-delgada` |
| `Gibraltar, UK territory` | `Gibraltar` | `UK territory` | `days:uk-territory/gibraltar` |
| `Atlantic` | `Atlantic` | (empty) | do not request |
| `Atlantic crossing` | `Atlantic crossing` | (empty) | do not request |
| `Foo, Bar, Baz` | `Foo, Bar` | `Baz` | last comma only |

The stamp in `TodayViewModel` splits on the first comma and uppercases the parts.
That is display only. The channel does not send `HALIFAX`.

`subjectKey()` in `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` already builds
the slug from `country` and `port_name`. The client does not invent a second key format.
It reads `subject_key` from the row it finds, or it asks the server create hook to stamp it.

Empty `country` after **K21** means no request. A sea day uses **K14** tiers 2–4.

### Live art

A row is live art when all of these are true:

1. `subject_key` matches the stop.
2. `role` is `postcard`.
3. `status` is `approved` or `published`.
4. The `image` file field is non-empty.

`requested` and `generating` are in-flight, not live. The client waits. It does not create
a second row. `failed`, `rejected`, and `superseded` are not live. A later retry is a new
row with `supersedes` set. This brief does not auto-retry. A failed stop stays on the plate
until a person or a later brief retries.

### Client request sequence

`ArtworkChannel::ensurePostcard()` runs when Today has a port stop and the channel is
configured (`TP_URL` non-empty). One sequence:

1. **Idle check.** If `TP_URL` or the password is empty, stop. `artworkState` is `idle`.
   `heroSource` uses **K14** tiers 2–4.
2. **Auth.** `POST /api/collections/users/auth-with-password` with
   `{ "identity": email, "password": password }`. Store `token` in memory. On auth fail,
   `artworkState` is `failed`. Stay on the plate.
3. **Parse, then find the day.** Parse `portTitle` with **K21**. If `country` is empty,
   stop. Stay `idle`. Else `GET /api/collections/days/records` with
   `country = "<parsed country>" && port_name = "<parsed port_name>"`, `perPage=1`.
   Pin: `"Halifax, Canada"` → `country = "Canada" && port_name = "Halifax"`.
   Use the first row. Read `id` and `scope`. On zero rows, `artworkState` is `failed`.
   Stay on the plate. This is the only non-artwork read.
4. **Find live or in-flight art.** `GET /api/collections/artworks/records` filtered by
   `subject_key` and `role`, newest first. Classify:
   - live → download if the cache misses, then `ready`.
   - in-flight (`requested` or `generating`) → poll. Do not create.
   - none, or only terminal rows → create.
5. **Create.** `POST /api/collections/artworks/records` with
   `scope`, `created_by` (auth user id), `subject_collection: "days"`, `subject_id`,
   `role: "postcard"`, `status: "requested"`. The hook stamps prompt, hash, versions, and
   `subject_key`. On unique-index conflict, re-list and treat as in-flight or live.
6. **Poll.** Re-list that row on a fixed 5 second interval until `approved` or `published`
   with a file, or until `failed` / `rejected`, or until 15 minutes pass. Then stop.
7. **Download.** `GET /api/files/artworks/{id}/{filename}` with the bearer token. Write
   bytes to app data. Verify size > 0. Then set `heroSource` to the `file://` path.

QML never runs this sequence. The ViewModel calls the channel. The channel emits change
signals. The ViewModel updates two properties.

### `artworkState` values

| Value | Meaning | `heroSource` |
|---|---|---|
| `idle` | Channel off (no URL or no password) | Bundle or plate |
| `checking` | Auth or lookup in progress | Plate (or cache if already on disk) |
| `requesting` | Create sent, or poll of `requested` / `generating` | Plate (or cache) |
| `ready` | Local file written, or cache hit | `file://` path |
| `offline` | Transport reports no network after a real attempt | Cache or plate |
| `failed` | Auth fail, no day, create 4xx, worker `failed`, or poll timeout | Cache or plate |

No new user-facing sentence is required. Word budget does not change. The state exists so
tests and a later chrome chip can read it. Today may ignore it in QML.

### Local cache

Directory: the Qt app-data location, subfolder `artwork/`.

```
<AppData>/TripPlanner/artwork/
  manifest.json
  canada-halifax.<hash8>.webp
```

`manifest.json` maps `subject_key` + `role` to `{ "file", "w", "h", "sha256", "artwork_id" }`.
A cache hit is: the file exists and the sha256 matches the live row (when the row was seen)
or matches the stored manifest (when offline). A mismatch deletes the file and re-downloads
when online.

**Brief 08 K18** file-name rule still holds. A changed image is a changed name.

### Auth default (locked)

| Item | Default |
|---|---|
| Method | PocketBase email / password |
| Collection | `users` |
| Email | `artwork-client@tripplanner.local` |
| Password | Environment `TP_ARTWORK_PASSWORD` only. Never in git. Never in QML. |
| URL | Environment `TP_URL`. No compiled default. |
| Email override | Environment `TP_ARTWORK_EMAIL`. Default is the address above. |
| Rights | Editor and member on the trip scope that owns the Escape days |
| Token | In-memory on `ArtworkChannel`. Dropped on process exit. |
| Seed | `D:\projects\tripplanner\tools\seed-artwork-client.mjs` creates the user and adds it to `scope.editors` and `scope.members`. It uses `TP_ADMIN_EMAIL` and `TP_ADMIN_PASSWORD`. It is idempotent. |

This is the smallest login that can create an `artworks` row and download a protected file.
A member-only user cannot create. A superuser is break-glass and is not the client identity.

Look-lock and a desktop run set the three environment variables. If they are unset, Today
behaves as Brief 06 plus the Brief 08 bundle. That is the idle path.

### Lifecycle (server)

The table is already legal. Do not reopen it. Review is not required.

```
requested  -> generating | failed
generating -> review | approved | failed | requested   (requested only on lease expiry)
review     -> approved | rejected
approved   -> published
published  -> superseded
```

`generating → approved` is already true in
`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` (`LEGAL_TRANSITIONS`).
`D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js` already pins it.
The worker already writes `approved`. Provenance must still be complete
(**Brief 08 K14**). The image file must be present.

`generating → review` stays legal so the old CLI path does not become an illegal write.
The worker does not write `review`.

`artwork-review.mjs` stays. This brief does not call it. Reject is later.

### What does not move

- `ARTWORK_OF` for `days`.
- Prompt assembly and the style pack.
- ComfyUI graphs and `sdxl-comfyui`.
- The QRC bundle and the four plates. They remain **K14** fallbacks.
- Collection rules. `artworks` stays T1.
- The unique index.

---

## API and interface changes

### No new collection

Collection count stays at the Brief 08 number. No new migration.
`generating → approved` is already legal. Do not edit
`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` for this edge.
No schema field is added.

### Worker

`D:\projects\tripplanner\tools\artwork-worker-lib.mjs` already writes `status = "approved"`
on bytes. Do not reopen that write. Do not write `review`. Still upload the file. Still
write the provenance fields. A zero-byte or wrong-size result still writes `failed`.

### Client types

New directory: `D:\projects\tripplanner\client\src\artwork\`.

| Type | Role |
|---|---|
| `ArtworkTransport` | Abstract GET/POST. Production uses `QNetworkAccessManager`. Tests use `FakeArtworkTransport`. |
| `ArtworkChannel` | Auth, find day, find art, create, poll, download. No QML. No prompt logic. |
| `ArtworkCache` | App-data directory, manifest, sha256, `file://` path. |

`TodayViewModel` gains:

```
Q_PROPERTY(QString heroSource READ heroSource NOTIFY journalChanged)
Q_PROPERTY(QString artworkState READ artworkState NOTIFY artworkStateChanged)
```

`heroSource` already exists from Brief 08. This brief changes its resolution to **K14**.
`artworkState` is new.

QML: `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` still binds
`source: Today.heroSource`. It gains no URL logic.

### Environment

| Name | Required for | Default |
|---|---|---|
| `TP_URL` | Channel on | empty (idle) |
| `TP_ARTWORK_EMAIL` | Channel on | `artwork-client@tripplanner.local` |
| `TP_ARTWORK_PASSWORD` | Channel on | empty (idle) |

Channel logic tests set `TP_URL` to a fake origin such as `http://artwork-channel.test`
and inject `FakeArtworkTransport`. They do not send packets.
`D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp` constructs
`QNetworkArtworkTransport` and talks to a local `QTcpServer` on `127.0.0.1`.
It never opens `:8091`.

---

## Alternatives considered

| Alternative | Verdict |
|---|---|
| **Keep Brief 06 no-network and export only** | Reject. Kelby 2026-08-13: the client talks to PocketBase. |
| **Build full 06b (store, installer, registration)** | Reject. Narrow channel only. |
| **Client talks to ComfyUI** | Reject. dad2023 and the worker stay the renderer. |
| **Keep human approve** | Reject. **K6**. Worker success is done. |
| **One image per day id** | Reject. One image per stop (`country` + `port_name`). |
| **Member-only login** | Reject. T1 create needs an editor. |
| **Persist the token to disk** | Reject for this brief. No store. |
| **Hardcode `:8091` in CMake or source** | Reject. **K17**. |
| **QML `XMLHttpRequest`** | Reject. QML computes nothing and stays off the network. |
| **Live `:8091` in CTest** | Reject. **K11**. |
| **Auto-retry on `failed`** | Reject. A retry is a new row. This brief does not create it. |

---

## Test plan by seam

Every seam gets expected cases, edge cases, and error or boundary cases. Client tests are
CTest. Server tests that change with **K6** join the explicit list in
`D:\projects\tripplanner\tools\verify.ps1`.

### Seam 1 — fake transport (`client\tests\tst_artwork_transport.cpp`)

| Case | Expect |
|---|---|
| Scripted 200 JSON | Channel parses the body |
| Scripted 401 | Auth fail, no throw |
| Scripted 400 with PocketBase error JSON | Named fail, no throw |
| Scripted timeout / no reply | `offline` or `failed`, no throw |
| Zero-length body on file GET | Download fails, cache unchanged |
| This file does not include `QNetworkAccessManager` | Compile-time / type assert |

### Seam 1b — production transport (`client\tests\tst_artwork_channel.cpp`)

Register `tst_artwork_channel` / `tst_artwork_channel.exe` in
`D:\projects\tripplanner\client\tests\CMakeLists.txt`. Link `Qt6::Network` on that
target. The test constructs the real `QNetworkArtworkTransport`. It talks to a local
`QTcpServer` on `127.0.0.1` with an ephemeral port. It never opens `:8091`.

| Case | Kind | Expect |
|---|---|---|
| GET list 200 JSON | expected | Body parsed. No throw |
| POST create 200 JSON | expected | Body parsed. No throw |
| GET file 200 with bytes | expected | Bytes match. Size > 0 |
| GET list 200 empty `items` | edge | Empty list. No throw |
| GET file 200 zero-length body | edge | Download fails. Cache unchanged |
| GET or POST 401 | error | Status 401. No throw |
| POST 400 unique-index JSON | error | Body available. No throw |
| No listener / timeout | error | `offline` or `failed`. No throw |
| Server port is not 8091 | boundary | Bind `127.0.0.1` ephemeral only |

### Seam 2 — editor login (`client\tests\tst_artwork_channel.cpp`)

| Case | Expect |
|---|---|
| Valid identity and password | Token stored in memory |
| Wrong password (401) | `artworkState == failed`, token empty |
| Empty password or empty URL | Channel stays `idle`, zero HTTP calls |
| Second `ensurePostcard` with a token | No second auth POST |

### Seam 3 — live-art lookup and skip (`tst_artwork_channel.cpp`)

| Case | Expect |
|---|---|
| Live row with file | No create POST. Download GET. Cache write. `ready` |
| In-flight `requested` | No create POST. Poll starts |
| In-flight `generating` | No create POST. Poll starts |
| Only a `failed` row | Create POST of a new `requested` row |
| Zero artwork rows | Create POST |
| Unique-index 400 on create | Re-list. Treat as live or in-flight. No crash |

### Seam 4 — day lookup and `portTitle` parse (`tst_artwork_channel.cpp`)

| Case | Expect |
|---|---|
| One matching day | Uses that `id` and `scope` on create |
| Zero days | `failed`, no create |
| Two days same port | Uses the first. Still one artwork key |
| `"Halifax, Canada"` | `country=Canada`, `port_name=Halifax`. Filter uses that pair. Not `HALIFAX` |
| `"Sydney NS, Canada"` | `country=Canada`, `port_name=Sydney NS` |
| `"Ponta Delgada, Portugal"` | `country=Portugal`, `port_name=Ponta Delgada` |
| `"Atlantic"` / `"Atlantic crossing"` | `country` empty. `port_name` is the full title. No request |
| `"Foo, Bar, Baz"` | last comma: `port_name=Foo, Bar`, `country=Baz` |
| Fixture / `TripData` have no `country` or `port_name` keys | Parse `portTitle` only. Pin in `tst_fixture_trip.cpp` that `portTitle` is the field |

### Seam 5 — download and cache (`client\tests\tst_artwork_cache.cpp`)

| Case | Expect |
|---|---|
| Bytes + sha256 | File on disk. Manifest entry. `file://` path |
| Second call, file present, hash matches | No file GET |
| Hash mismatch | File deleted. Next online pass re-downloads |
| Empty bytes | Fail. No manifest entry |
| Missing directory | Cache creates it |

### Seam 6 — `heroSource` (**K14**) (`client\tests\tst_today_view_model.cpp`)

| Case | Expect |
|---|---|
| Cache file present | `file://` path |
| No cache, bundle key present | `qrc:` bundle path |
| No cache, no bundle, `dayKind` known | Plate path |
| Nothing known | Empty string |
| In-flight, no cache | Plate or bundle, never empty `Image` error path |
| Channel `failed` | Same fallback as idle |

### Seam 7 — ViewModel to QML (`client\tests\qml\tst_journal_photo.qml`)

| Case | Expect |
|---|---|
| `Image.source` equals the resolved `heroSource` string value | Pass |
| `status !== Image.Error` for plate and for a real local file | Pass |
| QML source contains no `http://` and no `:8091` | Gate grep |

Do not assert `source === Today.heroSource` as a self-binding tautology without also
pinning the resolved string.

### Seam 8 — worker writes `approved` (`tests\artwork\worker_queue.test.js`)

Already green. Do not reopen.

| Case | Expect |
|---|---|
| Provider returns bytes | Row status is `approved`, file attached, provenance filled |
| Provider throws | `failed` |
| Zero bytes | `failed`, no file |

### Seam 9 — status table (`tests\artwork\prompt_resolve.test.js`)

Already green in `D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js`.
Do not add `prompt.test.js`. That file does not exist. The gate lists
`prompt_facts.test.js`, `prompt_resolve.test.js`, and `prompt_fill.test.js`.

| Case | Expect |
|---|---|
| `generating` → `approved` | `nextStatusAllowed` true (already pinned) |
| `generating` → `review` | Still true |
| `requested` → `approved` | Still false |
| Incomplete provenance on `approved` | Hook refuses. Worker only writes `approved` after it has the eight fields and the file |

### Seam 10 — gate greps (`client\tools\verify-ui.ps1`)

Align with the live script at lines 41–65. Do not drop `https://`.

| Case | Expect |
|---|---|
| `QNetwork` / `QHttp` under `client\src\artwork\` | Allowed |
| `QNetwork` in `client\tests\tst_artwork_channel.cpp` | Allowed |
| `QNetwork` under any other `client\src\` path | Gate fail |
| QML: `XMLHttpRequest`, `WebSocket`, `http://`, `https://`, `QNetwork`, `:8091` | Gate fail |
| C++ `src` and artwork: `:8091`, `100.102.12.105`, `http://`, `https://` | Gate fail |
| CMake: `Qt6::Network` / `find_package(Qt6.*Network` on the artwork-linked target | Allowed |
| CMake: `https://` outside a `FATAL_ERROR` line | Gate fail (keep the live CMake grep) |
| CMake: `Qt6::WebSockets` or `Qt6::Http` without `FATAL_ERROR` | Gate fail |
| `QNetworkArtworkTransport.cpp` never constructed | Gate fail (coverage: every `client\src\*.cpp` except `main.cpp` must load) |

---

## Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

1. Keep the artwork test files from Brief 08.
2. Do not remove `tests/artwork/worker_queue.test.js`. That file now pins `approved`.
3. Collection count does not move.
4. File stays ASCII only.

### `D:\projects\tripplanner\client\CMakeLists.txt`

1. Remove the `FATAL_ERROR` on the Network module only. Keep `FATAL_ERROR` on WebSockets.
2. Link `Qt6::Network` to the target that compiles `client\src\artwork\`.
3. `D:\projects\tripplanner\client\tests\CMakeLists.txt` registers `tst_artwork_channel`
   and links `Qt6::Network` on that test only.
4. Keep the rest of the QRC bundle.

### `D:\projects\tripplanner\client\tools\verify-ui.ps1`

The live script greps three trees (lines 41–65) and prints `PASS no-network`. Change that
block. Do not drop `https://`.

1. **QML** (`client\qml\**\*.qml`): keep the live forbid list
   `XMLHttpRequest|WebSocket|http://|https://`. Also fail on `QNetwork` and `:8091`.
2. **C++ outside artwork** (`client\src\**\*.{h,cpp}` except `client\src\artwork\`):
   keep the live pattern `QNetwork|QHttp|PocketBase|:8091|http://|https://`.
3. **C++ inside artwork** (`client\src\artwork\`): allow `QNetwork` and `QHttp`.
   Still fail on `:8091`, `100.102.12.105`, `http://`, `https://`, `PocketBase`.
4. **Production transport test** (`client\tests\tst_artwork_channel.cpp`): allow
   `QNetwork`. Still fail on `:8091`.
5. **CMake** (every `CMakeLists.txt`): keep the live pattern
   `find_package(Qt6.*Network|Qt6::Network|Qt6::Http|http://|https://`.
   Skip a line that matches `FATAL_ERROR`. After the unlock, also skip a
   `Qt6::Network` / `find_package(Qt6.*Network` hit on the artwork-linked target
   and on `tst_artwork_channel`. Still fail `https://` and `Qt6::Http` /
   WebSockets outside `FATAL_ERROR`.
6. Keep fixture-label, word-budget, and contrast checks.
7. `tst_artwork_channel` must construct `QNetworkArtworkTransport` so
   `QNetworkArtworkTransport.cpp` loads. The coverage floor (lines 348–360) fails
   closed if that file is never loaded.
8. Keep the pass line `PASS no-network` for the remaining forbids.

---

## Security and privacy

| Concern | Severity | Mitigation |
|---|---|---|
| Client holds an editor password | Medium | Env only. Never QML. Never git. Token not on disk |
| Editor can write other T1 collections | Medium | Accept for this smallest login. A narrower rule is later work |
| Artwork facts leave the phone | Low | Client sends ids and role. The hook resolves the prompt from the subject. The `facts` allow list still holds |
| A third-party vendor sees a prompt | Low | Providers stay on dad2023 (**K3**) |
| A broken URL paints a broken image | Medium | **K9** **K19**. Plate until a local file exists |
| Tests hit production | High | **K11**. Fake transport. Gate forbids hardcoded `:8091` |

---

## Observability

| Signal | Where |
|---|---|
| `artworkState` | ViewModel property. Tests read it. |
| Channel log | One qInfo line per auth, create, skip, download, fail. No prompt text in the log. |
| Worker line | Unchanged shape. Result text is now `approved` on success. |
| UI gate | Split network greps. New CTest names in the PASS line. |

---

## Open questions

| # | Question | Default if Kelby says nothing |
|---|---|---|
| **Q1** | Editor identity: new `artwork-client@tripplanner.local`, or reuse an existing Escape seed editor? | **Locked here.** New dedicated user. Seed script is idempotent. |
| **Q2** | Persist the token across process restarts? | No. In-memory only. |
| **Q3** | Auto-retry a `failed` row? | No. Plate. Retry is later. |
| **Q4** | Occasion cards on this channel? | No. Postcard on `days` only. |
| **Q5** | Poll interval and timeout? | 5 seconds. 15 minutes. Then `failed` and plate. |

No open question blocks the build brief.

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\CLAUDE.md` | TDD, coverage, PowerShell wrapper |
| `D:\projects\tripplanner\docs\product-spec.md` §14.3 | dad2023 renders |
| `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` | Brief 06 K1, K7, K20 |
| `D:\projects\tripplanner\docs\build-brief-06-ui-appearance.md` | Old 06b map this brief cuts |
| `D:\projects\tripplanner\docs\design-brief-08-artwork.md` | Brief 08 K5, K11, K12, K16, K19 |
| `D:\projects\tripplanner\docs\build-brief-08-artwork.md` | Worker, unique index, `heroSource`, Stage 5 |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1 create and view |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Network `FATAL_ERROR` to remove |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Greps to split |
| `D:\projects\tripplanner\docs\build-brief-06b-artwork-channel.md` | The work order. Locked **K1–K21** |

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-13 | Initial lock from Kelby: client request, dad2023 render, one image per stop, no human approve, narrow channel, fake HTTP, K19 offline |
| 1 | 2026-08-13 | **K21** last-comma `portTitle` parse. Production transport test on `QTcpServer`. Worker `approved` already shipped. Test files named as they exist. |

---

*End of Design Brief 06b.*

# Build Brief 06b — Artwork Channel (Client Request, Worker Approve, File Back)

**For:** the assistant writing the code
**Status:** ready to build
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Written:** 2026-08-13
**Depends on:** Briefs 01–05 and 07–08 on production `:8091`. Brief 06 client shell exists.
  Brief 08 shipped `artworks`, the prompt library, the style pack, and the dad2023 worker.
**Design:** `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` (authoritative
  for locked decisions **Brief 06b K1–K21**)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins**.

**Key Decision numbering:** every **K\*** below is a **Brief 06b** decision. Cross-brief
references always use the full form, for example **Brief 06 K1** or **Brief 08 K11**. Do not
renumber.

**Read `D:\projects\tripplanner\CLAUDE.md` first.** Its rules govern this brief: test first,
99% line coverage and 95% branch coverage, one explicit test list in each gate, and every
shell command through `powershell.exe -NoProfile -ExecutionPolicy Bypass`.

**Two supersessions, for this channel only:**

- **Brief 06 K1 and Brief 06 K20** (no network) do not apply to
  `D:\projects\tripplanner\client\src\artwork\`.
- **Brief 08 K11** (human approve) does not apply. Worker success writes `approved`.

---

## 1. What you are building

A narrow artwork channel. A stop needs art. The Qt client requests a row on PocketBase.
dad2023 generates the image. The image returns to the server and then to the client.

```
Today has a port stop
  -> ArtworkChannel          editor login, find day, find live art, create or wait, download
  -> PocketBase :8091        artworks row, T1
  -> artwork-worker.mjs      dad2023, lease, ComfyUI, status = approved
  -> app data file           <slug>.<hash8>.webp
  -> TodayViewModel          heroSource = file://  or Brief 08 K19 plate
  -> JournalPhoto.qml        binds source, computes nothing
```

**Scope of this brief:**

1. Unlock `Qt6::Network` for `D:\projects\tripplanner\client\src\artwork\` only.
2. Split the no-network greps in `D:\projects\tripplanner\client\tools\verify-ui.ps1`.
3. One C++ channel: auth, one day read, live-art lookup, create, poll, download, cache.
4. Fake HTTP in every unit test. Never a live socket to `:8091` in CTest.
5. Worker already writes `approved` on success. Review is not required. Do not reopen.
6. `nextStatusAllowed("generating", "approved")` is already true. Provenance still required. Do not reopen.
7. `heroSource` prefers the local cache file, then the Brief 08 bundle, then the plate.
8. One idempotent seed script for the editor user.
9. Test coverage of every seam: expected, edge, and error or boundary.

**Not in this brief:**

- Device registration, SQLite store, full collection sync, Windows installer.
- Client talk to ComfyUI.
- Reject UI.
- Occasion cards.
- Auto-retry of `failed` rows.
- A new collection or a new field.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

Brief 08 can render a postcard and can export a bundle. The phone still cannot ask. A
successful render already writes `approved`. Kelby 2026-08-13 closed the approve gap.
This slice still must let the client talk to PocketBase.

This slice must ship:

1. A desktop run with `TP_URL`, `TP_ARTWORK_EMAIL`, and `TP_ARTWORK_PASSWORD` set can
   request Halifax art, wait for the worker, and show a `file://` postcard.
2. A second run against live art downloads (or cache-hits) and does not create a second
   generate.
3. A run with those env vars unset looks like Brief 06 plus the Brief 08 bundle.
4. Offline and failure use the plate and stamp. Never `Image.Error` from a missing file.
5. Both gates green. Unit tests never call live `:8091`.

---

## 3. State as of this brief — verified 2026-08-13

| Item | State |
|---|---|
| Server `artworks` | Live. `D:\projects\tripplanner\pb\pb_migrations\010_artworks.js`. T1. Unique index `idx_artworks_live` on `(subject_key, role)` where status in `requested`, `generating`, `review`, `approved` |
| Prompt lib | `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js`. `LEGAL_TRANSITIONS` already allows `generating → approved` and `generating → review`. `D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js` already pins both. Do not reopen |
| Hook | `D:\projects\tripplanner\pb\pb_hooks\artwork.pb.js`. Thin. Freezes provenance at `approved` |
| Worker | `D:\projects\tripplanner\tools\artwork-worker-lib.mjs` already writes `approved` on bytes. `D:\projects\tripplanner\tests\artwork\worker_queue.test.js` already expects `approved`. Review is not required. Do not write `review` |
| Review CLI | `D:\projects\tripplanner\tools\artwork-review.mjs` exists. This brief does not call it |
| Client network | `D:\projects\tripplanner\client\CMakeLists.txt` `FATAL_ERROR` on Network / Http / WebSockets |
| Client greps | `D:\projects\tripplanner\client\tools\verify-ui.ps1` lines 41–65. C++ `src`: `QNetwork\|QHttp\|PocketBase\|:8091\|http://\|https://`. QML: `XMLHttpRequest\|WebSocket\|http://\|https://`. Every `CMakeLists.txt`: `find_package(Qt6.*Network\|Qt6::Network\|Qt6::Http\|http://\|https://` except a `FATAL_ERROR` line. Pass line: `PASS no-network`. Coverage lines 348–360 fail if any `client\src\*.cpp` except `main.cpp` is never loaded |
| Client hero | `TodayViewModel::heroSource` from Brief 08: bundle, plate, empty |
| Fixture | `D:\projects\tripplanner\client\fixtures\escape_day6.json` stores `portTitle` (example `"Halifax, Canada"`). `D:\projects\tripplanner\client\src\fixture\TripData.h` has `portTitle` only. No `country`. No `port_name` |
| QML | `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` binds `Today.heroSource` |
| Generation host | dad2023, RTX 4070, ComfyUI. SERVER-2019 never renders |

Do not guess gate counts. Run each gate and read the line.

---

## 4. Locked product rules (do not "improve")

1. **Test first, always.** Write the failing test. Run it. See it fail. Then write the code.
2. **Artwork channel only.** No store, no installer, no device registration, no full sync
   (**K1**).
3. **The client is the requester.** PocketBase is the bus (**K2**). Do not enqueue on day
   create in this brief.
4. **dad2023 renders.** The client never calls ComfyUI (**K3**).
5. **One image per stop.** Stop = `country` + `port_name` after **K21** parses
   `portTitle`. The fixture has no `country` or `port_name` keys. Key = existing
   `days` subject key (**K4**, **K21**).
6. **Skip generate when live art exists.** Live = `approved` or `published` plus a file
   (**K5**).
7. **Worker success = `approved`.** No human step. Reject is later (**K6**, **K16**).
8. **Qt Network only under `D:\projects\tripplanner\client\src\artwork\` and
    `tst_artwork_channel`.** QML stays off the network. Other C++ stays off the
    network. WebSockets stay forbidden (**K7**, **K20**).
9. **QML computes nothing** (**K8**).
10. **Offline is Brief 08 K19.** Plate plus stamp. Never a broken image (**K9**, **K19**).
11. **Auth is email / password.** Default identity `artwork-client@tripplanner.local`.
    Password from `TP_ARTWORK_PASSWORD`. Token in memory only (**K10**).
12. **Channel logic tests use `FakeArtworkTransport`.** The production transport test
    constructs `QNetworkArtworkTransport` and talks to a local `QTcpServer` on
    `127.0.0.1` (ephemeral port). No test opens `:8091` (**K11**).
13. **No hardcoded `TP_URL` default** and no hardcoded `:8091` or `100.102.12.105` in
    `D:\projects\tripplanner\client\src\` or `D:\projects\tripplanner\client\qml\` (**K17**).
14. **Empty `TP_URL` or empty password = idle.** Today uses the bundle or the plate.
15. **In-flight `heroSource` is the plate or the bundle**, never an empty remote URL
    (**K19**).
16. **`D:\projects\tripplanner\tools\verify.ps1` stays ASCII** and keeps an explicit test
    list. Never switch it to a glob.
17. **Do not change prompt text, the style pack, or `ARTWORK_OF` facts.**
18. **Do not add a collection or a field.** Do not reopen the status table or the
    worker success write.

---

## 5. The model (short)

```
fixture day (portTitle, dayKind, artworkKey)
   -> K21 parse portTitle at last comma -> country + port_name
   -> TodayViewModel.ensureArtwork()
   -> ArtworkChannel
        auth-with-password
        GET days?filter=country && port_name   (parsed pair, one page, first row)
        GET artworks?filter=subject_key && role
        if live     -> download if cache miss
        if in-flight -> poll
        if none     -> POST artworks status=requested
        poll until approved|published|failed|timeout
        GET /api/files/artworks/{id}/{file}
        ArtworkCache.write
   -> heroSource = file:// | qrc bundle | plate | ""
   -> JournalPhoto.qml source: Today.heroSource

dad2023 worker (unchanged poll/lease/ComfyUI)
   on bytes -> status = approved   (already shipped; do not reopen; do not write review)
```

### Live vs in-flight vs terminal

| Status | Class | Client action |
|---|---|---|
| `approved`, `published` | live (file required) | Download or cache hit. No create |
| `requested`, `generating` | in-flight | Poll. No create |
| `review` | treat as in-flight | Poll. A stale Brief 08 row may still sit here |
| `failed`, `rejected`, `superseded` | terminal | Create a new `requested` row only when no live and no in-flight row exists. This brief does **not** set `supersedes` and does **not** auto-retry a row this process just saw fail |

If the poll of a row this process created ends in `failed` or in timeout, leave the plate.
Do not POST a second row in the same `ensurePostcard` call.

### Lifecycle (server)

Legal transitions. No others.

```
requested  -> generating | failed
generating -> review | approved | failed | requested
review     -> approved | rejected
approved   -> published
published  -> superseded
```

`generating → approved` is already legal. The worker already uses it. Provenance must be
complete. `requested → approved` stays illegal. Do not reopen.

---

## 6. Auth and the editor user

### 6.1 Defaults

| Item | Value |
|---|---|
| Method | `POST /api/collections/users/auth-with-password` |
| Body | `{ "identity": "<email>", "password": "<password>" }` |
| Email | `TP_ARTWORK_EMAIL`, else `artwork-client@tripplanner.local` |
| Password | `TP_ARTWORK_PASSWORD`. Empty means idle |
| URL | `TP_URL`. Empty means idle. No compiled fallback |
| Token | `Authorization: Bearer <token>` on later calls |
| Storage | Memory on `ArtworkChannel`. Not disk |

The user must be an editor and a member of the trip scope. T1 create needs editor. File
GET needs view (member).

### 6.2 Seed script

`D:\projects\tripplanner\tools\seed-artwork-client.mjs`.

- Uses `TP_ADMIN_EMAIL`, `TP_ADMIN_PASSWORD`, `TP_URL`.
- Creates `artwork-client@tripplanner.local` if missing.
- Sets the password from `TP_ARTWORK_PASSWORD` (required for seed).
- Adds the user to `scope.members` and `scope.editors` of the Escape trip scope.
- Idempotent. Safe to run twice.
- Not called by unit tests. Not called by `verify.ps1`.
- Export a pure `planSeed(existingUsers, existingScopes, email)` so
  `D:\projects\tripplanner\tests\artwork\seed_client.test.js` can pin add-vs-skip without
  a live server.

---

## 7. Client types

All new production C++ lives under `D:\projects\tripplanner\client\src\artwork\`.

### 7.1 `ArtworkTransport`

Abstract HTTP. Two methods are enough:

```
struct ArtworkReply { int status = 0; QByteArray body; QString error; };

class ArtworkTransport {
public:
  virtual ~ArtworkTransport();
  virtual ArtworkReply get(const QUrl &url, const QString &bearer) = 0;
  virtual ArtworkReply post(const QUrl &url, const QString &bearer,
                            const QByteArray &json) = 0;
};
```

`QNetworkArtworkTransport` is the production type. It uses `QNetworkAccessManager`.
It is the only production type allowed to include Qt Network headers. It lives in
`D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.cpp`.

`FakeArtworkTransport` lives in the test tree
`D:\projects\tripplanner\client\tests\fake\FakeArtworkTransport.h`. It returns scripted
replies keyed by method + path. It never opens a socket.

`ArtworkChannel` takes `ArtworkTransport&`. Channel logic tests pass the fake. The app
passes the QNetwork type.

`D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp` constructs the real
`QNetworkArtworkTransport`. It talks to a local `QTcpServer` on `127.0.0.1` with an
ephemeral port. Register that binary as `tst_artwork_channel` /
`tst_artwork_channel.exe` in `D:\projects\tripplanner\client\tests\CMakeLists.txt`.
Link `Qt6::Network` on that test. It never opens `:8091`. If no test constructs this
type, `verify-ui.ps1` lines 348–360 fail closed (`QNetworkArtworkTransport.cpp` never
loaded).

### 7.2 `ArtworkCache`

`D:\projects\tripplanner\client\src\artwork\ArtworkCache.h` and `.cpp`.

- Root: `QStandardPaths::AppDataLocation` + `/artwork/`. Tests pass a temp path.
- `write(key, role, bytes, sha256, artworkId, w, h) -> QString path`
- `pathIfFresh(key, role, expectedSha256) -> QString` (empty if miss or mismatch)
- `fileUrl(path) -> QString` as `file://` with a real local file
- Manifest shape:

```json
{
  "entries": {
    "days:canada/halifax|postcard": {
      "file": "canada-halifax.7f3a91c2.webp",
      "w": 1080,
      "h": 720,
      "sha256": "…",
      "artwork_id": "…"
    }
  }
}
```

Reject zero-length bytes. Do not write a manifest entry in that case.

### 7.3 `ArtworkChannel`

`D:\projects\tripplanner\client\src\artwork\ArtworkChannel.h` and `.cpp`.

Inputs, all settable by the ViewModel or by tests:

- `baseUrl` (from `TP_URL`)
- `email`
- `password`
- `portTitle` (from `TripData.portTitle`; the fixture has no `country` or `port_name`)
- `pollIntervalMs` default 5000
- `pollTimeoutMs` default 900000

**K21 parse (locked).** Split `portTitle` at the **last** comma. Trim both sides.
Left is `port_name`. Right is `country`. No comma: `port_name` is the full trimmed
title and `country` is empty. Keep original case. Do not send stamp uppercase.
Do not add keys to the fixture or to `TripData`.

| `portTitle` | `port_name` | `country` | Action |
|---|---|---|---|
| `Halifax, Canada` | `Halifax` | `Canada` | Filter `country = "Canada" && port_name = "Halifax"` |
| `Sydney NS, Canada` | `Sydney NS` | `Canada` | Filter that pair |
| `Ponta Delgada, Portugal` | `Ponta Delgada` | `Portugal` | Filter that pair |
| `Gibraltar, UK territory` | `Gibraltar` | `UK territory` | Filter that pair |
| `Atlantic` | `Atlantic` | (empty) | Do not request |
| `Atlantic crossing` | `Atlantic crossing` | (empty) | Do not request |
| `Foo, Bar, Baz` | `Foo, Bar` | `Baz` | Last comma. Not the first |

The stamp in `TodayViewModel` splits on the first comma and uppercases. That is
display only. The channel must not send `HALIFAX`.

Public:

- `void ensurePostcard()`
- `QString artworkState() const` — `idle|checking|requesting|ready|offline|failed`
- `QString cachedFileUrl() const`
- `QString lastError() const`

Sequence: design brief § “Client request sequence”. Pin it with Seam 2–5 tests.
Pin **K21** in `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp`.
Pin that `TripData` has `portTitle` only in
`D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`.

Filter strings (PocketBase) after **K21**:

```
days:     country = "Canada" && port_name = "Halifax"
artworks: subject_key = "days:canada/halifax" && role = "postcard"
```

Escape filter quotes. Do not invent a second query language.

Create body:

```json
{
  "scope": "<day.scope>",
  "created_by": "<authRecord.id>",
  "subject_collection": "days",
  "subject_id": "<day.id>",
  "role": "postcard",
  "status": "requested"
}
```

Do not send `prompt`. The hook stamps it.

Empty `country` after **K21** (sea titles such as `"Atlantic"`): do not call the
channel. Leave `idle`. Today uses the plate. Same for `dayKind` of `sea`.

### 7.4 `TodayViewModel`

Keep `heroSource`. Change the order to **K14**:

1. `ArtworkChannel::cachedFileUrl()` non-empty → that `file://` string.
2. Else Brief 08 bundle path from `artworkKey`.
3. Else `plate_<dayKind>.webp` for `port|sea|embark|disembark`.
4. Else `""`.

Add `artworkState` as a `Q_PROPERTY`. Forward the channel state. Notify on change.

Call `ensurePostcard()` when the ViewModel loads a port day and `TP_URL` is non-empty.
Do not call it from QML.

### 7.5 QML

`D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` still binds
`source: Today.heroSource`. No new property required on the image. Keep
`fillMode: Image.PreserveAspectCrop`. Keep the plate rectangle behind the image. Keep
the stamp scrim.

Add no `XMLHttpRequest`. Add no URL string.

---

## 8. Worker and hook — already shipped

Do not describe review as required. Do not reopen these files for the approve edge.

### 8.1 Worker

`D:\projects\tripplanner\tools\artwork-worker-lib.mjs` already writes `status` to
`approved` on bytes. `D:\projects\tripplanner\tests\artwork\worker_queue.test.js`
already expects `approved`. Do not change the success write. Do not write `review`.
Still upload the file. Still write `provider_id`, `model_id`, `seed`, `params_json`,
`image_sha256`, `width`, `height`.

Failure path is unchanged: `failed`, error text, attempt raised.

### 8.2 Status table

`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` already returns true for
`generating` → `approved`. `generating` → `review` stays true.
`D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js` already pins both.
Do not add `D:\projects\tripplanner\tests\artwork\prompt.test.js`. That file does not
exist. The gate lists `prompt_facts.test.js`, `prompt_resolve.test.js`, and
`prompt_fill.test.js`.

`D:\projects\tripplanner\pb\pb_hooks\artwork.pb.js` already refuses `approved` without the
eight provenance fields. Keep that.

`requested` → `approved` stays false.

---

## 9. CMake and UI-gate greps

### 9.1 `D:\projects\tripplanner\client\CMakeLists.txt`

1. Remove the `FATAL_ERROR` that fires on Network (and on Http if that token is the same
   guard). Read the current guard and change only the Network / Http half.
2. Keep `FATAL_ERROR` on WebSockets.
3. `find_package` / `target_link_libraries` gain `Qt6::Network` for the app target that
   compiles `client\src\artwork\`.
4. Add the new `.h` / `.cpp` files to the target.
5. Do not add Qt Network to a QML module extra.
6. `D:\projects\tripplanner\client\tests\CMakeLists.txt` registers
   `tst_artwork_channel` (`tst_artwork_channel.cpp` → `tst_artwork_channel.exe`).
   Link `Qt6::Network` on that test only. The test must construct
   `QNetworkArtworkTransport`.

### 9.2 `D:\projects\tripplanner\client\tools\verify-ui.ps1`

The live script (lines 41–65) is not one grep. It scans three trees and prints
`PASS no-network`. Change that block. Keep `https://` in QML and in CMake.

1. **QML** (`client\qml\**\*.qml`): keep the live pattern
   `XMLHttpRequest|WebSocket|http://|https://`. Also fail on `QNetwork` and `:8091`.
2. **C++ outside artwork** (`client\src\**\*.{h,cpp}` except `client\src\artwork\`):
   keep the live pattern `QNetwork|QHttp|PocketBase|:8091|http://|https://`.
3. **C++ inside artwork** (`client\src\artwork\`): allow `QNetwork` and `QHttp`.
   Still fail on `:8091`, `100.102.12.105`, `http://`, `https://`, `PocketBase`.
   `QWebSocket` is not allowed.
4. **Production transport test** (`client\tests\tst_artwork_channel.cpp`): allow
   `QNetwork`. Still fail on `:8091`.
5. **CMake** (every `CMakeLists.txt`): keep the live pattern
   `find_package(Qt6.*Network|Qt6::Network|Qt6::Http|http://|https://`.
   Skip a line that matches `FATAL_ERROR`. After the unlock, also skip a
   `Qt6::Network` / `find_package(Qt6.*Network` hit on the artwork-linked target
   and on `tst_artwork_channel`. Still fail `https://` and `Qt6::Http` /
   WebSockets outside `FATAL_ERROR`.

Keep the fixture-label check, `word_budget_check.py`, and `contrast_check.py`.

Keep the pass line `PASS no-network` for the remaining forbids. The coverage floor
(lines 348–360) still fails if `QNetworkArtworkTransport.cpp` is never loaded.

---

## 10. The work — staged delivery

Every stage leaves both gates green. Every behavior item names the failing test first.
**Write the test. Run it. See it fail. Then write the code.**

Gate commands:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1
```

---

### Stage 1 — unlock Network and the fake transport

**Not in this stage:** auth, create, worker change.

#### 1.1 CMake unlock

| | |
|---|---|
| **Test first** | This is a build-config item. After the edit, `cmake` configures without `FATAL_ERROR` on Network, and still `FATAL_ERROR`s if you temporarily mention WebSockets in a probe you then revert. Do not leave a WebSockets probe in the tree |
| **Then build** | `D:\projects\tripplanner\client\CMakeLists.txt` §9.1 |

#### 1.2 Split greps

| | |
|---|---|
| **Test first** | Run `verify-ui.ps1` after you add a deliberate `QNetwork` include in a non-artwork file and confirm the gate fails. Remove that include. Then add `QNetwork` only under `client\src\artwork\` and in `tst_artwork_channel.cpp` and confirm `PASS no-network`. A `https://` in QML or in CMake outside `FATAL_ERROR` must still fail |
| **Then build** | `D:\projects\tripplanner\client\tools\verify-ui.ps1` §9.2 |

#### 1.3 Fake transport

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\client\tests\tst_artwork_transport.cpp`. Seam 1 cases in §13. Run it. It fails: the types do not exist |
| **Then build** | `ArtworkTransport`, `FakeArtworkTransport`, and an empty `ArtworkChannel` that holds a transport reference |

#### 1.4 Production transport

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp` Seam 1b. Construct `QNetworkArtworkTransport`. Bind a `QTcpServer` to `127.0.0.1` on an ephemeral port. Cover list, create, and download: expected, edge, and error. Run it. It fails: the type does not exist |
| **Then build** | `D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.h` and `.cpp`. Register the test in `D:\projects\tripplanner\client\tests\CMakeLists.txt`. Link `Qt6::Network` |

#### Stage 1 — definition of done

`verify-ui.ps1` prints `PASS no-network`. Server gate is unchanged. CTest includes
`tst_artwork_transport` and `tst_artwork_channel`. The latter constructs
`QNetworkArtworkTransport` against a local `QTcpServer`.

---

### Stage 2 — cache, login, lookup, download

#### 2.1 Cache

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\client\tests\tst_artwork_cache.cpp`. Seam 5 cases. Run it. It fails |
| **Then build** | `D:\projects\tripplanner\client\src\artwork\ArtworkCache.h` and `.cpp` |

#### 2.2 Login and idle

| | |
|---|---|
| **Test first** | Add Seam 2 cases to `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp`. Empty URL makes zero fake calls. Bad password is `failed`. Good password stores a token. Run it. It fails |
| **Then build** | `ArtworkChannel` auth + idle |

#### 2.3 Day lookup, live skip, download

| | |
|---|---|
| **Test first** | Seam 3 and Seam 4 cases on `tst_artwork_channel.cpp`. Live row → no create, file GET, cache write, `ready`. Zero days → `failed`, no create. **K21** parse table including Halifax and the no-comma sea titles. Run them. They fail |
| **Then build** | The rest of `ArtworkChannel` except create-and-poll if you split it. Create-and-poll may land in this stage if the tests are already red. Do not ship lookup without the skip-generate case |

#### 2.4 `heroSource` order

| | |
|---|---|
| **Test first** | Seam 6 cases in `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`. Run them. They fail on the new first tier |
| **Then build** | `D:\projects\tripplanner\client\src\TodayViewModel.h` and `.cpp` |

#### Stage 2 — definition of done

CTest covers cache, idle, auth fail, live skip, download, and `heroSource` order. No
worker change yet. UI gate still green. A QML test still shows the Halifax bundle when
the channel is idle.

---

### Stage 3 — create, poll, worker approve

#### 3.1 Create and poll

| | |
|---|---|
| **Test first** | On `tst_artwork_channel.cpp`: no rows → one POST `requested`; in-flight → no POST and poll; unique-index 400 → re-list, no crash; poll reaches `approved` with a file → download and `ready`; poll reaches `failed` → `failed`, no second POST; poll timeout → `failed`, plate. Run them. They fail |
| **Then build** | Create and poll in `ArtworkChannel` |

#### 3.2 Status table

Already green. Do not reopen.

`D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js` already asserts
`nextStatusAllowed("generating", "approved") === true` and
`nextStatusAllowed("requested", "approved") === false`.
Do not add `prompt.test.js`. The gate lists
`D:\projects\tripplanner\tests\artwork\prompt_facts.test.js`,
`D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js`, and
`D:\projects\tripplanner\tests\artwork\prompt_fill.test.js`.

#### 3.3 Worker success write

Already green. Do not reopen.

`D:\projects\tripplanner\tests\artwork\worker_queue.test.js` already expects `approved`.
`D:\projects\tripplanner\tools\artwork-worker-lib.mjs` already writes `approved`.
Do not write `review`.

#### 3.4 Seed script

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\seed_client.test.js`. `planSeed` with no user → create + add to editors and members. `planSeed` with the user already an editor → no duplicate add. Run it. It fails |
| **Then build** | `D:\projects\tripplanner\tools\seed-artwork-client.mjs` |

#### 3.5 Gate list

Append `tests/artwork/seed_client.test.js` to the explicit `ArgumentList` in
`D:\projects\tripplanner\tools\verify.ps1`. Keep the file ASCII.

#### Stage 3 — definition of done

| Command | Observable result |
|---|---|
| `D:\projects\tripplanner\tools\verify.ps1` | `PASS` with the same migration and collection counts as before this brief. New seed test in the count. Coverage still ≥ 99 line and ≥ 95 branch |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | `PASS no-network` and `PASS verify-ui` with `tst_artwork_channel` constructed against `QTcpServer`. Line coverage ≥ 99 on the client files this brief adds |

---

### Stage 4 — QML pin and idle look-lock

| | |
|---|---|
| **Test first** | Cases in `D:\projects\tripplanner\client\tests\qml\tst_journal_photo.qml`: with idle channel and the Halifax fixture, `Image.source` is the resolved bundle string and `status !== Image.Error`; with a temp cache file injected, `Image.source` is that `file://` string and `status !== Image.Error`. Run it. The second case fails |
| **Then build** | Only if a bind is missing. Do not add QML logic |

No new user-facing words. Word-budget gate stays unchanged.

---

## 11. Definition of done (whole brief)

All of these are true:

1. `D:\projects\tripplanner\tools\verify.ps1` prints `PASS` with unchanged migration and
   collection counts, coverage line ≥ 99 and branch ≥ 95.
2. `D:\projects\tripplanner\client\tools\verify-ui.ps1` prints `PASS no-network` and
   `PASS verify-ui`. QML still has no HTTP and no `https://`. Artwork C++ may use
   `QNetwork`. CMake may link `Qt6::Network` on the artwork target and on
   `tst_artwork_channel`.
3. Channel logic tests use `FakeArtworkTransport`. `tst_artwork_channel` constructs
   `QNetworkArtworkTransport` and talks to a local `QTcpServer` on `127.0.0.1`.
   No CTest case opens `:8091`.
4. Live art is a skip-generate. The skip test exists and passes.
5. Worker success writes `approved`. The worker test exists and passes.
6. `generating → approved` is legal. `requested → approved` is not.
7. Empty env keeps Today on the Brief 08 bundle or plate.
8. Offline, timeout, auth fail, and missing day leave a plate or a cache file. Never a
   broken image.
9. No store, no installer, no device registration, no full sync, no reject UI.
10. No hardcoded `:8091` or `100.102.12.105` under `D:\projects\tripplanner\client\src\`
    or `D:\projects\tripplanner\client\qml\`.

A live desktop proof (not a unit test): with env set, worker running on dad2023, and
`seed-artwork-client.mjs` applied on `:8091`, Halifax ends on a `file://` postcard. If
that proof cannot run in the session, say so. Do not call the unit suite a live proof.

---

## 12. Path map

| Path | Change |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Design. Already written |
| `D:\projects\tripplanner\docs\build-brief-06b-artwork-channel.md` | This work order |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Unlock Network. Link `Qt6::Network`. Keep WebSockets fatal |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Split greps as §9.2. Keep QML and CMake `https://`. Allow `Qt6::Network` on artwork + `tst_artwork_channel` |
| `D:\projects\tripplanner\client\src\artwork\ArtworkTransport.h` | New. Abstract GET/POST |
| `D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.h` | New |
| `D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.cpp` | New. Only production Network user. Must be constructed by `tst_artwork_channel` |
| `D:\projects\tripplanner\client\src\artwork\ArtworkCache.h` | New |
| `D:\projects\tripplanner\client\src\artwork\ArtworkCache.cpp` | New |
| `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.h` | New |
| `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp` | New |
| `D:\projects\tripplanner\client\src\TodayViewModel.h` | `artworkState`; `heroSource` order |
| `D:\projects\tripplanner\client\src\TodayViewModel.cpp` | Same |
| `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` | Bind only. No URL logic |
| `D:\projects\tripplanner\client\tests\tst_artwork_transport.cpp` | New |
| `D:\projects\tripplanner\client\tests\tst_artwork_cache.cpp` | New |
| `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp` | New. Constructs `QNetworkArtworkTransport`. Local `QTcpServer`. **K21** parse cases |
| `D:\projects\tripplanner\client\tests\CMakeLists.txt` | Register `tst_artwork_channel`. Link `Qt6::Network` on that test |
| `D:\projects\tripplanner\client\tests\fake\FakeArtworkTransport.h` | New |
| `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp` | Seam 6 cases |
| `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp` | Pin `portTitle` only. No `country` / `port_name` keys |
| `D:\projects\tripplanner\client\tests\qml\tst_journal_photo.qml` | Cache-file source case |
| `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` | Do not reopen. `generating → approved` already legal |
| `D:\projects\tripplanner\tools\artwork-worker.mjs` | Do not reopen. Success already `approved` |
| `D:\projects\tripplanner\tools\seed-artwork-client.mjs` | New |
| `D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js` | Already pins the transitions. Do not add `prompt.test.js` |
| `D:\projects\tripplanner\tests\artwork\worker_queue.test.js` | Already expects `approved`. Do not reopen |
| `D:\projects\tripplanner\tests\artwork\seed_client.test.js` | New |
| `D:\projects\tripplanner\tools\verify.ps1` | Append `seed_client.test.js` |

Do not edit `D:\projects\tripplanner\client\qml\` beyond `JournalPhoto.qml`. Do not edit
style-pack JSON. Do not add a migration.

---

## 13. Test plan by seam

Every seam gets expected, edge, and error or boundary cases.

### Seam 1 — fake transport — `D:\projects\tripplanner\client\tests\tst_artwork_transport.cpp`

| Case | Expect |
|---|---|
| Scripted 200 JSON | Body parsed |
| Scripted 401 | Status 401, no throw |
| Scripted 400 PocketBase error JSON | Body available, no throw |
| No scripted reply | Error set, status 0, no throw |
| Zero-length file body | Body empty, status still 200 if scripted so |
| This file does not include `QNetworkAccessManager` | Pass |

### Seam 1b — production transport — `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp`

Register `tst_artwork_channel.exe` in
`D:\projects\tripplanner\client\tests\CMakeLists.txt`. The test constructs
`QNetworkArtworkTransport`. It talks to a local `QTcpServer` bound to `127.0.0.1`
on an ephemeral port. It never opens `:8091`.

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
| Bound port is not 8091 | boundary | Ephemeral `127.0.0.1` only |

### Seam 2 — login — `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp`

| Case | Expect |
|---|---|
| Valid password | Token in memory, later calls send `Bearer` |
| 401 | `failed`, token empty |
| Empty URL | `idle`, zero transport calls |
| Empty password | `idle`, zero transport calls |
| Second `ensurePostcard` with token | No second auth POST |

### Seam 3 — live skip and create — `tst_artwork_channel.cpp`

| Case | Expect |
|---|---|
| Live row with file | No create. File GET. `ready` |
| `requested` row | No create. Poll |
| `generating` row | No create. Poll |
| `review` row | No create. Poll |
| Only `failed` row, no in-flight | Create `requested` |
| Zero artwork rows | Create `requested` |
| Create returns 400 unique | Re-list. No crash. Classify the existing row |
| Sea day / empty port | `idle`, zero calls |

### Seam 4 — day lookup and `portTitle` parse — `tst_artwork_channel.cpp`

| Case | Expect |
|---|---|
| One day | Create uses that `id` and `scope` |
| Zero days | `failed`, no create |
| Two days same port | First row only. One artwork key |
| `"Halifax, Canada"` | `country=Canada`, `port_name=Halifax`. Not `HALIFAX` |
| `"Sydney NS, Canada"` | `country=Canada`, `port_name=Sydney NS` |
| `"Ponta Delgada, Portugal"` | `country=Portugal`, `port_name=Ponta Delgada` |
| `"Atlantic"` / `"Atlantic crossing"` | `country` empty. Full title is `port_name`. No request |
| `"Foo, Bar, Baz"` | last comma: `port_name=Foo, Bar`, `country=Baz` |
| `TripData` / fixture have no `country` or `port_name` | Pin in `tst_fixture_trip.cpp` |

### Seam 5 — cache — `D:\projects\tripplanner\client\tests\tst_artwork_cache.cpp`

| Case | Expect |
|---|---|
| Write bytes | File + manifest + `file://` |
| Fresh hash | No need to write again |
| Hash mismatch | Miss. Caller re-downloads |
| Zero bytes | Fail. No entry |
| Missing parent dir | Created |

### Seam 6 — `heroSource` — `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`

| Case | Expect |
|---|---|
| Cache present | `file://` |
| No cache, bundle key | `qrc:` bundle |
| No cache, no bundle, `dayKind=port` | Plate |
| Nothing | `""` |
| `requesting` and no cache | Bundle or plate, not empty remote |
| `failed` | Same fallback |

### Seam 7 — QML — `D:\projects\tripplanner\client\tests\qml\tst_journal_photo.qml`

| Case | Expect |
|---|---|
| Idle Halifax | Source is the bundle string. `status !== Image.Error` |
| Injected cache file | Source is that `file://`. `status !== Image.Error` |

### Seam 8 — worker — `D:\projects\tripplanner\tests\artwork\worker_queue.test.js`

| Case | Expect |
|---|---|
| Bytes | `approved`, file, provenance |
| Throw | `failed` |
| Zero bytes | `failed`, no file |

### Seam 9 — status — `D:\projects\tripplanner\tests\artwork\prompt_resolve.test.js`

Already green. Do not add `prompt.test.js`.

| Case | Expect |
|---|---|
| `generating` → `approved` | true (already pinned) |
| `generating` → `review` | true |
| `requested` → `approved` | false |

### Seam 10 — seed plan — `D:\projects\tripplanner\tests\artwork\seed_client.test.js`

| Case | Expect |
|---|---|
| Missing user | Create + editor + member |
| User already editor | No duplicate |
| User member but not editor | Add editor only |

### Seam 11 — greps — `D:\projects\tripplanner\client\tools\verify-ui.ps1`

| Case | Expect |
|---|---|
| `QNetwork` in `client\src\artwork\` | Allowed |
| `QNetwork` in `client\tests\tst_artwork_channel.cpp` | Allowed |
| `QNetwork` elsewhere under `client\src\` | Fail |
| QML `http://`, `https://`, `XMLHttpRequest`, `WebSocket`, `:8091` | Fail |
| `:8091` or `https://` in `client\src\artwork\` | Fail |
| CMake `Qt6::Network` on the artwork target and `tst_artwork_channel` | Allowed |
| CMake `https://` or `Qt6::Http` outside `FATAL_ERROR` | Fail |
| `QNetworkArtworkTransport.cpp` never loaded by CTest | Fail (lines 348–360) |

---

## 14. Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

1. Append `tests/artwork/seed_client.test.js` to the explicit `ArgumentList`.
2. Do not drop any existing artwork path.
3. Collection count does not move. Migration count does not move.
4. File stays ASCII only.

### `D:\projects\tripplanner\client\tools\verify-ui.ps1`

1. Split no-network greps as in §9.2. Keep QML `https://`. Keep the CMake
   `Qt6::Network` / `https://` grep. Allow `Qt6::Network` on the artwork target
   and on `tst_artwork_channel`.
2. Register `tst_artwork_transport`, `tst_artwork_cache`, `tst_artwork_channel`.
   `tst_artwork_channel` must construct `QNetworkArtworkTransport`.
3. Keep word-budget and contrast. Keep `PASS no-network`.

### `D:\projects\tripplanner\client\CMakeLists.txt`

1. Unlock Network. Keep WebSockets fatal. Add the new sources. Link `Qt6::Network`.

### `D:\projects\tripplanner\client\tests\CMakeLists.txt`

1. Register `tst_artwork_channel` (`tst_artwork_channel.cpp` →
   `tst_artwork_channel.exe`). Link `Qt6::Network` on that test.
2. The test binds a `QTcpServer` to `127.0.0.1` on an ephemeral port.

---

## 15. Security

| Concern | Mitigation |
|---|---|
| Editor password | Env only. Never QML. Never git |
| Token | Memory only |
| Production host in the binary | Gate forbids `:8091` and `100.102.12.105` in client source |
| Tests against production | Fake transport. No socket |
| Facts to a vendor | Client does not send a prompt. Hook + dad2023 stay as Brief 08 |

---

## 16. Open questions

None that block. Defaults from the design brief § Open questions are locked: dedicated
user, no token disk, no auto-retry, postcard only, 5 s / 15 min poll.

---

## 17. References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\CLAUDE.md` | TDD, coverage, PowerShell |
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Locked K1–K21 |
| `D:\projects\tripplanner\docs\build-brief-08-artwork.md` | Worker, unique index, `heroSource`, K11, K19 |
| `D:\projects\tripplanner\docs\build-brief-06-ui-appearance.md` | Old no-network rule this brief splits |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1 |
| `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` | Status table |
| `D:\projects\tripplanner\tools\artwork-worker.mjs` | Success write |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Network guard |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Greps |

---

*End of Build Brief 06b.*

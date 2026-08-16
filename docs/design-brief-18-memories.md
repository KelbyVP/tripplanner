# Design: Brief 18 — Memories Tab

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 18 — Memories tab (fixture item 14) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Draft. Rev 7: the review tray (**K29**, **PR 7**). It reaches from the Memories tab and from a Today banner, groups under trip-day headers, preselects a suggested frame per group, and approves a whole day in two taps. It also paints the **Brief 15 K39** day shortlist. Rev 6: the tab shows both media source classes, `app_capture` and `imported` (**K28**, Brief 15 **K37**); the Windows client renders server bytes; the face index covers imported photographs. Rev 5: enroll once globally, match per scope; enrollment sheet; a scope picker; results never merge across scopes. |
| **Depends on** | Brief 15 (capture), and specifically **Brief 15 K38** / **PR 9** for the scan that fills the review tray, and **Brief 15 K39** / **PR 10** for the day shortlist the tray paints (**K29**). Briefs 01–09 in tree. Brief 06 fixture client. Brief 06b artwork channel (transport only). Brief 09 hero captions stay a different field. **TDD 01 §6.4** for `AssetChannel` and the asynchronous transport. **TDD 01 Phase 5 step 5.5** owns the conflict policy and the deletion registry this brief writes against. **Brief 15 PR 6** writes `faces/index.json`; this brief's PR 6 consumes it (**K27**). **Brief 15 K37** defines the `source` field, and **Brief 15 PR 8** writes the imported rows this tab lists (**K28**). |
| **Immediate use** | The Memories destination. Review of local captures Brief 15 wrote. Honest empty when the store is empty. |
| **Generation host** | None. Agents do not write `memories.caption`. No model writes this field. |
| **Numbering** | This brief is **18**. Cross-brief references use the full form, for example **Brief 15 K1** or **Brief 09 K17**. |

This document locks what the v1 Memories tab **is**. It is detailed enough that a build brief can be written largely by transcription.

**Key Decision numbering:** all **K1–K29** below are **Brief 18** decisions.

**Where this brief and Brief 15 disagree, Brief 15 wins on the capture host and the disk ledger.** Brief 18 wins on review, caption edit, and purge UI.

---

## Overview

The Memories tab is a stub. `D:\projects\tripplanner\client\qml\Destinations.qml:11–12` paints "Captures arrive in a later slice." App-spec **A09+** puts albums, share, and retrospective after the sailing. Product-spec §10.7 locks default-deny. Brief 09 already named `memories.caption` as the user's photo note.

This brief destubs the tab. The screen lists and reviews **local** rows in Brief 15's `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` and `QStandardPaths::AppDataLocation + "/captures/index.json"` (same parent as `ArtworkPipelineLog`). The user may type a caption. The user may confirm trash. The list is empty when Brief 15 wrote nothing. The fixture does not invent memories. Brief 15 does not upload. `backup` is `local_only`.

Albums, share links, the drafted journal, the retrospective, tier-1 screening, and the DeviceClock solver stay later. This tab does not promote a row. This tab does not host capture.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Nav | Four tabs. Memories is index 3. `JillBottomNav` already accepts `memories`. |
| Page | `AppFrame.qml:67–75` loads `StubScreen` for every non-Today tab. |
| Stub copy | `Destinations.qml` stubLine `"Captures arrive in a later slice."` (6 words). That line is in the chrome word count. |
| Capture chrome | `CaptureBar.qml` is icon-only today. Brief 15 replaces the toast with writes. |
| Brief 15 store (in-flight, rev 1) | Concrete `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`. Ledger `AppDataLocation + "/captures/index.json"`. Writes `poster`, `duration_ms`, `review_state`, `trash_after`. `backup = local_only`. No sidecar (Brief 15 K3). |
| Brief 15 network | **None.** No `MemoryChannel` POST. No `postParts`. No `patch`. No `AFTER_WRITE`. No `assertMemoryPersonalScope`. `drain()` is idle (Brief 15 K13–K15, K29). |
| Server `memories` | Live. `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:244–283`. Template **T4**. Fields: `day`, `kind` (`photo` / `voice` / `note` / `video`), `media` (protected, 50 MiB), `coords`, `captured_at`, `device`, `ship_time`, `caption` (text, max 500), `source_memory`. |
| T4 rules | `collection_rules.js:37–43`. List and view: `created_by = @request.auth.id`. Create: scope member. Update and delete: author. Isolation tests 8–9 (`D:\projects\tripplanner\tests\access\isolation.test.js:251–280`). |
| PARENT_OF | `memories` is **not** in `catalog.js` PARENT_OF. |
| Access §7.4 | Promotion **copies**. Live rules stay T4. Split collections are a later brief. |
| Hero caption | Brief 09. Different collection. Non-goal: do not change `memories.caption` semantics. |
| Client network | Allowed only under `client\src\artwork\` and `tst_artwork_channel`. Transport stays GET + POST (`ArtworkTransport.h:20–22`). This brief uses `get` plus the existing `post` for auth and `/api/files/token`. No new verbs. |
| Artwork session | `ArtworkSession.cpp:35–37` defaults to `artwork-client@tripplanner.local`. That T1 editor must never touch T4. |
| Fixture | `client\fixtures\escape_day6.json` has no `memories` key. Keep it that way. |
| Word budget | `CHROME_BUDGET = 23` in `client\tools\word_budget_check.py`. The script counts QML literals + nav + `stubLine` only. `BIND_RE` is `Today\|LeaveBy`. Bound chrome is a C++ pin. |
| A09+ | App-spec §15. Memories review can ship now. Albums, share, retrospective stay after the sailing. |

### Pain this brief closes

1. The tab still claims capture is later after Brief 15 writes files.
2. There is no place to read, caption, or trash a local capture.
3. A fake fixture album would break the §12 no-fake rule.

### What this is not

- App-spec §10.2 share flow, proposed-share gallery, or screening UI.
- App-spec §10.3 drafted journal entry.
- App-spec §10.4 albums, print book, or share links.
- App-spec §10.5 retrospective.
- Product-spec §10.6 end-of-trip sweep. The near-duplicate recommender now exists in **Brief 15
  K38**, and **K29** paints its groups; this tab still does not compute them.
- Product-spec §10.2 GPS-anchor DeviceClock solver and jump detection (Brief 15 Q7). This brief refuses that work.
- Access-control-contract §7.4 promotion path.
- A change to Brief 09 `captions.text` or to `Today.postcardCaption`.
- The desktop capture host. Brief 15 `--page capture` / `CaptureScreen.qml` wins (Brief 15 K17).

---

## Goals and non-goals

### Goals

1. **A real Memories destination.** `Destinations.tabs[3].page` becomes `"memories"`. `stubLine` becomes empty.
2. **List what Brief 15 wrote.** Photo, video, and voice from `index.json`. Group by `day_date`. Newest first.
3. **Honest empty.** Zero visible rows → one empty line. No invented thumbnails. No fixture memories.
4. **Optional user caption.** The user types it. Max 500 characters. Stored on the Brief 15 `caption` field.
5. **Confirm-trash that sticks.** One confirm moves a row to device trash. Restore until retention ends. A purge leaves a tombstone, so the row does not return once sync lands (**K12**).
6. **Default-deny.** This tab never writes a trip-scope or couple-scope row. It never promotes.
7. **Screening labels stay on the device.** The list channel never sends them. `screened: false` is not "clean."
8. **Gate coverage.** Tests first. Every seam gets expected, edge, and error cases.
9. **No last-write-wins.** A caption divergence writes a conflict record. It never overwrites what the traveler typed (**K22**).
10. **Enroll once, then search.** The user enrolls a person once, globally, then finds every
    photograph of that person in the open scope. One scope answers. Results never merge (**K27**).
11. **One list for both source classes.** A memory may be `app_capture` or `imported`. The tab
    lists both, sorts both, captions both, and trashes both. It paints no source badge (**K28**).
12. **A review tray that never nags.** The traveler reaches the scanned items from a permanent
    Memories badge or from one non-modal Today banner. The banner appears at most once per calendar
    day, and only when the count grew (**K29**).
13. **A whole day in two taps.** The tray groups under trip-day headers. `Approve day` and
    `Share this day with the trip` sit on every header, so the traveler decides by day, not by
    item (**K29**).

### Non-goals

- Albums, `album_media`, share proposals, share links, print book, `captions.txt` book pack.
- Retrospective and "use this next time".
- **Computing** near-duplicate clusters or sharpness scores. **Brief 15 K38** owns both, and **K29**
  paints what it produced. This tab groups nothing and scores nothing. A video "nothing changes"
  detector stays out of both briefs.
- Scanning the device library. **Brief 15 K38** owns the scan, the watermark, and the correlation.
- Computing a day, an occasion, or a day shortlist. **Brief 15 K38** Step B and **K39** own those.
  This tab renders chips it did not rank.
- **Tier-1 on-device classifiers.** Brief 15 K10 assigned that work here. This brief does **not** take it. A later share brief (A09+) runs classifiers before any promotion. Video sample rule stays in Brief 15 K10 for that brief.
- Promotion / `source_memory` writes.
- PocketBase schema change. This brief adds no collection, no T4 rule change, and **no** `AFTER_WRITE` hook.
- New `ArtworkTransport` verbs. No `postParts`, `patch`, or `del` in Brief 15 or this brief.
- POST create of `memories` rows. Neither brief uploads. `backup` stays `local_only`.
- SQLite store, device registration, full PocketBase sync, Windows installer.
- Qt Multimedia in this brief. No video player, no voice player, no poster extract.
- Qt Network in QML. No second Network stack.
- Face detection, face embedding, the signature, and the face index itself. Brief 15 PR 6 owns all
  four. This brief paints the enrollment sheet, reads matches, and writes the local gallery
  (**K27**). Face detection is not screening; **K5** still stands.
- A second `CaptureIndex.h` under `client\src\memories\`.
- A per-file sidecar.
- Agent-authored captions in fixtures, look-lock, or seed.
- A change to Brief 09 hero captions.
- DeviceClock solver.
- Hosting `CaptureBar` or `CaptureScreen` on the Memories tab.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **v1 is review of Brief 15 local captures.** List, optional caption, confirm-trash. Albums / share / retrospective stay A09+. | Product: capture first. This tab reads what Brief 15 wrote. |
| **K2** | **Honest empty. Do not invent fixture memories.** `escape_day6.json` gains no `memories` key. Look-lock Memories is an empty page. | Brief 06 K12 no-fake. |
| **K3** | **Default-deny on this tab's writes.** The tab does not set `scope`, does not write `source_memory`, and does not POST create. Brief 15 write path stays `scope_kind = "personal"`. | Product-spec §10.7. Access §7.4. |
| **K4** | **`memories.caption` is the user's photo note.** Not Brief 09 `captions.text`. Agents never author it. Tests use empty string or a token such as `x`. | Brief 09 non-goal. Schema max 500. |
| **K5** | **Screening labels never sync.** Do not add a screening field on PocketBase. List ingest drops keys `screen`, `screening`, `held_back`, `reason`, `screenFlags`, **`screened`**, and **`screen_state`** (**Brief 15 K38** section 11). Brief 15 `screened: false` and `screen_state: "unscreened"` both mean "not classified," never clean. Tier-1 classifiers are **not** this brief (A09+ before promotion). | App-spec §10.2. Product §10.7 rule 2. Brief 15 K10 deferred screening; this brief does not take the hand-off. |
| **K6** | **No Network in QML, and no new channel class.** Do not write a `MemoriesChannel` class. Register a `memories` **descriptor** on the one `AssetChannel` of TDD 01 §6.4, in a file under `D:\projects\tripplanner\client\src\artwork\`. The descriptor names the collection, the traveler-credential gate (**K8**), the paging, the file-token dance, and the ingest rule (**K22**). Every call on that transport is asynchronous: it returns at once and delivers by signal. `MemoriesViewModel` lives under `client\src\memories\`, reads the local index, and must not include Qt Network or name the descriptor's type. | TDD 01 §4 invariant I3 binds the client: a new client subject type is a descriptor, never a new class. TDD 01 §6.4 lists this brief's channel among the four queued classes and rules them out. Phase 3 step 3.3 merges `ArtworkChannel` and `CaptionChannel` into `AssetChannel`, so a new class would be merged out again. Brief 06b K7 / K20. `verify-ui.ps1` allows Network only in `artwork\`. |
| **K7** | **Optional list channel is GET only.** GET records + file-token GET. No POST create. No PATCH. No DELETE. No new transport verbs. Brief 15 does not upload and does not add verbs. | Brief 15 K13–K15. Shared lock: no full sync. |
| **K8** | **Channel idle without traveler credentials.** Never send `artwork-client@tripplanner.local` to T4. There is no Brief 15 `MemoryChannel`. `MemoriesChannel` is this brief's optional list only. A T1 editor token that lists memories must ingest **zero** rows. | T4 list is `created_by = auth`. Artwork mailbox must not author T4 (Brief 15 K13). |
| **K9** | **Tests first.** A new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K10** | **Word budget.** Empty chrome is **"Nothing captured."** (2 words) on `Memories.emptyLine`. Every chrome word lives on the ViewModel. Titles ≤ 3. Buttons ≤ 2. User captions are CONTENT. Destub drops 6 stub words (`CHROME_BUDGET` 23 → 17 if no new QML literal remains). Do not raise `CHROME_BUDGET` unless a literal stays. | `word_budget_check.py` counts literals + nav + stubLine only. Bound chrome is `tst_memories_chrome.cpp`. |
| **K11** | **Purge is confirm-trash.** No `rejected` state in v1. Keep closes the sheet. Trash asks once (`confirmLabel`). No near-duplicate recommender. | Product §10.6 "purge of rejects" in v1 is confirm-trash. A `markRejected` with no control is dead API. |
| **K12** | **Device trash retention is 7 days, and a purge leaves a tombstone.** Restore until then. After expiry, delete the local files. Paint `trashAfter` as a ViewModel string on the trash row (app-spec §10.1 leave date). **`purgeExpired` does not delete the row from `index.json`. It replaces the row with a tombstone** and it never calls PocketBase. See the deletion contract below. The tombstone is the deletion; the file removal is the effect. | Product names a retention period. A purge that deletes only local files is not a deletion: once TDD 01 Phase 5 step 5.5 lands `sync` with a collection registry, the next pull restores exactly what the traveler removed, and it does so silently. TDD 01 gap C6 records this and requires tombstones beside the `created` and `updated` fields of gap C3. A deletion that does not stick is worse than no deletion, because the traveler believes the photograph is gone. |
| **K13** | **Neither brief adds an `AFTER_WRITE` on `memories`.** No `assertMemoryPersonalScope`. Keep T4. Keep `caption` max 500. Do not add `memories` to PARENT_OF. Seed Scope A/B/C rows stay legal on the server. They must never appear on this personal tab. | Brief 15 K14. A personal-scope hook would 400 seed and §7.4 promotion. |
| **K14** | **One `CaptureIndex`.** Consume `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`. Do **not** add `client\src\memories\CaptureIndex.h`. One ledger: `QStandardPaths::AppDataLocation + "/captures/"`. No sidecar. Brief 15 already stores `review_state` / `trash_after` / `poster` / `duration_ms`. Tell Brief 15 to drop `markRejected`. Tests use `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`. Null index is empty. Glue PR wires `main.cpp`. | Brief 15 K3 / K33. Same parent as `ArtworkPipelineLog`. |
| **K15** | **QML computes nothing.** Grouping, sort, empty line, caption cap, trash expiry, kind labels, leave-date string, and file-URL checks live in C++. | Brief 06 K7. |
| **K16** | **Look-lock Memories is empty.** `--page memories` is a legal destination (`Destinations.has`). | Today look-lock must not gain fake photos. |
| **K17** | **No Qt Multimedia in this brief.** Consume Brief 15 `poster` and `duration_ms`. Photo binds `Image` to derived `fileUrl`. Video binds `Image` to derived `posterUrl` when `poster` is non-empty; else `videoLabel`. Voice / video paint `durationLine` from `duration_ms` when > 0; else the kind word. | Brief 15 K8 writes poster + duration so this tab can paint without Multimedia. |
| **K18** | **`isProtected` is always false in v1.** The API exists on the index. Hero / album / wardrobe protection arrives with those features. A protected item is not trashed. | Product-spec §10.6 rule 3. |
| **K19** | **Notification text stays generic.** A memory caption never enters a push title or body. | Existing product law. |
| **K20** | **Memories does not host capture, and it does not host the import picker.** Brief 15 wins the desktop host: `--page capture` → `CaptureScreen.qml` (Brief 15 K17). Windows Today has no bar (Brief 06 K16 / Brief 15 K17). Windows Memories lists `CaptureIndex` only. **The import picker lives on the Brief 15 capture overlay (Brief 15 PR 8), not on this tab.** This tab reads imported rows; it never creates one. | Orchestrator: Brief 15 wins on capture host. One host for every write keeps one write path. |
| **K21** | **Shared lock stands.** No SQLite, no device registration, no full sync, no installer. | `channel-pr-tracker.md`. |
| **K22** | **`ingestRemote(row, bytes)` updates by `remote_id` only, and it never resolves a caption divergence by overwriting.** Never append a new `index.json` row. Local trash stays hidden. Bytes land under `AppDataLocation + "/captures/"`. If `remote_id` is missing or unknown, ingested 0. **Caption merge, three cases:** (a) server text empty, local text non-empty → keep local, no conflict; (b) local text empty → take the server text; (c) **both non-empty and different → keep local, ingest every other field, and write a `conflicts` record that holds both versions.** Case (c) never overwrites and never discards. **Ingest gate:** ingest only a row whose `created_by` equals the authed user id **and** whose `remote_id` already matches a local row. There is no scope test, because there is nothing to test against; see the note below. | product-spec §13.2 forbids last-write-wins and requires a record that preserves every version. Case (c) was last-write-wins invented inside a channel: it silently replaced a note the traveler typed on the phone with different text from the server, and it left no trace. TDD 01 §12 names this brief as the evidence that the conflict seam must land before the merge code does, and TDD 01 §5.5 records that `RemoteEnvelopeWins` must not be adopted unchanged. Brief 15 does not upload, so the only live T4 rows a token can see are seed fixtures. Appending them is a fake album. |
| **K23** | **Destinations row:** `id: "memories"`, `label: "Memories"`, `stubLine: ""`, `page: "memories"`. `AppFrame` loads `MemoriesScreen`. | Stub copy would lie after this brief. |
| **K24** | **QML image sources are `file://` or empty.** A remote URL is a defect, same as `TodayViewModel::heroSource`. File-token GET stays in C++. Token fail → no ingest, no QML URL. | Isolation test 9: session bearer is not enough for a protected file. |
| **K25** | **No DeviceClock solver in this brief.** Do not solve GPS-anchor offsets. Do not split clock segments. Brief 15 `clocks[]` stays as written. | Brief 15 Q7 offered this brief. Refused. Needs place + track this tab does not have. |
| **K26** | **`kind = note` is ingest-only.** Brief 15 K12/K32 does not write `note`. If a T4 list row is `note`, show `noteLabel` and caption. Do not add a note composer. | Keep the server enum. Do not invent a capture kind Brief 15 forbids. |
| **K27** | **Memories paints the enrollment sheet and the person search. Enrollment happens once, globally.** A person enrolls with `enrollPerson(userId, photos)`, which hands the person's own photographs to the Brief 15 enrollment seam. Brief 15 PR 6 writes `users.enrollment_photos` and computes the signature (**Brief 15 K35**). This brief adds no transport verb (**K7**). The app then finds that person in every scope the traveler can open. **There is no `tagFace(faceId, name)` slot.** A correction is `confirmMatch(faceId, userId)`, and it writes to the **local confirmed gallery** in the open scope's `faces/index.json` only. It never re-fits the global signature. **A scope picker names the one scope that answers, and results never merge across scopes.** A search reads that scope's matches and that scope's media only. `MemoriesViewModel` holds a `FaceIndex *` the same way it holds a `CaptureIndex *`: null means no search, no crash, and no fake result. Brief 15 owns the migration, both files, and the models. | Kelby, 2026-08-15: name Jill once, and the app finds her in the other photographs. Per-scope naming failed that test. **Brief 15 K35** keeps the signature an attribute of the person: it travels into a scope and carries nothing out, because only that person's enrollment photos ever entered it. **Brief 15 K36** keeps matches inside the scope under TDD 01 §4 invariant **I6**, and forbids self-refinement, because a vector re-fitted on one scope's pixels is that scope's data on a globally readable row. A merged result would report that a person appears in a scope the searcher cannot open. **Brief 15 K34** keeps capture one library and one `MediaCapture` API, so this tab names no per-medium type. |
| **K28** | **The tab shows both source classes, and it does not separate them.** A memory may be `app_capture` (the app took it) or `imported` (the traveler picked it from the device). Brief 15 **K37** makes the class a `source` field on the row. **This tab reads that field and branches on nothing.** One list, one sort, one caption path, one trash path, one detail sheet. **It adds no source badge, no source filter, and no second list.** A quiet marker may stay only where one already exists; this brief adds none. **The face index covers both classes** (**K27**): an imported photograph joins the open scope's `faces/index.json` exactly as a captured one does, and a person search returns both. **The Windows client renders the same bytes every other client renders.** Windows has no camera roll and no picker on this tab, so it paints the local `CaptureIndex` rows plus whatever the traveler list channel ingested from the server (**K7**, **K22**). | Brief 15 **K37** and TDD 01 §4 invariant **I3**: origin is a value, not a branch. A badge would turn one list into two and would ask the traveler a question the traveler already answered at pick time. A filter would hide a memory that the traveler expects to find. The face index reads pixels, and the pixels of an imported photograph are the same pixels; a class test there would drop the very photographs the traveler chose to keep. Windows needs no special path: one server copy, one render, so a memory looks the same on every device. Invariant **I6** still holds, because an imported photograph takes the scope of the row it joins (Brief 15 **K37**), and this tab still answers from one scope. |
| **K29** | **The review tray, and it never nags.** **Brief 15 K38** scans the device library on every app open and proposes items. This tab shows them. **Two entry points, and they behave differently on purpose.** (1) **The Memories tab carries a count badge. The badge is permanent and it never nags:** it shows the pending count whenever the count is above zero, it never animates, it never interrupts, and it waits for the traveler to come to it. (2) **A Today banner is one line and non-modal.** It appears **at most once per calendar day**, and **only when the pending count grew** since the traveler last saw it. **Dismissing it snoozes until new items arrive, not until the next launch.** **The tray groups under trip-day headers.** Preselected on open: **every singleton, plus one suggested frame per near-duplicate group** (**Brief 15 K38** section 6). **Each day header carries two controls, "Approve day" and "Share this day with the trip"**, so **a whole day costs two taps**. **A group paints a "+3" style chip that expands** to show every other frame; nothing is hidden and nothing is discarded. The tray also paints the **Brief 15 K39** day shortlist on a "Needs a day" item: up to three day chips, one confidence word from `Probably` / `Maybe` / `Cannot tell`, one reason line, and a "Use for the next 7 items" offer. **No percentage ever reaches the screen.** | A tray nobody opens is a scan nobody benefits from, so the feature needs a way in. A tray that interrupts is a tray the traveler learns to dismiss, and then the badge is worthless too. So the two entry points split the job: the badge is patient and always true, and the banner is the one nudge, rate-limited twice over — once per day, and only on growth. "Only when the count grew" is the important half: a banner that repeats for items the traveler already declined is nagging, and a snooze that expires at next launch is nagging on a timer. Two taps for a day is the number that matters, because the scan produces days, not items: a traveler who must approve forty items approves none. The "+3" chip keeps **Brief 15 K38** section 6 honest on screen — the suggestion preselects, and every other frame stays one tap away. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph today [Today / CaptureScreen]
    Bar[CaptureBar]
    CapPage["CaptureScreen --page capture"]
  end

  subgraph brief15 [Brief 15 local only]
    Disk["AppDataLocation/captures/index.json"]
    Idx["capture/CaptureIndex.h"]
    FaceDisk["AppDataLocation/faces/index.json one per scope"]
    FIdx["faces/FaceIndex.h"]
  end

  subgraph brief18 [Brief 18]
    VM[MemoriesViewModel]
    Model[MemoryListModel]
    QML[MemoriesScreen.qml]
    Detail[MemoryDetail sheet]
  end

  subgraph artworkDir [client/src/artwork]
    MC["AssetChannel + memories descriptor"]
    T[ArtworkTransport]
    Sess[ArtworkSession]
  end

  subgraph server [SERVER-2019]
    Mem[memories T4 seed only]
  end

  Bar --> Idx
  CapPage --> Idx
  Idx --> Disk
  Idx --> VM
  FIdx --> FaceDisk
  FIdx -->|read and tag, one scope| VM
  VM --> Model
  VM --> QML
  QML --> Detail
  Detail -->|setCaption / confirmTrash / restore| Idx
  Sess -->|TP_MEMORIES_* only| MC
  MC -->|GET list + file token GET| T
  T -.->|idle without traveler auth| Mem
  MC -->|ingestRemote only if remote_id exists| Idx
```

QML still computes nothing. The ViewModel never includes Qt Network. The optional list channel never uses the artwork editor user. Brief 15 does not upload.

### Field map — Brief 15 `index.json` entry → this screen

One record type. Brief 18 does not invent a parallel `CaptureRecord` store.

| Brief 15 field | Memories display / action | Notes |
|---|---|---|
| `id` | row id | Local uuid |
| `kind` | `photo` / `voice` / `video` | `note` ingest-only (**K26**) |
| `source` | **never painted as a badge** | `app_capture` or `imported`. One list holds both (**K28**, Brief 15 **K37**) |
| `import_filename` / `import_captured_at` / `import_device` | not painted in v1 | The paper trail to the Google Photos copy. Empty on an `app_capture` row (Brief 15 **K37**) |
| `path` | `fileUrl` derived by `CaptureIndex` | `file://` + `AppDataLocation/captures/` + `path` |
| `poster` | `posterUrl` derived by `CaptureIndex` | Video JPEG. Empty on photo/voice |
| `duration_ms` | `durationLine` on the ViewModel | Voice/video. 0 → kind word only |
| `caption` | user note | Brief 15 writes `""`. This tab may fill it |
| `ship_at` | sort key | |
| `day_date` | group header | Skip a header when empty |
| `scope_kind` | must stay `"personal"` | |
| `remote_id` | ingest match key only | Empty while `backup = local_only` |
| `screened` | never painted; never sent | `false` ≠ clean (**K5**) |
| `backup` | unused on this tab | Always `local_only` from Brief 15 |
| `review_state` | Brief 15 writes `kept` | This tab sets `trash` |
| `trash_after` | Brief 15 writes `""` | This tab sets the leave instant |

`fileUrl` / `posterUrl` are derived. Do not persist them. Do not persist remote URLs.

### Both source classes, one list (**K28**)

A memory reaches this tab by one of two routes. The app took it (`source = "app_capture"`), or the
traveler picked it from the device (`source = "imported"`). Brief 15 **K37** owns both routes and
writes the field.

This tab reads `source` and branches on nothing:

- `listVisible` returns both classes, in one list, in one sort order.
- The detail sheet, the caption path, the trash path, and the tombstone path treat both alike.
- The tab paints **no source badge, no source filter, and no second list**. A quiet marker may stay
  only where one already exists. This brief adds none.

A test pins the rule: one `app_capture` row plus one `imported` row gives one list of two rows, and
no property names the class.

### What the Windows client renders (**K28**)

Windows has no camera roll, and this tab has no picker on any platform (**K20**). So the Windows
client needs no special path. It renders exactly what every other client renders:

1. The local `CaptureIndex` rows on that device.
2. Plus the rows the traveler list channel ingested, which are **the same server bytes any other
   client reads** (**K7**, **K22**). The file-token GET is identical, and the `file://` rule of
   **K24** is identical.

An import on Windows is a Brief 15 act, on the capture overlay, from a folder the person chooses
(Brief 15 **PR 8**). This tab shows the result, and it looks like every other memory.

`listVisible` = `review_state` omitted or `!= "trash"`.  
`listTrash` = `review_state == "trash"` and `trash_after` is in the future.  
`purgeExpired` removes expired trash rows and their local files, and it appends one tombstone per
removed row (**K12**). It never calls PocketBase.

### CaptureIndex — consume Brief 15

```cpp
// D:\projects\tripplanner\client\src\capture\CaptureIndex.h
// Brief 15 owns this type, CaptureRecord, and the disk layout.
class CaptureIndex
{
public:
    virtual QVector<CaptureRecord> listVisible() const = 0;
    virtual QVector<CaptureRecord> listTrash() const = 0;
    virtual bool setCaption(const QString &id, const QString &text) = 0;
    virtual bool confirmTrash(const QString &id) = 0;
    virtual bool restore(const QString &id) = 0;
    virtual int purgeExpired() = 0;
    virtual bool ingestRemote(const CaptureRecord &row,
                              const QByteArray &bytes) = 0;
};
```

Ask Brief 15 to drop `markRejected`. This brief does not call it.

Rules:

- Persist only by rewriting `index.json` (Brief 15 K25: tmp + flush + rename). No sidecar.
- `setCaption` trims. Empty is legal. `QString::size() > 500` refuses and keeps the old value.
- Only `MemoriesViewModel::setSelectedCaption` calls `setCaption` in production.
- `confirmTrash` on `isProtected` is a no-op and returns false. v1 `isProtected` is always false.
- `purgeExpired` never touches PocketBase. It leaves a tombstone (**K12**).
- `ingestRemote(row, bytes)` matches **`remote_id` only**. Unknown or empty `remote_id` → false, ingested 0, no new row. `created_by` not equal to the authed user id → false. A tombstoned id → false. Skip trash rows. Never overwrite a non-empty local `caption`; a divergence writes a `conflicts` record (**K22**). Drop screening keys (**K5**). Write `bytes` under `AppDataLocation + "/captures/"` on a match only.
- No method takes a caller-chosen scope. Brief 15 stamps `scope_kind = "personal"`.

### Why the ingest gate names no personal scope (**K22**)

The earlier rule read: never ingest a row whose server scope is not the traveler's personal
scope. **The channel could not evaluate that rule.** No personal scope exists in the data, and
`scopes` has no `kind` field: `D:\projects\tripplanner\pb\pb_migrations\001_access_spine.js`
gives `scopes` a `label`, an `enabled_modules` list, and the three relation lists `members`,
`editors`, and `owners`. Nothing marks a scope personal. A rule the code cannot evaluate is not a
rule; it is a comment that reads like one.

Two repairs were possible. **This brief takes the second, and here is why.**

| Repair | Verdict |
|---|---|
| Add `scopes.kind` and a personal scope per traveler | **Reject for this brief.** It is a migration, a new access concept, four seed rows, contract text, and isolation cases. It is a scope model change, and TDD 01 §4 invariant I1 makes the scope model the highest-risk part of the system. This brief adds no collection and no rule change, and it must not be the place that changes the access model. |
| Write the rule against what already exists | **Take.** `created_by` equals the authed user id, and `remote_id` already matches a local row. |

The replacement gate is **strictly narrower** than the rule it replaces, so nothing is loosened:

1. T4's `listRule` is `created_by = @request.auth.id`
   (`D:\projects\tripplanner\pb\pb_hooks\collection_rules.js:37-43`), so the server already hands
   back only the traveler's own rows. The client re-checks `created_by` rather than trusting the
   filter.
2. `remote_id` must already match a local row. Every local row came from this device's own
   capture, which Brief 15 stamped `scope_kind = "personal"`. So a row that passes both tests is
   the traveler's own capture by construction, whatever scope the server row carries.
3. Seed Scope A/B/C fixtures fail test 2, because no local row holds their id. They ingest 0,
   which is the behaviour the old rule wanted.

When a personal scope does exist, the gate gains a third test rather than replaces these two.
That work belongs to the brief that introduces the scope.

### The deletion contract (**K12**)

`purgeExpired` writes a tombstone. `index.json` gains one array:

```json
"tombstones": [
  {
    "id": "c0ffee00-...",
    "remote_id": "",
    "deleted_at": "2026-10-04T18:22:00Z",
    "device_local_id": "8f3c0a1e-..."
  }
]
```

Rules:

- `purgeExpired` deletes the media file and the poster, removes the row from `entries`, and
  appends one tombstone. It never calls PocketBase.
- A tombstone is permanent for this trip. Nothing prunes it in v1.
- **`ingestRemote` refuses any row whose `remote_id` or `id` carries a tombstone.** That is what
  makes the deletion stick.
- `listVisible` and `listTrash` never return a tombstone. A tombstone is not a row.
- The tombstone carries no caption, no path, and no coordinates. It carries an identity and an
  instant.

**Owner of the rest:** TDD 01 Phase 5 step 5.5. That step's collection registry must carry
deletion, not only rows, and gap C6 pairs tombstones with the `cascadeDelete` work. When `sync`
lands, it reads these tombstones and deletes the server row. Until then the server row survives
and the local deletion holds, which is honest for a device-review tab. This brief adds no DELETE
verb and no server write.

### The conflict record (**K22** case c)

A caption divergence writes a record; it never picks a winner.

| Field | Value |
|---|---|
| `entity_ref` | `memories/<remote_id>` |
| `field` | `caption` |
| `versions` | both texts, each with its origin (`local` / `remote`) and its instant |
| `resolution` | empty until a traveler resolves it |

Those field names are the `conflicts` collection of
`D:\projects\tripplanner\pb\pb_migrations\002_collections.js:307-314`, so the local record and the
server row share one shape. This brief writes the record **locally, in a `conflicts[]` array
inside `index.json`**, because it adds no server write and no new transport verb (**K7**). It is
one ledger and no sidecar, the same rule Brief 15 K3 sets. TDD 01 Phase 5 step 5.5
registers TripPlanner's conflict-record policy, and that step promotes these records into the
`conflicts` collection. app-spec §5.3 owns the rendering; this brief paints no conflict user
interface.

The local text stays on screen. The traveler loses nothing, and the other version is recoverable.

Until Brief 15 lands, `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h` implements the same method names. `MemoriesViewModel` holds `CaptureIndex *` (nullable). Null → empty list, no crash.

### Enrollment and person search (**K27**)

Brief 15 PR 6 computes the global signature, detects faces, and writes one `faces/index.json` per
scope, at idle. This tab paints the enrollment sheet and the search. It never runs a detector, and
it never builds an index.

**The enrollment sheet.** The user picks a person, then picks up to five photographs of that
person, then confirms. `enrollPerson(userId, photos)` writes them to `users.enrollment_photos`
(**Brief 15 K35**). Enrollment happens **once**. It is not repeated per scope, per trip, or per
device.

**The flow, in four steps:**

1. The user enrolls a person once, from the enrollment sheet.
2. Brief 15 computes the signature: up to five L2-normalized 128-float vectors, never averaged.
3. Every scope the traveler opens scores its own faces against that signature plus its own local
   confirmed gallery.
4. The user corrects a wrong match with `confirmMatch(faceId, userId)`. That correction lands in
   the open scope's local gallery. It never re-fits the global signature (**Brief 15 K36**).

**There is no `tagFace(faceId, name)` slot.** A free-text name per scope was the rejected design.

**The index covers both source classes (**K28**).** An imported photograph joins the open scope's
`faces/index.json` exactly as a captured one does. Brief 15 PR 6 detects and embeds from the pixels,
and the pixels of a picked photograph are the same pixels. A person search returns both classes in
one result, and no property in the result names the class. A test pins it: enroll one person, hold
one `app_capture` photograph and one `imported` photograph of that person in one scope, and expect
two matches.

**The scope picker.** The screen shows which scope answers, and the user changes it deliberately.
The picker is a chrome bind, not a QML literal. One scope answers at a time.

**Results never merge across scopes.** This is Brief 15 **K36**, restated so the two briefs agree:

- One face index exists per scope, on one device. It never syncs, never exports, and never enters
  a backup.
- A confirmed match belongs to the scope that made it, and so does the local gallery.
- A search in one scope reads that scope's matches and that scope's media only.
- A merged result would report that a person appears in a scope the searcher cannot open. That
  leaks membership without a photograph on screen, and a person cannot unsee it.

**The signature is global, and that is consistent with invariant I6.** It travels into a scope and
carries nothing out, because the only thing that ever entered it is the person's own enrollment
photographs. A photograph taken inside a scope is refused as an enrollment source, and Brief 15
enforces that with a distinct C++ type rather than a comment.

**The seam.** `MemoriesViewModel` holds a `FaceIndex *`, not owned, exactly as it holds
`CaptureIndex *`. Null gives an empty result and the empty line. Tests inject
`D:\projects\tripplanner\client\tests\fake\FakeFaceIndex.h`. Brief 15 owns the concrete type, the
migration, and both files. Phase P of the architecture plan ships the three model files and the
ONNX Runtime; brief 15 consumes them. This brief adds no model, no ONNX Runtime call, and no
detector. Per Brief 15 **K34**, capture is one library and one `MediaCapture` API, so this tab
names no per-medium type.

**QML computes nothing here either (K15).** Match ranking, the person list, the face box geometry,
and the scope label are C++.

### The review tray (**K29**)

**Brief 15 K38** produces a list of proposed items on every app open. This tab shows that list, and
this section locks how. **Brief 15 owns the scan, the grouping, the frame suggestion, the copy, and
the correlation. This brief owns the surface.** Nothing here re-derives a day, a group, or a
suggestion.

#### Two entry points

| Entry | Shape | Rate |
|---|---|---|
| **Memories badge** | A count on the nav item. Permanent. | Always visible while the pending count is above zero. |
| **Today banner** | One line. Non-modal. | At most once per calendar day, **and** only when the pending count grew. |

**The badge never nags.** It shows a true number and it waits. It never animates, it never pulses,
and it never interrupts anything. A traveler who ignores it for a week sees the same quiet number,
larger.

**The banner is the one nudge, and it is rate-limited twice.**

1. **At most once per calendar day.** Not once per launch. A traveler who opens the app eight
   times in a port day sees the banner once.
2. **Only when the pending count grew.** A count that has not moved since the traveler last saw
   the tray produces **no** banner. Repeating a prompt for items the traveler already declined is
   the definition of nagging.

**Dismissing snoozes until new items arrive, not until the next launch.** Persist
`banner_seen_count` and `banner_seen_date`. The banner shows again only when the pending count
exceeds `banner_seen_count`. A next-launch snooze is a timer, and a timer nags.

The banner is **non-modal**. It never blocks Today, it never takes focus, and it never covers the
day. Tapping it opens the tray; ignoring it costs nothing.

**Windows** paints the badge and the banner the same way. The Windows scan of **Brief 15 K38**
section 10 walks named folders, so the tray has content there too. This is not a `Theme.phoneChrome`
surface.

#### The tray body

**Group under trip-day headers.** The day comes from **Brief 15 K38** Step B; this tab formats it
and never computes it. Order days newest first, and order items inside a day by `ship_at` desc,
which matches `refresh()` above.

A **"Needs a day"** header collects the fail-closed items of Step B. It sorts last, so it never
pushes settled days off the first screen.

**Preselected on open:**

- **every singleton**, and
- **one suggested frame per near-duplicate group** (**Brief 15 K38** section 6).

Preselection is a checkbox state, not a write. It survives a scroll and it resets on nothing.

**Each day header carries two controls:**

| Control | Words | Effect |
|---|---|---|
| `Approve day` | 2 | Imports every preselected item under that header. |
| `Share this day with the trip` | 6 | Promotes that day's approved items out of the personal scope. |

**A whole day costs two taps.** That is the number the design is built around: `Approve day`, then
`Share this day with the trip`. A traveler who must decide item by item decides nothing.

**`Share this day with the trip` is gated.** **Brief 15 K10** blocks every promotion path and every
share path until Screening has an owner, and **Brief 15 K38** section 11 starts every imported row
at `screen_state = "unscreened"`. So the control ships **disabled with a stated reason** until that
owner exists. It does not ship hidden, because a hidden control gets re-invented, and it does not
ship working, because **K10** is a block this brief does not get to lift.

**A group paints a "+3" style chip.** The chip carries the count of the frames not preselected.
Tapping it expands the group and shows every frame. Three rules, carried straight from **Brief 15
K38** section 6:

- Every other frame stays **visible**.
- Every other frame is **one tap away**.
- **The tab never hides a frame and never discards a frame.**

A traveler who taps a different frame changes the preselection. The suggested frame is not special
after that; it is one frame among the group's frames.

#### The day shortlist on a "Needs a day" item (**Brief 15 K39**)

An item under the "Needs a day" header paints what **Brief 15 PR 10** computed. This tab renders
it and computes none of it.

| Element | Class | Rule |
|---|---|---|
| Up to **three** day chips | CONTENT | The ranked shortlist. Never more than three, and never a truncated wider list painted as three. |
| One confidence word | CHROME | `Probably` (1) \| `Maybe` (1) \| `Cannot tell` (2). **No percentage.** |
| One reason line | CHROME | A fixed enumerated set, so a wrong suggestion is falsifiable on sight. |
| `Use for the next 7 items` | CHROME | 6 words. Applies the tapped day to the next seven items in the bracket. |

**On `Cannot tell`, paint the plain day list and no chips.** That is the **Brief 15 K39** section 8
fail-closed path, and this tab must not dress it up. A shortlist the ledger could not narrow looks
different from one it could, and the traveler can see which they are looking at.

**A preselected day chip still takes the traveler's tap.** **Brief 15 K39** section 7:
**preselection buys a tap, never consent.**

#### What the tray does not do

- It does not scan. **Brief 15 K38** owns the scan, and this tab reads its output.
- It does not import. It calls the **Brief 15** approval path, which copies the bytes and advances
  the watermark.
- It does not screen (**K5**), and it does not lift the **Brief 15 K10** block.
- It does not host the picker. **Brief 15 PR 8** owns that, on the capture overlay (**K20**).
- It does not offer a per-item scope control. **Brief 15 K38** section 13 rules one day-level share
  control, and this tab paints exactly that one.

### MemoriesViewModel

Plain `QObject`. `QML_NAMED_ELEMENT(Memories)`. `QML_SINGLETON`. Same `create()` pattern as `TodayViewModel` (`D:\projects\tripplanner\client\src\TodayViewModel.h:85–91`).

| Property | Class | Text / role |
|---|---|---|
| `emptyLine` | CHROME | `Nothing captured.` when visible count is 0. Independent of trash. |
| `trashLabel` | CHROME | `Trash` when `trashCount > 0`. Else `""`. |
| `keepLabel` | CHROME | `Keep` |
| `trashAction` | CHROME | `Trash` |
| `confirmLabel` | CHROME | `Confirm` |
| `restoreLabel` | CHROME | `Restore` |
| `captionLabel` | CHROME | `Note` |
| `photoLabel` / `videoLabel` / `voiceLabel` / `noteLabel` | CHROME | `Photo` / `Video` / `Voice` / `Note` |
| `trashLeaveLine` | CHROME | ViewModel string with the leave date, e.g. `Until 21 Aug`. Counted in `tst_memories_chrome`. |
| `trashCount` | CONTENT | Integer |
| `items` | CONTENT | `MemoryListModel *` |
| `selectedCaption` | CONTENT | User text |
| `selectedKind` / `selectedSource` / `selectedPoster` / `selectedDay` / `durationLine` | CONTENT | Detail. Poster from Brief 15 `poster`. |
| `count` / `hasItems` | CONTENT | Visible rows only |
| `scopeLabel` | CHROME | `Scope` on the picker (**K27**) |
| `enrollLabel` | CHROME | `Enroll` on the enrollment sheet |
| `enrollPromptLine` | CHROME | `Pick five photos.` (3 words) |
| `confirmMatchLabel` | CHROME | `Correct` on a wrong match |
| `noMatchLine` | CHROME | `Nobody matched.` (2 words) |
| `scopeName` | CONTENT | The one scope that answers. Never a list of scopes |
| `people` | CONTENT | Enrolled people. Names come from `users`, not from a per-scope tag |
| `matches` | CONTENT | `MemoryListModel *` of media in this scope only |
| `pendingCount` | CONTENT | The review-tray badge number (**K29**). 0 hides the badge |
| `bannerVisible` | CONTENT | True at most once per calendar day, and only when `pendingCount` grew |
| `bannerLine` | CHROME | `New photos to review.` (4 words) |
| `approveDayLabel` | CHROME | `Approve day` (2 words) |
| `shareDayLabel` | CHROME | `Share this day with the trip` (6 words) |
| `shareDayEnabled` | CONTENT | **False until Screening has an owner** (**Brief 15 K10**) |
| `shareDayBlockedLine` | CHROME | `Screening is not ready.` (4 words). Shown when `shareDayEnabled` is false |
| `needsDayLabel` | CHROME | `Needs a day` (3 words). The last header |
| `pickerFallbackLine` | CHROME | `Pick photos yourself.` (3 words). Partial access (**Brief 15 K38** section 1) |
| `confidenceWord` | CHROME | `Probably` \| `Maybe` \| `Cannot tell`. **Never a percentage** |
| `reasonLine` | CHROME | One line from a fixed set, for example `The clock moved one hour that night.` |
| `useForNextLabel` | CHROME | `Use for the next 7 items` (6 words) |
| `dayChips` | CONTENT | Up to three ranked day dates from **Brief 15 K39**. Empty on `Cannot tell` |
| `groupExtraCount` | CONTENT | The `+3` chip number. Frames in the group that are not preselected |
| `tray` | CONTENT | `MemoryListModel *` of proposed items, grouped by day header |

Do not bind an on-page `pageTitle`. Nav already paints `Memories`.

Slots: `select(id)`, `clearSelection()`, `setSelectedCaption(text)`, `confirmTrashSelected()`, `restoreSelected()`, `openTrash()`, `closeTrash()`, `refresh()`. No `rejectSelected`.

Tray slots (**K29**): `openTray()`, `closeTray()`, `dismissBanner()`, `togglePreselect(id)`,
`expandGroup(groupId)`, `approveDay(dayDate)`, `shareDay(dayDate)`, `chooseDay(id, dayDate)`, and
`useForNext(id, dayDate)`. `approveDay` calls the **Brief 15** approval path once per preselected
item; it copies no bytes itself. `shareDay` is a no-op while `shareDayEnabled` is false. There is
no `approveAll` slot and no `approveItem` slot that bypasses a day header: the day is the unit
(**K29**).

Person slots (**K27**): `setScope(scopeId)`, `enrollPerson(userId, photos)`,
`confirmMatch(faceId, userId)`, `findPerson(userId)`, and `clearFind()`. There is no
`tagFace(faceId, name)`. `enrollPerson` is global and hands off to the Brief 15 seam. The other
four act on the open scope only, and `confirmMatch` writes the local gallery only.

`refresh()` calls `purgeExpired()` then `listVisible()`. Group by `day_date` desc, then `ship_at` desc. Header rows are ViewModel-made; QML does not format dates.

`selectedSource` is derived `fileUrl` for `photo`. `selectedPoster` is derived `posterUrl` for `video` when `poster` is non-empty. Voice has neither. Reject any string that is not empty and not `file://` (**K24**). `durationLine` formats `duration_ms` when > 0 (C++, not QML).

`emptyLine` is the two-word string whenever `count == 0`. A Trash footer may still show. The main list is blank. That is intended.

### MemoryListModel

Roles: `id`, `kind`, `source`, `poster`, `caption`, `dayDate`, `shipTime`, `kindLabel`, `durationLine`, `isHeader`, `isTrash`, `trashLeaveLine`.

### The `memories` descriptor

No new class (**K6**). Register a descriptor on the one `AssetChannel`, in a file under
`D:\projects\tripplanner\client\src\artwork\`:

```cpp
// D:\projects\tripplanner\client\src\artwork\MemoriesDescriptor.cpp
const AssetDescriptor kMemories = {
    /* collection   */ "memories",
    /* actorGate    */ &travelerCredentialsOnly,  // K8: never artwork-client
    /* listQuery    */ "filter=created_by=\"{authedId}\"&perPage=50&page={n}",
    /* paging       */ AssetDescriptor::FollowTotalPages,
    /* fileToken    */ AssetDescriptor::ProtectedFileToken,  // POST /api/files/token
    /* ingest       */ &ingestMemoryRow,          // K22 gate and caption merge
};
```

Brief 15 has no upload channel and this brief adds none. The call surface below is the shape that
descriptor drives. It is one instance of `AssetChannel`, and `MemoriesViewModel` never names it.
Every call is asynchronous: it returns at once and delivers by signal.

```cpp
// the surface, for reference only
class MemoriesChannel
{
public:
    explicit MemoriesChannel(ArtworkTransport &transport);
    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setIndex(CaptureIndex *index); // not owned; Brief 15 type
    void refresh();
    QString lastError() const;
    int ingested() const;
};
```

```mermaid
sequenceDiagram
    participant VM as MemoriesViewModel
    participant CH as MemoriesChannel
    participant T as ArtworkTransport
    participant PB as memories T4
    participant IX as CaptureIndex

    VM->>CH: refresh
    alt url/email/password missing or mailbox is artwork-client
        CH-->>VM: idle, ingested 0
    else traveler credentials
        CH->>T: POST /api/collections/users/auth-with-password
        T-->>CH: token + user id
        loop page = 1 .. totalPages
            CH->>T: GET /api/collections/memories/records?filter=created_by="<authedId>"&perPage=50&page=N
            T-->>CH: items + totalPages
        end
        loop each row created_by == authedId
            CH->>T: POST /api/files/token
            alt token fail
                CH-->>VM: no ingest for that row
            else token ok
                CH->>T: GET file?token=
                T-->>CH: bytes
                CH->>IX: ingestRemote(row, bytes) if remote_id matches
            end
        end
    end
```

Rules:

- `ArtworkSession::configureFromEnvironment` sets list credentials from `TP_MEMORIES_EMAIL` / `TP_MEMORIES_PASSWORD` only. It does **not** copy `TP_ARTWORK_EMAIL` or the artwork-client default.
- Mailbox `artwork-client@tripplanner.local` (case fold) → no-op.
- Filter uses the **authed user id**. PocketBase has no `me` token. Do not copy `ArtworkChannel::listArtworks` (no paging, `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp:394–404`).
- `perPage=50`. Follow `totalPages`. Tests pin 31 rows (two pages if `perPage` were 30) **and** 50 rows on one page plus a 51st on page 2.
- Protected file: same dance as `ArtworkChannel.cpp:439–452` (`POST /api/files/token`, then GET with `token=`). Session bearer alone is not enough (isolation test 9).
- Token fail or GET status 0: skip that row. Do not write a remote URL into the index. Local list unchanged for that id.
- Bytes land under `AppDataLocation + "/captures/"` and only when `remote_id` already exists and `created_by` equals the authed user id (**K22**). Seed Scope A/B/C rows never ingest, because no local row holds their id. Unknown server id → ingested 0. A tombstoned id → ingested 0 (**K12**).
- A caption divergence writes a `conflicts` record. It never overwrites (**K22**).
- `ArtworkSession` exposes the memories asset repository. The ViewModel header stays off Qt Network and names no channel type.

### QML surfaces

**`D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml`**

- Kraft ground. `Theme.pageMargin`.
- Empty list: `Text` bound to `Memories.emptyLine`. No stocked-album illustration.
- Non-empty: `ListView` of header + tiles. Photo: `Image` from `source`. Video: `Image` from `poster` when set, else `kindLabel`. Voice: `kindLabel` plus `durationLine`. Elide is paint, not storage.
- Tap → `Memories.select(id)`.
- Footer: `trashLabel` when trash is non-empty.

**`D:\projects\tripplanner\client\qml\components\MemoryDetail.qml`**

- Photo `Image`. Video `Image` on `selectedPoster` when set. Else kind label plus `durationLine`.
- Caption field. Commit on Accepted / lost focus → `setSelectedCaption`.
- `keepLabel` closes. `trashAction` reveals `confirmLabel`. No Reject control.

**`D:\projects\tripplanner\client\qml\components\PersonSearch.qml`** (**K27**)

- Scope picker bound to `scopeLabel` and `scopeName`. One scope answers.
- Person list bound to `people`. Result grid bound to `matches`. The matches come from the open
  scope only.
- `noMatchLine` when the result is empty. No invented thumbnail.
- Enrollment sheet: `enrollLabel`, `enrollPromptLine`, then `enrollPerson(userId, photos)`. Up to
  five photographs. Enrollment happens once, globally.
- Correction control on a face box in `MemoryDetail.qml`: `confirmMatchLabel`, then
  `confirmMatch(faceId, userId)`. It writes the local gallery only.
- No literal strings. No Network. No detector call.

**`D:\projects\tripplanner\client\qml\components\ReviewTray.qml`** (**K29**)

- `ListView` of day headers plus item tiles. Header bound to the day string the ViewModel made.
- Header controls: `approveDayLabel` and `shareDayLabel`. `shareDayLabel` renders disabled while
  `shareDayEnabled` is false, with `shareDayBlockedLine` beside it. Do not hide it.
- A tile in a group paints the `+N` chip from `groupExtraCount`. Tap expands the group in place.
- A "Needs a day" tile paints `dayChips`, `confidenceWord`, `reasonLine`, and `useForNextLabel`.
  When `dayChips` is empty, paint the plain day list instead, and paint no chips.
- Preselection is a checkbox bound to the model role. QML computes no preselection.
- `pickerFallbackLine` shows once when access is partial or denied. It never re-prompts.
- No literal strings. No Network. No scan call. No day arithmetic.

**`D:\projects\tripplanner\client\qml\components\ReviewBanner.qml`** (**K29**)

- Hosted on `TodayScreen.qml`. One line bound to `bannerLine`. `visible: Memories.bannerVisible`.
- **Non-modal.** No overlay, no focus grab, no dim. It never covers the day.
- Tap opens the tray. A dismiss control calls `dismissBanner()`.
- It never animates and it never repeats inside one calendar day.

**Nav badge** (**K29**): `JillBottomNav` binds `Memories.pendingCount` on the Memories item. Zero
hides it. It never animates.

**Trash sheet:** `listTrash()` rows. Each shows `trashLeaveLine` and `restoreLabel`. Hide the sheet when `trashCount` hits 0.

`AppFrame.qml`:

```qml
sourceComponent: pageLoader.modelData.page === "today" ? todayPage
               : pageLoader.modelData.page === "memories" ? memoriesPage
               : stubPage
```

Do not load `CaptureScreen` from this tab.

### Word budget

`word_budget_check.py` counts QML literals + nav + `stubLine`. Bound names are not in that total.

PR 1 clears the 6-word memories stub (`CHROME_BUDGET` measured 23 → 17 if Ports/Pack stubs stay). Put every chrome word on `Memories.*`. Add to `CHROME`: `emptyLine`, `trashLabel`, `keepLabel`, `trashAction`, `confirmLabel`, `restoreLabel`, `captionLabel`, `photoLabel`, `videoLabel`, `voiceLabel`, `noteLabel`, `trashLeaveLine`. PR 6 adds
`scopeLabel`, `enrollLabel`, `enrollPromptLine`, `confirmMatchLabel`, and `noMatchLine` (**K27**).
PR 7 adds `bannerLine`, `approveDayLabel`, `shareDayLabel`, `shareDayBlockedLine`, `needsDayLabel`,
`pickerFallbackLine`, `confidenceWord`, `reasonLine`, and `useForNextLabel` (**K29**). Add
`pendingCount`, `dayChips`, and `groupExtraCount` to `CONTENT`; a count and a date are content, not
chrome. **Every tray string binds. `ReviewTray.qml` and `ReviewBanner.qml` carry no QML literal**,
so `CHROME_BUDGET` does not move for PR 7.
Add caption binds to `CONTENT`. Extend `BIND_RE` to `Today|LeaveBy|Memories`. Do not raise `CHROME_BUDGET` unless a literal remains.

`tst_memories_chrome.cpp` pins: null index → `emptyLine` is 2 words; `hasItems` is false.

### Caption rules

- Writer: `MemoriesViewModel::setSelectedCaption` → `CaptureIndex::setCaption` → `index.json` `caption`.
- Max 500 (`QString::size()`). Pin 500 stored, 501 refused.
- No Brief 09 punctuation or uniqueness.
- `verify-ui.ps1` fails if `escape_day6.json` contains `"memories"`.

### Purge flow

```mermaid
stateDiagram-v2
  [*] --> kept: Brief 15 write
  kept --> trash: confirmTrash
  trash --> kept: restore before expiry
  trash --> tombstone: purgeExpired after 7 days
  tombstone --> [*]: sync deletes the server row (Phase 5 step 5.5)
```

No `rejected` state. No product §10.6 result line. A tombstone is terminal on the device: no
restore, no re-ingest (**K12**).

### Default-deny

| Act | v1 behavior |
|---|---|
| List | Local `CaptureIndex` unless traveler list ingest ran |
| Create server row | Forbidden in both briefs. `backup = local_only` |
| Change scope | Forbidden |
| Promote / `source_memory` | Forbidden. Later share brief + classifiers |
| Share / album | No UI |
| `screened` on the wire | Dropped on ingest. Never written by this tab |

There is no personal T4 backup in Brief 15. This tab lists the local index. Optional GET must not stock seed fixtures.

### Fixture and look-lock

- No `memories` key in `D:\projects\tripplanner\client\fixtures\escape_day6.json`.
- No QRC sample photos for this tab.
- Look-lock: `client\docs\look-lock\memories-empty.png` when a look-lock pass runs. Not a PR 1 merge gate.
- Tests write temp files through `FakeCaptureIndex`.

---

## API / interface changes

### Client (new)

| Symbol | Path |
|---|---|
| `MemoriesViewModel` | `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.h` |
| `MemoryListModel` | same folder, or nested as `OccasionModel` is today |
| `memories` descriptor (not a class, **K6**) | `D:\projects\tripplanner\client\src\artwork\MemoriesDescriptor.cpp` |
| `FakeCaptureIndex` | `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h` |
| `MemoriesScreen.qml` | `D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml` |
| `MemoryDetail.qml` | `D:\projects\tripplanner\client\qml\components\MemoryDetail.qml` |
| `PersonSearch.qml` (**K27**) | `D:\projects\tripplanner\client\qml\components\PersonSearch.qml` |
| `FakeFaceIndex` (**K27**) | `D:\projects\tripplanner\client\tests\fake\FakeFaceIndex.h` |

### Client (do not add)

| Symbol | Why |
|---|---|
| `client\src\memories\CaptureIndex.h` | Brief 15 owns `client\src\capture\CaptureIndex.h` |
| `client\src\memories\EmptyCaptureIndex.*` | Null index + fake. No colliding type name |
| `client\src\memories\FaceIndex.*` | Brief 15 PR 6 owns the face index and `faces/index.json` (**K27**) |
| A merged or cross-scope face index | Brief 15 **K36** and invariant **I6**. One index per scope |
| An ONNX Runtime call, a detector, or a model file | Brief 15 PR 6 owns detection and embedding |

### Client (touch)

| File | Change |
|---|---|
| `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` | Consume as written. Drop `markRejected`. `ingestRemote(row, bytes)` matches `remote_id` and `created_by` (**K22**). **Ask Brief 15 to carry two arrays in the one ledger:** `tombstones[]` (**K12**) and `conflicts[]` (**K22**). Both stay inside `index.json`; no sidecar, per Brief 15 K3 |
| `D:\projects\tripplanner\client\src\main.cpp` | Glue: construct Brief 15 index, pass to `MemoriesViewModel` |
| `D:\projects\tripplanner\client\qml\Destinations.qml` | **K23** |
| `D:\projects\tripplanner\client\qml\AppFrame.qml` | Load `MemoriesScreen` |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.h` | `memoriesChannel()` |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp` | Traveler env only |
| `D:\projects\tripplanner\client\CMakeLists.txt` | ViewModel + QML; include `src/memories` and `src/capture` |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | BIND_RE + CHROME + CONTENT; measure; do not raise unless needed |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Fail fixture `memories` key |
| `D:\projects\tripplanner\client\tests\CMakeLists.txt` | New test binaries. Do not steal Brief 15 `tst_capture_index.cpp` name for a second suite unless extending that file |
| `D:\projects\tripplanner\client\tests\qml\tst_theme.qml` | `tabs[3].page === "memories"`, empty `stubLine` |

### Server

Neither brief changes PocketBase. No hook. `memories.caption` stays user text, max 500. Seed A/B/C rows stay legal on the server and stay off this tab.

### Transport

This brief: `get` (and the existing `post` for auth + file token). No new verbs here.

---

## Data model changes

**None on PocketBase from this brief.** Brief 15 migration `015_face_enrollment.js` adds
`enrollment_photos`, `face_signature`, and `face_signature_model` to `users`. That migration is
Brief 15's, and this brief only paints the sheet that fills the first field (**K27**).
**The number is 015, not 012:** Phase 1 of the access wave holds `012`, Brief 12 holds `013`, and
Brief 11 holds `014`, so `015` is the first free number. Do not renumber it back.

Brief 15 already stores `review_state`, `trash_after`, `poster`, `duration_ms`, `backup = local_only`. This tab mutates `caption`, `review_state`, and `trash_after`. No sidecar. Do not treat `screened` as a share verdict.

Two local additions, both off PocketBase:

| Store | Change |
|---|---|
| `index.json` `tombstones[]` | New. One row per purged capture (**K12**). Identity and instant only. |
| `index.json` `conflicts[]` | New. One row per caption divergence (**K22**). Field names match the `conflicts` collection so Phase 5 step 5.5 can promote them. Still one ledger, still no sidecar. |
| `faces/index.json` | **Read, plus the local gallery.** Brief 15 PR 6 creates the file, version 1, one per scope. `confirmMatch` appends one row to the open scope's `gallery[]`. This tab never merges two files, and it never adds a face key to `captures/index.json` (**K27**, Brief 15 **K36**). |
| `users.enrollment_photos` | **Not written here.** `enrollPerson(userId, photos)` hands up to five photographs to the Brief 15 enrollment seam, and Brief 15 PR 6 owns the migration and the write. This brief adds no transport verb (**K7**), never writes `face_signature`, and never re-fits it (**K27**, Brief 15 **K35**). |

The first two are not server writes. The third is a hand-off: this brief paints the enrollment
sheet, and Brief 15 PR 6 performs the write. This brief still adds no collection, no rule change,
and no transport verb.

`device_clocks` / `clocks[]`: read-only. No solver (**K25**).

---

## Alternatives considered

### 1. Stock the fixture with Escape photos

**Rejected.** Brief 06 K12. Empty is honest.

### 2. Ship albums, share, and screening in this brief

**Rejected.** A09+ is after the sailing. Share is the highest-risk screen. Promotion cannot work on a single T4 collection. Tier-1 classifiers bounce to the later share brief.

### 3. A second `CaptureIndex` under `client\src\memories\`

**Rejected.** Same C++ name, two folders, two ledgers. Brief 15 K3 is the store.

### 4. PATCH caption and DELETE trash on PocketBase now

**Rejected for this brief.** This brief adds no verbs and no full sync. Local `index.json` is enough for sailing review.

### 5. List T4 rows with the artwork editor user

**Rejected.** T4 is author-only. **K8**. Brief 15 does not create T4 rows.

### 6. Host CaptureBar on Memories for Windows

**Rejected.** Brief 15 wins the capture host (`--page capture`). This tab lists only.

---

## Security and privacy

| Threat | Severity | Mitigation |
|---|---|---|
| Auto-pool into Scope A / B | **High** | **K3**. No create. No scope picker. |
| Artwork editor lists T4 | **High** | **K8**. Mailbox denylist. Ingest 0. |
| Seed A/B/C fixtures stock the tab | **High** | **K22**. Match `remote_id` only. Never append. |
| T4 file URL in QML | **High** | **K24**. File-token GET. `file://` only. |
| Screening label on the server | **High** | **K5**. Ingest denylist includes `screened`. |
| Treat `screened: false` as clean then share | **High** | No share UI. Later brief must classify before promotion. |
| A person search answers across two scopes | **High** | **K27** and Brief 15 **K36**. One index per scope. The picker names the one scope that answers. |
| A confirmed match leaks a person's presence in a scope the searcher cannot open | **High** | **K27**. A match and the local gallery stay in the scope that made them. Invariant **I6**. |
| A face index reaches an export, an album, or a backup | **High** | Brief 15 **K36**. The index is a derived artifact and it never leaves the device. |
| One scope's pixels reach `users.face_signature` | **High** | **K27** and Brief 15 **K35**. Only enrollment photographs feed the signature, and `confirmMatch` never writes back. |
| Caption in a push | Medium | **K19**. |
| Agent-written copy in the fixture | Medium | **K2**, **K4**. Gate fails a `memories` key. |
| Other member reads T4 via channel | Low | Isolation test 8. Client drops `created_by != authedId`. |

---

## Observability

- `MemoriesViewModel::lastError` empty when idle. Empty list plus no error is offline.
- `MemoriesChannel::lastError` for tests. Do not log a caption or a person-named path.
- `purgeExpired` count is test-visible, not painted.

---

## Rollout plan

1. PR 1 destubs the tab against a null / fake index. Users see "Nothing captured."
2. Glue PR (after Brief 15 `CaptureIndex` exists) wires `main.cpp`.
3. PR 2–3 unlock caption and trash on that index.
4. PR 4 is optional. Default idle. Traveler env only.
5. PR 6 adds the enrollment sheet and the person search after Brief 15 PR 6 lands. A null face
   index leaves the control off, so the tab still ships without it.
6. Rollback: restore `page: "stub"` and the old stubLine. Files and `index.json` stay.

Feature flag: none. The empty page is the off state.

---

## Open questions

| # | Question | Document default |
|---|---|---|
| **Q1** | Trash retention length? | **7 days.** |
| **Q2** | Traveler env now, or wait for leftover A01 login? | **Specify env. Ship idle.** `TP_MEMORIES_*`. Never artwork-client. No Brief 15 upload pair. |
| **Q3** | Play voice or video in v1? | **No.** Paint Brief 15 `poster` and `duration_ms`. No Multimedia. |

No question blocks PR 1. Q2 blocks only the production path of PR 4.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Brief 15 slips | Medium | Null index. Honest empty. Tab still destubs. |
| Two CaptureIndex headers | **High** | **K14**. Closed. |
| Channel used with artwork-client | **High** | **K8** unit test. |
| QML `http://` thumbnail | **High** | **K24**. `verify-ui.ps1`. File-token fail skips ingest. |
| Word-budget gate goes red | Medium | Clear 6-word stub. Bind chrome. Do not raise `CHROME_BUDGET` unless a literal remains. |
| Agents fill `escape_day6.json` | **High** | Gate on the key. |
| A purged photo returns on the next pull | **High** | **K12** tombstones. `ingestRemote` refuses a tombstoned id. TDD 01 gap C6 and Phase 5 step 5.5 own the server half. |
| A typed note is replaced by different server text with no trace | **High** | **K22** case (c). Keep local, write a `conflicts` record. product-spec §13.2 forbids last-write-wins. |
| An ingest rule the code cannot evaluate | Medium | **K22** rewritten against `created_by` and a matching `remote_id`. No `scopes.kind`, because none exists. |
| Seed T4 rows listed as memories | **High** | **K22**. ingested 0 on unknown `remote_id`. |
| A fourth hand-written channel class | **High** | **K6** descriptor. TDD 01 §4 I3 and §6.4. |
| A merged face result across scopes | **High** | **K27**, Brief 15 **K36**, invariant **I6**. One scope answers. A test pins zero rows from a second scope. |
| A correction re-fits the global signature | **High** | **K27**. `confirmMatch` writes the local gallery only. Brief 15 **K36** forbids self-refinement. |
| A per-scope name control returns as `tagFace` | **High** | **K27**. The slot does not exist. Enrollment is global and happens once. |
| A source badge or a source filter splits one list in two | Medium | **K28**. The class is a field, per invariant **I3**. A test fails any property that names the class. |
| The person search skips imported photographs | **High** | **K28**. The face index reads pixels, not origin. A test expects two matches from one `app_capture` and one `imported` photograph. |
| A Windows-only render path drifts from the phone render | Medium | **K28**. Windows paints the local index plus the same server bytes, through the same file-token GET and the same `file://` rule (**K24**). |

---

## Gate changes

### `D:\projects\tripplanner\client\tools\verify-ui.ps1`

1. Keep QML no-network greps.
2. Fail if `client\fixtures\escape_day6.json` matches `"memories"`.
3. `MemoriesChannel` under `src\artwork\`. Still fail `:8091`, `100.102.12.105`, `PocketBase`, `http://`.
4. Prefer fake-transport tests that do not link Network.
5. Word-budget script changes land with the first new bind.

### `D:\projects\tripplanner\tools\verify.ps1`

This brief adds no server test file and no hook. Isolation tests 8 and 9 stay.

### `D:\projects\tripplanner\client\tools\word_budget_check.py`

BIND_RE + CHROME + CONTENT as **K10**. ASCII only. Measure after destub. Do not raise the budget unless a literal remains.

### Coverage

Client floor 99% lines. `MemoriesViewModel` + fake index + `MemoriesChannel` error paths.

---

## Test seams

Every seam: expected, edge, error.

### Seam 1 — Destinations and frame

| Case | Kind | Expect |
|---|---|---|
| `tabs[3].page` | expected | `"memories"` |
| `stubLine` | expected | empty |
| `--page memories` | expected | destination `memories` |
| Unknown page | edge | Today |
| Ports / Pack | edge | still `stub` |
| Memories does not open capture | expected | no `CaptureScreen` from this tab |

### Seam 2 — CaptureIndex review methods

Extend Brief 15 `tst_capture_index.cpp` after glue, or `tst_memories_review.cpp` against `FakeCaptureIndex`.

| Case | Kind | Expect |
|---|---|---|
| Empty | expected | `listVisible` empty |
| One photo | expected | one row; derived `fileUrl`; empty caption |
| One video | expected | derived `posterUrl` when `poster` set; `duration_ms` > 0 |
| `setCaption` 500 | expected | stored |
| `setCaption` 501 | error | false; old value kept |
| Confirm trash | expected | **leaves the visible list**; enters trash |
| Restore | expected | back on visible |
| `purgeExpired` before 7 days | edge | still in trash |
| `purgeExpired` after 7 days | expected | gone from both lists; file deleted |
| `confirmTrash` on protected | error | false; still visible |
| One `app_capture` row plus one `imported` row | expected | one list of two rows; one sort order; no class filter (**K28**) |
| An `imported` row through the caption and trash paths | expected | same behaviour as an `app_capture` row |
| A row with an empty `source` | edge | listed; read as `app_capture` (Brief 15 **K37**) |
| A property or a role that names the source class | **error** | absent from the ViewModel and from `MemoryListModel` |
| `ingestRemote` drops `screened` | edge | key not required for display; not sent onward |
| `ingestRemote` empty caption onto local note | edge | local caption kept; **no** conflict record |
| `ingestRemote` server caption onto an empty local caption | expected | server text taken; no conflict record |
| `ingestRemote` different non-empty caption both sides | **error** | local text kept; every other field ingested; one `conflicts` record holds both versions with their origins (**K22**) |
| Same divergence twice | edge | one record, not two |
| `ingestRemote` unknown `remote_id` | error | ingested 0; no new row |
| `ingestRemote` row whose `created_by` is another user | error | ingested 0 |
| Seed Scope B T4 row | error | ingested 0; no local row holds its id |
| `ingestRemote` match on `remote_id` | expected | bytes under `AppDataLocation/captures/` |
| `purgeExpired` after 7 days | expected | file gone; row gone from `entries`; one tombstone appended |
| `ingestRemote` of a tombstoned id | error | ingested 0; no row returns |
| `listVisible` / `listTrash` with tombstones present | expected | tombstones never appear |
| Tombstone contents | boundary | id, `remote_id`, `deleted_at`, `device_local_id`. No caption, no path, no coordinates |

### Seam 3 — ViewModel

| Case | Kind | Expect |
|---|---|---|
| Null index | expected | `emptyLine` is two words; `hasItems` false; no crash |
| Two `day_date` values | expected | newest day first |
| `setSelectedCaption` | expected | `setCaption` called |
| Remote `http://` source | error | `selectedSource` empty |
| Photo `file://` | expected | passed through |
| Video with poster | expected | `selectedPoster` is `file://` |
| Voice with duration | expected | `durationLine` non-empty |
| Visible 0, trash > 0 | expected | `emptyLine` set; `trashLabel` set |

### Seam 4 — Channel

| Case | Kind | Expect |
|---|---|---|
| Unset env | expected | 0 GET; ingested 0 |
| Artwork-client mailbox | error | 0 ingest |
| Traveler token, new seed id | error | ingested 0; local list unchanged |
| Transport down (status 0) | error | local list unchanged |
| Row `created_by` other user | error | dropped |
| 31 rows | edge | all ingested (`perPage=50` is one page) |
| 51 rows | edge | page 2 fetched |
| File-token fail | error | no ingest; no QML URL |
| Screening keys on JSON | edge | not persisted as share labels |

### Seam 5 — Word budget and no-fake

| Case | Kind | Expect |
|---|---|---|
| Empty at rest | expected | `emptyLine` is 2 words |
| Fixture `memories` key | error | verify-ui FAIL |
| QML `http://` | error | no-network FAIL |
| QML has no `"Confirm"` literal | expected | bind `confirmLabel` |

### Seam 6 — Caption authorship

| Case | Kind | Expect |
|---|---|---|
| No `memories` key in fixture | expected | pass |
| ViewModel is the only production setter | expected | no other `setCaption` caller outside tests and Brief 15 |

### Seam 7 — Enrollment and person search (**K27**)

| Case | Kind | Expect |
|---|---|---|
| Null `FaceIndex` | expected | no search control; `noMatchLine`; no crash |
| Empty index | expected | `people` empty; `matches` empty |
| Enroll one person with three photographs | expected | one hand-off to the Brief 15 seam; no per-scope row |
| Enroll with six photographs | error | refused at five; no hand-off |
| Enroll with zero photographs | error | refused; no hand-off |
| Enroll once, then search in scope A and in scope B | expected | each scope answers from its own media, with the same person |
| Search a person | expected | every match in the open scope; each source is `file://` |
| Second scope holds the same person | **error** | zero rows from the second scope; results never merge |
| `confirmMatch` in scope A, then open scope B | **error** | the correction does not appear in scope B |
| `confirmMatch` writes back to `users` | **error** | never; the local gallery only |
| Change the scope picker | expected | `scopeName` changes; the result list reloads |
| `confirmMatch` on the same face twice | edge | one gallery row, not two |
| Face box on a photograph with no face row | edge | no control painted |
| `captures/index.json` after a correction | boundary | unchanged; no face key added |
| A `tagFace(faceId, name)` slot exists | **error** | the symbol is absent from the ViewModel |
| One `app_capture` and one `imported` photograph of one person, one scope | expected | two matches; no property names the class (**K28**) |
| An imported photograph with a face, in a scope with no enrolled person | edge | it joins `faces[]`; `matches` stays empty |
| Any export, album, or backup path | **error** | the face index is never named |

### Seam 8 — The review tray and the banner (**K29**)

| Case | Kind | Expect |
|---|---|---|
| Pending count 0 | expected | no badge; no banner |
| Pending count 5, never seen | expected | badge shows 5; banner shows once |
| Same calendar day, second app open | **edge** | badge shows 5; **banner does not show** |
| Next calendar day, count still 5 | **edge** | **banner does not show**; the count did not grow |
| Next calendar day, count grew to 9 | expected | banner shows once |
| Dismiss at 5, then count grows to 9 | expected | banner shows again |
| Dismiss at 5, then relaunch the app at 5 | **error** | **banner does not show**; a snooze is not a launch timer |
| Banner painted | boundary | non-modal; Today keeps focus; no overlay and no dim |
| Tray opens with 3 singletons and one group of 4 | expected | 4 items preselected: 3 singletons plus 1 suggested frame |
| Expand the group | expected | all 4 frames listed; the `+3` chip count matches |
| Group count after any tray action | boundary | never falls; no frame is hidden and none is discarded |
| Tap a non-suggested frame | expected | preselection moves; the suggested frame stays listed |
| `Approve day` on a day with 4 preselected items | expected | 4 approval calls; **two taps** reach a shared day |
| `Approve day` with nothing preselected | edge | zero approval calls; no error |
| `shareDayEnabled` before Screening has an owner | **error** | false; `shareDay` is a no-op; `shareDayBlockedLine` paints |
| `Share this day with the trip` control | boundary | present and **disabled**, never hidden (**Brief 15 K10**) |
| A per-item scope control | **error** | the symbol is absent; only the day header shares |
| An `approveAll` slot | **error** | absent; the day is the unit |
| "Needs a day" header position | expected | sorts last, after every settled day |
| Shortlist of 2 with `Probably` | expected | 2 chips; one confidence word; one reason line |
| Shortlist of 3 with `Maybe` | expected | 3 chips |
| `Cannot tell` | **boundary** | **zero chips**; the plain day list paints instead |
| Any percentage string | **error** | absent from the ViewModel and from QML |
| A preselected day chip | boundary | still requires a tap; no write happens on paint |
| `useForNext` on a bracket of 10 | expected | 7 items take the day; the 8th does not |
| Partial media access | expected | `pickerFallbackLine` once; tray empty; **zero** re-prompts on a second open |
| Windows | expected | badge, banner, and tray all paint; not `Theme.phoneChrome` |
| QML computes a day, a group, or a preselection | **error** | absent; C++ owns all three (**K15**) |
| Any tray QML literal | **error** | absent; every string binds |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

**The count: seven numbered, seven live.** The numbers run PR 1 to PR 7, and none is struck. Always
give both numbers together, the same form design brief 15 uses. A bare count invites a
disagreement, because a struck number makes the two figures differ.

**The precedence rule, so the next disagreement settles itself.** `D:\projects\tripplanner\docs\tdd-01-architecture.md`
owns the plan, the waves, and the phases. This plan owns the step list for the Memories screens.
Where `D:\projects\tripplanner\docs\channel-pr-tracker.md` disagrees with a title or a dependency
below, this plan wins and the tracker is corrected.

### PR 1 — Destub Memories (honest empty)

- **Title:** Destub the Memories tab with a nullable CaptureIndex
- **Files:** `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.h`; `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.cpp`; `D:\projects\tripplanner\client\tests\fake\FakeCaptureIndex.h`; `D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml`; `D:\projects\tripplanner\client\qml\Destinations.qml`; `D:\projects\tripplanner\client\qml\AppFrame.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_memories_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_memories_chrome.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_theme.qml`; `D:\projects\tripplanner\client\tools\word_budget_check.py`; `D:\projects\tripplanner\client\tools\verify-ui.ps1`
- **Depends on:** none
- **Changes:** `page: "memories"`, empty `stubLine`. ViewModel accepts `CaptureIndex *` (null = empty). **Do not add** `client\src\memories\CaptureIndex.h`. Empty line **"Nothing captured."** All chrome on binds. Gate fails a `memories` key in `escape_day6.json`. Measure `CHROME_BUDGET`; do not raise it unless a literal remains. Ports and Pack stay stubs. No capture host on this tab.

### PR 2 — Detail sheet and user caption

- **Title:** Let the user caption a local capture
- **Files:** `D:\projects\tripplanner\client\qml\components\MemoryDetail.qml`; `D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml`; `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.cpp`; `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` (add `setCaption` if Brief 15 has landed); `D:\projects\tripplanner\client\tests\tst_memories_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_memories_review.cpp`; `D:\projects\tripplanner\client\tools\word_budget_check.py`
- **Depends on:** PR 1
- **Changes:** Select a row. Bind caption onto Brief 15 `caption`. Cap 500. Refuse 501. Photo `fileUrl`. Video `posterUrl`. `durationLine` from `duration_ms`. No agent copy.

### PR 3 — Confirm-trash, restore, 7-day expiry

- **Title:** Add confirm-trash, restore, and 7-day expiry on index.json
- **Files:** Brief 15 `CaptureIndex` (already has `review_state` / `trash_after`); ViewModel; `MemoriesScreen.qml`; `tst_memories_review.cpp`; `tst_memories_view_model.cpp`
- **Depends on:** PR 2
- **Changes:** **K11** / **K12**. No `rejected`. `listVisible` excludes trash and tombstones. Trash row paints `trashLeaveLine`. Protected no-op. `purgeExpired` on refresh writes a tombstone, deletes the media and the poster, and never calls PocketBase. Tombstone shape pinned. No PocketBase DELETE.

### PR 4 — Optional traveler list, as a descriptor

- **Title:** List live T4 memories through a memories descriptor on the shared asset channel
- **Files:** `D:\projects\tripplanner\client\src\artwork\MemoriesDescriptor.cpp`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.h`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp`; `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` (`ingestRemote`, tombstones, conflict record); `D:\projects\tripplanner\client\tests\tst_memories_channel.cpp`; fake transport; `D:\projects\tripplanner\client\tools\verify-ui.ps1`
- **Depends on:** PR 1 and PR 3 (tombstones). **TDD 01 §6.4** for `AssetChannel` and the asynchronous transport. Production list is the local index. The optional GET stays idle without traveler env.
- **Changes:** A descriptor, not a class (**K6**). GET list + file-token GET only. Traveler env. Artwork-client → idle. `ingestRemote(row, bytes)` matches `remote_id` **and** `created_by` (**K22**). Seed A/B/C, unknown ids, and tombstoned ids → ingested 0. Divergent captions write a `conflicts` record and keep the local text. No append. No POST create. No new verbs. Pin: seed-shaped T4 row with a new id → ingested 0. Default useful path is local index only.

### PR 5 — Glue Brief 15 index into Memories

- **Title:** Wire CaptureIndex into MemoriesViewModel
- **Files:** `D:\projects\tripplanner\client\src\main.cpp`; `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_memories_view_model.cpp`
- **Depends on:** PR 1 and Brief 15 PR that ships `D:\projects\tripplanner\client\src\capture\CaptureIndex.h`
- **Changes:** Production `create()` uses `FileCaptureIndex` on `QStandardPaths::AppDataLocation + "/captures/"`. One `index.json`. No second tree.

### PR 6 — Enrollment sheet and person search

- **Title:** Enroll a person once and find that person in one scope
- **Files:** `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.h`; `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.cpp`; `D:\projects\tripplanner\client\qml\components\PersonSearch.qml`; `D:\projects\tripplanner\client\qml\components\MemoryDetail.qml`; `D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml`; `D:\projects\tripplanner\client\tests\fake\FakeFaceIndex.h`; `D:\projects\tripplanner\client\tests\tst_memories_person_search.cpp`; `D:\projects\tripplanner\client\tools\word_budget_check.py`
- **Depends on:** PR 2 and **Brief 15 PR 6**, which owns migration `015_face_enrollment.js`, the signature, `faces/index.json`, the detector, and the models.
- **Changes:** The enrollment sheet takes up to five photographs of one person and calls
  `enrollPerson(userId, photos)`. Enrollment happens **once, globally** (**K27**, Brief 15
  **K35**). A wrong match is corrected with `confirmMatch(faceId, userId)`, which writes the open
  scope's local gallery only and never re-fits the signature (Brief 15 **K36**). **There is no
  `tagFace(faceId, name)` slot.** A scope picker names the one scope that answers, and **results
  never merge across scopes**, per invariant **I6**. `MemoriesViewModel` holds `FaceIndex *`; null
  gives an empty result, no control, and no crash. New chrome binds `scopeLabel`, `enrollLabel`,
  `enrollPromptLine`, `confirmMatchLabel`, and `noMatchLine`. No QML literal. No detector, no model
  file, no ONNX Runtime call, and no transport verb in this brief. Per Brief 15 **K34**, name no
  per-medium type.

### PR 7 — The review tray, the badge, and the Today banner

- **Title:** Review and approve scanned items by trip day, in two taps
- **Files:** `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.h`;
  `D:\projects\tripplanner\client\src\memories\MemoriesViewModel.cpp`;
  `D:\projects\tripplanner\client\src\memories\ReviewTrayModel.h`;
  `D:\projects\tripplanner\client\src\memories\ReviewTrayModel.cpp`;
  `D:\projects\tripplanner\client\src\memories\BannerPolicy.h`;
  `D:\projects\tripplanner\client\src\memories\BannerPolicy.cpp`;
  `D:\projects\tripplanner\client\qml\components\ReviewTray.qml`;
  `D:\projects\tripplanner\client\qml\components\ReviewBanner.qml`;
  `D:\projects\tripplanner\client\qml\components\JillBottomNav.qml`;
  `D:\projects\tripplanner\client\qml\screens\MemoriesScreen.qml`;
  `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml`;
  `D:\projects\tripplanner\client\CMakeLists.txt`;
  `D:\projects\tripplanner\client\tests\tst_review_tray.cpp`;
  `D:\projects\tripplanner\client\tests\tst_banner_policy.cpp`;
  `D:\projects\tripplanner\client\tests\tst_memories_chrome.cpp`;
  `D:\projects\tripplanner\client\tools\word_budget_check.py`
- **Depends on:** PR 1 and PR 5. **Brief 15 PR 9** produces the proposed items, and **Brief 15
  PR 10** produces the day shortlist. The tray paints an empty list without either, so PR 7 may
  merge first and light up when Brief 15 lands.
- **Changes:** **K29**. The tray is a surface over **Brief 15** output. It scans nothing, imports
  nothing itself, and computes no day.
  - **Badge.** `pendingCount` on the Memories nav item. Zero hides it. **It never animates and it
    never nags.**
  - **Banner.** `BannerPolicy` is pure and testable: it returns true at most **once per calendar
    day**, and **only when the pending count grew** past `banner_seen_count`. A dismiss writes the
    current count, so the snooze ends when new items arrive, **not at the next launch**.
    Non-modal, no focus grab, no dim.
  - **Tray.** Group under trip-day headers, newest first, "Needs a day" last. Preselect **every
    singleton plus one suggested frame per group**. A `+N` chip expands a group, and **no frame is
    ever hidden or discarded**.
  - **Day controls.** `Approve day` (2 words) and `Share this day with the trip` (6 words) on every
    header. **A whole day costs two taps.** `Share` ships **disabled** with
    `shareDayBlockedLine`, because **Brief 15 K10** blocks every promotion path until Screening has
    an owner. Disabled, never hidden.
  - **Shortlist.** Paint up to three chips, one word of `Probably` / `Maybe` / `Cannot tell`, one
    reason line, and `Use for the next 7 items`. **No percentage.** On `Cannot tell`, paint the
    plain day list and **zero** chips.
  - **Word budget.** Every string binds. No QML literal, so `CHROME_BUDGET` does not move.
- **Tests:** Seam 8 above, in full. Expected, edge, and error on each. `BannerPolicy` is pure, so
  its whole truth table is a unit test with an injected clock and no Qt UI type. Pin that
  `shareDay` is a no-op while disabled, that no `approveAll` slot exists, that no per-item scope
  control exists, and that no percentage string reaches the ViewModel or QML.

PR 1 is independently mergeable as "Nothing captured." PR 4 does not destub. PR 5 is the compile-time include, not a runtime miss. PR 7 paints an empty tray until Brief 15 PR 9 lands, so neither brief blocks the other.

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\client\qml\Destinations.qml` | Memories stub to destub |
| `D:\projects\tripplanner\client\qml\AppFrame.qml` | Stub loader |
| `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` | Brief 15 store this brief consumes |
| `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-03d5be17.md` | Brief 15 in-flight design |
| `D:\projects\tripplanner\docs\app-spec.md` §4.1, §6.3, §10, §12, §15 A09+ | Tab meaning, capture, review, no-fake |
| `D:\projects\tripplanner\docs\product-spec.md` §10 | Filing, purge, default-deny, screening |
| `D:\projects\tripplanner\docs\access-control-contract.md` §5, §7.4 | T4, promotion copy, file URL trap |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:244` | `memories` fields; `caption` max 500 |
| `D:\projects\tripplanner\pb\pb_hooks\collection_rules.js:37` | T4 |
| `D:\projects\tripplanner\tests\access\isolation.test.js:251` | T4 isolation + file deny |
| `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` | `memories.caption` is not the hero line |
| `D:\projects\tripplanner\client\src\artwork\ArtworkTransport.h` | GET / POST today |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp:35` | artwork-client default |
| `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp:394` | list helper has no paging |
| `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp:439` | file-token dance to reuse |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | Literal + nav + stub count |
| `D:\projects\tripplanner\docs\channel-pr-tracker.md` | Item 14, Brief 15 → 18, shared locks |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K34** | One `media-capture` library, one `MediaCapture` API |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K35** | Enroll once, globally; `users.face_signature`; migration `015_face_enrollment.js` |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K36** | Per-scope matches, `faces/index.json`, no self-refinement |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K37** | Two media source classes; `source` is a field, never a branch; full-resolution import |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **PR 8** | The import path: the system photo picker on Android, a chosen folder on Windows |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K38** | The library scan, the near-duplicate grouping, and the suggested frame this tray shows |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K38** section 13 | One day-level share control; no per-item scope control |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K39** | The day shortlist: three chips, one confidence word, one reason line, no percentage |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` **K10** | Screening has no owner, so `Share this day with the trip` ships disabled |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` §4 | Invariant **I6**: no derived artifact crosses a scope boundary |

---

## PR Plan (DAG)

```
PR 1 destub + nullable index   (mergeable now)
 ├─ PR 2 caption / detail
 │    ├─ PR 3 confirm-trash
 │    │    └─ PR 4 traveler list descriptor   (needs PR 1 and PR 3 for tombstones;
 │    │                                        idle without traveler env)
 │    └─ PR 6 enrollment sheet + person search   (needs Brief 15 PR 6)
 └─ PR 7 review tray + badge + banner   (empty until Brief 15 PR 9;
                                         chips until Brief 15 PR 10)

Brief 15 CaptureIndex ── PR 5 glue (main.cpp)
```

Independently mergeable: PR 1 alone. PR 7 merges on PR 1 and PR 5, and it paints an honest empty
tray until **Brief 15 PR 9** produces items.

---

## Revision summary

Rev 7 (2026-08-15), Kelby's scan and clock rulings, on the surface side.

- **K29**: the review tray. **Brief 15 K38** scans the device library on every app open and proposes
  items; this tab shows them.
- **Two entry points.** A **count badge on Memories is permanent and never nags**. A **Today banner
  is one line and non-modal**, appears **at most once per calendar day**, and **only when the
  pending count grew**. **Dismissing snoozes until new items arrive, not until the next launch.**
- **The tray groups under trip-day headers.** Preselected on open: **every singleton, plus one
  suggested frame per near-duplicate group**. A group paints a **`+3` style chip that expands**, and
  **no frame is ever hidden or discarded**.
- **Each day header carries `Approve day` and `Share this day with the trip`, so a whole day costs
  two taps.** The share control ships **disabled**, never hidden, because **Brief 15 K10** blocks
  every promotion path until Screening has an owner.
- **The tray paints the Brief 15 K39 day shortlist**: up to three day chips, one word from
  `Probably` / `Maybe` / `Cannot tell`, one falsifiable reason line, and `Use for the next 7 items`.
  **No percentage.** `Cannot tell` paints the plain day list and zero chips.
- New ViewModel members, all bound: `pendingCount`, `bannerVisible`, `bannerLine`,
  `approveDayLabel`, `shareDayLabel`, `shareDayEnabled`, `shareDayBlockedLine`, `needsDayLabel`,
  `pickerFallbackLine`, `confidenceWord`, `reasonLine`, `useForNextLabel`, `dayChips`,
  `groupExtraCount`, and `tray`. New QML: `ReviewTray.qml` and `ReviewBanner.qml`, with **no
  literal**, so `CHROME_BUDGET` does not move.
- New **Seam 8** covers the tray and the banner. **PR 7** ships it.

Rev 6 (2026-08-15), Kelby's import ruling.

- **K28**: a memory may be `app_capture` or `imported`. The tab lists both in one list and branches
  on nothing. It adds no source badge, no source filter, and no second list. A quiet marker may
  stay only where one already exists.
- **The Windows client renders the same bytes every other client renders.** Windows has no camera
  roll, and this tab has no picker on any platform (**K20**). It paints the local index plus the
  rows the traveler list channel ingested.
- **The face index covers imported photographs.** A picked photograph joins the open scope's
  `faces/index.json` the same way a captured one does, and a person search returns both (**K27**).
- Brief 15 **K37** owns the `source` field and **Brief 15 PR 8** owns the import path: the system
  photo picker on Android, and a chosen folder on Windows.

Rev 5 (2026-08-15), Kelby's media pass.

- **K27**: the tab gains the enrollment sheet and the person search. It consumes
  `faces/index.json`, which Brief 15 PR 6 writes at idle. This brief builds no index.
- **Enrollment happens once, globally.** `enrollPerson(userId, photos)` and
  `confirmMatch(faceId, userId)` replace a slot shaped like `tagFace(faceId, name)`. A correction
  writes the local confirmed gallery only, per Brief 15 **K36**.
- A scope picker names the one scope that answers. **Results never merge across scopes**, per
  Brief 15 **K36** and TDD 01 §4 invariant **I6**.
- New PR 6, new Seam 7, new `FakeFaceIndex`, and five new chrome binds. Brief 15 **K34** keeps
  capture one library and one `MediaCapture` API, so this brief names no per-medium type.

Rev 4 (2026-08-14), architecture pass against TDD 01.

- **K6**: no `MemoriesChannel` class. The list is a `memories` descriptor on the one `AssetChannel` (invariant I3, §6.4). The transport is asynchronous.
- **K22** case (c): a divergence between two different non-empty captions no longer overwrites. It keeps the local text and writes a `conflicts` record that holds both versions. product-spec §13.2 forbids last-write-wins; TDD 01 §12 cites this brief as the reason the conflict seam must land first. The record shares the field names of the `conflicts` collection (`002_collections.js:307-314`) and Phase 5 step 5.5 promotes it.
- **K22** ingest gate: the personal-scope rule was unevaluatable, because no personal scope and no `scopes.kind` field exist. Rewritten against `created_by` equal to the authed user id plus a matching `remote_id`. That gate is strictly narrower, and adding `scopes.kind` would change the access model, which this brief must not do.
- **K12**: `purgeExpired` writes a tombstone and `ingestRemote` refuses a tombstoned id, so a purged photo does not re-pull once `sync` lands (gap C6). The server half belongs to Phase 5 step 5.5.

Rev 3 (2026-08-14) matches Brief 15 rev 1.

- Brief 15 is local-only. `backup = local_only`. No `MemoryChannel` POST. No `postParts`. No `patch`. No `assertMemoryPersonalScope`. Delete those claims.
- Consume `poster` and `duration_ms`. Derived `fileUrl` / `posterUrl`. `ingestRemote(row, bytes)`. `remote_id` only. Drop `markRejected`.
- Ledger: `QStandardPaths::AppDataLocation + "/captures/"`.
- PR 4 does not append seed T4 Scope A/B/C. Unknown `remote_id` → ingested 0. Default path is local index only.
- Rev 2 locks that still hold: one `CaptureIndex`, confirm-trash, screening bounce, no Windows capture host, no DeviceClock solver.

Rev 8 (2026-08-15) corrects one number. The Brief 15 face-enrollment migration is
`015_face_enrollment.js`, not `012_face_enrollment.js`. Phase 1 of the access wave holds `012`,
Brief 12 holds `013`, and Brief 11 holds `014`, so `015` is the first free number. All three
citations in this brief now read `015`. Nothing else changed, and no design decision moved.

---

*End of Design Brief 18.*

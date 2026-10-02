# TP-21 Spec — Memories: capture, browse, share

| Field | Value |
|---|---|
| **Ticket** | TP-21 Memories capture browse share |
| **Kind** | Spec only. No code, no PR. |
| **Wave / stage** | Wave stage 1, Travel lane. Aligns **Brief 15** (capture host + `CaptureIndex`), **Brief 18** (Memories tab review/purge/share UI), **Brief 19** (screening owner / share unlock). |
| **Document** | `docs/reviews/wave-memories-capture-spec/01-spec.md` |
| **Author** | opencode, for Kelby |
| **Date** | 2026-09-22 |

This document is the execute-ready product+client spec for the Memories surface end to end: take
→ stamp → list → open → filter → share. It is **spec only**. It does not implement, open a PR, touch
TP-19 publish/verify, or invent diary/calendar events.

---

## 1. Problem / why now

The Memories surface is the read side of the trip's raw media, and the write side already exists.
Brief 15 (capture) ships the device host and the disk ledger. Brief 18 (Memories tab) ships the list,
review, caption, trash, review-tray, and person-search UI. Brief 19 (screening) owns the classifier
and the share gate. What is missing is one **execute-ready product+client spec that binds the six
flows together and names the exact seams** so the implement slice can be planned without re-deriving
the contracts.

Why now:

1. Capture writes real files and index rows (Brief 15, all PRs 1–10 built). Before the sailing on
   2026-09-26, media never captured is gone; the browse/share surface is what makes that capture
   useful to trip mates.
2. Sharing is the highest-risk screen in the product (product-spec §10.7: "The cost of one mistake
   is permanent"). It must be fail-closed, and today the gate exists (`ScreeningService::ready()`)
   but the promoted-share gallery must be specified against it, default-deny, so a passport cannot
   reach four people.
3. There is no single spec that answers "how does a tap on the Memories tab lead to a shared,
   stamped, screened day." The briefs each own a slice; this spec is the join, and the join is what
   an implementer plans against.

The six flows share one spine: every take is written by Brief 15's `CaptureController` into the one
`CaptureIndex` (Brief 15 **K33**, **K14**), stamped with the `DeviceClock` observation (Brief 15
**K7**, **K8**, **K9**), listed and reviewed by Brief 18's `MemoriesViewModel` (Brief 18 **K1**),
and shared only through the Brief 19 gate (**Brief 19 K4**). This spec pins that spine.

---

## 2. Non-goals

These are deliberately out of scope for TP-21 and must not be slipped into the implement stack:

- **Albums, print book, share links.** Product-spec §10.4; Brief 18 **K1**.
- **Retrospective** and "use this next time". Product-spec §10.5; Brief 18 non-goals.
- **Invented fixtures.** No `memories` key in `escape_day6.json`; honest empty (**Brief 18 K2**).
  The fixture does not invent memories and agents never author captions (**Brief 15 K12**).
- **A second `CaptureIndex`** under `client/memories/` (**Brief 18 K14**, **K33**). One ledger.
- **Network on Client.** No new channel class, no new transport verbs; the memories descriptor
  registers on the one `AssetChannel` (**Brief 18 K6, K7**; `tp_forbid_network`).
- **Implement in this job.** TP-21 is spec only; the PR breakdown in §9 is the implement plan.
- **Do not touch TP-19 publish/verify** — the screening classifier release path is owned elsewhere.
- **Do not invent diary / calendar events.** No occasion or occasion-diary write on this surface.
  `kind = note` is ingest-only, never a composer (**Brief 18 K26**).

---

## 3. Done-when checklist (testable)

Each item is verifiable from the codebase, a test, or a document — not from intent.

- [ ] The spec names one capture host (`CaptureScreen` overlay via `--page capture`, Brief 15 **K17**)
      and confirms Memories does **not** host a second capture stack (Brief 18 **K20**).
- [ ] Every take stamps `ship_at`, `day_date`, `wall_at`, `device_local_id`, and a `DeviceClock`
      observation, referencing Brief 15 **K7/K8/K9/K22** and the formula
      `ship_at = utc_now + shipOffsetMin`. `coords` is written when the fix is fresh and the
      permission granted, and omitted otherwise (**K23**).
- [ ] Takes land in `client/capture/CaptureIndex.h` and appear on Memories through the
      `MemoriesViewModel` consume ABI, referencing Brief 15 **K33** and Brief 18 **K14/K23**.
- [ ] Open-media boundaries are stated: caption edit on `setCaption`, no Qt Multimedia, poster /
      `duration_ms` paint video/voice (Brief 18 **K17**), review/purge UI owned by Brief 18.
- [ ] The filter set is explicit and bounded: day (trip-day header, Brief 18 **K29**), kind, person
      (one-scope picker, Brief 18 **K27**), trash, review state. No invented unconstrained scope
      picker; **K28** one list with no source badge/filter.
- [ ] Share is fail-closed to its TP-21 end: gated on `ScreeningService::ready()` (**Brief 19 K4**),
      `shareDay` → `screenDay` gallery splits into `Proposed` / `Held back`, default-deny via
      `canPromote`, and returns via `Back` — nothing is promoted on exit (**product §10.7**,
      **access-control-contract §7.4**, **Brief 18 K29**, **Brief 19 K3/K7**), stays disabled with
      `"Screening is not ready."` when not ready.
- [ ] The promotion **copy** into the shared scope is a named follow-on, not TP-21: it is struck from
      §9 PR 6 and its seam is stated (§9 follow-on, per **product §10.7** and **access-control-contract
      §7.4**).

---

## 4. Touch points (files/modules) — measured against the tree

Naming the existing types so the implement plan can touch real seams.

| Area | Existing type / file | Role |
|---|---|---|
| Capture host | `client/qml/CaptureScreen.qml`, `CameraView.qml`, `ImportSheet.qml` | The one write surface, reached as a stack overlay (`AppFrame.captureOpen`, `--page capture`). Memories reaches capture **here**, never a second stack (**Brief 15 K17**, **K20**). |
| Capture singleton | `CaptureController` → `Capture` (Brief 15 **K16**) | `CaptureBar` binds `Capture.toast` and calls Q_INVOKABLEs. The single write entry. |
| Disk ledger | `client/capture/CaptureIndex.h` (+ `FileCaptureIndex.cpp`, root `AppDataLocation + "/captures/index.json"`) | The one store (**K14**, **K33**). Consume ABI: `listVisible`, `listTrash`, `setCaption`, `confirmTrash`, `restore`, `purgeExpired`, `ingestRemote`, `canPromote`. |
| Media source / files | `MediaSource` (Core) + `QtMediaSource` (app), files under `captures/YYYY-MM-DD/uuid.ext` | One `MediaCapture` API for all three media (**Brief 15 K34**). |
| Memories UI | `client/qml/MemoriesScreen.qml`; ViewModel `client/memories/MemoriesViewModel.h` (singleton `Memories`, **K23**) | List / detail / trash / review tray / person search. Painter over `CaptureIndex`; null index is empty (**K14**). |
| Memory model | `MemoryListModel` | Roles: `id`, `kind`, `source`, `poster`, `caption`, `dayDate`, `shipTime`, `kindLabel`, `durationLine`, `isHeader`, `isTrash`, `trashLeaveLine`, `preselected`, `groupId`, `groupExtraCount`, `groupExtraLine`, `needsDay`, `confidenceWord`, `reasonLine`, `dayChips`, `plainDays`. |
| Screening | `client/screening/ScreeningService.h` | Owns the seven categories, worst-wins, `ready()`, `screen()`, `screenClip()`. **K4/K5/K9**. |
| Backend seam | `IScreenBackend.h`, `NullScreenBackend.h`, `OnnxScreenBackend.cpp` (app-only `TP_HAS_ORT`) | Null holds everything back (**K3**). `ready()` only from a real backend. |
| Gallery | `ScreeningViewModel.h` / `ScreeningScreen.qml` (`--page screening`), proposed-share gallery | Proposed / Held back with reason; override path (§10.7). |
| Share promotion | `MemoriesViewModel::shareDay(dayDate)` → `shareDayRequested` → gallery; `CaptureIndex::canPromote(id)` / `setScreenVerdict` | personal→trip promotion (**product §10.7**, **access-control-contract §7.4**). Gate read: `shareDayEnabled`, `shareDayBlockedLine`. |
| Tests | `client/tests/tst_capture_index.cpp`, `tst_memories_view_model.cpp`, `tst_screening_service.cpp`, `tst_review_tray.cpp`, `tst_screening_gallery.cpp` | The gate-coverage seams (Brief 15 **K32**, Brief 18 **K9**, Brief 19 **K12**). |
| Word budget | `client/tools/word_budget_check.py` (`CHROME_BUDGET = 23`) | Chrome budget pins (Brief 18 **K10**). |

Existing **types** this spec relies on and names: `CaptureController` (`Capture`), `CaptureIndex`,
`CaptureRecord`, `ClockObservation`, `MemoriesViewModel`, `MemoryListModel`, `ScreeningService`,
`IScreenBackend`, `ScreenVerdict`, `FaceIndex`, `EnrollmentPhoto`. No new channel class (**K6**).

---

## 5. User flows: take → stamp → list → open → filter → share

### 5.1 Take — how Memories reaches Brief 15 capture (must-cover #1)

Memories does **not** host capture and does **not** add a second capture stack (Brief 18 **K20**).
The surface routes into the one Brief 15 host:

- The traveler starts from the **Today** tab (`CaptureBar`, phone chrome only), or from
  `CaptureScreen` reached as a stack overlay (`AppFrame.captureOpen: initialPage === "capture"`,
  Brief 15 **K17**). This is the one write surface.
- **Photo** → tap shutter. **Video** → press-and-hold shutter. **Talk (voice)** → press-and-hold the
  mic (lock-slide keeps the take) (Brief 15 **K18**).
- `CaptureBar`/`CameraView` call `CaptureController` (singleton `Capture`, Brief 15 **K16**)
  `Q_INVOKABLE`s: `startVoice` / `takePhoto` / `startVideo`. The controller is the single write
  entry; there is no second capture stack under Memories.

### 5.2 Stamp — auto time + location (must-cover #2)

The stamp happens at capture, not at review (Brief 15 **K8**), and writes a `DeviceClock`
observation into `index.json` `clocks[]` (Brief 15 **K7**):

- **Clock / day stamp:** `setDayStamp` fills `shipOffsetMin` from the additive extra
  `ship_time_offset_min` (`DayIdentityRow.extra["ship_time_offset_min"]`), else fixture, else `0`
   (Brief 15 **K9**). `ship_at = utc_now + shipOffsetMin` (Brief 15 **K22**). `day_date`,
   `day_id` from the visible day, and `port_at` sourced from `DayIdentityRow.portName` (the ledger
   carries `port_at`, not `portName`; CaptureIndex.h:38). `wall_at` is device wall time.
   `device_local_id` is the one `IPlatformServices::deviceId()` (**K21**).
- **Location:** `coords` from `QtLocationSource`, optional and never blocking a write
  (Brief 15 **K23**). Omitted when permission is denied or the fix is older than 120 s.
- **DeviceClock observation:** one `ClockObservation` per successful write (**K7**), carrying
  `detected_offset_min`, `confidence`, `source`, `observed_at`. K39 adds the anchor row with the
  monotonic `mono_ms` — never derived from two displayed wall times.

### 5.3 Collection — how takes land in CaptureIndex and appear (must-cover #3)

Every take is written to the one ledger by Brief 15's `CaptureController` (via `commitFile` /
`append`), `scope_kind = "personal"` by client rule (Brief 15 **K6**), `backup = "local_only"`
(no T4 upload, **K13**). Memories consumes that store through the **consume ABI**:

- `MemoriesViewModel::setIndex(CaptureIndex *)` (nullable → empty list, no crash, Brief 18 **K14**).
- `refresh()` = `purgeExpired()` then `listVisible()`, grouped by `day_date` desc then `ship_at` desc
  (Brief 18 **K15/K29**). Rows appear under the Memories tab (`Destinations` row
  `{ id: "memories", page: "memories" }`, **K23**).
- Both source classes appear in one list — `app_capture` and `imported` (Brief 15 **K37** /
  Brief 18 **K28**), no badge, no branch.

### 5.4 Open media — detail / playback / caption edit (must-cover #4)

Brief 18 wins the review UI (Brief 15/18 agreement line: "Where this brief and Brief 15 disagree,
Brief 18 wins for review, purge, albums, and share").

- **Photo:** detail binds `Image` to derived `fileUrl` (file:// only, never a remote URL —
  **K24**). **Video:** binds `Image` to derived `posterUrl` when `poster` is non-empty, else shows
  `videoLabel`; paints `durationLine` from `duration_ms` when > 0 (**K17**). **Voice:** paints
  `durationLine` from `duration_ms`, else the kind word. **No Qt Multimedia** in this brief
  (**K17**); `poster` and `duration_ms` are the paint path.
- **Caption edit:** `setSelectedCaption(text)` → `CaptureIndex::setCaption(id, text)`. Trims,
  empty is legal, `size() > 500` refuses and keeps the old value (Brief 18 **K4**, schema max 500).
  Only `setSelectedCaption` calls `setCaption` in production.
- **Purge / trash:** `confirmTrash` (confirm-trash, no `rejected` state, **K11**), `restore`,
  `purgeExpired` leaves a tombstone (**K12**). `isProtected` is always false in v1 (**K18**).
- Boundaries: no video/voice player in this brief; no media decoding on the Memories path.

### 5.5 Filter — what filters exist (must-cover #5)

Filters are **bounded**; the spec does not invent unconstrained scope pickers or source filters.

| Filter | Surface | Owner / K |
|---|---|---|
| **Day** | Trip-day group headers in the list and review tray; a "Needs a day" header sorts last (**K29**) | Brief 18 |
| **Kind** | `photo` / `voice` / `video` / `note` labels; `note` is ingest-only (**K26**) | Brief 18 |
| **Person** | Enrollment + one-scope search; one scope answers, results never merge across scopes (Brief 18 **K27**, Brief 15 **K36**) | Brief 18 |
| **Trash** | `listTrash` view; 7-day retention, tombstone purge (**K11/K12**) | Brief 18 |
| **Review state** | `kept` (visible) / `trash` (trash list). No `rejected` (**K11**). `screened`/`screen_state` never painted, never sent (**K5**). | Brief 18 |

Deliberately **not** a filter: `source` (`app_capture` vs `imported`) — no badge, no filter, one
list (**K28**). The scope picker names **the one scope that answers** (never a list of scopes)
(**K27**). Person search reads **one scope's matches and one scope's media** — results never merge
across scopes, so a face match cannot report a person appearing in a scope the searcher cannot
open (**Brief 18 K27**, **Brief 15 K36**).

### 5.6 Share — fail-closed gallery and gate (must-cover #6)

Sharing runs only through the Brief 19 gate. **TP-21 ends at the reviewed gallery + the
`ready()` gate.** The shared-scope copy is a named follow-on, not TP-21 work (§9). The seam that
later ticket will use is sketched in §9 so nothing is re-derived.

1. **Gate:** `Share this day with the trip` on a day header enables only when
   `ScreeningService::ready()` is true (**Brief 19 K4**). Until then it stays disabled with
   `"Screening is not ready."` (4 words, already in the budget, **K29**). It does not ship hidden.
   `ScreeningService::ready()` is the **only author** of `shareDayEnabled`;
   `setProductionScreening` (MemoriesViewModel.h:256) is the composition-root *installer*, not a
   second opinion (§6 rule 2).
2. **Proposed-share gallery:** tapping share opens the gallery on one day via
   `MemoriesViewModel::shareDay(dayDate)` → `shareDayRequested` → `ScreeningScreen`, whose
   `ScreeningViewModel::screenDay(dayDate)` screens that day's rows through `ScreeningService` and
   splits into `Proposed` (nothing detected) and `Held back` (a reason names the category — §10.7).
   Worst-wins severity (**Brief 19 K5**).
3. **Default-deny:** no row is ever shared by default. `screen_state` must be `screened` for
   `canPromote(id)`; `unscreened` and `held_back` both refuse (Brief 15 **K10**, Brief 19 **K3/K7**).
   A later promotion act is a **copy**, and only under the gate (**product §10.7**,
   **access-control-contract §7.4**, **Brief 18 K3**). That copy is out of TP-21 (§9).
4. **Fail-closed:** with no model (null backend) `ready()` is false and every item holds back, so
   share is unavailable by construction, not by a flag (**Brief 19 K3**). The traveler may override a
   held-back item; the app states its reason once and never argues twice (§10.7). **No bulk
   override** — this is locked, not open (§8).
5. **Labels never sync:** verdicts stay on the device (Brief 19 **K10**; ingest drops the keys,
   Brief 18 **K5**). Screening never runs on the capture path (**Brief 19 K11**).
6. **Exit:** the gallery returns via `Back` (`backLabel`, ScreeningViewModel.h:127-129). On TP-21
   nothing is promoted on exit; the day stays in the personal scope. The promotion act is the
   follow-on in §9.

---

## 6. Access / scope / screening fail-closed rules

These are the invariants an implementer must not loosen.

1. **Default-deny on every write.** `scope_kind = "personal"` is a client write rule (Brief 15
   **K6**). Memories never writes trip/couple scope, never sets `scope`, never POST-creates
   (Brief 18 **K3**). Promotion is a copy, gated (product §10.7).
2. **Screening gate is fail-closed.** `ScreeningService::ready()` is the only author of
   `shareDayEnabled` (Brief 19 **K4**); `setProductionScreening` (MemoriesViewModel.h:256) is the
   composition-root *installer*, not a second opinion. Null / Tier-0-only both keep `ready()` false
   (**K3/K7**).
   `screen_state` must be `screened` for `canPromote`; `unscreened` is "not classified", never
   clean (Brief 15 **K10**).
3. **No Network on Client / no new channel class.** The memories list rides the one `AssetChannel`
   as a descriptor; `tp_forbid_network`; GET-only, idle without traveler credentials (Brief 18
   **K6/K7/K8**, **K15**). No `patch` / `del` / `postParts` (**K7**).
4. **Labels never sync.** Screening verdicts and `screened` / `screen_state` drop on ingest
   (Brief 19 **K10**, Brief 18 **K5**). Face index and confirmed matches are per-scope, on-device,
   never exported (Brief 15 **K36**).
5. **Deletion sticks.** Purge leaves a tombstone; `ingestRemote` refuses a tombstoned id
   (Brief 18 **K12**). Caption divergence writes a `conflicts` record, never last-write-wins
   (**K22**).
6. **One store, one id.** One `CaptureIndex` (**K14/K33**); one `device_local_id` from
   `IPlatformServices` (**K21**).

---

## 7. Word-budget / chrome notes

- `CHROME_BUDGET = 23` in `client/tools/word_budget_check.py`; the script counts QML literals + nav
  + `stubLine` only. Destub drops the 6 stub words (`23 → 17`) if no new literal stays
  (Brief 18 **K10**). Do not raise the budget unless a literal must remain.
- Every chrome word lives on `MemoriesViewModel` (titles ≤ 3, buttons ≤ 2). User captions are
  CONTENT, not chrome.
- Reused strings (already in the budget): `Nothing captured.` (2), `Trash`, `Keep`, `Confirm`,
  `Restore`, `Note`, `Photo`/`Video`/`Voice`/`Note`, `Until <date>`, `Scope`, `Enroll`,
  `Pick five photos.` (3), `Correct`, `Nobody matched.` (2), `New photos to review.` (4),
  `Approve day` (2), `Share this day with the trip` (6), **`Screening is not ready.`** (4),
  `Needs a day` (3), `Pick photos yourself.` (3), `Probably`|`Maybe`|`Cannot tell` (never a
  percentage), `Use for the next 7 items` (6).
- No percentage, no count-as-chrome; `pendingBadge` is a number, `+N` group chip is CONTENT
  (Brief 18 **K29**).

---

## 8. Risks and open Kelby decisions (do not invent policy)

| Risk | Severity | Control | Open to Kelby? |
|---|---|---|---|
| A partial screen fills `Proposed` and a passport is shared | Highest | Null/Tier-0 keep `ready()` false (**K3/K7**); override is single, stated once (§10.7) | No — locked |
| A screening label or face match crosses a scope/device boundary | High | **K10/K5** denylist; **K36** per-scope face index | No |
| Memories hosts a second capture stack, breaking one-write-path | Medium | **K20**; route only into `CaptureScreen` | No |
| Promotion / `scope_kind` stops being default-deny | High | client write rule + gate (**K6/K3**) | No |
| Network creeps onto Client (second channel) | High | `tp_forbid_network`, descriptor-only (**K6**) | No |
| Override becomes a habit → bulk override added | Medium | §10.7 never-argue-twice; **no bulk override — locked** (matches the code: `overrideHeldBack` is single-item and idempotent) | No — locked |
| Review-tray "Approve day" vs promotion boundary | Medium | Approve = Brief 15 import path (copies bytes); Share = promotion (**K29**) | Confirm the two-tap day flow stays |

The spec deliberately does **not** invent new policy: share stays fail-closed, default-deny, gated on
`ScreeningService::ready()`, per product-spec §10.7 and access-control-contract §7.4. Any change to
these is a Kelby decision outside this spec.

---

## 9. Suggested later PR breakdown (TP-21 implement stack — plans only, no code)

Ordered so each PR lands a testable, shippable seam and the share gate stays last.

| PR | Implement focus | Ships |
|---|---|---|
| 1 | `CaptureController` reachable from Memories: wire Memories → `Capture` singleton / `CaptureScreen` overlay (`--page capture`), remove any stray path. Confirm no second capture stack (Brief 18 **K20**). | Capture host reachable; one write entry. |
| 2 | Stamp verify on take: `setDayStamp` offset read order, `ship_at = utc_now + shipOffsetMin`, `coords` via `QtLocationSource`, `ClockObservation` per write (**K7/K8/K9/K22/K23**). | Correct stamps on every take. |
| 3 | Memories consume ABI: `setIndex`, `refresh`, grouping/sort, `listVisible` (Brief 18 **K14/K15**). | Takes appear on Memories. |
| 4 | Open-media detail: photo `fileUrl`, video `posterUrl`/`durationLine`, voice `durationLine`, caption edit `setCaption`, no Qt Multimedia (**K17/K4**). | Detail + caption edit. |
| 5 | Filters: day headers, kind labels, person search (one scope, **K27**), trash list, review-state; `K28` one-list rule test. | Bounded filters. |
| 6 | Share gate + gallery: `shareDay` → `screenDay` gallery on one day, `canPromote`/`setScreenVerdicts`, default-deny; gate on `ScreeningService::ready()` (**Brief 19 K4/K5/K10**; §10.7; §7.4). Gallery returns via `Back`; nothing is promoted on TP-21. | Fail-closed share gate + gallery, stays disabled when not ready. |

Plans only. No code in this ticket.

### Follow-on (NOT in TP-21): Memories promotion copy

The shared-scope **copy** is deliberately cut out of TP-21 PR 6 into its own ticket. It is the
seam M1 asked the spec to name, and it lands on the day TP-21's gallery + gate are green:

| Field | Value |
|---|---|
| **Title** | Memories share promotion copy (published_media / trip scope) |
| **Client seam** | `promoteDay(dayDate, scopeId)` on `ScreeningViewModel` or `MemoriesViewModel`, operating on the day's `Proposed` (+ overridden `Held back`) rows, each confirmed by `CaptureIndex::canPromote(id)`. |
| **Copy contract** | Access-control-contract §7.4: the promotion **copies** into `published_media` (T1); the copy carries its own file token. Server does the copy; the client authors the request — choose the day's proposed set, decide the target scope (trip), drive the copy. |
| **Gate** | Same `ScreeningService::ready()` (**Brief 19 K4**) + default-deny (**K3/K7/K10**). |
| **Done-when** | A screened day's proposed (+ overridden) set can be promoted to a named scope, and each promoted copy carries its own file token and is readable in that scope. |

This follow-on must not be pulled forward silently into TP-21; it is a separate PR on top of PR 6.

---

## 6-bis. Coverage of the six must-cover bullets (concrete K references)

1. **Take photo/video/talk → how Memories reaches capture.** Via `CaptureScreen` overlay / the
   `Capture` singleton, not a second stack: Brief 15 **K16/K17/K18/K20**; Brief 18 **K20**. §5.1.
2. **Auto time + location stamp.** Brief 15 **K7** (DeviceClock), **K8** (stamp at capture),
   **K9** (offset), **K22** (ship formula), **K23** (coords), **K21** (device id). §5.2.
3. **Collection → CaptureIndex → Memories.** Brief 15 **K33/K6/K13**; Brief 18 **K14/K23/K15**.
   §5.3.
4. **Open media / playback / caption.** Brief 18 **K17/K4/K11/K12/K24**; Brief 15 **K34**. §5.4.
5. **Filter.** Brief 18 **K26/K27/K28/K29/K11**; Brief 15 **K36**. §5.5.
6. **Share with trip mates.** Brief 19 **K4/K5/K7/K9/K10/K11**; Brief 18 **K29/K3**; product-spec
   §10.7; access-control-contract §7.4; `ScreeningService::ready()`. §5.6, §6.

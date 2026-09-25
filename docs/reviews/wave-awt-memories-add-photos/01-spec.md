# wave-awt-memories-add-photos — 01-spec (Cody 2026-09-25)

Status: spec only — **no code in this job**. Depends on 0.6.15 harvest hotfix (`TripPlanner-wt-pr102`) already on channel; this wave does not touch or slow it. Ship as **0.6.16+**.

## 0. One-paragraph shape

"Add photos" on a Memories day opens the **same** system photo picker → `MediaImport` → `CaptureIndex` pipeline the capture screen already uses, but stamps the ingest to **that Memories day** instead of "today". Three gaps exist today and this spec closes exactly them: (a) no Memories-side affordance, (b) no per-day stamp path (controller stamp is global, set by Today for the visible day), (c) `AndroidPhotoPicker` hardcodes `image/*` so videos cannot be picked, and Memories never rebuilds after a local ingest.

---

## 1. UX

### Where the control lives
- **Memories day headers** are the day/event surface. `MemoriesViewModel::rebuild()` (`client/memories/MemoriesViewModel.cpp:738-745`) already paints one `isHeader` row per `dayDate` group; `MemoriesScreen.qml:106-112` renders it as a muted date Text. Add a second small Text affordance on that header row: label **"Add photos"**, `objectName: "memoriesDayAdd"` (tap: `memoriesDayAddTap`, matching the `memoriesEnrollTap` / `memoriesRestoreTap` naming convention in `MemoriesScreen.qml:43,142`).
- Tap → `Capture.importPhotosToDay(row.dayDate)` (new invokable, §3). The system picker opens over the app; no intermediate sheet, no ImportSheet reuse — ImportSheet stays owned by the capture screen.
- On header rows only. An un-grouped, empty Memories plate keeps its existing sentence; per-day add is v1 scope. (Empty-plate add is deferred, §5.)
- Desktop/Windows builds: `AndroidPhotoPicker::pick()` returns empty off-Android (`AndroidPhotoPicker.cpp:139-142`), so the tap is a silent no-op there. Acceptable for 0.6.16 (Android is the field of use); do not special-case visibility yet.

### Cancel / empty selection
- User backs out of the system picker or picks nothing → `resultCode != RESULT_OK` → `photosFromIntent` yields empty → `applyImport` early-returns (`CaptureController.cpp:327-329`). **No toast, no state change, no list churn.** Keep exactly this contract.
- Single tap = one picker session; re-tap re-opens. No in-app selection UI is added.

### Success feedback / refresh
- After ingest, the list must show the new rows under that day without a screen round-trip. Mechanism in §4 (rebuild glue).
- Feedback reuses the existing `CaptureController` toast pipeline verbatim — `Photo saved` / first-use `Saved to you only.` / `Already imported` / `Storage is low` (`CaptureController.cpp:340-357`). MemoriesScreen gains a small transient toast Text **bound to `Capture.toast`**; no toast literals in QML (the `tst_media_import.cpp:600-604` rule "no toast literals in QML" applies to the new screen too).

---

## 2. Picker contract

- **System gallery picker only**: `android.provider.action.PICK_IMAGES` with camera-roll thumbnails, multi-select via `android.provider.extra.PICK_IMAGES_MAX` (currently hardcoded `10`, `AndroidPhotoPicker.cpp:119-125`). **Explicitly not** in-app camera / `takePicture` / `MediaStore.ACTION_IMAGE_CAPTURE` — the take-picture path belongs to the capture/0.6.15 harvest seam and is out of bounds here.
- **Gap: `image/*`-only.** `AndroidPhotoPicker.cpp:119-121` calls `setType("image/*")`; the system picker hides videos. **Minimal change:** advertise both — keep `setType("image/*")` and add `EXTRA_MIME_TYPES` (`android.intent.extra.MIME_TYPES`, a `String[]` of `image/*`, `video/*`) via the existing JNI style, **or** `setType("*/*")` if the device's picker shows a clean Photos+Videos grid with it; pick one, verify on device, and pin the choice in the PR description. Request code `0x1508` and the `ClipData` walk (`photosFromIntent`) are unchanged — `getClipData` items already carry video URIs.
- **Second gap, same PR: extension-less display names.** `readContentUri` fills only `bytes` + `filename` (`AndroidPhotoPicker.cpp:70-82`); `MediaImport::mimeOf` then falls back to extension (`MediaImport.cpp:27-36`) and a name like `VID_20260925` would be mis-mimed as `image/jpeg`. Minimal fix: query `ContentResolver.getType(uri)` (one more JNI call beside the existing `displayNameOf` pattern) and set `PickedPhoto.mime`. `MediaImport` already does the right thing with a non-empty mime, and kind detection from `video/*` mime is already proven by `tst_media_import.cpp:748-767` (`videoKindFromMimeAndFilename`).
- **Max count**: keep `10`. Raising it inflates the memory risk below for zero product value in v1.
- The URL/item id never leaves the picker (existing `PickedPhoto` rule, `MediaImport.h:14-15`) — unchanged; nothing in index.json records a `content://` (enforced by `tst_media_import.cpp:539-564`).

---

## 3. Bind to that Memory (day/event)

**Problem.** `CaptureController::applyImport` stamps with `m_session.dayStamp()` (`CaptureController.cpp:336`), and that stamp is global state written only by `TodayViewModel::notifyAll()` for the **visible (today) day** (`features/today/TodayViewModel.cpp:511`). Picking from a past Memories day would silently land on today.

**Contract.**
- New `Q_INVOKABLE void importPhotosToDay(const QString &dayDate);` on `CaptureController` (next to `importPhotos`, `CaptureController.h:73`).
  - Guards identical to `importPhotos`: refuse while session state is `recording`/`saving`; refuse with no picker.
  - Resolves the day from the trip window already held by the controller: `m_scan->tripWindow().days` (`BinderDay{date,id,shipOffsetMin}`, `DayBinder.h:14-18,31`) and builds `DayStamp{date=dayDate, dayId=bd.id, portName={}, shipOffsetMin=bd.shipOffsetMin, offsetSource="day_field", occasionId={}}` — the same shape `dayStampFrom` produces for a dated day (see `halifaxDay()`, `tst_media_import.cpp:257-265`).
  - **Scoped override, never a permanent write**: pass the stamp into `applyImport` as an optional parameter (default `std::nullopt` → `m_session.dayStamp()`). The Today-owned global stamp is untouched; a capture-screen import the next second still binds today. `MediaImport::setDayStamp` itself stays as-is.
  - Day not in the trip window (window empty on offline builds): ingest with `DayStamp{date=dayDate}` only — `MediaImport` already handles partial stamps; `dayDate` is what Memories groups by (`MemoriesViewModel.cpp:739`) and the capture row's `day_date` folder (`MediaImport.cpp:217-222`). `dayId` may be empty in the index; `CaptureRecord.dayId` is already written as-is (`MediaImport.cpp:202`).
- **Event (occasion) binding**: v1 stamps **day only**. `occasionId` stays empty — consistent with the standing rule that no unconfirmed `occasion_id` is ever written (`tst_day_binder.cpp:196`), and Memories has no event grouping surface yet to bind against. `DayStamp.occasionId` plumbing already works the day occasions exist (`MediaImport.cpp:203`).
- **Import route**: reuse the existing `"picker"` route (`MediaImport.cpp:214`). Records from Memories entry are `source=imported, importRoute=picker` with a different `dayDate` — readers must not branch on source (enforced by `tst_media_import.cpp:651-671`), so no new route value in v1.
- **No reassignment UI**: the stamp is fixed at pick time from the header tapped. Re-assigning an already-imported row is out of scope (§5).

---

## 4. Reuse map

| Piece | Verdict |
|---|---|
| `AndroidPhotoPicker` intent + `ClipData` walk + content-URI read | **As-is**; one PR adds video MIME + resolver-mime (§2) |
| `PickedPhoto` / `PhotoPicker::setDeliver` contract | **As-is** — no shape change |
| `MediaImport` (copy-whole, sha dedup, trash-dup, storage gate, EXIF clock) | **As-is**, zero edits; day routing is purely the stamp handed to it |
| `CaptureIndex::commitFile` / folder layout | **As-is** |
| `CaptureController::applyImport` toast/dup/full handling | **As-is**; gains an optional stamp parameter |
| `openImport` / `closeImport` / `ImportSheet.qml` | Capture-screen only — **untouched** |
| `AndroidLibraryScanner` / `LibraryScanner` (MediaStore enumerate) | **Untouched** — scanner stays the Denied/fallback offer path (`pickerFallbackLine`, `MemoriesViewModel.cpp:398-405`); it is not the Add-photos UX |
| **New** | `CaptureController::importPhotosToDay` (+ stamp plumbing into `applyImport`); `MemoriesScreen` header affordance + toast binding; refresh glue below |

**Refresh glue (small, deliberate).** Memories rebuilds only on `setIndex` / `refresh()` / its own actions — a local ingest notifies nobody. Cheapest correct wire: `MemoriesViewModel::setCapture` (called with the live controller from `app/SessionAttach.cpp:77`) connects `CaptureController::recentChanged` → `rebuild()`. `recentChanged` already fires after every successful import (`CaptureController.cpp:33-37, 338-339` reconnect the recent model). No new signal, no polling. (`SessionAttach.cpp` also shows the remote-ingest side already refreshes Memories — that path is untouched.)

---

## 5. Non-goals (v1)

- Reassigning an existing Memory to another day/event (incl. `chooseDay`-style chips for picked items).
- In-app camera / take-picture — owned by the capture seam / 0.6.15 harvest wave; do not reopen or touch those files beyond what §2 lists.
- Complex metadata editors (caption-on-import, rotation, trim, etc.).
- MediaStore full-library browse as the primary Add-photos UX (scanner keeps its existing Denied/fallback role).
- New network sync / Spark model changes (rows land `scopeKind=personal, backup=local_only`, `MediaImport.cpp:210-211` — unchanged).
- Occasion/event stamping (§3), empty-plate Add photos on the Memories empty state, desktop folder-picker parity for Memories.
- Anything that touches 0.6.15 harvest hotfix / `TripPlanner-wt-pr102`.

---

## 6. Done-when + verify

### Unit tests (tests run before flourish; match `tst_media_import` Harness style)
- `tst_media_import.cpp`:
  - ingest with a Memories-day stamp → row `dayDate/dayId` = that day, `occasionId` empty, folder starts with the day (`2026-09-28/` pattern already asserted at `tst_media_import.cpp:391`), `importRoute=="picker"`.
  - stamp override with day absent from window → row keeps `dayDate`, `dayId` empty.
- `tst_capture_controller.cpp`:
  - `importPhotosToDay("2026-09-26")` → `FakePhotoPicker.photos` land on 2026-09-26 **and** a subsequent `importPhotos()` still lands on the Today-set stamp (override did not leak).
  - guard: refuses while `recording`/`saving`; no-op with no picker; empty picker result → no row, no toast.
- `tst_photo_picker.cpp` (source-assert style like `androidPickerLaunchesSystemPhotoPicker`): intent advertises video MIME (`EXTRA_MIME_TYPES` / chosen `setType` string) — lock the §2 decision as a regression fence.
- `tst_memories_view_model.cpp`: index grows → `itemsChanged` after a controller ingest reaches it through the `recentChanged` glue (fake controller or direct emit).
- QML: extend `client/tests/qml/tst_memories_screen.qml` — day header exposes `memoriesDayAdd` and taps call `Capture.importPhotosToDay(dayDate)`; toast Text binds `Capture.toast` and contains no literals.

### Device verification (Android)
Gallery multi-select of photos **and** videos from camera-roll thumbnails; rows appear under the chosen past day immediately; re-picking the same file → `Already imported`; cancel → nothing; storage-full path → `Storage is low`; today's capture-screen import unaffected afterwards.

### Risks
- **URI permissions**: system picker grants temporary read; we read bytes synchronously in the activity-result callback (`readContentUri`) — safe as long as reading stays inside the deliver callback. Do not persist URIs.
- **Video size**: copy-whole `readAll()` loads each clip into memory (`AndroidPhotoPicker.cpp:79`); 10 videos can be hundreds of MB. v1 accepts this (max stays 10) and documents it; stream-to-temp-file ingest is the follow-up if device testing shows pressure. `StorageSource::canAccept` gates disk, not RAM.
- **Extension-less names**: covered by resolver-mime fallback (§2); otherwise rows mis-mime silently.
- **Imported videos have no poster/duration** (`commitFile` gets no poster bytes) — Memories v1 is a text list, so nothing renders broken; revisit when posters land.
- **Trip window empty** on some builds → day binds by `dayDate` only; acceptable, covered by test.

---

## 7. Suggested small PR stack (0.6.16+, after 0.6.15 on channel)

1. **PR-A — controller seam + refresh glue**: `importPhotosToDay` with scoped stamp override; `MemoriesViewModel` ↔ `recentChanged` rebuild wire; unit tests (`tst_capture_controller`, `tst_media_import`, `tst_memories_view_model`). No UI.
2. **PR-B — picker video support**: video MIME advertisement + resolver-mime fill in `AndroidPhotoPicker`; `tst_photo_picker` fence. No UI.
3. **PR-C — Memories affordance**: day-header "Add photos" + toast binding in `MemoriesScreen.qml`; QML test; manual device pass. Cuts alone are inert; PR-C ships the UX.

Each PR compiles green and tests green independently; ship order A → B → C.

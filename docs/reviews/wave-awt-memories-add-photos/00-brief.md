# wave-awt-memories-add-photos — brief (Cody 2026-09-25 ~11:18 AM PT)

## Ask
In Memories UI for a day/event: an **Add photos** (or similar) control opens the **Android system/gallery photo picker** (camera-roll thumbnails — NOT take-picture / in-app camera), allows **multi-select** of existing photos/videos, adds them into that Memory, and shows them in Memories.

## Product / version
- TripPlanner AWT Memories (`client/qml/MemoriesScreen.qml`, `client/capture/*`).
- **Depends on:** 0.6.15 Memories camera harvest hotfix already live on channel (separate wave; do not touch / slow `TripPlanner-wt-pr102` / 0.6.15 harvest work).
- **Ship as:** **0.6.16+** (lower urgency than the 0.6.15 hotfix).

## Code context already in tree (why this wave starts at 01-spec, not 00-survey)
- `AndroidPhotoPicker` — system picker via `android.provider.action.PICK_IMAGES`, multi-select (`PICK_IMAGES_MAX`), content-URI read.
- `PhotoPicker` / `PickedPhoto` / `MediaImport` — copy-whole ingest into `CaptureIndex` with import route stamp.
- `AndroidLibraryScanner` / `LibraryScanner` / `LibraryScan` — MediaStore enumerate path (picker is the Denied/fallback path; do not confuse with Add-photos UX).
- `CaptureController` — `openImport` / `closeImport` / `importPhotos` / `importOpen` / `setPicker` / `setDayStamp` / `applyImport`.
- Tests: `tst_photo_picker`, `tst_media_import`, `FakePhotoPicker`.

Spec must confirm what is missing for Memories day/event entry (QML affordance, day/event stamp binding, video MIME if needed, refresh after ingest) vs what can be reused as-is.

## In scope (v1)
1. Memories day/event UI → Add photos (label may vary; meaning is clear).
2. Launch Android **system/gallery** photo picker (camera-roll thumbnails).
3. Multi-select existing photos **and** videos.
4. Ingest into **that** Memory (day/event) and show in Memories.

## Out of scope (v1)
- Reassign a Memory photo to another day/event.
- In-app camera / take-picture flow (owned by capture / 0.6.15 harvest path — do not reopen).
- Complex metadata editors.
- New network sync / Spark model changes.
- Slowing or editing the 0.6.15 harvest hotfix wave.

## Wave order
1) **01-spec** (this filing) → 02-spec-review loop → later PR drafts / implement (not this turn).
2) One Door job this turn only.

## Hard locks
- TripPlanner only. Door: **priority + difficulty only** — never `assigned_model` / `prefer=*` / `want-*` / reload.
- Do **not** touch 0.6.15 harvest hotfix / `TripPlanner-wt-pr102` / camera harvest paths under active fix.
- No implement, no publish, no channel ship from this wave's first job.
- Tests before flourish; match existing capture/import patterns.

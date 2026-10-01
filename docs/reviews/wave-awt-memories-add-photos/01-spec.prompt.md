# 01-spec — Memories Add photos (system gallery picker → Memory)

## Read first (required)
- `D:\Projects\TripPlanner\docs\reviews\wave-awt-memories-add-photos\00-brief.md`
- Code (reuse, do not redesign blindly):
  - `client/capture/AndroidPhotoPicker.cpp` / `.h` (system `PICK_IMAGES`, multi-select)
  - `client/capture/MediaImport.h` / `.cpp` (`PhotoPicker`, `PickedPhoto`, `MediaImport::ingest`)
  - `client/capture/CaptureController.h` / `.cpp` (`openImport`, `importPhotos`, `setDayStamp`, `applyImport`, picker/scanner wiring)
  - `client/capture/AndroidLibraryScanner.*` / `LibraryScanner.*` (MediaStore path — contrast with picker; picker is Add-photos UX)
  - `client/qml/MemoriesScreen.qml` and related capture QML under `client/qml/capture/`
  - Tests: `client/tests/tst_photo_picker.cpp`, `tst_media_import.cpp`, `fake/FakePhotoPicker.h`
- Adjacent context only (read-only; do not edit or reopen): wave-awt-media-capture-seam / post-save-empty / 0.6.15 harvest notes if present. **Do not modify harvest hotfix work.**

## Spec must define
1. **UX:** Where Add photos lives on a Memories day/event surface; label; cancel; empty selection; success toast / Memories refresh.
2. **Picker contract:** Android system/gallery picker only (camera-roll thumbnails). Explicitly **not** in-app camera / take-picture. Multi-select photos **and** videos — call out any current `image/*`-only gap in `AndroidPhotoPicker` and the minimal change to allow video.
3. **Bind:** How selected media attaches to **that** Memory (day/event) via existing `DayStamp` / `setDayStamp` / import route — no reassignment UI.
4. **Reuse map:** What stays as-is (`PhotoPicker` → `MediaImport` → `CaptureIndex`) vs new QML/controller glue.
5. **Non-goals:** reassign across days/events; in-app camera; complex metadata editors; MediaStore full-library browse as the primary Add-photos UX (scanner may remain a separate path); anything that touches 0.6.15 harvest hotfix.
6. **Done-when + verify:** unit/QML tests (FakePhotoPicker), device gallery multi-select path; risks (URI permissions, video size, max count).
7. **Suggested small PR stack** for 0.6.16+ (after 0.6.15 is on channel).

## Hard locks
- Do **not** implement code in this job.
- Do **not** edit or slow 0.6.15 Memories camera harvest hotfix / `TripPlanner-wt-pr102`.
- Do **not** File further Door jobs from this run.
- No `assigned_model` / `prefer=*` / `want-*` / reload.

## ResultPath
`D:\Projects\TripPlanner\docs\reviews\wave-awt-memories-add-photos\01-spec.md`

Succeed when ResultPath exists as a complete spec covering the items above.
End with: FL_AWT_MEMORIES_ADD_PHOTOS_SPEC_DONE

# 02-implement — Memories Add photos (0.6.16)

Shipped from `00-brief.md` + Door `01-spec.md` (j_01M3CWSTQSHDA9S2VDVXF5D2W9).

## Changes
- Memories day header **Add photos** (`memoriesDayAdd`) → `Capture.importPhotosToDay(dayDate)`.
- One-shot `m_importStampOverride` so async Android deliver keeps that day (Today stamp untouched).
- AndroidPhotoPicker: `image/*`+`video/*` via EXTRA_MIME_TYPES; `ContentResolver.getType` for mime.
- FolderPhotoPicker: `*.mp4`; MediaImport ftyp→video/mp4.
- MemoriesViewModel: `addPhotosLabel` = "Add photos".
- MemoriesScreen toast bound to `Capture.toast`.
- applyImport: `closeImport()` on empty/cancel/done.
- Version **0.6.16** / versionCode **616**.

## Out
- No camera harvest / #102 / TripPlanner-wt-pr102 edits.
- No reassign-across-days / occasion stamp / metadata editors.

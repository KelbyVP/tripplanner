# 02-implement — Memories Add photos (0.6.16)

Shipped from `00-brief.md` + code survey (Door `j_01M3CWSTQSHDA9S2VDVXF5D2W9` 01-spec not yet on disk; did not wait).

## Changes
- MemoriesScreen: **Add photos** (`memoriesAddPhotos`) → `Capture.importPhotos()` (system gallery picker; not camera).
- takeRow visible without camera; Photo/Video still `Platform.hasCamera`.
- AndroidPhotoPicker: `image/*` + `video/*` via `EXTRA_MIME_TYPES`.
- FolderPhotoPicker: include `*.mp4` for desktop parity.
- MediaImport: ftyp (non-hei) → `video/mp4`.
- MemoriesViewModel: `addPhotosLabel` = "Add photos".
- applyImport: `closeImport()` on empty/cancel/done so ImportSheet does not linger.
- Version **0.6.16** / versionCode **616**.

## Out
- No camera harvest / #102 / TripPlanner-wt-pr102 edits.
- No reassign-across-days / metadata editors.

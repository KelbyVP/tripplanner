# 01-spec — shared media capture seam (picture / video / voice)

## Read first
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\00-brief.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-memories-post-save-empty\00-survey.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-memories-post-save-empty\01-implement.md
- Current code: client/capture/CaptureSources.h (MediaSource), CaptureSession.*, QtMediaSource.*, CaptureController.*, CaptureIndex.*, client/qml/capture/*

## Spec must define
1. Shared seam / interface (C++ + QML boundary) that picture, video, and voice all implement — one lifecycle: arm → capture/record → harvest → commit → toast/outcome. Explicit MediaKind enum or equivalent.
2. What stays common (index commit, toast surface, Memories refresh, backstop/retry policy hooks) vs kind-specific (still JPEG harvest, video file, voice file).
3. How the post-save-empty picture fixes (toast render, still re-request, commit failure wording, recentChanged→Memories wire) sit behind the seam without a second path.
4. Non-goals: MediaStore gallery export; new network sync; Spark model changes.
5. Done-when + verify plan (unit/QML tests + device shutter path) + risks.
6. Suggested PR stack (small PRs).

## Output
Write full spec to ResultPath. End with: FL_AWT_MEDIA_SEAM_SPEC_DONE

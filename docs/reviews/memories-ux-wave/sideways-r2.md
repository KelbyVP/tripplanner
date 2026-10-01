# Sideways R2 review

Repository: TripPlanner. Spark checkout /home/kelby/projects/TripPlanner. Branch: fix/memories-sideways-0626.

## 1. Commit presence

`git cat-file -t b504c231` -> `commit`, and `git branch --contains b504c231` -> the branch `fix/memories-sideways-0626` itself. So the repair job's commit `b504c231` (seam-inventory L10 marker on the photo still-saved leg; guard that an upright portrait is never turned) is present, and the branch already tracks it in a worktree at `/tmp/opencode/tp-sideways`, which is where this job edits and commits.

## 2. Stored hold search (discriminator)

Re-searched for a stored signal that separates a portrait-shaped sideways landscape from an upright portrait: a filename difference, an index field, EXIF other than Orientation tag `0x0112` value 1, or a sidecar. `encodeJpeg92` always writes EXIF Orientation 1, so the tag cannot discriminate. No stored signal exists.

## 3. New-take hold persisted

Because no stored signal exists, we persist the capture-time display hold for NEW takes only. `MediaTake` gains `holdDegrees`; `QtMediaSource::captureStill` records `androidDisplayDegrees()` (the display hold) on the take; `CaptureSession::commitTake` copies it to the record; `FileCaptureIndex` writes it as `hold_degrees` and reads it back. Historical tall files carry no `hold_degrees` (absent -> 0) and are never rotated. TDD: `newTakePersistsCaptureHoldDegrees` written first, then the field landed. `uprightPortraitIsNotTurned` still passes (an upright portrait is not turned). `tst_capture_index` 88/88 green (87 base + the new pin). Capture-kind-table gate verified: the photo-only still-saved leg carries its `// seam-inventory L10` marker on the leg line, and replaying verify-ui.ps1's scan logic yields zero unmarked raw `kind == kPhoto/kVideo/kVoice` compares on the spine — no new kind branch was added.

## 4. Commit and push

`0f1f873a` on `fix/memories-sideways-0626`, pushed to origin with no force; the branch was absent from origin before (ls-remote empty) and now exists. Working tree before the edit held only this branch's tip with no foreign uncommitted work, so nothing was discarded.

## 5. Historical tall files

Not rotated. The wide-only repair and the capture path are unchanged for existing rows: a historical tall JPEG stays tall whether it is an upright portrait or a portrait-shaped sideways landscape, because no stored signal tells them apart. Only new takes persist `hold_degrees`.

## Pre-existing note (out of scope)

`tst_capture_index_import` fails 5 tests on this branch even at the base commit b504c231: the `CaptureSchema.cpp` media schema never declared `pixels_upright` or `hold_baked` (both written by `commitFile`), so the import-against-schema validation rejects rows. This job adds `hold_degrees` to that same undeclared set, but the failures are pre-existing and unrelated to the rotation repair; fixing the import schema is out of this job's scope and is left for the wave that retires the hand-rolled ledger.

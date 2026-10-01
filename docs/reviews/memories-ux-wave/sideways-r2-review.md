# sideways-r2 review — fix/memories-sideways-0626

Review of the sideways/portrait repair. Code review only; no product-code changes, no commit, no push.

Standing check: b504c231 `uprightPortraitIsNotTurned` must still hold (upright portraits are not turned).
Pass condition: a stored hold (filename, index field, EXIF other than Orientation 1, or a sidecar) was found and is what the code uses, OR no such hold exists and only new takes persist a capture-time display hold.
Failing findings (fail the finding, not the job): historical tall files rotated; every tall JPEG rotated; the photo-only `kind == kPhoto` stillSaved leg is an unmarked raw kind compare.

## 1. Commit presence
- `git cat-file -t b504c231` -> `commit`. It is an ancestor of the branch tip `0f1f873a` on `fix/memories-sideways-0626` (history: `eb850527` -> `d6e13b14` -> `3871346f` -> `1b13d78d` -> `b504c231` -> `0f1f873a`).
- The `uprightPortraitIsNotTurned` guard (b504c231) is intact: declared and implemented in `client/tests/tst_capture_index.cpp`, and `FileCaptureIndex::repairSidewaysLandscapes` (client/capture/CaptureIndex.cpp:676-725) only rewrites when the decoded image is wide. The guard still holds at the branch tip.

## 2. Rotation behavior (the core question)
- `FileCaptureIndex::repairSidewaysLandscapes` (CaptureIndex.cpp:676-725) rewrites a row only when `kind == "photo"` AND `source == kAppCapture` AND `!holdBaked && !pixelsUpright` AND the decoded image is **wide** (`width() > height()`); it then applies `rotate(270)` and sets `pixelsUpright`/`holdBaked`.
- Historical tall files are never rotated: a tall file (height > width) fails the `wide` predicate and is only flagged `pixelsUpright`/`holdBaked`, never byte-rewritten. `uprightPortraitIsNotTurned`, `tallUnmarkedPortraitStaysTall`, `uprightPortraitBeforeHoldBakeStaysTall`, and `rewrittenTallCaptureIsLeftAlone` assert exactly this; `widePhotoIsTurnedOnce` asserts a wide unmarked file turns exactly once and is idempotent (second call returns 0). All pass.
- No heuristic was added; the repair still decides purely on pixel shape plus ledger flags, as b504c231 mandated.

## 3. Hold persistence (the discriminator added by this commit)
- No pre-existing stored hold exists: `encodeJpeg92` (QtMediaSource.cpp:242) always stamps EXIF Orientation 1, filenames carry no orientation, and no sidecar is written. So nothing distinguishes a portrait-shaped sideways landscape from an upright portrait in historical files — confirming the review file's finding.
- New takes now persist the capture-time display hold: `QtMediaSource::captureStill` records `take->holdDegrees = androidDisplayDegrees()` (QtMediaSource.cpp:968, 980); `CaptureSession::commitTake` copies it to the record (CaptureSession.cpp:391); `recordToJson`/`recordFromJson` round-trip `hold_degrees` (CaptureIndex.cpp:149, 204; absent -> 0 for legacy rows). `newTakePersistsCaptureHoldDegrees` passes.
- Informational (not a failure): `hold_degrees` is currently write-only — no consumer reads it yet. That matches the stated intent ("for future consumers"); the immediate sideways display fix remains the bake-at-capture path, and nothing downstream consumes the hold yet.

## 4. Failing-findings checks (the three that would fail the finding)
1. Historical tall files rotated — NOT observed (see §2).
2. Every tall JPEG rotated — NOT the case; only wide unmarked app-captured photos are turned, once.
3. Photo-only `kind == kPhoto` stillSaved leg unmarked — NOT the case. The leg at CaptureSession.cpp:456 carries `// seam-inventory L10: photo-only still-saved signal`, which is in verify-ui.ps1's blessed set (L4 / L10 / L1-folded). It is the only raw `kind == kPhoto` compare on the spine besides the blessed L4 leg (line 473); all other kind lookups route through `CaptureKindTable`.

## 5. Tests (built in /tmp/opencode/tp-sideways-build, Qt 6.11.1)
- `tst_capture_index`: 88 passed, 0 failed — includes the four sideways guards plus the new `newTakePersistsCaptureHoldDegrees`.
- `tst_capture_index_import`: 5 of 21 FAIL — see §6.

## 6. Pre-existing / out-of-scope defect — noted, not fixed
`CaptureSchema::mediaSchema()` (client/store/CaptureSchema.cpp) does not declare `pixels_upright`, `hold_baked`, or `hold_degrees`, yet `FileCaptureIndex::recordToJson` writes all three. `runImport` therefore rejects every ledger row ("capture_media.X is not declared by the schema"), and 5 `tst_capture_index_import` tests fail. The mismatch predates this commit: `pixels_upright`/`hold_baked` were added to `recordToJson` earlier on this branch (3871346f / 1b13d78d) and `hold_degrees` here (0f1f873a), while `client/store/CaptureSchema.cpp` was never updated on the branch. It is unrelated to the sideways-turn behavior under review and is flagged for the wave that retires the hand-rolled ledger. No product code was changed (review-only scope).

## Verdict
PASS. None of the three failing conditions are present: historical tall files are not rotated, tall JPEGs are not blanket-rotated, and the photo-only stillSaved leg is marked (L10). b504c231's upright-portrait guard still holds, and all sideways-related tests pass. The `tst_capture_index_import` failures are a real but out-of-scope schema/ledger mismatch, flagged for follow-up.

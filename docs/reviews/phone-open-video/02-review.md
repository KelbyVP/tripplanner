# phone-open-video / 02-review

Branch reviewed: `origin/fix/phone-open-video-0628d`, tip `3a1f6e30022a26564dee74c52094b1ec30544883`,
one commit over `origin/master` (`cb4b487`), not merged. Matches the branch and tip named in
`docs/reviews/phone-open-video/01-fix.md`. `git fetch origin` was run; no phone was examined.

Diff scope is exactly five files: `CMakeLists.txt`, `app/main.cpp`,
`app/tests/tst_face_probe.cpp`, `client/capture/QtMediaSource.cpp`,
`client/tests/tst_qt_capture_sources.cpp`. Nothing else moved.

## Verification basis

- The full diff against `origin/master` was read, and the touched regions were re-read at the
  branch tip in `client/capture/QtMediaSource.cpp` and `app/main.cpp`.
- This review machine runs Qt 6.4.2; the project requires Qt 6.11 (`CMakeLists.txt:20`), so the
  tests could not be rebuilt here. As an independent check on the parts of the tests that are
  plain string searches, this review extracted the same `startVideo` / `captureStill` bodies and
  `app/main.cpp` regions the tests extract (same `indexOf`/`mid` logic) and re-ran every
  assertion out-of-band: all pass.
- Red-first and authoritative runs (Qt 6.11.1 MSVC Dad2023, gcc_arm64 Spark, offscreen) are
  documented in `01-fix.md` with concrete totals: red `videoStartDoesNotCaptureAStill`
  (`!body.contains("toImage")` false) and red `heavyBackendsWaitForTheShownWindow`
  (`at > loadAt` false); green 25/25 and 26/26 at the tip. The claims are internally consistent
  with the test bodies and the source text.

## Required change, item by item

1. **startVideo does not grab a viewfinder frame** — the 0.6.27 poster block after
   `recorder->record()` is gone (`client/capture/QtMediaSource.cpp:913-917` is only a comment
   plus `return true`). No `videoSink()`, `toImage`, `encodeJpeg92`, or
   `uprightViewfinderFrame` anywhere in the record-start path. The poster is filled only by
   `Impl::grabPoster()` (`:534-549`), whose sole caller is `Impl::harvest()` (`:522`), which
   runs after the recorder reaches `StoppedState`. This is not a repeat of 0.6.27.
2. **startVideo does not call setCameraFormat on an active camera** — the format pick moved to
   `chooseVideoFrameRate` (`:129-161`); `setCameraFormat` fires only under
   `if (!camera->isActive())` (`:148`). Fresh open: called before `camera->start()` (`:845-846`).
   Keep path: camera is `previewing`/active, so the device format is never touched (`:850`); the
   recorder fps is still recomputed and `mode_effective 30` is kept (`:139-141`).
3. **startVideo does not attach QImageCapture** — the fresh-open branch uses the new
   `Impl::setupVideoCamera` (`:416-428`, camera + session + errorOccurred only, no
   `QImageCapture`); `setupPhoto` is now reached only from the photo path
   (`startPhoto`/`ensurePhoto`, `:810`). `captureStill` still encodes the viewfinder
   (`:1008-1017`: `videoSink()` grab, `toImage()`, upright turnaround, `encodeJpeg92`) and does
   not call `QImageCapture::capture()`; the only `imageCapture->capture()` is the pre-existing
   `retryStill` rescue (`:1043`), untouched and photo-only.
4. **Startup defers the heavy backends** — `OnnxFaceBackend`, `FaceIndex`, `OcecEyeBackend`,
   `EyeState`, `OnnxScreenBackend`, and `AndroidLibraryScanner` are all constructed inside the
   deferred lambda, strictly after `engine.load(url)` and `markFirstFrame()`
   (`app/main.cpp:267-269`, constructs at `:283-302`, scanner at `:320`). One
   `QTimer::singleShot(0, &app, ...)` hands construction to `QThreadPool::globalInstance()`
   (`:279-280`), and the wiring (`setFaceIndex`, `setEye`, `tier0.setEyeState`, `setScanner`,
   `setProductionParts`, `setProductionScreening`) lands back on the GUI thread via a queued
   `QMetaObject::invokeMethod` (`:312-327`). `SleepProbe`, pickers, attach hooks, and QML
   registrations are untouched; `--smoke` (`:218-225`), bad-`--page` (`:229-235`), and
   look-lock (`:241-248`) exits return before the deferral is scheduled. `FaceProbeWorker` is
   still not waited on during startup (`joinProbe` at `:338` only). All statics are declared
   before the queued hop is posted, so the GUI-thread wiring cannot observe a half-built object.
5. **Version** — `project(TripPlanner VERSION 0.6.28 ...)` (`CMakeLists.txt:2`).
6. **Tests** — `videoStartDoesNotCaptureAStill` now forbids `toImage`, `setCameraFormat`,
   `videoSink()`, `encodeJpeg92`, `uprightViewfinderFrame`, and `setupPhoto` in the startVideo
   body, and drops the old "must contain videoSink()" pin (the one from 0.6.27). New
   `heavyBackendsWaitForTheShownWindow` pins each heavy constructor below `engine.load(url)`
   plus the pool-thread and post-show trigger. Both documented red-first, then green on the
   branch tip.

## Findings

None blocking. Two observations, both pre-existing or by-design, recorded for the record:

- `retryStill` still calls `QImageCapture::capture()` (`QtMediaSource.cpp:1043`). That is the
  parked-take rescue path from the post-save-empty wave, photo-kind only, untouched by this
  branch, and out of scope for the required change.
- The deferred backends mean a user who opens capture before the queued hop lands sees the
  fail-closed null-backend behavior for a few hundred ms. That is the accepted trade of this
  change and the failure mode is the pre-PR-2 one (no screening parts), not a crash.

## Conclusion

The required change is present, narrow, and exactly as described in `01-fix.md`: no poster grab
on the record-start path, format only on the fresh open, no `QImageCapture` on the video
session, `captureStill` unchanged in behavior, heavy backends off the pre-first-frame path, and
the version bumped. Tests are documented as run red-first and green at the tip on the proper
toolchain, and the source-pinning assertions reproduce cleanly against the tip sources.

BLOCKING: no

FLEET_DONE

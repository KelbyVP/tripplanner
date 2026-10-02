# phone-open-video / 01-fix

Branch `fix/phone-open-video-0628d` from `origin/master` (`cb4b487`).
Tip SHA: `3a1f6e30022a26564dee74c52094b1ec30544883`, pushed to origin, not merged.
Suffix note: `fix/phone-open-video-0628d` did not exist anywhere (a local
`fix/phone-open-video-0628` and worktrees `-0628c` did); the requested name was
used unchanged. No phone was examined; no device log was read.
Version: root `CMakeLists.txt` `project(TripPlanner VERSION 0.6.28 ...)` (was 0.6.27).

## 1. Video: `client/capture/QtMediaSource.cpp`

`startVideo` no longer grabs a viewfinder poster after `recorder->record()`.
The whole block is gone from the record-start path: no `videoSink()->videoFrame()`,
no `toImage()`, no `uprightViewfinderFrame`, no `encodeJpeg92`. The poster stays
empty for the whole recording; `Impl::grabPoster()` fills it only from
`Impl::harvest()`, which runs after the recorder reaches `StoppedState`.

- New `Impl::setupVideoCamera` is the video-only camera setup: camera on the
  session, `errorOccurred -> failed`, nothing else. `QImageCapture` is not
  attached to the video session; the fresh-open branch no longer calls
  `setupPhoto`. `setupPhoto` itself is untouched for the photo path.
- The 1080p60/30 device-format pick moved out of `startVideo` into
  `chooseVideoFrameRate(QCamera*, bool standard)`. It applies the camera
  format only when `!camera->isActive()`, and on the fresh open it runs
  before `camera->start()`. The keep path (camera already active) recomputes
  the effective fps for the recorder settings but never touches the device
  format. The `mode_effective 30` fallback log is kept.
- `captureStill` is unchanged: it encodes the viewfinder frame. Neither
  `captureStill` nor `startVideo` calls `QImageCapture::capture()`, and no
  comment in `startVideo` contains that call text (the source test matches it).

## 2. Cold start: `app/main.cpp`

Before the window is shown, the app no longer constructs the ONNX face
backend (`OnnxFaceBackend`), `FaceIndex`, the eye backend (`OcecEyeBackend`),
or the screening backend (`OnnxScreenBackend`), and does not construct or run
the library scanner (`AndroidLibraryScanner`). `engine.load(url)` and the
first-frame mark now happen first; then one `QTimer::singleShot(0, &app, ...)`
hands the heavy construction to `QThreadPool::globalInstance()` (off the GUI
thread), and the finished objects are wired on the GUI thread via a queued
`QMetaObject::invokeMethod` hop: `setFaceIndex`, `setEye`, `setScanner`,
`tier0.setEyeState`, `ScreeningViewModel::setProductionParts`,
`MemoriesViewModel::setProductionScreening`. Nothing was deleted;
`SleepProbe`, pickers, and all other early composition stay where they were.
`FaceProbeWorker` is untouched and still not waited on during startup
(`joinProbe` remains exit-path only). `--smoke` and the bad-`--page` exits
return before the deferral is scheduled.

## 3. Tests

Extended `client/tests/tst_qt_capture_sources.cpp`
`videoStartDoesNotCaptureAStill`: the `startVideo` body must not contain
`toImage` or `setCameraFormat` (new), and must not contain `videoSink()`,
`encodeJpeg92`, `uprightViewfinderFrame`, `setupPhoto`, or
`imageCapture->capture()`.

New `app/tests/tst_face_probe.cpp` slot `heavyBackendsWaitForTheShownWindow`:
fails if any of `OnnxFaceBackend onnx`, `FaceIndex faces`,
`OcecEyeBackend ocec`, `OnnxScreenBackend screenBackend`,
`AndroidLibraryScanner libraryScanner` is constructed before
`engine.load(url)` in `app/main.cpp`, and pins the off-GUI-thread
`QThreadPool` start plus the post-show trigger.

Red first, proven by checking the old sources out of `origin/master` into the
clone and running the built tests:

```
$ tst_qt_capture_sources
FAIL!  : TstQtCaptureSources::videoStartDoesNotCaptureAStill() '!body.contains("toImage")' returned FALSE.
Totals: 24 passed, 1 failed, 0 skipped, 0 blacklisted, 613ms
$ tst_face_probe
FAIL!  : TstFaceProbe::heavyBackendsWaitForTheShownWindow() 'at > loadAt' returned FALSE. (the ONNX face backend must not be constructed before the window is shown)
Totals: 25 passed, 1 failed, 0 skipped, 0 blacklisted, 1ms
```

Authoritative run on Dad2023 (Windows MSVC 2026 v18.8.2 x64, Qt
`D:\SDKs\Qt\6.11.1\msvc2022_64`, Ninja `D:\SDKs\Qt\Tools\Ninja\ninja.exe`),
over SSH in a new worktree `D:\Projects\TripPlanner-wt-phone0628d` at the tip
SHA, build dir `_work\build-phone0628d` (`vcvars64.bat && cmake -G Ninja
-DCMAKE_PREFIX_PATH=D:\SDKs\Qt\6.11.1\msvc2022_64
-DCMAKE_MAKE_PROGRAM=D:\SDKs\Qt\Tools\Ninja\ninja.exe`), then:

```
set QT_QPA_PLATFORM=offscreen&& set PATH=D:\SDKs\Qt\6.11.1\msvc2022_64\bin;%PATH% && tst_qt_capture_sources.exe
Totals: 25 passed, 0 failed, 0 skipped, 0 blacklisted, 208ms

set QT_QPA_PLATFORM=offscreen&& set PATH=D:\SDKs\Qt\6.11.1\msvc2022_64\bin;%PATH% && tst_face_probe.exe
Totals: 26 passed, 0 failed, 0 skipped, 0 blacklisted, 25ms
```

Spark cross-check (Qt 6.11.1 gcc_arm64, offscreen): both targets compile,
`tst_qt_capture_sources` 25/25 and `tst_face_probe` 26/26 on the new sources;
`TripPlannerApp` links; a live offscreen run shows the screening log landing
after the TTFF mark (333 ms), i.e. the backends are off the start path.

`tools/verify.ps1` and `tools/verify-ui.ps1` were not run, separately or
together. Application name, captures directory, gallery, and all QML text are
untouched.
FLEET_DONE

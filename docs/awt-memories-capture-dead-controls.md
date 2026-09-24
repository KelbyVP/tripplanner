# AWT Memories capture — dead Close / shutter (0.6.11)

**Status:** Fixed on `cursor/awt-memories-dead-controls-9380`. Ship past channel `0.6.11`.
**Against:** cleared v2 spec `docs/awt-memories-capture-v2-spec.md` / PR #98 §§2.1, 4–6.
**Out of scope:** Gap 1 event browse, Gap 2 scrapbook (docs-only until Kelby greenlights).

## Phone report

Memories → Photo / Video **opens** the capture surface, but Close does not dismiss and the shutter does not take a still or start/stop a clip.

## Root causes (measured on tree)

1. **Android native `VideoOutput` ate every touch.** `CameraView.qml` filled the parent with `VideoOutput`. On Android that surface sits above QML chrome and steals Close / shutter / mode taps while the preview still paints. Fix: inset the viewfinder; put top/bottom chrome outside it; `enabled: false` on `VideoOutput`.

2. **`closeCamera` no-op while recording.** `CaptureSession::closeCamera` returned early on `kRecording`. Memories **Take video** called `openCamera()` then `startVideo()` immediately, so the first Close after Video was a silent no-op. Fix: with the viewfinder open, Close aborts the in-flight clip and dismisses; voice (no camera) is unchanged. Memories Video now sets `Capture.mode = "video"` and `openCamera()` only — shutter starts/stops.

3. **Permission was toast-only.** `QtMediaSource::permitted` probed devices and never raised CAMERA / RECORD_AUDIO. `openCamera` / `takePhoto` / `startVideo` / `startVoice` now call `requestPermission` before the `"Need the camera"` / `"Need the mic"` toast. Hard refusal still lands `denied` + the named toast.

4. **Camera Loader z-order.** `AppFrame` loaded `CameraView` at **z: 2**, under onboarding (10) and update (20). Raised to **z: 25** so a live viewfinder is never covered (v2 §4).

## Done-when (this slice)

| Check | How |
|---|---|
| Take picture → shutter writes `CaptureIndex` | Session + FakeMedia tests; device after publish |
| Take video → start/stop on shutter | Mode open + shutter path; Close aborts mid-clip |
| Close / back dismisses | `closeCameraWhileRecordingAbortsAndDismisses` |
| OS permission when needed | `requestPermission` + grant-on-request harness |

## Files

- `client/qml/capture/CameraView.qml` — inset viewfinder, chrome bands
- `client/qml/MemoriesScreen.qml` — video opens mode, no auto-record
- `client/capture/CaptureSession.cpp` — Close aborts; permission before toast
- `client/capture/QtMediaSource.cpp` / `.h` — Android `requestPermission`
- `client/capture/CaptureSources.h` — `MediaSource::requestPermission`; Fake grant hook
- `app/qml/AppFrame.qml` — camera Loader `z: 25`
- Capture / Memories chrome tests updated

## Publish

Bump past `0.6.11` on the channel (`https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`). Dad2023: `git pull --rebase`, `tools/verify-ui.ps1` (and server gate if hooks touched — they were not), launch smoke, then `app/tools/publish-release.ps1 -NoUsb`.

### Shipped 2026-09-24

| Gate | Result |
|---|---|
| PR | #99 merged (`fb012d2`) |
| Dad2023 `verify-ui` | `PASS tests 136/136 coverage line 99.02 floor 99` (`-QtPrefix D:\SDKs\Qt\6.11.1\msvc2022_64`) |
| Launch smoke | `launch.ps1 -Page memories` → `SMOKE_OK` |
| Channel | **0.6.12** / versionCode **612** / sha256 `dafb6ac6aee0280cd5a6f2178cd0200fd30a98516909e37b0d4ae9eb59bcbdde` / size 155111212 |

Phone: open the app on Wi-Fi; it should offer 0.6.12. Then Memories → Take picture / Take video → shutter → Close.

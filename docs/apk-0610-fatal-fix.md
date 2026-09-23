# 0.6.10 fatal — root cause and fix

| Field | Value |
|---|---|
| **Date** | 2026-09-23 |
| **Broken** | 0.6.10 / 610 |
| **Fixed** | **0.6.11** (this ship) |

## Reproduce (Pixel on Dad2023)

Device `57291FDCQ0032W` (Pixel 10 Pro XL). Installed house-signed 0.6.10 APK, launched `QtActivity`.

Logcat (pid 3334):

```
E/QtLoader: Can't find '.../lib/arm64/libQt6QuickControls2FusionStyleImpl_arm64-v8a.so'
E/QtLoader: Loading Qt native libraries failed
I/AndroidRuntime: VM exiting with result code -1, cleanup skipped.
```

That is the system “encountered a fatal error” dialog. App never reaches QML.

House log: `docs/reviews/apk-shrink/0610-logcat-full.txt` (and `/opt/cursor/artifacts/0610-logcat.txt` excerpt).

## Root cause

`build-android.ps1` for 0.6.10 deleted Quick Controls style `.so` files (Fusion/Material/Imagine/Universal/Fluent + QtTest) from `android-build/libs/arm64-v8a` **after** `androiddeployqt` and **before** Gradle package.

Qt’s Android `QtLoader` still loads **every** native library named in the deployment list. The Fusion (and other) names remained; the files did not → hard fail at native load, before `main`/QML.

CLIP omit was **not** the fatal: `OnnxScreenBackend` already refuses when `TP_HAS_SCREEN_MODEL` is off. `libTripPlannerApp` on 0.6.10 was ~48 MiB uncompressed (CLIP gone).

## Fix

1. **Stop deleting** style/QtTest `.so` after `androiddeployqt`. Comment in `build-android.ps1` records why.
2. Keep **Android CLIP omit** (the real ~70 MiB win).
3. Keep Basic-style preference (`qputenv` + `qtquickcontrols2.conf`) — optional with all plugins present; harmless.
4. Package gates keep CLIP RCC / app `.so` size / &lt;100 MiB APK checks; drop the “banned style libs” gate that assumed stripping.

## Launch smoke before publish (required)

On Dad2023 against Pixel `57291FDCQ0032W`:

1. `adb install -r` the new signed APK  
2. `am start` QtActivity  
3. logcat must **not** contain `Loading Qt native libraries failed` or `Can't find '…StyleImpl…'`  
4. Process stays up (not `VM exiting with result code -1`) for ≥8 s  

Evidence folder: `docs/reviews/apk-shrink/` (`0611-smoke-logcat.txt`, `12-publish.md`).

## Channel

After publish: `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` → **0.6.11**.

| Field | Value |
|---|---|
| version | **0.6.11** |
| versionCode | **611** |
| size | **85,466,998** bytes (~81.5 MiB) |
| sha256 | `a26e797e4c8e010537b6f8c6eedeeab8fd199e1ff94ceb893b0b556abca4dfd1` |
| releasedAt | see live `latest.json` |

## Launch smoke (PASS)

Pixel `57291FDCQ0032W`, Dad2023 adb:

- `versionName=0.6.11`
- `pidof` after 12s: **5013** (alive)
- `FusionStyleImpl` / `BasicStyleImpl` load **ok**
- No `Loading Qt native libraries failed`
- No `Can't find …StyleImpl`

House: `docs/reviews/apk-shrink/0611-smoke.md`, `0611-smoke-logcat.txt`.

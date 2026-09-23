# APK shrink — before / after

| Field | Value |
|---|---|
| **Date** | 2026-09-23 |
| **Channel** | `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` |
| **Before** | `0.6.7` / `0.6.8` / `0.6.9` all **~148 MiB** (not a 0.6.9-only spike) |
| **After** | **0.6.10** / **610** — **81,171,700 bytes (77.4 MiB)** |

## Diagnosis (measured)

Channel APKs compared on 2026-09-23:

| Version | Bytes | MiB |
|---|---:|---:|
| 0.6.7 | 155,012,908 | 147.8 |
| 0.6.8 | 155,066,156 | 147.9 |
| 0.6.9 | 155,107,116 | 147.9 |
| **0.6.10** | **81,171,700** | **77.4** |

Saved vs 0.6.9: **~70.5 MiB (~48%)**.

Zip composition (0.6.9; 0.6.7/0.6.8 match within 0.2 MiB):

| Entry | Uncompressed | In-APK (zip) |
|---|---:|---:|
| `libTripPlannerApp_arm64-v8a.so` | **133.1 MiB** | **106.3 MiB** |
| `libonnxruntime.so` | 18.3 MiB | 6.5 MiB |
| `libavcodec.so` (FFmpeg / capture) | 11.9 MiB | 6.0 MiB |
| Other Qt / OpenSSL / dex / res | ~rest | ~rest |

Inside `libTripPlannerApp` (Qt RCC):

| Resource | On-disk / role |
|---|---|
| `clip_vision_int8.onnx` | **~89 MB** screening CLIP (gitignored; present on Dad2023 builds → embedded) |
| `sface.onnx` | 36.9 MB face match (Memories person search) |
| `yunet.onnx` / `ocec.onnx` / `probe_face.jpg` | ~0.5 MB face detect / eyes |
| Artwork / fixtures / fonts | ~1–2 MB |

Also packaged but unused on the phone UI:

- Every Qt Quick Controls style plugin (FluentWinUI3, Material, Universal, Fusion, Imagine) — Skin paints with **Basic**.
- `libQt6Test` / `libQt6QuickTest` despite `TP_BUILD_TESTS=OFF`.

Serve path is fine: Cloudflare `cf-cache-status: HIT`, `accept-ranges: bytes`, APK `Content-Type: application/vnd.android.package-archive`. UpdateService is a single `QNetworkAccessManager::get` — not the bottleneck vs **148 MiB of payload**.

Not duplicate ABIs: package is **arm64-v8a only**.

## Cuts shipped in 0.6.10

| Cut | What | Tradeoff |
|---|---|---|
| **Omit CLIP on Android** | `app/CMakeLists.txt`: `if(ANDROID)` forces `TP_HAS_SCREEN_MODEL OFF` and drops `clip_vision_int8.onnx` from RCC | Share stays fail-closed (`ScreeningService::ready()` false) until a later OTA model path. Desktop can still embed. |
| **Strip unused style / Test .so** | `build-android.ps1` deletes Fluent/Material/Universal/Fusion/Imagine + QtTest libs after `androiddeployqt`, before Gradle | Must keep `QT_QUICK_CONTROLS_STYLE=Basic` (`main.cpp` + `android/assets/qtquickcontrols2.conf`). |
| **Package gates** | Fail stage 1 if CLIP is RCC-embedded (UTF-16), if `libTripPlannerApp` ≥ 80 MiB uncompressed, if banned libs remain, or if APK ≥ **100 MiB** | Prevents silent re-bloat. |

Kept for trip use: Multimedia/FFmpeg (photo/video/voice), ORT + yunet/sface/ocec, single arm64 ABI, UpdateService channel URL unchanged.

Not done (larger follow-ups):

- Split / download `sface.onnx` on first enroll (~37 MB still inside the app .so).
- AAB / Play asset packs (no Play Store for this channel).
- Differential / bsdiff updates.
- Range-resume in `UpdateService` (helps flaky networks, not first-byte size).

## After (published)

| Field | Value |
|---|---|
| Version | **0.6.10** (versionCode **610**) |
| APK bytes | **81,171,700** |
| MiB | **77.4** |
| sha256 | `2bf40dc98c8284b7dc8237067b2a68bec554116faecec1061fc1387d832d220e` |
| Channel `releasedAt` | see live `latest.json` |
| Dad2023 | `PASS stage 1 … package 81149557 bytes` then publish to SERVER-2019 |

House evidence: `docs/reviews/apk-shrink/12-publish.md` on Dad2023.


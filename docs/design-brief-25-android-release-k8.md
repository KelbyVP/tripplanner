# Design: Brief 25 — Android Release Packaging & Physical Device Verification (K-8)

| Field | Value |
|---|---|
| **Document** | Product & Release Engineering Spec for Build Brief 25 — Android Release Packaging & Physical Device Verification (K-8) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner release engineering (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft |
| **Depends on** | `app/tools/build-android.ps1`, `docs/HANDOFF.md` item K-8, Brief 15 (capture), Brief 19 (screening), Android API 33+ (Android 13+), Qt 6.11.1 (`android_arm64_v8a`). |
| **Hardware target** | Physical ARM64 handset (`arm64-v8a`), Android 13+ (API 33+), attached via USB, identified by `TP_ANDROID_SERIAL`. |
| **Numbering** | This brief is **25**. Cross-brief references use the full form, for example **Brief 15 K38** or **Brief 19 PR 2**. |

---

## Overview

TripPlanner targets Android as a first-class offline-first client for four travelers on the Norwegian Escape (New York to Barcelona, 2026-09-26 to 2026-10-12). `app/tools/build-android.ps1` implements Phase P packaging:
- **Stage 1** compiles Qt 6.11.1 C++ and QML into an `arm64-v8a` shared object (`libTripPlannerApp_arm64-v8a.so`), pulls the pinned ONNX Runtime Android AAR (`TP_ONNXRUNTIME_VERSION`), packages `libonnxruntime.so` into `lib/arm64-v8a/`, embeds face models (`yunet.onnx`, `sface.onnx`, `ocec.onnx`) and the screening model (`clip_vision_int8.onnx` when `TP_HAS_SCREEN_MODEL` is ON), and asserts package manifest metadata via `aapt2`. **Stage 1 also performs 4-byte zipalign and production/debug APK signing**, outputting a signed release APK artifact (`_work/dist/TripPlanner-v<version>-arm64-v8a-release.apk`) headless without waiting for an attached device.
- **Stage 2** deploys and validates the signed APK on a physical target handset when `TP_ANDROID_SERIAL` is set.

Item **K-8** in `docs/HANDOFF.md` requires verifying the application on a physical `arm64-v8a` phone running API 33+ (Android 13+). An emulator returns `PARTIAL` for hardware-dependent biometric and camera paths.

This brief specifies:
1. **Production release signing architecture**: Transition from the local debug keystore fallback to a hardened release signing pipeline supporting APK Signature Schemes v2 and v3, executed during Stage 1 packaging.
2. **Physical device deployment workflow**: ADB provisioning and device validation under `TP_ANDROID_SERIAL`.
3. **Runtime permission matrix**: API 33+ granular media access (`READ_MEDIA_IMAGES`, `READ_MEDIA_VIDEO`, `READ_MEDIA_VISUAL_USER_SELECTED`), camera, audio, and notifications, handled in `client/capture/AndroidLibraryScanner.cpp`.
4. **Offline ONNX Runtime & model weight execution**: Verification that neural models (`yunet.onnx`, `sface.onnx`, `ocec.onnx`, `clip_vision_int8.onnx`) execute locally in Airplane Mode without network access.
5. **Battery and sleep resilience**: Validation across Android Doze states, process suspension, and clock jumps.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **APK Signature Scheme v2 + v3 mandatory.** Release builds must be signed using `apksigner` with APK Signature Scheme v2 and v3. v1 (JAR signing) is preserved only for backwards verification compatibility, but v2/v3 is required by Android 13+ (API 33). | Prevents APK tampering, speeds up Android package verification at installation, and complies with Android 11+ signature enforcement. |
| **K2** | **Keystore credentials passed via environment variables, never committed.** `TP_RELEASE_KEYSTORE_PATH`, `TP_RELEASE_KEYSTORE_PASSWORD`, `TP_RELEASE_KEY_ALIAS`, `TP_RELEASE_KEY_PASSWORD`. If unset, `build-android.ps1` builds with the local debug key and flags the output as `UNSIGNED/DEBUG`. | Prevents credential leaks in git history while enabling automated signing in CI/release environments. |
| **K3** | **Zipalign 4-byte boundary before signing in Stage 1.** `zipalign -f -p 4 <input> <aligned>` must execute before `apksigner sign` as part of Stage 1 packaging. Any modification after signing invalidates v2/v3 signatures. | Android runtime maps uncompressed assets directly from the APK via `mmap()`; improper alignment causes memory overhead or install failures. Doing this in Stage 1 guarantees dist artifacts are immediately installable. |
| **K4** | **Target SDK 35, Minimum SDK 33.** `minSdkVersion 33` guarantees granular media permissions (`READ_MEDIA_IMAGES`, `READ_MEDIA_VIDEO`) are always available, avoiding legacy `READ_EXTERNAL_STORAGE` branches. Enforced via `aapt2 dump badging` assertions. | Removes deprecated storage permission paths from the client codebase. |
| **K5** | **Explicit device targeting via `TP_ANDROID_SERIAL`.** If multiple ADB devices are present, the script fails closed unless `TP_ANDROID_SERIAL` matches an attached physical device. An emulator (`ro.kernel.qemu == 1`) returns `PARTIAL` and cannot satisfy K-8. | Prevents accidental verification against emulators or incorrect physical devices. |
| **K6** | **Granular media permission handling (API 33/34) in `AndroidLibraryScanner`.** TripPlanner already declares `READ_MEDIA_IMAGES`, `READ_MEDIA_VIDEO`, and `READ_MEDIA_VISUAL_USER_SELECTED` in `AndroidManifest.xml`. `AndroidLibraryScanner` must request media permissions and handle three states: full library access (`READ_MEDIA_*`), partial selection access (`READ_MEDIA_VISUAL_USER_SELECTED`), and denial. Partial access or denial must not crash the app; it presents the fallback line `Memories.pickerFallbackLine` ("Pick photos yourself."). | Android 14 (API 34) grants partial photo access; failing to handle partial grants breaks library scanning. |
| **K7** | **Zero-network inference assertion.** ONNX Runtime models (`yunet.onnx`, `sface.onnx`, `ocec.onnx`, `clip_vision_int8.onnx`) must execute in Airplane Mode. Logcat probe must capture successful execution while network interfaces (`wlan0`, `rmnet+`) are down. | Adheres to invariant I2: the client is offline-first and never depends on network connectivity for core features. |
| **K8** | **Sleep and clock-jump verification.** App must survive Android Doze mode (`dumpsys deviceidle force-idle`) and resume without losing uncommitted state. `SleepProbe` must record uptime differentials without triggering false clock-jump alarms. | Cruise ships traverse time zones at sea; phone clock updates and deep sleep states must not corrupt timetable or leave-by calculations. |
| **K9** | **Logcat probe contract.** Automated verification checks for exact sentinel strings in logcat: `qt loaded`, `onnxruntime <version>`, `yunet faces 1`, `sface dim 128`, and zero `FATAL` or `SIGSEGV` signals within 45 seconds of launch. | Deterministic, headless verification in automated scripts. |
| **K10** | **Release APK naming convention in Stage 1.** Production artifacts are named `TripPlanner-v<version>-arm64-v8a-release.apk` and output to `_work/dist/` at the conclusion of Stage 1 packaging. | Distinguishes release-signed distributable binaries from intermediate build artifacts in `_work/build-android-arm64/`. |

---

## Release Signing Architecture

### 1. Keystore Specification

The production release keystore is stored out-of-tree and managed by Kelby.

- **Keystore format:** PKCS12 (`.p12` or `.keystore`)
- **Key algorithm:** RSA 4096-bit (or EC P-384)
- **Validity:** Minimum 25 years (exceeding 2051)
- **Alias:** `tripplanner-release`

Generation command (for initial setup by operator):
```powershell
keytool -genkeypair -v `
  -keystore "C:\Users\kelby\.android\tripplanner-release.keystore" `
  -alias "tripplanner-release" `
  -keyalg RSA `
  -keysize 4096 `
  -validity 10000 `
  -storetype PKCS12 `
  -dname "CN=TripPlanner Release, OU=KelbyVP, O=TripPlanner, C=US"
```

### 2. Signing Pipeline in `app/tools/build-android.ps1`

The build script inspects environment variables:
```powershell
$isReleaseSigned = $false
if ($env:TP_RELEASE_KEYSTORE_PATH -and (Test-Path -LiteralPath $env:TP_RELEASE_KEYSTORE_PATH)) {
    $keystore = $env:TP_RELEASE_KEYSTORE_PATH
    $alias = if ($env:TP_RELEASE_KEY_ALIAS) { $env:TP_RELEASE_KEY_ALIAS } else { "tripplanner-release" }
    $storePass = $env:TP_RELEASE_KEYSTORE_PASSWORD
    $keyPass = if ($env:TP_RELEASE_KEY_PASSWORD) { $env:TP_RELEASE_KEY_PASSWORD } else { $storePass }
    $isReleaseSigned = $true
} else {
    # Fallback to debug keystore for development builds
    $keystore = Join-Path $env:USERPROFILE ".android\debug.keystore"
    $alias = "androiddebugkey"
    $storePass = "android"
    $keyPass = "android"
}
```

Pipeline sequence (executed during Stage 1 packaging, prior to Stage 2 device checks):
1. `gradle assembleRelease`: Compiles native libraries and packages base APK under `outputs/apk/release/`.
2. `zipalign -f -p 4 <raw_apk> <aligned_apk>`: Aligns all uncompressed data on 4-byte boundaries.
3. `apksigner sign --ks <keystore> --ks-key-alias <alias> --ks-pass pass:<storePass> --key-pass pass:<keyPass> --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true --out <signed_apk> <aligned_apk>`.
4. `apksigner verify --verbose <signed_apk>`: Asserts signatures and certificates.
5. Copy signed artifact to `_work/dist/TripPlanner-v<version>-arm64-v8a-release.apk`.

Verification output confirms:
```text
Verifies
Verified using v1 scheme (JAR signing): true
Verified using v2 scheme (APK Signature Scheme v2): true
Verified using v3 scheme (APK Signature Scheme v3): true
Verified using v4 scheme (APK Signature Scheme v4): false
Number of signers: 1
```

---

## Physical Device Verification Checklist (K-8)

### Hardware Requirements
- Physical Android phone with ARM64-v8a CPU (`ro.product.cpu.abi == arm64-v8a`).
- Operating system: Android 13 (API 33) or Android 14/15 (API 34/35).
- Developer options enabled:
  - `USB debugging` ON.
  - `Install via USB` ON.
  - Computer RSA fingerprint authorized permanently.

### Step-by-Step Operator Runbook

#### 1. Device Identification
Connect device via USB and verify ADB visibility:
```powershell
adb devices -l
```
Record the serial number and export it:
```powershell
$env:TP_ANDROID_SERIAL = "<device_serial>"
```

#### 2. Pre-flight ADB Probes
Run property probes to assert physical hardware and ABI:
```powershell
$abi = adb -s $env:TP_ANDROID_SERIAL shell getprop ro.product.cpu.abi
$sdk = adb -s $env:TP_ANDROID_SERIAL shell getprop ro.build.version.sdk
$isEmulator = adb -s $env:TP_ANDROID_SERIAL shell getprop ro.kernel.qemu
if ($abi.Trim() -ne "arm64-v8a" -or [int]$sdk.Trim() -lt 33 -or $isEmulator.Trim() -eq "1") {
    Write-Error "Device does not satisfy K-8 physical arm64 API 33+ requirements"
}
```

#### 3. Build, Sign, and Deploy
Execute `app/tools/build-android.ps1`:
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File app/tools/build-android.ps1
```
The script builds, signs, installs via `adb install -r`, launches the main activity, and monitors logcat.

#### 4. Runtime Permissions Probe
Verify permissions both via manual UI interaction and ADB commands:
- Grant permissions via ADB:
  ```powershell
  adb -s $env:TP_ANDROID_SERIAL shell pm grant com.kelbyvp.tripplanner android.permission.CAMERA
  adb -s $env:TP_ANDROID_SERIAL shell pm grant com.kelbyvp.tripplanner android.permission.RECORD_AUDIO
  adb -s $env:TP_ANDROID_SERIAL shell pm grant com.kelbyvp.tripplanner android.permission.READ_MEDIA_IMAGES
  adb -s $env:TP_ANDROID_SERIAL shell pm grant com.kelbyvp.tripplanner android.permission.READ_MEDIA_VIDEO
  adb -s $env:TP_ANDROID_SERIAL shell pm grant com.kelbyvp.tripplanner android.permission.POST_NOTIFICATIONS
  ```
- Test revoking media permissions to verify non-fatal fallback:
  ```powershell
  adb -s $env:TP_ANDROID_SERIAL shell pm revoke com.kelbyvp.tripplanner android.permission.READ_MEDIA_IMAGES
  ```
  Check that the UI displays `Memories.pickerFallbackLine` and does not crash.

#### 5. Offline Inference Probe
1. Enable Airplane mode:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell cmd connectivity airplane-mode enable
   ```
2. Clear logcat and launch app:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL logcat -c
   adb -s $env:TP_ANDROID_SERIAL shell am start -W -n com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity
   ```
3. Inspect logcat output:
   - Ensure `onnxruntime <version>` is printed.
   - Ensure `yunet faces 1` and `sface dim 128` are verified.
   - Ensure zero HTTP requests or DNS resolution failures appear.
4. Disable Airplane mode:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell cmd connectivity airplane-mode disable
   ```

#### 6. Battery & Sleep Resilience Probe
1. Put app in background:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell input keyevent KEYCODE_HOME
   ```
2. Trigger Doze mode step-by-step:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell dumpsys battery unplug
   adb -s $env:TP_ANDROID_SERIAL shell dumpsys deviceidle step
   adb -s $env:TP_ANDROID_SERIAL shell dumpsys deviceidle force-idle
   ```
3. Verify sleep state:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell dumpsys deviceidle get
   ```
4. Wake device and bring app to foreground:
   ```powershell
   adb -s $env:TP_ANDROID_SERIAL shell dumpsys battery reset
   adb -s $env:TP_ANDROID_SERIAL shell am start -n com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity
   ```
5. Confirm application resumes seamlessly with no UI stutter or state reset.

---

## PR Plan

### PR 1 — Release Signing Pipeline in Stage 1 Packaging
- **Title:** `brief-25/android-release PR 1 - release keystore and stage 1 signing pipeline`
- **Files:** `app/tools/build-android.ps1`.
- **Changes:** Move zipalign (4-byte alignment) and APK signing from Stage 2 into Stage 1 so headless builds produce a signed release artifact (`_work/dist/TripPlanner-v<version>-arm64-v8a-release.apk`) before device checks. Add support for release keystore environment variables (`TP_RELEASE_KEYSTORE_*`) with fallback to local debug keystore, enforcing APK Signature Schemes v2 and v3 via `apksigner`.

### PR 2 — Granular Media Permission (API 33/34) Access Resolution
- **Title:** `brief-25/android-release PR 2 - api 33+ permissions and denial handling`
- **Files:** `client/capture/AndroidLibraryScanner.cpp`, `client/tests/tst_library_scan.cpp`.
- **Changes:** Ensure `AndroidLibraryScanner::requestAccess()` properly handles Android 14+ partial grants (`READ_MEDIA_VISUAL_USER_SELECTED`) without blocking or crashing, asserting that `resolveLibraryAccess` maps partial grants to `LibraryAccess::Partial` and that `MemoriesViewModel::pickerFallbackLine()` returns "Pick photos yourself." when partial access is granted.

### PR 3 — Offline Inference Verification in Stage 2 Probes
- **Title:** `brief-25/android-release PR 3 - offline inference probe and logcat contracts`
- **Files:** `app/tools/build-android.ps1`.
- **Changes:** Add automated airplane-mode assertion (`cmd connectivity airplane-mode enable`) during Stage 2 physical device probes to verify that ONNX Runtime models (`yunet.onnx`, `sface.onnx`, `ocec.onnx`, and `clip_vision_int8.onnx` if present) execute with zero network connectivity. Do not touch production inference C++ code (`FaceDetector.cpp`).

### PR 4 — Physical Device Runbook & Battery/Sleep Probe Script
- **Title:** `brief-25/android-release PR 4 - physical device doze and sleep verification script`
- **Files:** `app/tools/verify-android-device.ps1`, `docs/HANDOFF.md`.
- **Changes:** Author the dedicated physical device verification tool `verify-android-device.ps1` implementing ADB device checks, Doze mode transitions, and logcat probe contracts. Document the operator execution steps for K-8. (Note: K-8 remains open in `docs/HANDOFF.md` until Kelby executes the script on real hardware with `TP_ANDROID_SERIAL` and records the PASS line).

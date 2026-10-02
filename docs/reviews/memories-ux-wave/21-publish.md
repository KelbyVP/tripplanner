# 21-publish — memories-ux-wave

**Status: PUBLISHED to the public channel. Phone install NOT done — the Pixel never appeared on Dad2023 (no USB device, no mDNS service) across ~30 minutes of polling; nothing was installed and nothing was uninstalled.**

## Git

- Published master SHA: **`29e19a57d7ea5b39c2415d3939689d98b1638285`**
- Merge performed on the Spark (`spark-c076`) in a fresh detached worktree `/tmp/opencode/tp-publish-master` at `origin/master` `18004f0fd8130f1da83980c4ca77891c1b0df3ec` (the SHA named at filing). `git merge --ff-only 29e19a5` — a pure fast-forward of the 20 commits `18004f0f..29e19a57` from `origin/fix/memories-ux-0627` (verified `29e19a5` == `origin/fix/memories-ux-0627`; the local branch `fix/memories-ux-0627` has diverged at `019f572f` and does NOT contain the reviewed SHA, so the exact reviewed SHA was merged, not the branch name).
- Push: `git push origin HEAD:master` → `18004f0f..29e19a57`, **no force**.
- The laptop main tree (branch `docs/awt-memories-capture-v2-amend-r1`, dirty with untracked review docs) was not checked out, reset, or touched. No dirty tree was merged.
- Dad2023 `D:\projects\TripPlanner`: GitHub HTTPS fetch fails over SSH (no credential prompt possible), so it fetched from its `spark` remote after the Spark's local `master` was fast-forwarded to `29e19a5` (same step as the previous release job). Tree moved `fix/memories-grid-0622`@`b0aa801` → `master` ff to `29e19a5`. Its untracked `docs/reviews` reports (no path overlap with the checkout) were untouched.

## Version

**0.6.26 / versionCode 626** (from `CMakeLists.txt` `project(TripPlanner VERSION 0.6.26)` on the merged master). Higher than the public channel (0.6.25 / 625) and higher than the phone's 0.6.25 (625). No `-Version` override was passed; the script took the version from CMake.

## Build and sign — Dad2023 only

- This session ran on the Spark: no PowerShell, no `D:\SDKs` Qt android kit, no adb, no Dad2023 keystore — nothing was built or signed on the Spark.
- Ran exactly: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\Projects\TripPlanner\app\tools\publish-release.ps1 -QtAndroid D:\SDKs\Qt\6.11.1\android_arm64_v8a -QtHost D:\SDKs\Qt\6.11.1\msvc2022_64 -Ninja D:\SDKs\Qt\Tools\Ninja\ninja.exe` — launched detached via `Win32_Process.Create` of `cmd.exe` with stdout/stderr redirected to `_work\publish-21-*.log` (Start-Process over SSH dies).
- `PASS  stage 1  abi arm64-v8a  package 85633963 bytes  onnxruntime lib present  models 3/3  manifest ok`; gradle `BUILD SUCCESSFUL`; stage 2 signed and verified (`app-release-signed.apk`).
- Keystore: Dad2023 `%USERPROFILE%\.android\debug.keystore`, keytool `Owner: CN=Kelby Van Patten, OU=Unknown, O=Unknown, L=Unknown, ST=Unknown, C=Unknown`. `apksigner verify --print-certs` on the signed APK: `CN=Kelby Van Patten`, cert SHA-256 `fe48c7e940841e4aa49a1b39c99ba2f41d27663d3274012f066a7ef54e220ccd`. Not the laptop debug keystore.

## Manifest and share copy

- `latest.json` first came out of PowerShell 5.1 with a BOM (`EF BB BF`) — rewritten in place as UTF-8 **without BOM** (`first3: 7B 0D 0A`, first byte `{`) before anything was copied to the share.
- The share `\\server-2019\Z\Dad\Coding\HealthTracker\pb_public\updates-tripplanner` denies the SSH session (`Test-Path` → `ItemExistsUnauthorizedAccessError`), so the script staged artifacts in `D:\projects\TripPlanner\_work\dist` and the copy ran through the interactive scheduled task `TripPlannerPublishCopy` (recreated to point at a fresh `tp-copy-0626.ps1` because the old `tp-copy-0625.ps1` temp script had been deleted and `schtasks /Change` demanded a run-as password). Result log: `COPY-OK version=0.6.26 apkBytes=85659510 manifestFirstByte=123`.

## Public channel verification

`https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` serves 0.6.26 / 626. `TripPlanner-0.6.26-arm64.apk` was downloaded from the public URL and hashed: **sha256 `4e173a18a4d3af496b47b6f07a9461f68a548d85d80a917e7da3b8d4425f633a`, size 85659510** — byte-identical to the built `app-release-signed.apk` and equal to the manifest body below.

## Public manifest body (verbatim)

```json
{
    "version":  "0.6.26",
    "versionCode":  626,
    "releasedAt":  "2026-09-28T19:38:07Z",
    "notes":  "TripPlanner release with auto-update, real-time travel item sync, and offline support",
    "platforms":  {
                      "android-arm64":  {
                                            "url":  "https://pb.rock-my-retirement.com/updates-tripplanner/TripPlanner-0.6.26-arm64.apk",
                                            "sha256":  "4e173a18a4d3af496b47b6f07a9461f68a548d85d80a917e7da3b8d4425f633a",
                                            "size":  85659510
                                        }
                  }
}
```

## Phone

Pixel serial `57291FDCQ0032W` was expected on Dad2023. `adb devices` (server restarted, persistent server via `Win32_Process.Create`) listed only `emulator-5562 offline`; `adb mdns services` empty; repeated polls over ~30 minutes never showed the Pixel. The Spark has no adb and no Pixel on USB (`lsusb`). Per instruction the install would have been `adb -s 57291FDCQ0032W install -r` only, package `com.kelbyvp.tripplanner`; **not performed — no uninstall was run anywhere.** When the phone is next attached to Dad2023, install `_work\build-android-arm64\app-release-signed.apk` (sha256 `4e173a18a4d3af496b47b6f07a9461f68a548d85d80a917e7da3b8d4425f633a`).

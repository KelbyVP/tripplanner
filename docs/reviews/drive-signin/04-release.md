# drive-signin 04-release

**Status: PUBLISHED — 0.6.30 (versionCode 630) live on the public channel.** No adb was
run and nothing was uninstalled anywhere. Nothing was force-pushed.

## Gate

`docs/reviews/drive-signin/03-fix.md` verdict is **SHIP** (not DO-NOT-SHIP), so the
merge and publish proceeded. Its note that step 02 (`c9629756`) changed no code meant
the feature branch already carried everything; verified
`origin/fix/video-imagereader-0629` contains `2649796` (`26497964`, the 0.6.29 release)
and the sign-in wire (`c9629756`, "Wire the real Drive sign-in through the composition
root so the client id ships.").

## Landing the tip

- The public channel was at 0.6.29 (versionCode 629, APK sha256
  `b6226582e3a783a7d823a64908f0e1e6c1098c5afdba35d63e6aadeef549de99`).
- The house checkout was dirty (untracked `docs/reviews` reports) and on a docs
  branch, so the bump was made in a new detached worktree
  `/tmp/opencode/TripPlanner-rel0630` at `c9629756`; no dirty tree was touched or
  discarded. The stale local branch `fix/video-imagereader-0629` (at `3a1f6e30` in
  `wt-video-save-root`, whose dirty capture files overlap this diff) was not used.
- Bumped root `CMakeLists.txt` 0.6.29 → **0.6.30**;
  `TP_VERSION_CODE = 0*10000 + 6*100 + 30 = 630`. Committed as `ee363acb`
  "release: 0.6.30 (versionCode 630)".
- Pushed only the feature branch (`c9629756..ee363acb`), then fast-forwarded
  `origin/master` `26497964..ee363acb` — plain pushes, **no force**.

## Publish on Dad2023 (kelby@100.124.92.80, D:\projects\TripPlanner)

- Dad2023 cannot pull over HTTPS, so delivered a git bundle
  (`26497964..tp-0630`, prerequisite `26497964`, ref `tp-0630` → `ee363acb`;
  `git bundle verify` OK both sides), scp'd to
  `D:\projects\TripPlanner\_work\tp-0630.bundle`, then on Dad2023:
  `git fetch <bundle> tp-0630` + `git merge --ff-only FETCH_HEAD` →
  `Updating 26497964..ee363acb, Fast-forward`; CMakeLists pins 0.6.30. Dad's untracked
  `docs/reviews` files had no path overlap and were untouched.
- Launched publish with **`Win32_Process.Create`** (`Invoke-CimMethod`),
  `cmd.exe /c powershell.exe -NoProfile -ExecutionPolicy Bypass -File
  D:\Projects\TripPlanner\app\tools\publish-release.ps1 -QtAndroid
  D:\SDKs\Qt\6.11.1\android_arm64_v8a -QtHost D:\SDKs\Qt\6.11.1\msvc2022_64 -Ninja
  D:\SDKs\Qt\Tools\Ninja\ninja.exe` with output redirected to
  `_work\publish-0630.log` (C:\Qt is an empty mount on Dad2023, so the kit paths were
  passed as in prior releases) — **not Start-Process**. `TP_ANDROID_SERIAL` empty, so
  stage 2 install never ran.
- Log: `Publishing TripPlanner version 0.6.30 (versionCode 630)`, gradle
  `BUILD SUCCESSFUL in 9s`,
  `PASS  stage 1  abi arm64-v8a  package 85671219 bytes  onnxruntime lib present  models 3/3  manifest ok`.
  The share `Test-Path` threw `UnauthorizedAccess` — the documented non-failure; dist
  artifacts were present and complete afterward.
- Signing verified with apksigner (build-tools 36.1.0,
  `D:\SDKs\Android\Sdk\build-tools`) on
  `_work\build-android-arm64\app-release-signed.apk`: signer DN
  `CN=Kelby Van Patten`, certificate SHA-256
  `fe48c7e940841e4aa49a1b39c99ba2f41d27663d3274012f066a7ef54e220ccd` (the Kelby Van
  Patten keystore, matching the required digest exactly). A Spark cannot sign;
  nothing was signed or built on this machine.

## Manifest fix and share copy

- `_work\dist\latest.json` came out of PowerShell 5.1 with a UTF-8 BOM
  (first bytes `239 187 191`, 664 bytes). Rewrote it as UTF-8 **without BOM**
  (`UTF8Encoding($false)`): 661 bytes, first bytes `123 13 10` — first byte 123 (`{`).
- The SSH session cannot reach `\\server-2019\Z\...`, so the copy ran through the
  interactive scheduled task `TripPlannerPublishCopy`; its script
  `C:\Users\kelby\AppData\Local\Temp\tp-copy-0626.ps1` was repointed in place from
  0.6.29 to 0.6.30 (same pattern as the 0.6.29 release), then
  `Start-ScheduledTask`; `LastTaskResult 0`. Marker
  `D:\projects\TripPlanner\_work\publish-0630-copy.txt`:
  `COPY-OK version=0.6.30 apkBytes=85696374 manifestFirstByte=123`.

## Published artifact (verified live)

- URL: `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`
- latest.json version: **0.6.30** — versionCode **630**, served UTF-8 no BOM
  (first byte 123).
- APK URL: `https://pb.rock-my-retirement.com/updates-tripplanner/TripPlanner-0.6.30-arm64.apk`
- APK sha256: **65df125990436d3fa0a73a5579026bc5b7c28f0064c254253ee5e68a8b700d17**
- size: **85696374** bytes — the served APK was downloaded and hashed locally; it
  matches the manifest and the built `app-release-signed.apk` exactly.

FLEET_DONE

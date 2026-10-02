# drive-backup 06-release

**Status: PUBLISHED — 0.6.29 (versionCode 629) live on the public channel.** No adb was
run and nothing was uninstalled anywhere.

## Gate

`docs/reviews/drive-backup/05-fix.md` verdict is **SHIP** (not DO-NOT-SHIP), so the
merge and publish proceeded.

## Landing the tip

- Verified `origin/fix/video-imagereader-0629` tip `3817f559` contains the drive backup
  commits (`cbbaab76`, `6bec8a4b`, `b64d8bec`, `3817f559`), `0452febc` "Open the video
  detail from the tile, not the grid", and the baked Google client id from 07-client.md
  (`947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com` in
  `host/DriveUploadTransport.cpp`, environment override still winning).
- The house checkout was dirty (untracked `docs/reviews` reports) and on a docs branch,
  so the bump was made in a new detached worktree `/tmp/opencode/wt-drive-release-0629`
  at `3817f559`; no dirty tree was touched or discarded. The diverged local branch
  `fix/video-imagereader-0629` (at `3a1f6e30` in `wt-video-save-root`) was not used.
- Bumped root `CMakeLists.txt` 0.6.28 → **0.6.29** (it was ≤ 0.6.28);
  `TP_VERSION_CODE = 0*10000 + 6*100 + 29 = 629`. Committed as `26497964`
  "release: 0.6.29 (versionCode 629)".
- Pushed only the feature branch (`3817f559..26497964`), then fast-forwarded
  `origin/master` `3a1f6e30..26497964` — plain pushes, **no force**.

## Publish on Dad2023 (kelby@100.124.92.80, D:\projects\TripPlanner)

- Dad2023 cannot pull over HTTPS, so delivered a git bundle
  (`3a1f6e30022a26564dee74c52094b1ec30544883..tp-0629`, prerequisite `3a1f6e30`,
  ref `tp-0629` → `26497964`; `git bundle verify` OK), scp'd to
  `D:\projects\TripPlanner\_work\tp-0629.bundle`, then on Dad2023:
  `git fetch <bundle> tp-0629` + `git merge --ff-only FETCH_HEAD` →
  `Updating 3a1f6e30..26497964, Fast-forward`; CMakeLists pins 0.6.29. Dad's untracked
  `docs/reviews` files had no path overlap and were untouched.
- Launched publish with **`Win32_Process.Create`** (`Invoke-CimMethod`),
  ReturnValue 0, PID 8896 — **not Start-Process**:
  `cmd.exe /c powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\Projects\TripPlanner\app\tools\publish-release.ps1 -QtAndroid D:\SDKs\Qt\6.11.1\android_arm64_v8a -QtHost D:\SDKs\Qt\6.11.1\msvc2022_64 -Ninja D:\SDKs\Qt\Tools\Ninja\ninja.exe`
  with output redirected to `_work\publish-0629.log` (C:\Qt is an empty mount on
  Dad2023, so the kit paths were passed as in prior releases).
- Log: gradle `BUILD SUCCESSFUL`,
  `PASS  stage 1  abi arm64-v8a  package 85655627 bytes  onnxruntime lib present  models 3/3  manifest ok`.
  The share `Test-Path` threw `UnauthorizedAccess` — the documented non-failure; dist
  artifacts were present and complete afterward.
- Signing verified with apksigner (build-tools 35.0.0) on
  `_work\build-android-arm64\app-release-signed.apk`: signer DN
  `CN=Kelby Van Patten`, certificate SHA-256
  `fe48c7e940841e4aa49a1b39c99ba2f41d27663d3274012f066a7ef54e220ccd` (the Kelby Van
  Patten keystore). A Spark cannot sign; nothing was signed or built on this machine.

## Manifest fix and share copy

- `_work\dist\latest.json` came out of PowerShell 5.1 with a UTF-8 BOM
  (first bytes `239 187 191`, 664 bytes). Rewrote it as UTF-8 **without BOM**
  (`UTF8Encoding($false)`): 661 bytes, first bytes `123 13 10` — first byte 123 (`{`).
- The SSH session cannot reach `\\server-2019\Z\...`, so the copy ran through the
  interactive scheduled task `TripPlannerPublishCopy`; its script
  `C:\Users\kelby\AppData\Local\Temp\tp-copy-0626.ps1` was repointed in place from
  0.6.28 to 0.6.29 (same pattern as the 0.6.28 release). Marker
  `D:\projects\TripPlanner\_work\publish-0629-copy.txt`:
  `COPY-OK version=0.6.29 apkBytes=85679990 manifestFirstByte=123`.

## Published artifact (verified live)

- URL: `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`
- latest.json version: **0.6.29** — versionCode **629**, served UTF-8 no BOM
  (first byte 123).
- APK URL: `https://pb.rock-my-retirement.com/updates-tripplanner/TripPlanner-0.6.29-arm64.apk`
- APK sha256: **b6226582e3a783a7d823a64908f0e1e6c1098c5afdba35d63e6aadeef549de99**
- size: **85679990** bytes — the served APK was downloaded and hashed locally; it
  matches the manifest and the built `app-release-signed.apk` exactly.

FLEET_DONE

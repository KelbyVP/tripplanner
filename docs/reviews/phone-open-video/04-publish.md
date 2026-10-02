# phone-open-video / 04-publish

Gate `docs/reviews/phone-open-video/03-fix.md` says **SHIP**, so the publish ran. No phone was examined. No adb uninstall was performed.

## Landing the tip

- Fast-forwarded `origin/master` from `cb4b487` to `3a1f6e30022a26564dee74c52094b1ec30544883`
  (branch `fix/phone-open-video-0628d`, one commit: "Start the clip without a
  start-path still grab, and lift the heavy backends past the first frame.").
  Done from a fresh clone (`git push origin 3a1f6e30022a26564dee74c52094b1ec30544883:refs/heads/master`);
  plain push, no force. The sandbox worktree stays on `docs/awt-memories-capture-v2-amend-r1`
  and was not reset; laptop `C:\projects\tripplanner` untouched.
- Version check at the tip: root `CMakeLists.txt` pins `project(TripPlanner VERSION 0.6.28)`;
  `TP_VERSION_CODE = 0*10000 + 6*100 + 28 = 628`.

## Build on Dad2023 (kelby@100.124.92.80)

- Dad2023 cannot pull over HTTPS, so shipped a git bundle
  (`git bundle create ... 'cb4b4873eccd14190253083d2d7eea8770489c35..fix/phone-open-video-0628d'`,
  rev range quoted; bundle verified: ref `3a1f6e3`, prerequisite `cb4b487`),
  scp'd to `D:\projects\TripPlanner\_work\tp-0628d.bundle`, then on Dad2023:
  `git fetch <bundle> fix/phone-open-video-0628d` + `git merge --ff-only FETCH_HEAD`
  → `Updating cb4b4873..3a1f6e30, Fast-forward`, HEAD `3a1f6e30022a26564dee74c52094b1ec30544883`.
- Launched publish with `Win32_Process.Create` (`Invoke-CimMethod`), ReturnValue 0, PID 45520:
  `cmd.exe /c powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\Projects\TripPlanner\app\tools\publish-release.ps1 -QtAndroid D:\SDKs\Qt\6.11.1\android_arm64_v8a -QtHost D:\SDKs\Qt\6.11.1\msvc2022_64 -Ninja D:\SDKs\Qt\Tools\Ninja\ninja.exe`
  with output redirected to `D:\projects\TripPlanner\_work\publish-0628d.log`.
- Log: Gradle `BUILD SUCCESSFUL`, `PASS stage 1 abi arm64-v8a package 85635443 bytes
  onnxruntime lib present models 3/3 manifest ok`. The share `Test-Path` threw
  `UnauthorizedAccess` after the dist files existed — the documented non-failure; dist
  artifacts were present and complete afterward.
- Signing verified with apksigner (build-tools 35.0.0): signer DN `CN=Kelby Van Patten`,
  SHA-256 `fe48c7e940841e4aa49a1b39c99ba2f41d27663d3274012f066a7ef54e220ccd`.

## Manifest fix

`_work\dist\latest.json` came out of the script with a UTF-8 BOM (first byte 239, 664 bytes).
Rewrote it as UTF-8 without BOM (`UTF8Encoding($false)`): 661 bytes, first byte 123 (`{`).

## Copy to the live share

- Task XML shows the action runs `C:\Users\kelby\AppData\Local\Temp\tp-copy-0626.ps1`, so the
  script file (not the task) was repointed from 0.6.27 to 0.6.28: it now copies
  `TripPlanner-0.6.28-arm64.apk`, `TripPlanner-release.apk`, and `latest.json`.
- `schtasks /Run /TN TripPlannerPublishCopy` → SUCCESS; marker
  `D:\projects\TripPlanner\_work\publish-0628-copy.txt`:
  `COPY-OK version=0.6.28 apkBytes=85659510 manifestFirstByte=123`.

## Published artifact (verified live)

- URL: `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`
- version: **0.6.28**
- versionCode: **628**
- apk URL: `https://pb.rock-my-retirement.com/updates-tripplanner/TripPlanner-0.6.28-arm64.apk`
- sha256: **5b98fa5dd246d8049387d0be5de6b8549f715fe5e6e4242f81388eab46458339**
- size: **85659510** bytes

The served `latest.json` reads version 0.6.28 / versionCode 628 with that sha256, and the
served APK was downloaded and hashed locally — it matches exactly.

FLEET_DONE

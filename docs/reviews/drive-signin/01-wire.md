# Drive sign-in, step 01: wire the real sign-in into the app

**Commit:** `c9629756` — "Wire the real Drive sign-in through the composition root so the client id ships."
**Branch:** `fix/video-imagereader-0629` (pushed, only this branch; base `26497964`, the 0.6.29 release tip; nothing merged, nothing published)
**Worktree:** `/tmp/opencode/wt-drive-signin`

## Cause, confirmed in the tree

0.6.29 shipped the Memories "Connect Google Drive" control with no working sign-in behind it:
`DriveUploadTransport.cpp` was listed in `host/CMakeLists.txt` and `app/CMakeLists.txt` links
`TripPlannerHost`, but no production translation unit referenced `DriveUploadTransport` or
`DriveSignIn`. Both objects are members of static libraries, so the linker dropped them - and with
them the baked-in client id and every googleapis.com string. The only `setDriveSignIn` call in the
tree was the client test's fake; `MemoriesViewModel::connectDrive` returns immediately when
`m_driveSignIn` is null. The AndroidManifest VIEW intent-filter for scheme
`com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0` was already present and
is kept untouched.

## What landed

- **Production wiring, in a .cpp the app target compiles** (`app/SessionAttach.cpp`): the Memories
  attach path now runs `pointDriveAt`, which constructs one `DriveProcessSecretStore`, one
  `DriveUploadTransport`, one `DriveConsentSignIn`, and one `DriveBackupController` over
  `CaptureController::index()`, and calls both `setDriveBackup` and `setDriveSignIn` with the real
  objects. One shared secret store serves both sides: the plan writes the token under its minted
  `token_ref`, the transport resolves that same reference at send time. No fake is planted in
  production; `DriveProcessSecretStore` was moved from a file-private class to the public
  `client/capture/DriveBackupController.h` precisely so the composition root could share one store
  instead of duplicating it.
- **`host/DriveOAuth.{h,cpp}`** (TripPlannerNetwork): the pure half - `drivePkceChallenge` (S256,
  base64url, unpadded; pinned to the RFC 7636 appendix B vector), `driveRedirectUri` (reversed
  client id + `:/oauth2redirect`), `driveParseRedirect` (accepts a code; refuses an `error` answer
  naming it; refuses a state mismatch with the code unread; refuses a redirect with no code;
  fully-decodes Google's percent-encoded `4%2F...` code), and `driveTokenRequestBody`
  (`grant_type=authorization_code`, client id, redirect, code, `code_verifier`; no client secret).
- **`host/DriveUploadTransport.{h,cpp}`**: `consentUrl()` now mints a fresh PKCE verifier
  (256 bits base64url, RFC 7636 4.1 shape) and state per consent and carries
  `code_challenge`/`code_challenge_method=S256`/`state`; scope stays `drive.file`, the redirect
  stays the reversed client id, `TP_GOOGLE_DRIVE_CLIENT_ID` still wins, and the baked id is
  unchanged. New transport calls hold all the HTTP: `exchangeCode` posts the PKCE exchange to
  `oauth2.googleapis.com/token`, `ensureOwnFolder` finds the traveler's own "Are We There Yet"
  folder by name before making it through the Drive files API (no duplicate folders, still
  `drive.file`, scope not widened), and `accountLabel` asks Drive's `about?fields=user` for the
  display name (email fallback) with a graceful empty on refusal.
- **`host/DriveConsentSignIn.{h,cpp}`** (TripPlannerNetwork): the production `DriveSignIn`. It opens
  the transport's consent URL - `QDesktopServices` on desktop; on Android an ACTION_VIEW intent the
  way `host/UpdateApplier.cpp` starts an activity, read back through the existing QtActivity via
  `QtAndroidPrivate::registerNewIntentListener` (CorePrivate, the same private seam
  `client/capture/QtLocationSource.cpp` already uses; no second activity). A redirect on another
  scheme is left for somebody else; an error answer, a state mismatch, or a refused exchange all
  complete with an empty token, which the existing `MemoriesViewModel::connectDrive` completion
  treats as no consent and stores nothing. Only `token_ref` is kept on a row; nothing uploads
  through memories.media; no Google Photos or camera-roll copy; a failed copy deletes no phone file
  (the drain law is untouched).

The client tree gained no QNetwork, no URL scheme, and no https string. `QtMediaSource`,
`CaptureSession`, the video encoder, the manifest, migration 020, and the app display name are
untouched. No adb was used.

## Red, then green

The failing tests were written first and seen to fail:

- `host/tests/tst_drive_transport.cpp` - failed to build: `DriveOAuth.h: No such file or directory`
  (the new API did not exist). Ten new slots: the RFC vector, challenge-of-the-minted-verifier on
  both the baked and environment client, no client secret asked, fresh verifier and state per
  consent, RFC 7636 4.1 verifier shape, redirect parse accept/error/state-mismatch/no-code, and
  the token-exchange body contract.
- `host/tests/tst_link_boundary.cpp` -
  `FAIL! : TstLinkBoundary::compositionRootNamesTheRealDriveSignIn() 'src.contains("DriveConsentSignIn")' returned FALSE.`
  This is the gate the prompt demands: production sources must name the real sign-in (and the real
  wire, and both wiring calls) or the linker drops them again.

After the implementation, both run green: `tst_drive_transport` 16 passed / 0 failed,
`tst_link_boundary` 12 passed / 0 failed.

## Test runs

Built and run on this Linux (aarch64) box against Qt 6.11.1 (`~/Qt/6.11.1/gcc_arm64`), Ninja,
`-DTP_BUILD_TESTS=ON`; worktree build dir `build-tp/` (untracked, not committed).

- Full suite: `ctest` 140 tests - **135 pass, 5 fail**, and all five failures reproduce
  **identically at the pristine base commit** (verified by stashing my diff and rerunning):
  - `tst_android_manifest::manifestRefusesForbiddenPermissions` - the shipped manifest carries
    `ACCESS_FINE_LOCATION` (camera geotag); the gate test predates it.
  - `tst_media_import::readersDoNotBranchOnSource` - flags the pre-existing
    `row.source == QLatin1String("app_capture")` in `DriveBackupController.cpp` (HEAD line 154;
    my header change only moved it to line 142).
  - `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` - expects
    `getLastKnownLocation`/`lastKnown` in `QtLocationSource.cpp`, which now uses the `GpsFix` JNI.
  - `tst_artwork_pipeline_log::defaultPathIsRoamingTripPlannerLogs` - Windows roaming-path
    expectation; this box resolves Linux paths.
  - `tst_qml_today::JournalPhoto::test_injected_cache_file_is_the_image_source` - needs an on-disk
    halifax webp under the Windows checkout root.
- Affected suites re-run green: `tst_drive_backup`, `tst_drive_offer`, `tst_memories_view_model`,
  `tst_memories_chrome`, `tst_memories_channel`, `tst_session_attach`, `tst_android_cmake`,
  `tst_models`.
- `tools/verify.ps1` and `tools/verify-ui.ps1` were **not run at the same time** - neither was run
  at all: they require Windows PowerShell 5.1 + PocketBase/node, none of which exist on this Linux
  box. Their no-network greps were checked by hand instead: `app/SessionAttach.cpp` and both new
  host files add no `http://`/`https://`/QNetwork strings; the only new https literal is the token
  endpoint, which lives in `host/DriveUploadTransport.cpp` where the prompt places the HTTP.

## Not done here, deliberately

No Android APK was built on this box (the arm64 Android toolchain is not installed here; the
linker-drops-the-object claim was already measured on the published 0.6.29 APK). The fix's
mechanism - SessionAttach.cpp.o is referenced by main.cpp, pulls `DriveConsentSignIn.o` from
libTripPlannerNetwork.a, which pulls `DriveUploadTransport.o` and its baked client id - is pinned
by `tst_link_boundary::compositionRootNamesTheRealDriveSignIn` so the hole cannot reopen.
The Android redirect read-back path compiles only under `Q_OS_ANDROID` and mirrors
`UpdateApplier.cpp`/`QtLocationSource.cpp`, which are proven to build in the Android gate
(`tst_android_cmake` green).

FLEET_DONE

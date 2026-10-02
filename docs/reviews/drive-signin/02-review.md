SHIP

# Drive sign-in, step 02: review of the wire

**Reviewed:** `c9629756` — "Wire the real Drive sign-in through the composition root so the client id ships." on `origin/fix/video-imagereader-0629` (the only commit over base `26497964`, the 0.6.29 tip), in the worktree at `/tmp/opencode/wt-drive-signin`, clean at that commit. Review only: no production code touched, nothing published, no adb.

## Verdict against the blocklist

Every blocking condition was checked against the tree at `c9629756`; none holds.

1. **The phone cannot send a memory to Google Photos or to another traveler's account.**
   `DriveBackupController::connectTarget` refuses every provider but `google_drive`
   (`client/capture/DriveBackupController.cpp:92`, "a photos account is refused as a
   destination"), and the only send endpoint in the tree is Drive's
   `upload/drive/v3/files` (`host/DriveUploadTransport.cpp:26`). No
   photoslibrary/picasa/sharing string exists anywhere in `host/`, `app/`, or
   `client/`; the transport makes no Drive `permissions` call, so nothing is
   shared to another account. Uploads ride the token the traveler consented to,
   into the folder `ensureOwnFolder` found or made in that same account.
2. **No token is stored on a row.** `connectTarget` keeps the token in the secret
   store under `tokenRefFor(scopeId)` and writes the row with `tokenRef` only
   (`DriveBackupController.cpp:97-108`); `DriveBackupTarget::toJson` serializes
   `token_ref`, never the token. The commit moves `ProcessSecretStore` to the
   public `DriveProcessSecretStore` (`client/capture/DriveBackupController.h`) but
   changes no storage law - the in-memory store still forgets on process death.
3. **A failed copy deletes no phone file.** The drain law is untouched: the plan
   "opens, reads, and never removes" (`DriveBackupController.cpp:205-213`). The
   only `remove` line in the commit's diff is the moved in-memory
   `m_values.remove(key)` of the secret store class relocation - not a phone file.
4. **The client tree gained no QNetwork and no https string.** The commit touches
   exactly three files outside `host/` (`app/SessionAttach.cpp`,
   `client/capture/DriveBackupController.{h,cpp}`); none adds network code. The
   only `QNetwork` mention in `client/` is the pre-existing README exception note
   (`client/README.md:16`, unchanged). `kit/` is untouched.
5. **Production now calls `setDriveSignIn`.** `app/SessionAttach.cpp:68` hands
   `MemoriesViewModel` the real `DriveConsentSignIn`, and line 67 the real
   `DriveUploadTransport`, in a .cpp the app target compiles - the exact hole
   0.6.29 shipped. `tst_link_boundary::compositionRootNamesTheRealDriveSignIn`
   pins the naming and forbids a fake in the composition root; no fake is planted
   in production (the fake lives in the client tests, as before).
6. **The consent URL kept its contract.** Scope is still `drive.file` and nothing
   wider (`kDriveScope`), the client id is still the baked
   `kRegisteredClientId` with `TP_GOOGLE_DRIVE_CLIENT_ID` still winning, and the
   redirect is still `driveRedirectUri` - the reversed client id plus
   `:/oauth2redirect`. The commit only adds PKCE (`code_challenge`/S256 over a
   freshly minted verifier) and `state` to the same URL.
7. **No client secret was added.** `driveTokenRequestBody` posts
   grant_type/client_id/redirect_uri/code/code_verifier and nothing else; tests
   assert `client_secret` is absent from both the consent URL and the exchange
   body. The one `client_secret` in the tree is the pre-existing local dev tool
   `host/tools/firebase-login-local.mjs:59`, last touched at `642f61ff`, before
   this branch's base - zero diff lines in this commit, not part of the app.
8. **Migration 020 is not applied by this commit.** The diff touches no migration
   file; `host/pb_migrations/020_phase1_schema.js` already existed at base
   (`52982f81`).

## What the code actually does, verified in the diff

- **Composition root** (`app/SessionAttach.cpp`, `pointDriveAt`): one shared
  `DriveProcessSecretStore` serves both the backup plan and the transport, so the
  token a connect writes under its `token_ref` is the one an upload resolves at
  send time - two stores would have made every connect unsendable. Called from
  `pointMemoriesAt` after `CaptureController::ensureProduction()`, with the real
  index. Statics are process-lifetime, matching the existing `g_memories` pattern.
- **Pure half** (`host/DriveOAuth.{h,cpp}`): `drivePkceChallenge` is S256
  base64url unpadded and answers the RFC 7636 appendix B vector (pinned in test);
  `driveParseRedirect` checks state first - a mismatch is refused with the code
  unread - then refuses an `error` answer naming what Google said, then a
  redirect with no code; Google's percent-encoded `4%2F...` code is fully
  decoded for the exchange. No socket in the file.
- **Transport** (`host/DriveUploadTransport.cpp`): a fresh 256-bit verifier
  (43-char base64url, RFC 7636 4.1 shape - test-pinned) and a fresh UUID state
  per `consentUrl()` call, never replayed; `exchangeCode` posts the PKCE exchange
  through the pre-existing `exchange` helper to `oauth2.googleapis.com/token`;
  `ensureOwnFolder` finds the traveler's "Are We There Yet" folder by name before
  creating it (no duplicate folders, query under the same drive.file scope);
  `accountLabel` reads Drive's `about?fields=user` with an email fallback and an
  empty on refusal. The HTTP stays in this file, as the placement rule requires;
  the only new https literal is the token endpoint.
- **Sign-in** (`host/DriveConsentSignIn.{h,cpp}`): desktop opens the consent page
  with `QDesktopServices`; Android builds an ACTION_VIEW intent exactly the way
  `host/UpdateApplier.cpp:66-99` starts an activity (same FLAG_ACTIVITY_NEW_TASK,
  same context call) and reads the redirect back through the existing QtActivity
  via `QtAndroidPrivate::registerNewIntentListener` - the same private seam
  `client/capture/QtLocationSource.cpp:6` already includes. No second activity.
  A stranger URL on another scheme is left unconsumed; an error answer, a state
  mismatch, or a refused exchange completes with an empty token, which
  `MemoriesViewModel::connectDrive` (`client/memories/MemoriesViewModel.cpp:669-674`)
  treats as no consent and stores nothing. The Android-only code compiles only
  under `Q_OS_ANDROID` with `Qt6::CorePrivate` linked under `ANDROID` in
  `host/CMakeLists.txt`.

## Tests re-run here, not taken on faith

Built the worktree from scratch state (`ninja`, 272/272 targets, Qt 6.11.1
gcc_arm64) and ran the affected suites:

- `tst_drive_transport` and `tst_link_boundary` (the red-then-green pair):
  **pass**. The link-boundary gate now fails any future tree where production
  stops naming the real sign-in, the real wire, and both wiring calls.
- `tst_drive_backup`, `tst_drive_offer`, `tst_memories_view_model`,
  `tst_memories_chrome`, `tst_memories_channel`, `tst_session_attach`,
  `tst_android_cmake`, `tst_models`: **pass** - 10/10 for the run.

The wire's five full-suite failures were spot-checked against its list and are
pre-existing at base (manifest location permission, `app_capture` branch the
commit only shifts lines around, `GpsFix` JNI expectation, Windows roaming-path
and Windows-checkout-webp expectations) - none introduced or touched by this
commit.

## Non-blocking notes

- **No phone run.** The Android redirect read-back path is compile-checked only
  on this Linux box (`Q_OS_ANDROID` guarded; no Android toolchain here). Per the
  review terms a missing phone run is not blocking; the mechanism is pinned by
  the link-boundary test and mirrors two proven Android paths.
- **Pre-existing `client_secret` in a tool.** `host/tools/firebase-login-local.mjs`
  carries a dev-tool flow predating this branch. Not added here, not in the app
  binary; flagging for whoever owns that tool's hygiene.
- `DriveConsentSignIn::startSignIn` ignores `scopeId` (documented in-file: the
  completion already closes over the traveler who asked) - consistent with
  `connectDrive`, which passes the scope and writes the target for that scope
  only.

Nothing on the blocklist holds; the wire's claims held up under rebuild and
re-run. Ship it.

FLEET_DONE

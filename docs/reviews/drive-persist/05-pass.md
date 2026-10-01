BRANCH: fix/drive-consent-pass
COMMIT: 8d6effaaba29b8f3b6b6946590a957947f4eb0de
PARENT: fix/drive-persist-target
PR: GH_PR_NOT_OPENED

The consent record, the signature, and the pass.

PR 5 of the accepted Drive design, started from the BRANCH in 04-target.md
(fix/drive-persist-target, whose tip is beffadcc) and merging the BRANCH in
03-token.md (fix/drive-token-parse, whose tip is c1844f8d) with
`git merge --no-edit`. 04-target.md and 03-token.md both ended in FLEET_DONE,
so this job is a pass. The base commit ee363ac was confirmed with
`git rev-parse origin/master`; origin/fix/video-imagereader-0629 is the same
commit, but this PR was cut from the persist-target tip per the 04 PARENT.

What changed:

- `DriveUploadTransport` constructor becomes a non-const `ISecretStore &`.
  `consentUrl(scopeId)` persists `tripplanner.drive.pending` and the pending
  verifier (`tripplanner.drive.pending.verifier`) into the store before the URL
  returns, on every platform, so a later redirect matches back to the scope. The
  token record is stored under `tripplanner.drive.token.<scopeId>`.
  `acceptRedirect` loads that scope, sets `exchanging` before the exchange, and
  ignores a second delivery (a queued redirect never completes twice).
  `resolveToken` rejects a non-record string; a refresh runs once, parsing with
  `driveParseTokenResponse(body, true)` where a missing scope is legal only on
  refresh. `setOnGrantRevoked` is added; on `invalid_grant` the wire calls it
  and never reaches into DriveBackupController.
- `DriveBackupController` gains `completeConsent(scopeId, account, folder, ok)`
  (stores a google_drive target referencing the record the wire minted, never a
  token; on ok false stores nothing), `noteGrantRevoked` (clears the token and
  the target, does not set declined, and is the only writer of targets.json on
  that path), `refreshFree`/`queryFreeBytes` (fill and read the free-space cache
  the report reads only from), and `startPass` (joins
  `QDir(mediaRoot).filePath(row.path)`, uses the `queryFreeBytes` result never
  `freeBytes`, one pass per scope, sends through the wire's `putFileLater`). The
  abstract `DriveTransport::putFileLater` default opens the same path, calls the
  sync `putFile` with the bytes, and runs done before return; a failed open is
  done(false) and does not upload. The production `putFile`/`freeBytes` stay the
  PR 1 stubs (false, -1, no HTTP).
- `DriveConsentSignIn::startSignIn` completion is now (account, folder, ok); the
  connectDrive lambda's one new call is `completeConsent`, it receives no token
  and does not call connectTarget. `setDriveBackup` connects `backupChanged` to
  `driveChanged`. The first `pointDriveAt` sets the empty scope to
  `platformServices()->deviceId()` and calls `startPass` when a target was
  restored; a second attach does not. `recentChanged` calls `startPass` when a
  target exists. New app captures stamp `scopeId` with `deviceId()` in
  CaptureSession (scope id on the existing record builder, not captureStill).
  An empty scope id matches only the sole non-declined target.
- Tests: tst_drive_offer and tst_drive_backup FakeDriveSignIn/FakeDriveTransport
  updated to the (account, folder, ok) signature; tst_drive_offer sets
  freeQuota before the connectDrive that caches it (150 and -1), and gains a
  successful-sign-in-leaves-row-uploaded, ok-false-stores-nothing, and
  empty-scope-row-goes-only-to-one-target tests; the shortfall test's drain still
  calls freeBytes. tst_drive_backup gains startPass-through-putFileLater,
  noteGrantRevoked clears token/target/not-declined, and
  empty-scope-matches-sole-non-declined-target tests; its space-report test now
  calls refreshFree before it asserts 150. tst_drive_transport gains
  second-delivery-is-ignored and consentUrl-persists-the-pending tests and the
  (account, folder, ok) completion. tst_link_boundary still requires the
  composition root to name the real sign-in and wire.

VERIFY: VERIFY_UI_NOT_RUN

This machine (Linux, aarch64) cannot run tools/verify-ui.ps1 (Windows
PowerShell 5.1 / Visual Studio / Qt 6.11.1 MSVC). Per the ticket, the named
test targets were built and run instead:

  cmake -S . -B /tmp/opencode/build-consent-05 -G Ninja \
    -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON
  cmake --build /tmp/opencode/build-consent-05 --target tst_drive_transport \
    tst_drive_backup tst_drive_offer tst_link_boundary tst_session_attach \
    TripPlannerApp
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-consent-05/host/tests/tst_drive_transport
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-consent-05/client/tests/tst_drive_backup
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-consent-05/client/tests/tst_drive_offer
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-consent-05/host/tests/tst_link_boundary
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-consent-05/app/tests/tst_session_attach

Results:
  tst_drive_transport: Totals: 28 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_drive_backup:    Totals: 22 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_drive_offer:     Totals: 11 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_link_boundary:   Totals: 12 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_session_attach:  Totals: 29 passed, 0 failed, 0 skipped, 0 blacklisted.

The full app target (TripPlannerApp, which compiles SessionAttach.cpp and
links the Drive composition root) also builds and links. The red step was
confirmed first: the new tests reference symbols that did not exist on the
parent branch (completeConsent, noteGrantRevoked, startPass, refreshFree,
queryFreeBytes, putFileLater, setOnGrantRevoked, consentUrl(scopeId), the
(account, folder, ok) completion), so they could not compile until the headers
grew them; the runs above are the after-green.

Pushed to origin/fix/drive-consent-pass (no --force). A GitHub CLI is not
installed and no API token is available, so the pull request could not be
opened from this machine; use:
https://github.com/KelbyVP/tripplanner/pull/new/fix/drive-persist-target...fix/drive-consent-pass

FLEET_DONE

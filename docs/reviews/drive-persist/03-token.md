BRANCH: fix/drive-token-parse
COMMIT: c1844f8da3ff7eb52c9e0944948eef0929aa402e
PARENT: 3246af09d5a77a176d8361325ee18444b98f9e22
PR: GH_PR_NOT_OPENED

Pure token response and refresh body.

PR 3 of the accepted Drive design, cut from the 01-gate branch
(fix/drive-verify-ui-gate 3246af09, PARENT line in 01-gate.md), not from raw
ee363ac and not from the index branch. 01-gate.md ended in FLEET_DONE.

This PR adds two free functions to host/DriveOAuth, beside the redirect and
code-exchange seams already there, still pure and still socket-free.

driveRefreshRequestBody(refreshToken, clientId) is the form body the token
refresh posts: grant_type=refresh_token, client_id, and refresh_token, with no
client secret.

driveParseTokenResponse(json, refresh) reads one token-endpoint answer. ok and
refusal describe the whole answer; accessToken, refreshToken, expiresIn, and
scope carry the parts. refresh changes one behavior only: a missing scope is
refused when false and accepted when true. Everything else is the same for
both. A refresh_token that was never present stays absent (empty). expiresIn
must be present and positive. token_type must be exactly Bearer. The scope
must be drive.file - either the short form or the full
https://www.googleapis.com/auth/drive.file URL - and nothing wider; a wider
scope is refused.

The tests cover the nine named cases: success body, refresh body with no
client secret, missing refresh_token kept as absent, missing or non-positive
expires_in refused, non-Bearer refused, drive.file and the full drive.file URL
accepted, a wider scope refused, and missing scope refused when refresh is
false and accepted when refresh is true. No caller changed: exchangeCode still
posts the code exchange (refresh=false) and still drops the refresh token from
its completion.

VERIFY: VERIFY_UI_NOT_RUN

This machine (Linux, aarch64) cannot run tools/verify-ui.ps1 (Windows
PowerShell 5.1 / Visual Studio / Qt 6.11.1 MSVC). Per the ticket, the named
test target was built and run instead:

  cmake -S . -B /tmp/opencode/tp-token-03-build -G Ninja \
    -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON
  cmake --build /tmp/opencode/tp-token-03-build --target tst_drive_transport
  QT_QPA_PLATFORM=offscreen \
    /tmp/opencode/tp-token-03-build/host/tests/tst_drive_transport

Result: Totals: 26 passed, 0 failed, 0 skipped, 0 blacklisted.

The write-failing-first step is implied by the new tests referencing symbols
that did not exist on the parent branch (DriveParsedToken,
driveParseTokenResponse, driveRefreshRequestBody), so they could not compile
until the header grew them; the test run above is the after-green.

Pushed to origin/fix/drive-token-parse (no --force). A GitHub CLI is not
installed and no API token is available, so the pull request could not be
opened from this machine; use:
https://github.com/KelbyVP/tripplanner/pull/new/fix/drive-verify-ui-gate...fix/drive-token-parse

FLEET_DONE

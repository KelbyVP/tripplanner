BRANCH: fix/drive-verify-ui-gate
COMMIT: 3246af09d5a77a176d8361325ee18444b98f9e22
PARENT: ee363acb31c944fcee4e207a4c051229cc51faa9
PR: GH_PR_NOT_OPENED

Make verify-ui green: allow the Drive URLs, delete the nested loop.

PR 1 of the accepted Drive design, cut from origin/master ee363ac.

The verify-ui no-network grep in tools/verify-ui.ps1 now builds the
repo-relative path the way the CMake scan does (substring after the repo root,
TrimStart the backslash - PowerShell 5.1 leaves backslashes, never a
forward-slash suffix) and waives only an https:// hit, and only in
host\DriveUploadTransport.cpp, host\DriveHttp.cpp, or host\DriveHttp.h.
Every other pattern (:8091, PocketBase, 100.102.12.105, http://, QWebSocket)
still fails inside those three files, and every file outside them - client
included - still records every pattern. No second grep was added.

The nested event loop is gone. DriveUploadTransport drove its token, folder,
and account calls through a synchronous QEventLoop that verify-ui bans. Those
calls move onto host/DriveHttp, an asynchronous engine shaped like
QNetworkArtworkTransport::onReplyFinished: a call returns before the reply,
the finished slot parses, and the completion runs from that slot - never from
a nested loop. exchangeCode/ensureOwnFolder/accountLabel now take a completion
and return void. DriveConsentSignIn::acceptRedirect returns before the queued
finished and the completion still receives the access-token string;
acceptLaunchUrl is callable with a string. putFile returns false and freeBytes
returns -1: neither reaches for a socket in this PR and neither grows a
QEventLoop, so the bool and qint64 signatures are untouched and the upload is
deferred. consentUrl() keeps its no-argument signature. No client secret, no
token in AuthSession, no consent record written, const kept on the secret
store, MemoriesViewModel untouched.

VERIFY: VERIFY_UI_NOT_RUN

This machine (Linux, aarch64) cannot run tools/verify-ui.ps1 (Windows
PowerShell 5.1 / Visual Studio / Qt 6.11.1 MSVC). Per the ticket, the named
test target was built and run instead:

  cmake -S . -B /tmp/opencode/build-gate -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON
  cmake --build /tmp/opencode/build-gate --target tst_drive_transport
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-gate/host/tests/tst_drive_transport

Result: Totals: 18 passed, 0 failed, 0 skipped, 0 blacklisted.

The two new tests prove the async contract with a scripted local HTTP server:
acceptLaunchUrl is callable with a string, and acceptRedirect returns before
the queued finished yet the completion still receives the access-token string
(account "Kelby", folder "folder-1", token "scripted-token").

Pushed to origin/fix/drive-verify-ui-gate (no --force). A GitHub CLI is not
installed and no API token is available, so the pull request could not be
opened from this machine; use:
https://github.com/KelbyVP/tripplanner/pull/new/fix/drive-verify-ui-gate

FLEET_DONE

BRANCH: fix/drive-index-writer
COMMIT: 6b0d0a059ff40b4e5b6bdc683ed9f5462e5a5890
PARENT: 3246af09d5a77a176d8361325ee18444b98f9e22
PR: GH_PR_NOT_OPENED
VERIFY: VERIFY_UI_NOT_RUN

PR 2 of the accepted Drive design, cut from origin/fix/drive-verify-ui-gate
(3246af09, whose own parent is origin/master ee363ac). Read docs/reviews/
drive-persist/01-gate.md, which ended FLEET_DONE.

The backup pass now writes the capture index. FileCaptureIndex and
FakeCaptureIndex gain setBackupState and setBackupStates; both copy m_entries
before changing, save, and restore m_entries when the save fails or a value is
refused, so a refused write leaves the row's `backup` untouched in memory and
on disk. The base CaptureIndex::setBackupState returns false and the base
setBackupStates is a loop over it, so the base default does not promise
rollback. BareCaptureIndex::setBackupState returns false so tst_capture_index
compiles. DriveBackupController::drain collects every row it decided in a pass
and persists them through one setBackupStates call, still calling freeBytes;
a refused save is returned as failed and get(id).backup is unchanged. No
QFile::remove was added. DriveProcessSecretStore stays. DriveUploadTransport
.cpp was not touched.

Tests: after drain, index.get(id).backup is uploaded or pending_too_large; a
forced putFile false leaves the file bytes in place and the index failed; a
forced save failure leaves local_only in memory and on disk.

VERIFY_UI_NOT_RUN. This machine (Linux, aarch64) cannot run tools/verify-ui
.ps1 (Windows PowerShell 5.1 / Visual Studio / Qt 6.11.1 MSVC). Per the
ticket, the named test targets were built and run instead:

  cmake -S /tmp/opencode/tp-drive-index-writer-02 -B /tmp/opencode/build-drive-index-02 -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON
  cmake --build /tmp/opencode/build-drive-index-02 --target tst_capture_index tst_drive_backup
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-drive-index-02/client/tests/tst_capture_index
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-drive-index-02/client/tests/tst_drive_backup

Results:
  tst_capture_index: Totals: 93 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_drive_backup:  Totals: 14 passed, 0 failed, 0 skipped, 0 blacklisted.

The 5 new capture-index tests and 3 new drive-backup tests all pass. The red
step was confirmed first: the new tests failed to compile because
setBackupState / setBackupStates did not exist yet.

Pushed to origin/fix/drive-index-writer (no --force). A GitHub CLI is not
installed and no API token is available, so the pull request could not be
opened from this machine; use:
https://github.com/KelbyVP/tripplanner/pull/new/fix/drive-verify-ui-gate...fix/drive-index-writer

FLEET_DONE

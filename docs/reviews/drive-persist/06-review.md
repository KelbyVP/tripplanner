BRANCH: fix/drive-consent-pass
COMMIT: 8d6effaaba29b8f3b6b6946590a957947f4eb0de
PARENT: fix/drive-persist-target
PR: GH_PR_NOT_OPENED

NO_ISSUES

Reviewed the diff of origin/fix/drive-consent-pass against origin/master
ee363ac. Every line of the contract holds:

- verify-ui.ps1 builds the repo-relative path with a backslash TrimStart and
  waives an https:// hit only in host\DriveUploadTransport.cpp, host\DriveHttp
  .cpp, and host\DriveHttp.h. :8091, PocketBase, 100.102.12.105, http://, and
  QWebSocket are still recorded there and everywhere else.
- The production QEventLoop is gone (no QEventLoop anywhere in host/, client/,
  or app/ outside tests). putFile returns false and freeBytes returns -1.
- FileCaptureIndex::setBackupStates restores m_entries on a failed save; the
  base setBackupState returns false and BareCaptureIndex::setBackupState
  returns false so tst_capture_index compiles.
- driveParseTokenResponse takes a bool refresh; a missing scope is refused on
  a code exchange and accepted on a refresh.
- DriveProcessSecretStore is deleted; targets and declines persist to
  targets.json; the target row carries only token_ref and never the token, and
  AuthSession is untouched.
- putFileLater takes the absolute path startPass built with
  QDir(m_index->mediaRoot()).filePath(row.path). Client code has no QNetwork.
- DriveSignIn, FakeDriveSignIn, and MemoriesViewModel::connectDrive change the
  completion together to (account, folder, ok); completeConsent is the one new
  call and connectDrive does not call connectTarget.
- setOnGrantRevoked is set from pointDriveAt; host tests leave it empty;
  noteGrantRevoked does not set declined.
- The two space-line tests (spaceLineInformsAndNeverBlocksTheTakeVerbs and
  spaceLinePaintsUnknownSpaceAsWhatItIs) set freeQuota before connectDrive().
- No migration 020, no publish, no adb, no captureStill edit, and the app
  folder name is still "Are We There Yet".

Tests: tst_drive_transport (28), tst_drive_backup (22), tst_drive_offer (11),
tst_link_boundary (12), tst_session_attach (29) per 05-pass.md.

FLEET_DONE

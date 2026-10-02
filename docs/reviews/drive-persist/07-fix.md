BRANCH: fix/drive-consent-pass
COMMIT: 8d6effaaba29b8f3b6b6946590a957947f4eb0de
PARENT: fix/drive-persist-target
PR: GH_PR_NOT_OPENED

06-review.md begins with NO_ISSUES, so there was nothing to change. No commit
was made on fix/drive-consent-pass. The branch and commit above are the ones
recorded in 05-pass.md. 06-review.md lists no defects against
origin/fix/drive-consent-pass relative to origin/master ee363ac.

VERIFY: VERIFY_UI_NOT_RUN

Per 05-pass.md this machine (Linux, aarch64) cannot run tools/verify-ui.ps1;
the named test targets were built and run there (tst_drive_transport 28,
tst_drive_backup 22, tst_drive_offer 11, tst_link_boundary 12,
tst_session_attach 29) and no code changed in this job.

FLEET_DONE

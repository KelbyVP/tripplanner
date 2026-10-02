BRANCH: fix/drive-persist-target
COMMIT: beffadccc27e22ae9b8125effe4d6ff09df7c77a
PARENT: fix/drive-index-writer
PR: GH_PR_NOT_OPENED

Persist the target, the decline, and the secret.

PR 4 of the accepted Drive design, cut from the 02-index branch
(fix/drive-index-writer, the PARENT line in 02-index.md, whose tip is
6b0d0a05). 02-index.md ended in FLEET_DONE.

What changed:

- New `client/store/FileKeyValueStore.{h,cpp}` (in TripPlannerClient): a
  `kvp::store::IKeyValueStore` over JsonFileStore. One atomic JSON file,
  read at construction and written after every set. Fail-closed: an empty or
  unreadable root means a lookup fails, and a write that cannot commit rolls
  the in-memory value back.
- `DriveProcessSecretStore` is deleted. The controller now takes an
  `ISecretStore &` in its constructor and no longer owns or swaps a default
  store; `setSecretStore` is gone.
- The controller now persists to `<root>/targets.json`: after every connect
  or decline it writes the target rows (never a token - only token_ref, via
  the existing `toJson`) and the declined scopes. Its constructor loads that
  file back into `m_targets` and `m_declined`. Load keeps a row with
  `declined:true` only in `m_declined`; a missing `declined` is false and the
  row lands in `m_targets`; an empty scope id is skipped; a second
  non-declined row next to a declined one is kept.
- `app/SessionAttach.cpp` `pointDriveAt` now heap-allocates, on first call
  only, in this order: FileKeyValueStore, KeyValueSecretStore, the existing
  DriveUploadTransport (constructor stays `const ISecretStore &`), the
  existing DriveConsentSignIn, then the DriveBackupController over
  `index->mediaRoot()`. The objects are anonymous-namespace pointers, null
  until that call - not namespace objects - and a second `pointMemoriesAt`
  does not allocate again and does not start a pass (there is no `startPass`
  yet). The same key/value backing backs the controller and the transport, so
  a connect a host made is resolvable at send time.
- Tests: `tst_drive_backup` gains a temp FileKeyValueStore +
  KeyValueSecretStore harness and five new slots (reload on a fresh
  controller over the same root, NullSecretStore fails connectTarget, the
  stored secret is exactly the string connectTarget was given, targets.json
  carries no token field, a declined row does not drop the non-declined
  target). `tst_drive_offer` passes a temp KeyValueSecretStore harness.
  `tst_link_boundary` now also requires the composition root to name
  FileKeyValueStore and KeyValueSecretStore and to not name
  DriveProcessSecretStore.

No new ViewModel sentences (word budget 24 unchanged); MemoriesViewModel.cpp
was not edited; the DriveSignIn completion stays (accountId, folderId, token).

VERIFY: VERIFY_UI_NOT_RUN

This machine (Linux, aarch64) cannot run tools/verify-ui.ps1 (Windows
PowerShell 5.1 / Visual Studio / Qt 6.11.1 MSVC). Per the ticket, the named
test targets were built and run instead:

  cmake -S . -B /tmp/opencode/build-persist-04 -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON
  cmake --build /tmp/opencode/build-persist-04 --target tst_drive_backup tst_drive_offer tst_link_boundary tst_session_attach
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-persist-04/client/tests/tst_drive_backup
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-persist-04/client/tests/tst_drive_offer
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-persist-04/host/tests/tst_link_boundary
  QT_QPA_PLATFORM=offscreen /tmp/opencode/build-persist-04/app/tests/tst_session_attach

Results:
  tst_drive_backup:  Totals: 19 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_drive_offer:   Totals: 8 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_link_boundary: Totals: 12 passed, 0 failed, 0 skipped, 0 blacklisted.
  tst_session_attach: Totals: 29 passed, 0 failed, 0 skipped, 0 blacklisted.

The full app target (TripPlannerApp, which compiles SessionAttach.cpp and
links the Drive composition root) also builds and links. The red step was
confirmed first: the new tests failed to compile against the parent branch
because FileKeyValueStore and the controller's new ISecretStore& signature
did not exist yet.

Pushed to origin/fix/drive-persist-target (no --force). A GitHub CLI is not
installed and no API token is available, so the pull request could not be
opened from this machine; use:
https://github.com/KelbyVP/tripplanner/pull/new/fix/drive-index-writer...fix/drive-persist-target

FLEET_DONE

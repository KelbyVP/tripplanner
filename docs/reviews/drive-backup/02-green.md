# drive-backup 02-green

Wave: per-traveler memories backup to each traveler's own Google Drive.
Step: GREEN — make the red tests pass without weakening them.
Date: 2026-09-30.

## Base and worktree

- Base: `origin/fix/video-imagereader-0629` = `cbbaab76` ("Write the failing tests
  for the per-traveler Drive backup."), the red step's tip. Verified the tip contains
  `0452febc` ("Open the video detail from the tile, not the grid") and `7e2f9d8`
  ("Finish a parked video stop after an earlier harvest."). Not cut from master
  (`origin/master` = `3a1f6e30`, untouched throughout).
- `/tmp/opencode/wt-drive-backup` already existed (the red step's worktree, left
  untouched), so per the instruction the fresh worktree was made at
  `/tmp/opencode/wt-drive-backup-2`, detached HEAD at `cbbaab76`.
  `wt-video-save-root` and `tp-memories-ux-0627` were not used. The checkout of
  `docs/awt-memories-capture-v2-amend-r1` at `/home/kelby/projects/TripPlanner`
  was not touched (this report file is the only write there, as instructed). No
  reset, clean, or restore anywhere; no adb, no phone inspection, no migrations
  against the live server; nothing was placed into a camera roll or Google Photos.

## What was implemented

### The pure plan — `client/capture/DriveBackupController.{h,cpp}` (new)

No Qt Network anywhere in the client tree: the client build still passes
`tp_forbid_network(TripPlannerClient)`, and the new files contain none of the
forbidden literals (`https://`, `QNetwork`, `PocketBase`, `:8091` — the production
client tree is clean; the only matches under `client/` remain the tests' own
assertions that police this law).

- `DriveBackupTarget` — the local half of a `backup_targets` row
  (`docs/access-control-contract.md:340`): `scope`, `provider` (`google_drive`),
  `account_id`, `folder_id`, `token_ref`, `encrypt` (default **false**), `key_ref`.
  `toJson()` serializes exactly those fields; the raw OAuth token appears nowhere
  in the struct or its serialized row — only `token_ref` does.
- `DriveSpaceReport` — `neededBytes` / `freeBytes` / `fits`. Informs and never
  blocks (app-spec §3.5).
- `DriveTransport` — the abstract wire: `putFile(target, row, bytes)` and
  `freeBytes(target)`. The test's fake supplies the free-space number and
  accepts (or could reject) the bytes; a rejection decides `failed`.
- `DriveBackupController` — over the `CaptureIndex` seam:
  - `connectTarget` refuses every provider that is not `google_drive` (Google
    Photos is a different product, product-spec §14.6) and an empty token. The
    token goes to the platform secret store (`kvp::auth::ISecretStore`, D12's
    seam; production injects the platform-backed store via `setSecretStore`,
    the default keeps it behind the same seam in-process) under a deterministic
    per-scope `token_ref`; only that reference lands on the target record.
  - `decline` records the decline, forgets the scope's target, and clears the
    stored token. Drain for a declined scope sends nothing — D26, no fallback
    to another person's account.
  - `drain(scopeId)` returns every `source = app_capture` row of the scope with
    its `backup` decided — the plan's four decisions: `pending` (target
    connected, no wire wired), `uploaded` (the wire took the bytes), `failed`
    (the wire refused or the file could not be read), `pending_too_large`
    (row above the reported free space; unknown free space decides nothing).
    No target leaves every row `local_only`. The plan never deletes a capture
    file: the phone file stays the original even when a copy fails.
  - `spaceReport(scopeId)` sums what is still to send against the reported
    free space; the shortfall gates nothing.

Wired as `capture/DriveBackupController.cpp` in `TripPlannerClient`
(`client/CMakeLists.txt`).

### The HTTP upload — `host/DriveUploadTransport.{h,cpp}` (new)

Lives in `host/` inside the same network exception the artwork channel already
has: it is compiled into `TP_NETWORK_SOURCES` (`TripPlannerNetwork`), where Qt
Network is allowed — the same list `QNetworkArtworkTransport.cpp` sits on — while
`TripPlannerHost` still forbids the network. Registered in `host/CMakeLists.txt`.

- Uploads the capture file's bytes as a multipart POST to Drive's upload
  endpoint, named after the row, into the target's `folderId`, with the row's
  own mime type. Nothing consults `memories.media`: per-traveler backup is a
  different product to a different destination.
- Scope is **drive.file only** (`kDriveScope`, used in the consent URL; the
  token sent must carry drive.file and nothing wider).
- The raw token is resolved from the platform secret store by the target's
  `token_ref` at send time; no raw token is carried on a `backup_targets` row
  or in the transport.
- `oauthClientId()` reads the environment name `TP_GOOGLE_DRIVE_CLIENT_ID`.
  No Google OAuth client id exists in this repo and none was invented. When
  the environment is absent, the result records `CLIENT_ID_ABSENT`
  (`lastState()`, and the consent-URL path returns empty with the same mark);
  an upload attempted without any stored token records `CLIENT_ID_ABSENT` for
  the same reason rather than failing obscurely.
- `freeBytes` reads the account's storage quota and returns `-1` when it cannot
  be learned; unknown space decides nothing downstream.

## GREEN evidence

The red report built its failure on an out-of-tree harness because it found only
system Qt 6.4.2. This machine also has the `~/Qt/6.11.1/gcc_arm64` kit, so the
real tree was configured against it (`CMAKE_PREFIX_PATH=~/Qt/6.11.1/gcc_arm64`,
build dir `/tmp/opencode/wt-drive-backup-build-green`) and the real test target
was built and run — no harness, no source pinned to the older Qt.

```
$ cmake -S /tmp/opencode/wt-drive-backup-2 -B /tmp/opencode/wt-drive-backup-build-green \
    -DCMAKE_PREFIX_PATH=$HOME/Qt/6.11.1/gcc_arm64 -DTP_BUILD_TESTS=ON -G Ninja
-- Configuring done (3.4s)
$ cmake --build /tmp/opencode/wt-drive-backup-build-green --target tst_drive_backup
[134/134] Linking CXX executable client/tests/tst_drive_backup
$ ctest --test-dir /tmp/opencode/wt-drive-backup-build-green -R tst_drive_backup
    Start 53: tst_drive_backup
1/1 Test #53: tst_drive_backup .................   Passed    0.04 sec
100% tests passed, 0 tests failed out of 1
```

The binary itself: `Totals: 11 passed, 0 failed, 0 skipped` — all nine red slots
green (`eachScopeBacksUpToItsOwnDrive`, `googlePhotosIsNeverADestination`,
`declineKeepsRowsLocalAndNeverFallsBack`, `encryptDefaultsOff`,
`tokenRefNeverTheToken`, `spaceReportInformsDoesNotBlock`,
`fileTooLargeIsPendingTooLargeAndKept`, `noTargetLeavesEveryRowLocalOnly`,
`inAppPhotosVideoAndVoiceAreIncluded`). No red test was touched: the diff
changes no test file.

Also built and run:

- `TripPlannerNetwork` builds clean with `DriveUploadTransport.cpp` (the
  `tp_forbid_network` guards in `host/CMakeLists.txt` still pass —
  `TripPlannerHost` links no Qt Network).
- Capture cluster regression pass: `tst_capture_index`,
  `tst_capture_index_import`, `tst_capture_session`, `tst_capture_storage`,
  `tst_capture_video`, `tst_capture_voice`, `tst_capture_photo` all pass.
  `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph`
  fails — **pre-existing at the base commit**: the files it reads
  (`client/capture/QtLocationSource.cpp`, `app/main.cpp`,
  `client/capture/CaptureController.cpp`) are byte-identical to `cbbaab76`
  (`git diff cbbaab76` on them is empty), the scanned text has no
  `lastKnown`/`getLastKnownLocation`, and nothing in this diff touches them.
  Out of scope for this step and left exactly as found.

## Commit and push

- Commit: `6bec8a4b5c11f6590a76b25e1e40b1b0dd9b9107` — "Decide the per-traveler
  Drive backup in the client and send it from host.", parent `cbbaab76`,
  exactly six files, +627: `client/capture/DriveBackupController.{h,cpp}`,
  `client/CMakeLists.txt` (+1), `host/DriveUploadTransport.{h,cpp}`,
  `host/CMakeLists.txt` (+1). No test file changed.
- Push: `cbbaab76..6bec8a4b HEAD -> fix/video-imagereader-0629` (fast-forward).
  Only that branch was pushed; `origin/master` remains `3a1f6e30`. No merge was
  performed, nothing was published, and no verify script was run
  (`tools/verify.ps1` and `tools/verify-ui.ps1` were not run at all, singly or
  together).

FLEET_DONE

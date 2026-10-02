# drive-backup 01-red

Wave: per-traveler memories backup to each traveler's own Google Drive.
Step: RED — write the failing tests and stop. The production exporter was **not** written.
Date: 2026-09-30.

## Decision under test

Decided 2026-08-15, product-spec §14.6 (`docs/product-spec.md:1332-1460`), app-spec §3.5
(`docs/app-spec.md:651-696`), TDD-01 C27/D26 (`docs/tdd-01-architecture.md:558,643`),
`backup_targets` contract (`docs/access-control-contract.md:340`):

- Each traveler's memories back up to that traveler's own Google Drive; nobody's private
  media lands in another person's account.
- Google Photos is not a destination. Drive and Photos are two different products.
- Decline is allowed and must not fall back to anyone else's account (D26).
- The space report informs and does not block a capture or a backup pass.
- `encrypt` defaults off; encryption is a separate choice.
- The OAuth token is never stored on the backup target; only a `token_ref` is.
- Photos, video, and voice taken in the app are included (`source = "app_capture"`,
  `CaptureSession.cpp:398`).
- A file that does not fit the reported free space is marked `pending_too_large` and kept
  on the device (Kelby's shortfall ruling, product-spec §14.6).
- No target leaves every row `local_only` (Brief 15 K13 base state).

## Base and worktree

- Base: `origin/fix/video-imagereader-0629` = `0452febc` ("Open the video detail from the
  tile, not the grid"). Verified the tip contains `7e2f9d8` ("Finish a parked video stop
  after an earlier harvest."). Not cut from master (`origin/master` = `3a1f6e30`,
  untouched throughout).
- Fresh worktree: `/tmp/opencode/wt-drive-backup` (detached HEAD at `0452febc`; path was
  free, so the `-2` fallback was not needed). `wt-video-save-root` and
  `tp-memories-ux-0627` were not used. The checkout of `docs/awt-memories-capture-v2-amend-r1`
  at `/home/kelby/projects/TripPlanner` was not touched. No reset, clean, or restore; no
  adb, no phone inspection, no migrations against the live server; nothing was placed into
  a camera roll or Google Photos.

## What was added (tests only)

New file `client/tests/tst_drive_backup.cpp` (344 lines), registered in
`client/tests/CMakeLists.txt` exactly like the neighboring capture tests:

```cmake
tp_add_cpp_test(tst_drive_backup tst_drive_backup.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
```

The tests exercise a type that does not exist yet — `DriveBackupController`,
`DriveBackupTarget`, `DriveSpaceReport`, `DriveTransport` in
`client/capture/DriveBackupController.h` — over a `FakeCaptureIndex` (rows seeded through
`commitFile` with `source = app_capture`, `backup = local_only`) and an in-file
`FakeDriveTransport` recording every put. Test slot → decided law:

| Slot | Law pinned |
|---|---|
| `eachScopeBacksUpToItsOwnDrive` | Two scopes, two targets; each row goes only to its own scope's account and folder |
| `googlePhotosIsNeverADestination` | `connectTarget` refuses `google_photos`; the target and its `backup_targets` row report `google_drive` |
| `declineKeepsRowsLocalAndNeverFallsBack` | Decline records no target; drain sends nothing, every row stays `local_only`, file stays on the device, connected accounts get nothing |
| `encryptDefaultsOff` | Fresh target has `encrypt == false`, empty `keyRef`, row JSON `encrypt: false` |
| `tokenRefNeverTheToken` | Target row carries `token_ref`; the raw OAuth token appears nowhere in the target or its serialized row |
| `spaceReportInformsDoesNotBlock` | Report says needed 240 / free 150 / `fits == false`; the pass still runs and the file that fits still uploads |
| `fileTooLargeIsPendingTooLargeAndKept` | Row above free space returns `backup == "pending_too_large"`, nothing uploaded, bytes still on the device |
| `noTargetLeavesEveryRowLocalOnly` | With no target ever connected, drain returns every row `local_only` and sends nothing |
| `inAppPhotosVideoAndVoiceAreIncluded` | Photo, video, and voice rows taken in the app all upload and land `uploaded` |

## RED evidence

The tree pins Qt 6.11; the machine has system Qt 6.4.2, so the failure was produced with
an out-of-tree harness (`/tmp/opencode/wt-drive-backup-harness`, same pattern as previous
red builds) compiling only the test TU with AUTOMOC and the repo include paths
(`client`, `client/tests`, `client/tests/fake`, `kit/tests`).

```
$ cmake --build /tmp/opencode/wt-drive-backup-harness/build
[3/4] Building CXX object .../tst_drive_backup.cpp.o
FAILED: CMakeFiles/tst_drive_backup.dir/.../tst_drive_backup.cpp.o
/tmp/opencode/wt-drive-backup/client/tests/tst_drive_backup.cpp:23:10: fatal error:
  capture/DriveBackupController.h: No such file or directory
   23 | #include "capture/DriveBackupController.h"
      |          ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
compilation terminated.
ninja: build stopped: subcommand failed.
```

Build exit code 1. Full log: `/tmp/opencode/wt-drive-backup-red.log`. The tests call a
type that does not exist yet, so the build fails — the RED state. No production exporter
code was written anywhere under `client/capture/` (verified: no `DriveBackup*`/
`google_drive` symbol exists under `client/`).

## Commit and push

- Commit: `cbbaab76e5b7f966acb50de844efd391385f6bf7` — "Write the failing tests for the
  per-traveler Drive backup.", parent `0452febc`, containing exactly
  `client/tests/tst_drive_backup.cpp` (+344) and `client/tests/CMakeLists.txt` (+3).
- Push: `0452febc..cbbaab76 HEAD -> fix/video-imagereader-0629` (fast-forward). Only that
  branch was pushed; `origin/master` remains `3a1f6e30`; no merge was performed.

## Next step (green, out of scope here)

Implement `client/capture/DriveBackupController.{h,cpp}` so `tst_drive_backup` compiles
and passes: per-scope `backup_targets` rows (`provider` `google_drive`, `token_ref` never
the token, `encrypt` default off), scope-scoped drain over `CaptureIndex` rows with
`source = app_capture`, space report that informs, `pending_too_large` for files that do
not fit, and `local_only` everywhere when no target exists. Then wire it into
`TripPlannerClient` and the test target's build.

FLEET_DONE

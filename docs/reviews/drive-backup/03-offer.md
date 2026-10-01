# drive-backup 03-offer

Wave: per-traveler memories backup to each traveler's own Google Drive.
Step: OFFER — add the offer the decision already names, on the Memories screen.
Date: 2026-09-30.

## Base and worktree

- Base: `origin/fix/video-imagereader-0629` = `6bec8a4b` ("Decide the per-traveler
  Drive backup in the client and send it from host."), the green step's tip. Verified
  the tip contains `0452febc` ("Open the video detail from the tile, not the grid")
  and `7e2f9d8` ("Finish a parked video stop after an earlier harvest."). Not cut
  from master (`origin/master` = `3a1f6e30`, untouched throughout).
- `/tmp/opencode/wt-drive-backup` already existed (the red step's worktree, left
  untouched), so per the instruction the fallback `/tmp/opencode/wt-drive-backup-2`
  was named. That path existed too — the green step's worktree, detached at exactly
  the fetched tip `6bec8a4b` with a clean status — so it was used as found, with no
  checkout, reset, clean, or restore of anything in it. `wt-video-save-root` and
  `tp-memories-ux-0627` were not used. The checkout of
  `docs/awt-memories-capture-v2-amend-r1` at `/home/kelby/projects/TripPlanner`
  was not touched (this report file is the only write there, as instructed). No
  reset, clean, or restore anywhere; no adb, no phone inspection, no migrations
  against the live server; nothing was placed into a camera roll or Google Photos.

## What was implemented

The decision (product-spec §14.6, app-spec §3.5, D26) names an offer on the
Memories screen: Connect Google Drive, and Not now. This step adds exactly that
offer — and Google Photos is not a choice: no control, no bind, no string names
it anywhere in the diff.

### The sign-in seam — `client/capture/DriveBackupController.h`

- `DriveSignIn` — the abstract seam the offer starts. The client tree refuses
  Qt Network, so whatever opens the consent page lives behind this seam, exactly
  as the plan decides without a socket. The completion carries the account and
  folder the person consented to and the token the consent returned — or an
  empty token, which is no consent and stores nothing.

### The offer's words and verbs — `client/memories/MemoriesViewModel.{h,cpp}`

- Four new binds, all sentences or labels on the ViewModel, not one a QML
  literal: `connectDriveLabel` ("Connect Google Drive"), `notNowLabel`
  ("Not now"), `noOffPhoneCopyLine` ("No copy off this phone yet" — one short
  bind that states there is no off-phone copy until this traveler's own Drive
  is connected), and `driveSpaceLine` (the space report as a sentence:
  "240.0 kB to back up · 4.9 GB free"). Plus `driveConnected`, and one signal
  (`driveChanged`) behind the offer's state.
- `connectDrive()` — the Connect control. Starts this scope's own Drive
  sign-in through the seam. The completion writes a `google_drive` target for
  the scope that signed in only; a second traveler's id is never written. An
  empty token stores nothing (no consent, no target), and a missing plan
  stores nothing — fail-closed in both directions.
- `notNow()` — the Not now control. Stores the decline through the plan's
  `decline(scopeId)` (D26). The same two controls remain available after a
  decline — nothing on the ViewModel retires them — and connecting one's own
  account afterwards is a fresh decision that lifts the decline.
- `driveSpaceLine` answers from `spaceReport(scopeId)` and gates nothing
  (app-spec §3.5): a shortfall is a number a traveler reads, unknown free
  space is reported as what it is (what is still to send, no number on the
  other side), and nothing about taking a photo or a video reads it first.
  The line re-answers when the scope changes or a capture lands.

### The screen — `client/qml/MemoriesScreen.qml`

- A `memoriesDriveOffer` column parked at the foot of the page so it never
  paints over the take verbs or the filter row: the no-off-phone-copy line
  (`memoriesNoOffPhoneCopy`, painted only while `!Memories.driveConnected`),
  the space line (`memoriesDriveSpace`, painted only when it has an answer),
  and the two controls (`memoriesConnectDrive`/`memoriesConnectDriveTap`,
  `memoriesNotNow`/`memoriesNotNowTap`) in the take row's own visual style.
  Every `text:` is a `Memories.*` bind; the diff adds no QML literal.

### The gate — `client/tools/word_budget_check.py`

- The only tool file touched. The four bind names are registered in `CHROME`,
  so a rename fails this gate instead of painting an unknown string. All four
  are binds, so none spends the chrome budget: the measured total is unchanged
  at 24 (qml 19 + nav 5 + stub 0).

## Tests

- New `client/tests/tst_drive_offer.cpp` (registered in `client/tests/CMakeLists.txt`
  beside `tst_drive_backup`, linking `TripPlannerMemories`), six slots over a
  `FakeDriveSignIn` and the same `FakeDriveTransport`/`FakeCaptureIndex` shape
  the red file uses:
  - `fakeSignInWritesGoogleDriveTargetForThatTravelerOnly` — the successful
    fake sign-in writes a `google_drive` target for that traveler's scope only
    (`provider`, `scopeId`, `accountId`, `folderId`, a `token_ref` that is not
    the token); a second traveler's id is not written — no target, no row
    scope, no `token_ref` minted under their name.
  - `noConsentStoresNothing` — an empty token stores nothing.
  - `notNowStoresTheDeclineAndTheControlsRemain` — the decline is stored, the
    target is forgotten, and both binds are still the offer's words.
  - `connectingOwnAccountLiftsAnEarlierDecline` — a fresh connect after a
    decline reconnects this traveler's own Drive.
  - `spaceLineInformsAndNeverBlocksTheTakeVerbs` — the line paints a shortfall
    ("to back up … free"), the pass still runs, and the file that fits still
    uploads; the offer's words are unchanged by the shortfall.
  - `spaceLinePaintsUnknownSpaceAsWhatItIs` — free space unknown means the
    line names what is still to send and claims no free side.
- `tst_memories_chrome.cpp` +1 slot (`driveOfferControlsAreBinds`): the two
  control strings pinned exactly, the no-off-phone-copy line short and
  percent-free, and no plan wired means no space line and not connected.
- `client/tests/qml/tst_memories_screen.qml` +4 functions: the two controls are
  binds (never literals), Not now leaves both controls available and visible,
  the no-off-phone-copy line is a bind painted exactly while not connected,
  and the space line is a bind that never blocks the take verbs (Take photo
  still forces photo mode with the space line's element on the screen).
- No red test was touched: `client/tests/tst_drive_backup.cpp` is
  byte-identical to `6bec8a4b` (`git diff 6bec8a4b` on it is empty).

## Evidence

Configured and built against the `~/Qt/6.11.1/gcc_arm64` kit (build dir
`/tmp/opencode/wt-drive-backup-build-green`, the same configuration the green
step used, re-run against this step's tree) — no harness, no source pinned to
the older Qt. The full tree builds, `TripPlannerApp` included.

```
$ ctest --test-dir /tmp/opencode/wt-drive-backup-build-green \
    -R "tst_drive_offer|tst_memories_chrome|tst_drive_backup"
1/3 Test #53: tst_drive_backup .................   Passed    0.07 sec
2/3 Test #54: tst_drive_offer ..................   Passed    0.03 sec
3/3 Test #82: tst_memories_chrome ..............   Passed    0.03 sec
100% tests passed, 0 tests failed out of 3
$ ctest --test-dir /tmp/opencode/wt-drive-backup-build-green \
    -R "tst_memories|tst_drive|tst_voyage|tst_capture|tst_banner|tst_review_tray|tst_qml_client"
Only tst_capture_controller failed — pre-existing at the base commit
$ python3 client/tools/word_budget_check.py
at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)
PASS word-budget
```

- `tst_drive_offer` binary: 6 passed, 0 failed. `tst_memories_chrome`: 12
  passed, 0 failed. `tst_qml_client` (the QML screen cluster, MemoriesScreen
  functions included): 100% passed. `tst_memories_view_model`,
  `tst_memories_review`, `tst_memories_person_search`, `tst_voyage_stats`,
  `tst_banner_policy`, `tst_review_tray`, and the capture cluster
  (`tst_capture_index`, `tst_capture_index_import`, `tst_capture_session`,
  `tst_capture_storage`, `tst_capture_video`, `tst_capture_voice`,
  `tst_capture_photo`, and the rest) all pass.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph`
  fails — pre-existing at the base commit, the same failure the green report
  recorded: the files it reads (`client/capture/QtLocationSource.cpp`,
  `app/main.cpp`, `client/capture/CaptureController.cpp`) are byte-identical
  to `6bec8a4b` (`git diff 6bec8a4b` on them is empty), and nothing in this
  diff touches them. Out of scope for this step and left exactly as found.

## Commit and push

- Commit: `b64d8bec13e3230e33567801c4d05fea10fe229b` — "Offer the Drive backup
  choice on the Memories screen.", parent `6bec8a4b`, exactly nine files,
  +605: `client/capture/DriveBackupController.h` (+18), `client/memories/
  MemoriesViewModel.{h,cpp}` (+132), `client/qml/MemoriesScreen.qml` (+91),
  `client/tools/word_budget_check.py` (+8), `client/tests/CMakeLists.txt`
  (+3), `client/tests/tst_drive_offer.cpp` (new, +227),
  `client/tests/tst_memories_chrome.cpp` (+17), `client/tests/qml/
  tst_memories_screen.qml` (+71). No red test changed.
- Push: `6bec8a4b..b64d8bec HEAD -> fix/video-imagereader-0629` (fast-forward).
  Only that branch was pushed; `origin/master` remains `3a1f6e30`. No merge was
  performed and nothing was published.

FLEET_DONE

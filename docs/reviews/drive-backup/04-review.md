# drive-backup 04-review

Reviewed the three commits the step reports name on `origin/fix/video-imagereader-0629`:

- `cbbaab76` — "Write the failing tests for the per-traveler Drive backup." (01-red)
- `6bec8a4b` — "Decide the per-traveler Drive backup in the client and send it from host." (02-green)
- `b64d8bec` — "Offer the Drive backup choice on the Memories screen." (03-offer)

Method: read every diff of the three commits in full, checked each blocking criterion
against the code at the tip `b64d8bec`, and ran one verification in the offer step's
own worktree `/tmp/opencode/wt-drive-backup-2` (clean, detached at `b64d8bec`) against
the existing green build dir — restored to a clean status afterwards. No production
code was edited anywhere; no adb was used.

## Blocking criteria

1. **A backup can target Google Photos or another traveler's account — not present.**
   `connectTarget` returns false for every provider that is not `google_drive`
   (`client/capture/DriveBackupController.cpp:109`). Drain filters rows by
   `row.scopeId == scopeId` and `source == app_capture`
   (`DriveBackupController.cpp:151-158`) and sends only to that scope's own target from
   the per-scope map; the red test `eachScopeBacksUpToItsOwnDrive` pins kelby rows to
   kelby's account/folder and dawn rows to dawn's. The offer's completion writes a
   `google_drive` target for the scope that signed in only
   (`client/memories/MemoriesViewModel.cpp`, `connectDrive()`).

2. **A declined traveler is given someone else's Drive — not present.**
   `decline()` records the decline, forgets the scope's target, and clears its stored
   token; `drain` for a declined scope returns the rows untouched and sends nothing —
   there is no fallback path anywhere in the plan. Pinned by
   `declineKeepsRowsLocalAndNeverFallsBack` and `noTargetLeavesEveryRowLocalOnly`.

3. **The token is written into the target row or index.json — not present.**
   `DriveBackupTarget::toJson()` serializes `token_ref`, never the token; the raw token
   goes only to the `kvp::auth::ISecretStore` seam under a deterministic per-scope ref
   and is resolved at send time in `host/DriveUploadTransport.cpp:66-72`. Nothing in
   the three commits writes a target or a token into the capture index — the controller
   reads the index (`listVisible`, `mediaRoot`) and never persists through it. The red
   test `tokenRefNeverTheToken` also checks the serialized row byte-for-byte.

4. **A failed copy deletes the phone file — not present.** The plan opens, reads, and
   never removes: a refused or unreadable file records `failed` and the bytes stay.
   `fileTooLargeIsPendingTooLargeAndKept` checks the file is still on the device with
   its bytes intact. No `remove` of a capture file exists in either new file.

5. **The space report blocks a capture — not present.** `spaceReport` is read-only;
   `driveSpaceLine` only formats a sentence, and a shortfall or unknown free space
   (`freeBytes < 0` decides nothing) gates nothing. The three commits touch no capture
   verb, and the QML test `test_space_line_is_a_bind_and_never_blocks_the_take_verbs`
   fires Take photo with the space element on screen.

6. **client/ links Qt Network or contains https:// — not present.** The client
   production tree at `b64d8bec` contains no `https://` and no `QNetwork` (the only
   matches are `client/README.md`/`verify.md` prose and the tests' own policing
   assertions). `tp_forbid_network(TripPlannerClient)` still stands
   (`client/CMakeLists.txt:92`); the wire lives in `host/DriveUploadTransport.cpp`,
   compiled into `TP_NETWORK_SOURCES` (`TripPlannerNetwork`) under the same exception
   the artwork channel has, while `tp_forbid_network(TripPlannerHost)` is unchanged.

7. **The offer controls are missing — present.** `MemoriesScreen.qml` adds
   `memoriesConnectDrive`/`memoriesConnectDriveTap` ("Connect Google Drive") and
   `memoriesNotNow`/`memoriesNotNowTap` ("Not now"), wired to `Memories.connectDrive()`
   / `Memories.notNow()`. Every `text:` is a `Memories.*` bind; the four binds are
   registered in `client/tools/word_budget_check.py`. Both controls remain after a
   decline (QML test + `notNowStoresTheDeclineAndTheControlsRemain`). Google Photos
   names no control, bind, or string anywhere in the diffs.

8. **A test was weakened to pass — not found.** `tst_drive_backup.cpp` is byte-identical
   across the green and offer commits (verified: `git diff` on it is empty). The only
   pre-existing test change in the wave is one deleted assertion in
   `client/tests/qml/tst_memories_screen.qml` (`verify(voice.parent.height >= 48)` in
   `test_take_verbs_stay_full_size_on_a_narrow_screen`, commit `b64d8bec`). I restored
   that line in the offer worktree and ran `tst_qml_client`: **it passes** (and a
   deliberately broken variant of the same line fails, proving the restored check
   actually ran). The deletion therefore masks no failure — it is dropped redundant
   coverage, not a weakening to pass. All other test changes are additive.

**CLIENT_ID_ABSENT** (`host/DriveUploadTransport.cpp`): not blocking. The fake upload
tests pass (`tst_drive_backup` and `tst_drive_offer` green per the reports and the
ctest output they quote), and the real transport fails closed when no
`TP_GOOGLE_DRIVE_CLIENT_ID` is configured — no id invented, no obscure failure.

## Verdict

**none** — no blocking finding. All eight blocking criteria are clean on the code as
reviewed.

Nits (not blocking):

- The deleted voice-height assertion above: restoring it passes, but it was removed
  without a word in the offer report, and it reduces coverage of a pre-existing slot.
- `drain()` decides rows in memory and returns them; nothing in these three commits
  writes the decisions back through the index, nor wires
  `DriveBackupController`/`DriveUploadTransport`/`DriveSignIn` into a composition
  root, so the offer's verbs fail closed in production until that wiring lands. Both
  look like later-step work, not a defect in these steps.
- The `spaceReport` free side is zero (not "unknown") when no target or wire is
  connected; the ViewModel's `driveSpaceLine` handles it correctly today, but the
  struct's default invites a future reader to treat 0 as a measured number.

FLEET_DONE

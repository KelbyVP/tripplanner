# wave-awt-media-capture-seam — wave report (PR 5)

Status: implement complete on the stacked branches; **device pass pending (Kelby, §6.2 step 3)**. This report is the §6.1 asymmetry-record owner (drafts PR 5). It records the §4.6 and §4.7 asymmetries as deliberate and holds the device-pass checklist; it closes nothing else (§8 guard rail).

## 1. What landed

| PR | Branch | Head | Content |
|---|---|---|---|
| 1 | `feat/awt-capture-seam-1-phases` | `60d4340b` | `CaptureSources.h` three-phase table (arm / capture-record / harvest), three-outcome parking contract, new-verb entry rule, commit-never-on-source; `CaptureSession.h/.cpp` spine-ownership comments. Docs only, zero behavior change. |
| 2 | `feat/awt-capture-seam-2-kind-table` | `e2520488` | New `client/capture/CaptureKindTable.h` (ext/mime/backstop/refusal/stalled/success/isCameraKind). Migrations L2 (all-kind `retryStill()` ask, one-shot kept), L3 (clip-limit toast by filled fields), L5 (backstop from table, numbers unchanged), L6 (refusal wording via table, byte-identical), L7 (`videoPath` + duration/poster by filled `MediaTake`), L8 (success chain via table), L9 (`isCameraKind`), L1 folded into the table. L4 + L10 remain with `// seam-inventory L4` / `// seam-inventory L10` markers. Same-commit pin moves in `tst_capture_session.cpp` (:182 ternary → kind-table expression; :184–185 message now all-kind) and `tst_capture_video.cpp` (:576). New `verify-ui.ps1` step 1k `capture-kind-table`: fails on any raw spine `kind ==` outside the blessed `seam-inventory` markers (L4 / L10 / L1-folded). |
| 3 | `feat/awt-capture-seam-3-failure-pins` | `8b5381c5` | §2.6 failure-truth-table pins (rows 1–7 mapped below, named tests per drafts), P1 refusal-marker emission (`capture take refused kind=%s` on the photo outcome-3 leg and the voice/video stop-refusal legs, tip `kDenied` + flow kept), P3 EXIF-splice session-side path (take-flag variant — see §3), P2 fake knobs (`setRescueAllKinds`, `setStopRefusal`, `setUnsplicableExif`, `lastTempPath`) + named video/voice stalled-take and stop-refusal tests. |
| 4 | `feat/awt-capture-seam-4-toast-refresh-pins` | `71835722` | `tst_capture_controller` §2.5 outcome walk per kind (refusal / stalled / discarded / saved / could-not-save), explicit **no-toast** asserts on the recording-Close legs, QML toast-literal sweep; `tst_session_attach` voice-commit Memories refresh pin. `CameraView.qml` and `SessionAttach.cpp` zero-diff, as the drafts predicted. |
| 5 | `feat/awt-capture-seam-5-device-report` | this commit | This report. |

PRs 6/7 (video/voice adapters) stay filed-only outlines per the drafts; nothing here pre-lands their scope.

## 2. Rebase re-measure (§0.2 / §6.1 item 1)

Stack basis `feat/awt-memories-post-save-empty` @ `5ab15c3f`. Landed capture sweep re-run green on the untouched tip **before** any seam edit: `tst_capture_session, tst_capture_photo, tst_capture_video, tst_capture_voice, tst_capture_index, tst_capture_index_import, tst_capture_storage, tst_capture_controller, tst_capture_transcript, tst_qt_capture_sources` — 10/10 (Qt 6.11.1/gcc_arm64, offscreen, Release, Linux). Every PR above re-ran the named sweep green on its own stacked tree.

## 3. Decisions taken once (drafts-carry)

- **nit-1 (04-pr-review-r3): splice-detection = take-flag variant.** `MediaTake` gains `bool spliceFailed{false}` (one flag on the one struct, spec-clean per §2.2 K37). The fake fabricates the failing input (`setUnsplicableExif`); the session owns the audible marker `capture exif splice failed; committing raw` and commits the raw JPEG exactly as the success path. No session-side bytes-prefix scan (that would have duplicated source-side JPEG-shape knowledge on the spine); no raw spine `kind ==` (static check stays green).
- **P1 (drafts pin): outcome-3 state stays tip `kDenied`** — "restore prior state" wording deferred this wave, as pinned.
- **Index law respected on §2.6 row 6:** `FileCaptureIndex::commitFile` keeps the caller's source file on every index-level failure (landed pin `commitFileRefusesEmptyMediaAndFillsClockIds`). Row 6's "best-effort delete orphan temp" is therefore pinned on the session-owned pre-`commitFile` legs (0-byte/missing temp → `QFile::remove(tempPath)` + `capture commit failed kind=video` + "Could not save"), which already landed on post-save-empty; the new named test `videoTempRelocateFailureDeletesOrphanTemp` pins sentence + marker + orphan delete there. An index-side delete was tried and rejected: it broke the landed keep-src pin, and the drafts' PR 3 touch list never included the index files.

## 4. §2.6 failure-truth-table → named-test map (auditable, §6.1 item 5)

| §2.6 row | Named test home | Verdict |
|---|---|---|
| 1 Park refusal (outcome 3) | `tst_capture_photo::parkRefusalOutcomeThreeNeverSaves`, `tst_capture_session::parkRefusalOutcomeThreeAtSessionLevel`, `tst_capture_voice::voiceStopRefusalEmitsRefusedMarker`, `tst_capture_video::videoStopRefusalEmitsRefusedMarker` | green |
| 2 `takePending` empty / stalled | landed photo stall pins (`photoHarvestHangAbortsAndToasts`, `stalledStillRescueStallsAgainAborts`) + `tst_capture_video::videoStalledTakeOneRescueThenBackstopAbort` + `tst_capture_voice::voiceStalledTakeOneRescueThenBackstopAbort` + `tst_capture_voice::voiceTakeLostEmitsMarker` + `tst_capture_session::takeLostMarkerEmitsAtSessionLevel` | green |
| 3 Empty video poster | `tst_capture_video::emptyPosterPayloadLaw` (both halves) + landed `emptyPosterSkipped` | green |
| 4 `durationMs == 0` | `tst_capture_video::zeroDurationVideoWithValidFileCommits` (no client-side probe — the client target never links QtMultimedia; clamp path runs, nothing invented) | green |
| 5 EXIF splice failure | `tst_capture_photo::exifSpliceFailureCommitsRawWithMarker` (marker half + raw-commit half, both owned by PR 3) | green |
| 6 `tempPath` relocate failure | `tst_capture_video::videoTempRelocateFailureDeletesOrphanTemp` (session-owned legs; see §3) | green |
| 7 `commitFile` partial | landed `tst_capture_index` rollback suite (`fakeCommitFileFailNextAppendRollsBack`, `commitFileRefusesEmptyMediaAndFillsClockIds`) + session "Could not save" pins (`photoCommitFailureToastsCouldNotSave`, `voiceCommitFailureToastsCouldNotSave`, `emptyPosterPayloadLaw` failure half) | green |

## 5. Mutation-red evidence (§6.2 step 1)

Each pin was deliberately mutated red on production, then reverted (runs on the stacked tree, offscreen):

| Mutation | Pin that went red | Observed |
|---|---|---|
| Commit-failure toast made photo-only | `tst_capture_voice::voiceCommitFailureToastsCouldNotSave` | FAIL (toast mismatch) |
| Rescue branch ignores default-false | `tst_capture_photo::defaultFalseRetryStillAbortsIdentically` | FAIL at 15.0 s (`timer < 12000` — burned a second window) |
| Photo refusal `qWarning` dropped | `tst_capture_photo::parkRefusalOutcomeThreeNeverSaves` | FAIL (`spy.saw("capture take refused kind=photo")`) |
| One-shot broken (`m_stillRetried` never set) | `tst_capture_voice::voiceStalledTakeOneRescueThenBackstopAbort` | FAIL (rescues 2 ≠ 1, 30 s run) |
| EXIF-splice `qWarning` dropped | `tst_capture_photo::exifSpliceFailureCommitsRawWithMarker` | FAIL (`spy.saw("capture exif splice failed; committing raw")`) |

All pins green again after each revert. Per the drafts these pins are not required to fail against unmodified feat (the behaviors already exist except the new markers, which are new owned work).

## 6. Static gates measured here

- `verify-ui.ps1` itself runs on Dad (Windows PowerShell 5.1 + MSVC + coverage) per drafts §0; no PowerShell on this Linux box, so step 1k's logic was validated with a byte-faithful Python mirror (`kind|Kind == k{Voice,Photo,Video}` regex, `//`-comment strip, blessed `seam-inventory` markers): clean spine → PASS; seeded fake legs (`if (kind == kPhoto) { … }` inserted at two spine sites) → FAIL listing both lines; reverted → PASS. Dad runs the real gate on every PR.
- `all_qmllint` target: exit 0 on the stacked tip; output byte-identical to the untouched post-save-empty base build (no new findings).
- QML toast-literal sweep: new controller test walks `client/qml`, `app/qml`, `features` for §2.5 sentences — green.

## 7. §4.6 / §4.7 asymmetries — recorded as deliberate (this report is the owner)

- **§4.6 Dismiss during saving (photo-only discard):** photo while `saving` → tick stopped, take aborted, "Capture discarded", back to idle. Video/voice while `saving` → Close refuses (no state change, no sentence). Deliberate per spec §4.6; any change is Kelby's §7 decision 1.
- **§4.7 Close during recording:** video mid-clip → `abort()`, discard, idle, **no sentence** (deliberate silence today); voice mid-recording → silent refuse (Close without camera returns, recording continues). Deliberate per spec §4.7; §7 decisions 2–3 hold any change. `tst_capture_controller::recordingCloseLegsStaySilent` pins the silence so a future sentence lands as a visible diff.

## 8. Device pass (§6.2 step 3) — PENDING KELBY

No device is attached to this Linux desk; the checklist below is prepared and awaits the device run. Each step names the logcat marker that must (or must not) appear.

| Step | Expectation | Logcat verdict |
|---|---|---|
| Photo shutter (preview open) | row lands, "Photo saved" (first: "Saved to you only."), back to preview | `capture committed kind=photo` |
| Video start/stop | row + poster, "Video saved"; 180 s cap → "Clip limit 3 min" | `capture committed kind=video` |
| Hold-to-talk voice | row lands, "Voice saved" / first-use sentence, transcript requested | `capture committed kind=voice` |
| Close during saving (photo) | "Capture discarded", no row | none (abort path) |
| Close during saving (video/voice) | Close refuses, saving continues to its outcome | `capture committed …` or `capture commit failed …` |
| Close during recording (video) | silent abort + discard, no sentence | none |
| Close during recording (voice) | silent refuse, recording continues | none |
| Stalled still (airplane-mode camera abuse if reproducible) | "Camera stalled" after one bounded re-request | `capture take lost kind=photo timedOut=1` |
| Storage-low commit failure | "Could not save", no row | `capture commit failed kind=…` |

Verdicts get appended to §8 by the device pass; until then §6.1's device-pass checkbox stays open and this wave does not claim it.

## 9. Known base failures

None observed in the capture scope on this desk (full named sweep green at tip and on every stacked PR). The repo-wide offscreen ctest baseline on this box was not re-measured in full for this wave; Dad's verify-ui remains the full-gate owner.

## 10. Hard locks respected

`01-spec.md` untouched (hash `3d6a7a88…` verified before and after); PR #102 untouched (still draft, held, not merged/published); no Door jobs filed from this run; no `assigned_model` / `prefer=*`; no full video/voice adapters (seam stubs/hooks only, PRs 6/7 remain outlines); no second capture stack.

FL_AWT_MEDIA_SEAM_WAVE_REPORT_DRAFT

## 11. PR 6 video adapter — evidence (appended by `feat/awt-capture-seam-6-video-adapter`, this commit)

Branch `feat/awt-capture-seam-6-video-adapter`, one commit stacked on PR 5 tip `644a298d` (§1's "PRs 6/7 stay outlines" note was written at PR 5; this section is the first follow-on landing, per the brief's step 3 order — video, then voice).

**Scope landed (drafts §4 PR 6 + 06 nit 3):**

- **Nit-3 carry — session-side orphan-temp delete after `commitFile` failure.** §2.6 row 6's letter ("best-effort delete orphan temp") now also holds on the commitFile-failure leg: `CaptureSession::commitTake` deletes its own `srcPath` temp best-effort after a `commitFile` failure returns. Field-driven (`srcPath` is non-empty only on the video commit path) — no `kind ==` on the spine, static check 1k PASS (Python mirror re-run on the edited file: clean PASS). Index law untouched: `FileCaptureIndex::commitFile` still rolls back and restores the caller's source and never deletes it (re-measured at `CaptureIndex.cpp` `commitFile` rollback branch); the delete is session-side, after the failure, exactly as 06 nit 3 scoped it.
- **Test first + mutation-red:** `tst_capture_video::videoCommitFileFailLeavesHashedTemp` became `videoCommitFileFailDeletesOrphanTemp` and now asserts commit-failure sentence ("Could not save"), `capture commit failed kind=video` marker, and the temp gone after the failure. Pre-implementation run on the unmodified stacked tip: **1 failed / 32 passed** (the new pin red — the gap was real). Implementation → 33/33 green. Mutation (session-side delete dropped) → pin red again → revert → green. Index-level law pins (`tst_capture_index` rollback suite) untouched and green.
- **No other video gaps qualified:** every video kind-table row landed in PR 2 (ext/mime/backstop 300/refusal/success/isCameraKind/stalled-empty); `QtMediaSource.{h,cpp}` untouched — re-traced the video impl end to end (recorder park until StoppedState, `tempPath`/poster/duration/clipCapped fill, in-flight-still poster, preview restore) and found no hole that a spec row already names; no new `MediaSource` verbs (entry rule: nothing needs one); no device-exposed rows yet (§8 device pass still pending Kelby).

**§7 decision 2 (video Close-mid-recording sentence): NOT landed.** Kelby has not ruled in writing in these review docs — spec §7 lists it open, PR 5's §7 above records the silence as deliberate, and PR 4 pins the no-toast legs. Behavior stays exactly as landed (abort + discard, no sentence); PR 4's `recordingCloseLegsStaySilent` still guards it.

**PR body notes (for the Windows-desk draft PR):** nit 1 disclosure per 06 — PR 2 reworded the harvest-stall log line (`"photo harvest stalled; re-requested the still"` → `"harvest stalled; re-requested the take kind=%s"`, justified by the L2 all-kind ask); PR 6 touched no harvest logs, disclosed here anyway for the PR 2 body.

**Gates re-measured on this stacked tree (offscreen, Release, Qt 6.11.1/gcc_arm64):** §0.2 sweep 12/12 green on untouched `644a298d` **before** the edit; named sweep 12/12 green after; `all_qmllint` exit 0; static check 1k PASS. §6.1's device-pass checkbox remains open — no Kelby device pass claimed.

FL_AWT_MEDIA_SEAM_VIDEO_ADAPTER_DONE

## 12. PR 7 voice adapter — evidence (appended by `feat/awt-capture-seam-7-voice-adapter`, this commit)

Branch `feat/awt-capture-seam-7-voice-adapter`, one commit stacked on PR 6 tip `b49dbff3` — the second follow-on landing per the brief's step 3 order (video, then voice).

**Scope landed (drafts §4 PR 7): transcript/error-path pins — tests only.**

- **Voice rides the seam end to end — traced, no spec-named hole, `CaptureSession.cpp` untouched.** Re-traced the voice path on the stacked tip: `QtMediaSource::startVoice` (fresh impl per take, recorder/temp setup, record() success gate), parked stop (recorder not yet StoppedState → `pendingStop()`, session kSaving tick), sync stop (finishRecorder), `Impl::harvest` (voice reads bytes + removes the temp, never sets `tempPath` → the commit rides the field-driven bytes path; `clipCapped` ≥180 s for audio), recorder-error legs (parked error → harvest → empty take → row-2 wording; mid-recording error before release → plain refusal → outcome-3 marker + "Need the mic", never silent), backstop 300 via the kind table with the L2 one-shot all-kind ask, and the post-commit legs (`commitTake` bytes path → "Voice saved" → `refreshRecent` → **L4** `requestTranscript`). Every voice kind-table row (`.m4a` / `audio/mp4` / 300 / "Need the mic" / "Voice saved" / stalled-empty / not-camera-kind) landed in PR 2 — nothing device-exposed to complete yet (§8 pass still pending). Per drafts: the `requestTranscript` leg stays untouched unless a pin proves a hole — **no pin proved one** (both new pins green against unmodified production).
- **New pin 1 — `tst_capture_voice::voiceCommitFailureNeverStartsTranscript`:** on the voice commit-failure leg (`failNextAppend`), the take must not vanish into a listener pointed at a row that was never written: no row, "Could not save", `capture commit failed kind=voice` marker, back to idle, and the recognizer never starts (`startCount == 0`, `acquireCount == 0`, not listening). L4 stays strictly post-commit. (The voice Harness gains a default-off `FakeSpeechController`, mirroring the transcript harness; no existing assertion changes.)
- **New pin 2 — `tst_capture_transcript::errorLegReleasesAcquireAndNextTakeStillTranscribes`:** a transcript error leg (denied recognizer) must release the capture owner and clear the pending id — audio kept, transcript empty, `releaseCount ≥ 1`, owner freed — and the NEXT voice take must still transcribe (`startCount` advances, `startedAtId` = the new row, transcript lands). A stuck release would silently drop every later voice transcript; the pin makes that a visible red, not a silent omit.
- **Mutation-red evidence (§6.2 protocol, both this session):** (1) L4 request hoisted above the commit gate → `voiceCommitFailureNeverStartsTranscript` **FAIL** (`startCount` 1 ≠ 0) → reverted → green; (2) `onSpeechError` release dropped → `errorLegReleasesAcquireAndNextTakeStillTranscribes` **FAIL** (`releaseCount ≥ 1` returned false) → reverted → green. `CaptureSession.cpp` byte-identical to the PR 6 tip after both reverts (verified by `git diff` — only the two test files differ).

**§7 decision 3 (voice Close-mid-recording sentence): NOT landed.** Kelby has not ruled in writing in these review docs — spec §7 lists it open, §7 above records the silent refuse as deliberate, and PR 4's `recordingCloseLegsStaySilent` pins the no-toast legs. Behavior stays exactly as landed; nothing invented.

**Gates re-measured on this stacked tree (offscreen, Release, Qt 6.11.1/gcc_arm64):** §0.2 sweep 12/12 green on untouched `b49dbff3` **before** the edits; named sweep 12/12 green on the final tree; `all_qmllint` exit 0; static check 1k PASS (Python mirror — blessed set unchanged: L4 / L10 / L1-folded). §6.1's device-pass checkbox remains open — no Kelby device pass claimed.

**PR body notes (for the Windows-desk draft PR):** nit 1 disclosure per 06 stands for the PR 2 body (harvest-stall log reword); PR 7 touched no log lines and no production code. 06 nit 4 (controller-level close-during-saving pins) stays out — `tst_capture_controller.cpp` is outside the drafts' PR 7 touch surface; left for the desk PR bodies. 06 nit 3 was already carried field-driven by PR 6 (voice sets no `srcPath`; voice commit-failure legs leave no orphan temp to delete).

FL_AWT_MEDIA_SEAM_VOICE_ADAPTER_DONE

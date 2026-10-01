# wave-awt-media-capture-seam — 08 voice adapter (PR 7)

Executed per the `08-voice-adapter` prompt (brief step 3, voice after video 07 CLEAR). **Succeeded.** PR 7 landed as one commit stacked on the PR 6 tip; the named suites are green on the stacked tree; §7 decision 3 was **not** ruled in writing and was left alone.

## Gates

| Gate | Result |
|---|---|
| Clearing gate | `07-video-adapter.md` marker `FL_AWT_MEDIA_SEAM_VIDEO_ADAPTER_DONE` present (1 occurrence); 06 cleared earlier (0 majors, 6 nits, `FL_AWT_MEDIA_SEAM_CODE_REVIEW_DONE`) ✓ |
| Hash gate: `03-pr-drafts.md` | `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035` — exact match, re-verified after implement ✓ |
| Hash gate: `01-spec.md` | `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504` — exact match, never edited ✓ |
| Stack | PR 7 head `03a9b50d` = one commit on parent `b49dbff3` (PR 6 tip); merge-base verified; not rebased onto master; #102 still draft/HOLD at `5ab15c3f` ✓ |

## Branch

| PR | Branch | Head | Parent |
|---|---|---|---|
| 7 | `feat/awt-capture-seam-7-voice-adapter` | `03a9b50d` | `b49dbff3` (PR 6) → `644a298d` (PR 5) → … → `5ab15c3f` (post-save-empty). Not rebased onto master; #102 still draft/HOLD. |

Commit: `awt capture seam: voice adapter completion`. Diff: `client/tests/tst_capture_voice.cpp` (+39), `client/tests/tst_capture_transcript.cpp` (+37), `docs/reviews/wave-awt-media-capture-seam/wave-report.md` (§12 appended) — 95 insertions, zero deletions. **`CaptureSession.cpp` untouched** — byte-identical to the PR 6 tip (verified by `git diff` after both mutation reverts); `CaptureKindTable.h` untouched (every voice row landed in PR 2); `QtMediaSource.{h,cpp}` untouched (voice impl re-traced end to end — no hole that a spec row names, so the drafts' "only if pinned" condition never fired); no new `MediaSource` verbs (entry rule: nothing needed one).

## What landed (drafts §4 PR 7)

**Voice rides the seam end to end — traced, no spec-named hole, production untouched.** Re-traced the voice path on the stacked tip: `QtMediaSource::startVoice` (fresh impl per take, recorder availability + record() success gate, temp file, level probe), parked stop (recorder not yet StoppedState → `pendingStop()==true`, session parks in `saving` on the one tick loop), sync stop (finishRecorder), `Impl::harvest` (voice reads bytes, removes the temp, never sets `tempPath` → commit rides the field-driven bytes path; `clipCapped` ≥180 s audio), recorder-error legs (parked error → harvest → empty take → row-2 wording; mid-recording error before release → plain refusal → parking outcome 3 → `capture take refused kind=voice` + "Need the mic", never silent), backstop 300 via the kind table with the L2 one-shot all-kind ask, and the post-commit legs (`commitTake` bytes path → "Voice saved" → `refreshRecent` → **L4** `requestTranscript`). Voice kind-table rows (`.m4a` / `audio/mp4` / 300 / "Need the mic" / "Voice saved" / stalled-empty / not-camera-kind) all landed in PR 2; no device-exposed rows exist yet (§8 device pass still pending Kelby). Per drafts: the `requestTranscript` leg stays untouched **unless a pin proves a hole** — no pin proved one (both new pins green against unmodified production).

**New pin 1 — `tst_capture_voice::voiceCommitFailureNeverStartsTranscript` (error-path):** on the voice commit-failure leg (`failNextAppend`), the take must not vanish into a listener pointed at a row that was never written — no row, "Could not save", `capture commit failed kind=voice` marker, back to idle, and the recognizer never starts (`startCount == 0`, `acquireCount == 0`, not listening). L4 stays strictly **post-commit**. (The voice Harness gains a default-off `FakeSpeechController` mirroring the transcript harness; no existing assertion changes.)

**New pin 2 — `tst_capture_transcript::errorLegReleasesAcquireAndNextTakeStillTranscribes` (error-path):** a transcript error leg (denied recognizer) must release the capture owner and clear the pending id — audio kept, transcript empty, `releaseCount ≥ 1`, owner freed — and the **next** voice take must still transcribe (`startCount` advances, `startedAtId` = the new row, transcript lands). A stuck release would silently drop every later voice transcript; the pin makes that a visible red, not a silent omit.

## §7 decision 3 — NOT landed

**Voice Close-mid-recording sentence: behavior unchanged.** Kelby has not ruled in writing in these review docs — spec §7 lists it open, 05/wave-report §7/06/07 record the silent refuse as deliberate pointing at §7, and PR 4's `recordingCloseLegsStaySilent` pins the no-toast legs. Per the prompt: left as-is; nothing invented overnight.

## Tests (first) + mutation-red evidence

- Tests written first, run against **unmodified production**: `tst_capture_voice` **21/21** (was 20) and `tst_capture_transcript` **16/16** (was 15) — both new pins green, confirming the behaviors already hold (no production change required, so no new-behavior mutation obligation; §6.2 protocol still demonstrated below).
- **Mutation 1 (§6.2):** L4 `requestTranscript` hoisted above the commit gate in `commitTake` → `voiceCommitFailureNeverStartsTranscript` **FAIL** (`startCount` 1 ≠ 0) → reverted → green.
- **Mutation 2 (§6.2):** `release` dropped from `onSpeechError` → `errorLegReleasesAcquireAndNextTakeStillTranscribes` **FAIL** (`releaseCount ≥ 1` returned false) → reverted → green.
- §0.2 re-measure: named sweep **12/12 green on untouched `b49dbff3` before** the edits; **12/12 green on final `03a9b50d` after** (both runs this session, offscreen, Release, Qt 6.11.1/gcc_arm64).
- Static gates: check 1k `capture-kind-table` **PASS** (Python mirror on the tip `CaptureSession.cpp` — blessed set unchanged: L4 / L10 / L1-folded; production file untouched); `all_qmllint` **exit 0**; QML untouched.

## 06 nits — disposition

- **Nit 3** (orphan temp after `commitFile` failure): already carried field-driven by PR 6; voice sets no `srcPath`, so voice commit-failure legs leave no orphan temp — nothing voice-side to carry, index law untouched.
- **Nit 4** (controller-level close-during-saving pins for video/voice): `tst_capture_controller.cpp` is outside the drafts' PR 7 touch surface — left for the desk PR bodies.
- **Nits 1/2/5/6**: PR-body disclosures / follow-ups per 06 and 07; PR 7 touched no log lines.

## PR body notes (for the Windows-desk draft PR; `gh` absent on this box — verified)

- Nit 1 disclosure per 06 stands for the PR 2 body (harvest-stall log reword); PR 7 touched no logs, no production code.
- Mutation runs (2) and both sweep runs are this-session evidence; `verify-ui.ps1` full gate stays with Dad; device pass stays with Kelby. **No Kelby device pass claimed here.**

## What was intentionally deferred (not invented)

- **§7 decisions 1–4** — Kelby has not ruled; behaviors unchanged (voice Close-mid-recording stays silent refuse; `recordingCloseLegsStaySilent` still guards it).
- **Recorder-error partial-audio observation (for the device pass, not a spec row):** a real-device recorder error mid-take after bytes exist would commit the partial m4a with an empty transcript (fail-open, "failures keep audio"). §2.6 names no row for this shape; inventing a discard gate would be new product behavior without a ruling. Flagged for Kelby's device pass / §7 if it ever surfaces.
- **Nit 4 controller pins** — desk PR bodies (outside drafts' touch surface).
- **Nit 2 (1k hardening) / Nit 5 (injectable ticks)** — follow-ups, not PR 7.
- **GitHub draft PR for PR 7** — `gh` absent on this box; PR ops happen from the Windows desk, same flow as PRs 1–6 and #102.

## Hard locks — respected

`01-spec.md` untouched (hash re-verified post-implement); `03-pr-drafts.md` untouched; PR #102 untouched (still draft, held; `feat/awt-memories-post-save-empty` tip still `5ab15c3f`); no merges/publishes; no Door jobs filed from this run; no `assigned_model` / `prefer=*`; no GitHub PR operations from this box; static check 1k green (no new raw spine `kind ==`; the two blessed legs L4/L10 remain the only raw compares); no per-kind class split; no import/permission surface edits; main checkout left on `docs/awt-memories-capture-v2-amend-r1` untouched (work done in a dedicated worktree).

FL_AWT_MEDIA_SEAM_VOICE_ADAPTER_DONE

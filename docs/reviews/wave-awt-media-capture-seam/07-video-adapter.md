# wave-awt-media-capture-seam — 07 video adapter (PR 6)

Executed per `07-video-adapter` prompt (brief step 3, video before voice). **Succeeded.** PR 6 landed as one commit stacked on the PR 5 tip; the named suites are green on the stacked tree; §7 decision 2 was **not** ruled and was left alone.

## Gates

| Gate | Result |
|---|---|
| Clearing gate | `06-code-review.md` marker `FL_AWT_MEDIA_SEAM_CODE_REVIEW_DONE` present; verdict **0 majors, 6 non-blocking nits** ✓ |
| Hash gate: `03-pr-drafts.md` | `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035` — exact match, re-verified after implement ✓ |
| Hash gate: `01-spec.md` | `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504` — exact match, never edited ✓ |
| Stack tips | PR 1–5 heads match 05/06 exactly (`60d4340b` / `e2520488` / `8b5381c5` / `71835722` / `644a298d`); PR 6 parent = `644a298d` ✓ |

## Branch

| PR | Branch | Head | Parent |
|---|---|---|---|
| 6 | `feat/awt-capture-seam-6-video-adapter` | `b49dbff3` | `644a298d` (PR 5) → … → `5ab15c3f` (post-save-empty). Not rebased onto master; #102 still draft/HOLD. |

Commit: `awt capture seam: video adapter completion`. Diff: `client/capture/CaptureSession.cpp`, `client/tests/tst_capture_video.cpp`, `docs/reviews/wave-awt-media-capture-seam/wave-report.md` (§11 appended) — exactly the drafts' PR 6 touch surface. `CaptureKindTable.h` untouched (every video row landed in PR 2); `QtMediaSource.{h,cpp}` untouched (video impl re-traced end to end — recorder park, tempPath/poster/duration/clipCapped fill, in-flight-still poster, preview restore — no hole that a spec row already names, so the "only if an impl gap is proven" condition never fired); no new `MediaSource` verbs (entry rule: nothing needed one).

## What landed (drafts §4 PR 6 + 06 nit 3)

**Nit-3 carry — session-side orphan-temp delete after `commitFile` failure.** §2.6 row 6's letter ("best-effort delete orphan temp") now also holds on the commitFile-failure leg: `CaptureSession::commitTake` deletes its own `srcPath` temp best-effort after a `commitFile` failure returns. Field-driven (`srcPath` is non-empty only on the video commit path) — no `kind ==` on the spine. Index law preserved: `FileCaptureIndex::commitFile` still rolls back and restores the caller's source and never deletes it (re-measured at the `CaptureIndex.cpp` rollback branch); the delete is session-side, after the failure, exactly as 06 nit 3 scoped the candidate. The 0-byte/missing-temp pre-`commitFile` legs and their test (`videoTempRelocateFailureDeletesOrphanTemp`) are unchanged.

**§7 decision 2 (video Close-mid-recording sentence): NOT landed — no Kelby ruling in writing.** Spec §7 lists it open; 05/06/wave-report record the video abort+discard-silent leg as deliberate pointing at §7; PR 4 pins the no-toast legs (`recordingCloseLegsStaySilent`). Behavior stays exactly as landed; nothing invented.

**Video rides the PR-2 field-driven commit end to end:** verified by the existing pins (rows 2/3/4/6 + stop-refusal + stalled-take one-shot + backstop 300 + clip-cap toast + poster/duration/clamp), all green on the stacked tip. No device pass has run, so no device-exposed kind-table rows exist to complete.

## Tests (first) + mutation-red evidence

- Test renamed/extended: `tst_capture_video::videoCommitFileFailLeavesHashedTemp` → **`videoCommitFileFailDeletesOrphanTemp`** — asserts no row, "Could not save", `capture commit failed kind=video` marker, state restore to idle, and the temp gone after the failed relocate.
- Pre-implementation run on the unmodified stacked tip: **1 failed / 32 passed** — the new pin red, proving the gap (old behavior left the restored temp in place).
- Implementation → **33/33 green**.
- Mutation (§6.2 protocol): session-side delete dropped → pin **red** again → reverted → **green**. Index-level rollback pins (`tst_capture_index` suite) untouched and green throughout.
- §0.2 re-measure: named sweep **12/12 green on untouched `644a298d` before** the edit; **12/12 green on final `b49dbff3` after** (both runs measured this session, offscreen, Release, Qt 6.11.1/gcc_arm64).
- Static gates: check 1k `capture-kind-table` **PASS** (Python mirror on the edited `CaptureSession.cpp` — blessed set unchanged: L4 / L10 / L1-folded); `all_qmllint` **exit 0**; QML untouched.

## PR body notes (for the Windows-desk draft PR; `gh` absent on this box)

- Nit 1 disclosure per 06/prompt: PR 2 reworded the harvest-stall log line (`"photo harvest stalled; re-requested the still"` → `"harvest stalled; re-requested the take kind=%s"`, justified by the L2 all-kind ask). PR 6 touched no harvest logs; disclosed here for the PR 2 body.
- Mutation runs (3) and both sweep runs are this-session evidence; `verify-ui.ps1` full gate stays with Dad; device pass stays with Kelby.

## What was intentionally deferred (not invented)

- **PR 7 (voice adapter)** — separate job per the prompt; not started.
- **§7 decisions 1–4** (saving-dismiss asymmetry, video/voice recording-Close sentences, table home) — Kelby has not ruled; behaviors unchanged.
- **Nit 2** (1k pattern hardening) — 06 scoped it to a follow-up, not PR 6.
- **Nit 4** (controller-level close-during-saving pins for video/voice) — `tst_capture_controller.cpp` is outside PR 6's touch surface; left for the desk PR bodies.
- **Nit 5** (injectable ticks for wall-clock pins) — follow-up if Dad sees flakes.
- **Nit 6** — Dad's `verify-ui` + Kelby's device pass remain the outstanding un-draft gates; **no device pass claimed here**.
- **GitHub draft PR for PR 6** — `gh` absent on this box (verified); PR ops happen from the Windows desk, same flow as PRs 1–5 and #102.

## Hard locks — respected

`01-spec.md` untouched (hash re-verified post-implement); `03-pr-drafts.md` untouched; PR #102 untouched (still draft, held; `feat/awt-memories-post-save-empty` tip still `5ab15c3f`); no merges/publishes; no Door jobs filed from this run; no `assigned_model` / `prefer=*`; no GitHub PR operations from this box; static check 1k green (no new raw spine `kind ==`); no per-kind class split; no import/permission surface edits.

FL_AWT_MEDIA_SEAM_VIDEO_ADAPTER_DONE

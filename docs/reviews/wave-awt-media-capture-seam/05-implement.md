# wave-awt-media-capture-seam — 05 implement

Executed per `05-implement.prompt` against the r3-cleared drafts. **Succeeded.** All five PR branches landed stacked on `feat/awt-memories-post-save-empty` @ `5ab15c3f`; the named suites are green on every stacked tree; the mutation-red protocol ran with real red runs; draft PRs could not be opened from this box (`gh` absent — drafts §1 anticipated this: PR ops happen from the Windows desk, same flow as #102).

## Gates

| Gate | Result |
|---|---|
| Clearing gate | `04-pr-review-r3.md` marker `FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE` present; verdict 0 majors, 1 non-blocking nit ✓ |
| Hash gate | `03-pr-drafts.md` sha256 `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035` — exact match ✓; `01-spec.md` sha256 `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504` — exact match ✓. Re-verified unchanged after implement. |
| Rebase re-measure (§0.2) | Landed capture sweep re-run green on untouched tip `5ab15c3f` **before** any seam edit: 10/10 (Qt 6.11.1/gcc_arm64, offscreen, Release, Linux) ✓ |
| nit-1 carry | **Take-flag variant chosen** for splice detection: `bool spliceFailed` on the one `MediaTake` struct (§2.2 K37). No session-side bytes-prefix scan. Noted in wave-report §3 and here per instruction. |

## Branches (stacked, each green alone)

| PR | Branch | Head | Test evidence |
|---|---|---|---|
| 1 | `feat/awt-capture-seam-1-phases` | `60d4340b` | Docs-only (phases / parking trio / entry rule on `CaptureSources.h`; spine comments on `CaptureSession.h/.cpp`). Named sweep 10/10 after edit — zero behavior change. |
| 2 | `feat/awt-capture-seam-2-kind-table` | `e2520488` | New `client/capture/CaptureKindTable.h`; L2/L3/L5/L6/L7/L8/L9 migrations + L1 folded; L4/L10 remain with `// seam-inventory` markers. Same-commit pin moves (`tst_capture_session.cpp` :182→kind-table expression + all-kind :184–185 message; `tst_capture_video.cpp` :576). New `verify-ui.ps1` step 1k `capture-kind-table` (fails on raw spine `kind ==` outside blessed markers); logic validated with a Python mirror: clean spine PASS, seeded fake legs at two sites FAIL with line numbers, revert PASS. Sweep green; toasts byte-identical (existing sentence pins pass). |
| 3 | `feat/awt-capture-seam-3-failure-pins` | `8b5381c5` | P1 refusal markers (`capture take refused kind=%s`: photo outcome-3 leg + voice/video stop-refusal legs; tip `kDenied`/flow kept); P3 EXIF-splice session-side path (`capture exif splice failed; committing raw`, take-flag variant, raw commit, no take drop); P2 knobs (`setRescueAllKinds`, `setStopRefusal`, `setUnsplicableExif`, `lastTempPath`) + named video/voice stalled-take + stop-refusal tests; §2.6 rows 1–7 mapped to named tests (wave-report §4). Mutation-red: 5 mutations → 5 reds → reverts (wave-report §5). |
| 4 | `feat/awt-capture-seam-4-toast-refresh-pins` | `71835722` | `tst_capture_controller` §2.5 outcome walk per kind + explicit **no-toast** pins on recording-Close legs + QML toast-literal sweep; `tst_session_attach` voice-commit Memories refresh pin. `CameraView.qml` / `SessionAttach.cpp` zero-diff as predicted. |
| 5 | `feat/awt-capture-seam-5-device-report` | `644a298d` | `docs/reviews/wave-awt-media-capture-seam/wave-report.md`: §4.6/§4.7 asymmetries recorded as deliberate (pointing at §7), §2.6 row map, mutation evidence, device-pass checklist **pending Kelby** (§6.2 step 3; no device on this desk — checkbox honestly open). Closes nothing else. |

Final stacked-tip sweep: **12/12** named suites green (`tst_capture_{session,photo,video,voice,index,index_import,storage,controller,transcript,clock}`, `tst_qt_capture_sources`, `tst_session_attach`). `all_qmllint` exit 0 with output byte-identical to the untouched base build.

## Notable implementation facts (for 06-code-review)

1. **Splice marker owner honored:** session emits `capture exif splice failed; committing raw` in `commitTake` before the write; fake only fabricates the input; `QtMediaSource` untouched.
2. **§2.6 row 6 layering:** the landed index law (`commitFile` never deletes the caller's source — pinned by `commitFileRefusesEmptyMediaAndFillsClockIds`) surfaced mid-run: an index-side orphan delete broke that pin and was reverted. Row 6 is pinned on the session-owned pre-`commitFile` legs (0-byte temp → delete + `capture commit failed kind=video` + "Could not save") via `videoTempRelocateFailureDeletesOrphanTemp`. Documented in wave-report §3.
3. **One pin repair during PR 1:** the new spine comment briefly contained the literal `commitTake`, shifting `commitTakeHasNoDetectOrIndexIdle`'s body extraction; comment reworded (docs-only), sweep green.
4. **First-use sentence handling in new tests:** fresh-root harnesses spend the "Saved to you only." first commit before pinning kind sentences (matches the existing `fakeEncodeCommitWritesPosterAndDuration` pattern).
5. **`CaptureLogSpy`** (`client/tests/fake/CaptureLogSpy.h`) added for marker pins; clears on construction, restores the prior handler on scope exit.

## Hard locks — respected

- `01-spec.md` never edited (hash re-verified post-implement: `3d6a7a88…`).
- PR #102 untouched: still draft, held; local branch tip still `5ab15c3f`.
- No Door jobs filed from this run; no `assigned_model` / `prefer=*`.
- No full video/voice adapters: PRs 6/7 remain drafts-filed outlines; only seam stubs/hooks named in spec/drafts landed.
- No merges/publishes: nothing left this desk except local stacked branches; draft-PR opening (one per branch, per drafts §1) is the Windows desk's step.

## What is intentionally NOT done

- Device pass (§6.2 step 3) — Kelby, with the checklist prepared in wave-report §8.
- `verify-ui.ps1` full gate on Dad (Windows-only: MSVC + coverage); step 1k validated by mirror here and ready for Dad.
- Draft PRs on GitHub (no `gh` on this box).

FL_AWT_MEDIA_SEAM_IMPLEMENT_DONE

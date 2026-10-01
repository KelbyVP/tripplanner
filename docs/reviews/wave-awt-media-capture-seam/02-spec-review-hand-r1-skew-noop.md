# wave-awt-media-capture-seam — 02 spec review, hand-rewrite gate (adversarial)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md` as it stands on disk (`76868cc8`, `docs/awt-memories-capture-v2-amend-r1`).
Expected: the Cody hand rewrite (SHA256 `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431`).
Every hash below was computed with `sha256sum`; every code cite below was re-measured from the feat worktree (`/tmp/opencode/feat-post-save-empty`, tip `5ab15c3f`, verified present) before this verdict was written.

**Verdict: NO-OP / incomplete. The hand rewrite never landed. The spec on disk is byte-identical to the baseline r1 reviewed — it hashes to the forbidden baseline value exactly, carries none of the rewrite markers, and contains no Change log. Consequently all six majors M1–M6 remain OPEN. Filer must STOP — no auto fix job.**

---

## Hard gates

| Gate | Requirement | Measured | Result |
|---|---|---|---|
| 1 | `01-spec.md` exists, non-empty | 26,982 bytes, 227 lines | **PASS** |
| 2 | SHA256 == `d14897cb…bb431` (hand rewrite); != `3933c224…28c95f` (baseline) | `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f` — the **baseline value exactly** | **FAIL (major)** |
| 3 | Contains `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE` + Change log naming M1–M6 | File ends `FL_AWT_MEDIA_SEAM_SPEC_DONE` (line 227, baseline marker); `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE` appears **nowhere in the repo** (whole-tree grep, all worktrees); no "Change log" section exists | **FAIL (major)** |
| 4 | Re-score M1–M6 against the NEW text | There is no new text. The file is the identical bytes r1 reviewed, so every major is still open by construction; the re-scores below were **re-measured against the code and spec text**, not carried over on trust | **FAIL — 6/6 OPEN** |

Ruled out a misplaced rewrite: `git stash list` empty; no branch or commit on this repo touches the spec after r1; no worktree (main, `_work/wt-*`, `/tmp/opencode/*`) holds an `01-spec.md` newer than r1; the feat branch has no commits for the file. The rewrite was either never produced or never saved.

---

## Gate 4 — re-score of M1–M6 (against the text actually on disk)

The on-disk text is unchanged, so each "remaining gap" is the same one r1 stated — but each is re-confirmed below with fresh measurement so the OPEN calls stand on today's evidence, not r1's.

### M1 — kind-leg inventory — **OPEN**
Spec line 92 still says "Common spine — one path, no kind branch allowed" and line 115 still grandfathers exactly one leg ("the voice transcript … as the one allowed kind leg there"). Re-measured, the feat spine still carries at least four raw kind tests, none inventoried in §3.2:
- rescue guard: `if (m_saveKind == kPhoto && !m_stillRetried && m_media && m_media->retryStill())` — `client/capture/CaptureSession.cpp:559–566` (feat), photo-only member `m_stillRetried` + `m_saveTicks = 0` reset, redundant with the source contract (`CaptureSources.h:52` default-false, re-verified verbatim);
- timed-out wording: `if (timedOut && kind == kPhoto) setToast("Camera stalled")` — `:593–594` (feat);
- clip-limit leg: `else if (kind == kVideo && (take.clipCapped || m_clipAutoStopped)) setToast("Clip limit 3 min")` — `:432–433` (feat), contradicting §3.2's own "filled `tempPath` selects the path" law;
- voice transcript leg `:438–439` — the one §3.2 does name.
Remaining gap: unchanged from r1's fix — enumerate every kind leg with an owner or migration row; move the rescue guard into the capability contract or schedule it with PR 2.

### M2 — red-first verify — **OPEN**
Spec line 175 still demands: "Red-first: the two new tests (voice commit-failure, default-false rescue abort) must fail before their seam moves." Re-measured: the "Could not save" commit-failure leg is still all-kind on feat (`:601–607`, the `setToast` at `:607` has no kind test), the default-false rescue-abort is still pre-fix behavior by definition, and PR 3 is still test-only. Red-against-the-base remains impossible for both tests. Remaining gap: r1's fix — restate red-first as mutation-red.

### M3 — parking third leg + post-park failure table — **OPEN**
Spec line 39 still defines only the refused-vs-parked ambiguity ("the session MUST distinguish via `pendingStop()`"). A whole-tree grep of the spec finds no third leg ("false + not parked"), no harvest/commit failure-truth table, and no done-when item for empty `takePending`, empty poster, `durationMs{0}` commit, relocation failure, or EXIF-splice failure. Remaining gap: unchanged from r1's fix.

### M4 — mid-recording Close asymmetry — **OPEN**
Re-measured verbatim on feat (`:664–672`): `if (m_state == kRecording)` — voice Close during recording silently returns (`if (!m_cameraOpen) return;`); video Close mid-clip aborts the recorder and discards the take with no sentence. The spec's §2.5 table (lines 81 ff.) still has no recording-state Close row; §4.6 (line 141) still covers saving-dismiss only; §7.1's open decision (line 193) still covers finalization only; §6.2 step 3 (line 177) still exercises "every saving window," never mid-recording. Remaining gap: r1's fix — recording-Close leg per kind in §2.5, deliberate-or-open decision, device pass extended.

### M5 — PR 5 closes nonexistent done-when items — **OPEN**
§8 PR 5 (line 210) still closes "Done-when device items." §6.1's checklist (lines 163–170) still contains nine code/test-level items and **no** device-pass checkbox, no rebase-verified checkbox, no kind-table artifact check beyond the unfalsifiable "reachable from one kind-table location" (line 164). Remaining gap: r1's fix — add the missing checkboxes.

### M6 — fourth-kind claim vs interface evolution — **OPEN**
Spec line 150 still says: "A fourth media type is a `MediaKind` row + table rows + a source-impl section, never a target." §2.1's phase grouping is still pinned as a header comment (line 163) with no entry rule for new verbs, while §3.2 still establishes default-false `MediaSource` methods as the evolution precedent (`retryStill`, `CaptureSources.h:52`). Remaining gap: r1's fix — honest restatement + phase-tag entry rule.

## Nits

No new nits. r1's seven nits stand unaddressed against this identical text (line cites, dual refresh wire, `retryStill` postcondition, §7.2 doc dual-stack, fake parity, §2.5 state column, absent brief).

## Attack-dimension coverage

Same as r1 — the text attacked is the text present. Picture-only leakage → M1; test gaps → M2; silent failure paths → M3; video/voice half-specs → M4; done-when honesty → M5; fourth-kind/MediaSource verb evolution → M6.

---

## Required outcome

**All of M1–M6 remain OPEN as majors: the filer must STOP. No auto fix job may run.** The Cody hand rewrite must be produced and actually written to `01-spec.md` — carrying `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE`, a Change log naming M1–M6, and hashing to `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` — before this gate can be re-run.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_HAND_DONE

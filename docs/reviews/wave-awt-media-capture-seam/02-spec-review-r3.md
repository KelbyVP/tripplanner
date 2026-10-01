# wave-awt-media-capture-seam — 02 spec review r3 (adversarial re-review after fix-r2)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md`.
Basis: every load-bearing cite re-measured this round from the working tree (HEAD `76868cc8`) and from `feat/awt-memories-post-save-empty` (branch tip `5ab15c3f`, code tip `ae313142`, both verified present locally) via `git show`. Each passage r1/r2 flagged was located in the current spec text before judging. The brief (`00-brief.md`) **is still absent** at r3 time; the prompt's six must-define items remain the only authority.

**Meta-finding, stated first because it governs everything below: the spec is word-for-word unchanged from r2's baseline — which was itself word-for-word unchanged from r1's. The fix-r2 pass left no trace, the second consecutive no-op fix.** Evidence, none of it inferential:

1. **The required fix marker is absent.** The prompt requires the spec to show `FL_AWT_MEDIA_SEAM_SPEC_FIX_R2_DONE`; a tree-wide search of the review directory finds no such marker. The file still ends with the original `FL_AWT_MEDIA_SEAM_SPEC_DONE`.
2. **No fix artifact exists.** The directory contains exactly `01-spec.md`, `02-spec-review-r2.md`, and this review's predecessors — no fix record, no revision marks.
3. **The file predates both reviews.** `01-spec.md`'s last modification (21:25) precedes r1's write time (21:39) and r2's (22:04). No edit has touched the spec since before the first re-review.
4. **Every flagged passage is present verbatim**, re-located this round: §2.1's two-outcome parking sentence (`01-spec.md:39`); §3.1 item 9's "asks the source whether a rescue exists" (`:104`); §3.2's single grandfathered leg, "the one allowed kind leg there" (`:115`); §4.6's photo-only asymmetry framing (`:140–141`); §5's fourth-kind sentence (`:150`); §6.1's nine checkboxes (`:163–171`, recounted); §6.2's "must fail before their seam moves" (`:175`); §7.2's "or both" (`:194`); §8 PR 5's "Done-when device items" (`:210`); §2.5's unmarked mixed-basis commit row (`:83`).

**Verdict: 0 of 6 majors closed, twice in a row. M1–M6 all remain open at full strength, re-confirmed by fresh measurement. The wave cannot proceed to implement on this text.**

---

## Major status (each re-measured this round, not carried forward on faith)

### M1 — Spine kind-leg inventory still incomplete; "one allowed kind leg" still false — **OPEN**

All contested kind legs re-measured on `ae313142`:

1. `commitTake`'s outcome leg: `else if (kind == kVideo && (take.clipCapped || m_clipAutoStopped)) setToast("Clip limit 3 min")` — `CaptureSession.cpp:432–433` (feat), inside spine item 4, still contradicting §3.2's own law for `commitTake` video legs ("a filled `tempPath` selects the path — not a `kind ==` test", `01-spec.md:116`).
2. `onCaptureTick`'s rescue branch: `if (m_saveKind == kPhoto && !m_stillRetried && m_media && m_media->retryStill())` with the `m_stillRetried`/`m_saveTicks = 0` photo-only members — `:559–565` (feat), inside spine item 2. The redundancy claim stands re-measured: `QtMediaSource::retryStill` itself refuses non-photo (`:818–821`, `m_impl->kind != MediaKind::Photo → false`) and the virtual default is `false` (`CaptureSources.h:52` feat) — the session-side `kPhoto` guard is a second, redundant kind encoding of a fact the capability contract already carries.
3. `finishHarvest`'s timed-out wording: `if (timedOut && kind == kPhoto) setToast("Camera stalled")` — `:593–594` (feat), inside spine item 3, with the camera/mic refusal split two lines below (`:596`).
4. The voice transcript leg — still the only one §3.2 names (`01-spec.md:115`).

PR 2 still migrates only `extFor`/`mimeFor`/refusal wording/backstop limit (`01-spec.md:207`). Closure still requires the r1 fix: exhaustive §3.2 inventory with per-leg owner or migration row.

### M2 — Red-first still unachievable for both new tests — **OPEN**

Re-measured: `finishHarvest`'s commit-failure leg (`:599–607` feat) still has **no kind test** — `if (!commitTake(kind, take))` → `kFull` suppression → `"Could not save"`, all-kind by construction; `takePhoto`'s synchronous leg (`:717–721`) is likewise kind-free. A voice commit-failure test written against feat passes on arrival. The default-false rescue path still short-circuits to `abort()` + `finishHarvest({}, true)` (`:559–565`) — pre-fix behavior by definition, passes on arrival. PR 3 is still test-only, so no product change exists for a pin test to be red against. §6.2 step 1 (`01-spec.md:175`) still demands red-against-the-base. Closure still requires the r1 fix: red-against-a-mutation (break the behavior, show red, revert).

### M3 — Parking contract still two-outcome; post-park failure paths still unnamed — **OPEN**

§2.1 (`01-spec.md:39`) is unchanged: a `false` return "is ambiguous between *refused* and *parked*". The third leg — `false` + `pendingStop()==false` (plain refusal) — is still absent from the contract text. Re-measured this round:

- The unsafe default is real: `MediaTake::durationMs{0}` (`CaptureSources.h:26` feat) and the clamp bounds only `>180000` and `<0` (`CaptureSession.cpp:400–403` feat — note: r2 placed the feat clamp at `:415–418`; measured it is `:400–403`, identical to WT) — a 0-duration video sails through `row.durationMs = take.durationMs` (`:399`) to commit.
- The harvest race is real: the tick path `takePending(&take)` → `finishHarvest(take)` (`:567–571` feat) hands an empty take to `finishHarvest`, whose empty leg yields `kDenied` + "Need the mic" for voice (`:588–596`) — *denied* is a permission state miswired to a lost race, exactly as r2 measured.

None of r1's post-park legs (empty `takePending`, empty poster, 0 duration, EXIF splice failure, `tempPath` relocation failure, `commitFile` partial-failure ordering) has a truth-table row or done-when item. Closure still requires the r1 fix verbatim.

### M4 — Mid-recording Close asymmetry still missing from the spec — **OPEN**

Feat `closeCamera` re-measured (`:643–679`): photo-saving dismiss with "Capture discarded" (`:645–660`); `kSaving` refuse for video/voice (`:661–662`); then the recording branch (`:663–672`) verbatim as r1/r2 quoted — voice Close mid-recording silently returns (`:665–666`), video Close mid-recording aborts and discards the clip (`:667–668`), falls through to `setState(kIdle)` with **no `setToast` anywhere in the tail**. §2.5 still has no recording-state Close leg, §4.6 still frames dismiss-during-saving as *the* asymmetry, §7.1 still opens only the finalization question, §6.2 step 3 still exercises only "every saving window." Closure still requires the r1 fix: a §2.5 recording-Close row per kind (with "no sentence" as an explicit chosen row), a §7 decision or deliberate-rationale record, and a device-pass extension.

### M5 — PR 5 still closes done-when items §6.1 does not contain — **OPEN**

§6.1 still has exactly nine checkboxes (recounted, `01-spec.md:163–171`), all code/test-level. Still missing: a device-pass checkbox (PR 5's claim "Done-when device items", `:210`, still points at nothing), a rebase/re-measure checkbox (§6.3's highest-severity risk still has no done-when control), a falsifiable kind-table artifact (checkbox 2 still says "reachable from one kind-table location" — a comment satisfies it), and a non-circular §4.6 record. Closure still requires the r1 fix verbatim.

### M6 — Fourth-kind claim still contradicts the evolution law the spec sets — **OPEN**

§5's sentence is verbatim unchanged (`01-spec.md:150`: "a `MediaKind` row + table rows + a source-impl section, never a target"), and §2.1 still pins the phase grouping as a fixed table with no entry rule for new verbs. The precedent re-measured and standing: `retryStill` arrived as a **new default-false method** (`CaptureSources.h:52` feat), not a row. Closure still requires the r1 fix: restate the claim honestly ("…+ possible new `MediaSource` verbs") and add the §2.1 entry rule (phase tag in the declaration comment + the failing-behavior test §3.2 already demands).

---

## Nits (all still open in the text)

1. **Line-cite precision.** Re-measured: the spec's rescue-branch cite `:559–565` is **exact** (the `if` opens at 559, the branch's closing brace is 565) — r1's ":558–564" nit was itself off by one, and r2's feat-side clamp cite (`:415–418`) is also wrong (measured `:400–403`). The spec's feat-side drift is smaller than the reviewers claimed, but the text still carries no precision caveat and §2.5's commit row (`:83`) still mixes WT (`:438–439, 443–456`) and feat positions without markers.
2. **§3.1 item 9 still calls `retryStill` a query** (`01-spec.md:104`). Re-measured: side-effecting (`m_impl->imageCapture->capture()` re-issued, `QtMediaSource.cpp:826–831` feat), with no pinned postcondition. Open.
3. **§7.2's "or both" doc dual-stack** (`:194`) — unchanged; no canonical home named. Open.
4. **FakeMediaSource parity still untested** — rescue knobs remain on both sources (`CaptureSources.h:113–118` feat); no parity test in §6.1 or PR 3. Open.
5. **§2.5 still has no state column** — the two auto-stop mechanisms (session-side poll setting `m_clipAutoStopped`; source-side `durationChanged`) remain, and the column that would have caught M4 is still absent. Open.
6. **Dual refresh wire** (§4.4) — unchanged; no dedup/idempotence pin. Open.
7. **Brief still absent** — verified at r3 time; §0.1's honest record remains accurate; §9's mapping to the six prompt items remains accurate.

---

## Attack-dimension coverage (same dimensions as r1/r2, re-judged)

| Attack item | Result |
|---|---|
| Missing done-when | **M5 OPEN** (PR 5 closes nonexistent items; rebase + artifact gaps unchanged) |
| Hand-wavy interface | **M6 OPEN**; nits 2, 5 open |
| Picture-only leakage | **M1 OPEN** — all four legs re-measured this round |
| Video/voice half-specs | **M4 OPEN** (mid-recording Close still absent); nit 5 open |
| Silent failure paths | **M3 OPEN** (third parking leg + post-park truth table missing; voice harvest race → `kDenied`/"Need the mic" re-measured); M4's silent video discard open |
| Test gaps | **M2 OPEN** (red-first still impossible; PR 3 still test-only); nit 4 open |
| Scope creep (MediaStore) | **No issue, re-verified.** §5 fences MediaStore/gallery export, network sync, Spark models, import path, permission work, backstop retuning, perf; all five §8 PRs remain inside the fence |
| Unsafe defaults | **Open, inside M3**: `durationMs{0}` passes the clamp (bounds only `>180000`/`<0`, feat `:400–403`); empty-poster rows unspecified. `retryStill` default-false remains correctly law'd |
| Dual stacks vs evolving MediaSource | **M6 OPEN**; nits 3, 6 open |

## What r3 concludes

The citation base again survives adversarial re-measurement — and again that makes the outcome worse, not better: **the text needed only edits, and for the second consecutive round no edit landed.** The required fix marker is missing, no fix artifact exists, the file's mtime predates both prior reviews, and every flagged passage is byte-identical. All six majors are open with their r1 fixes still pending. The wave stops here until a fix pass actually modifies `01-spec.md` — per-major closure evidence (revised §3.2 kind-leg inventory, mutation-based red-first, §2.1 third parking leg + harvest/commit failure truth table, §2.5 recording-Close row + §7 decision, §6.1 device/rebase/artifact checkboxes, §5+§2.1 evolution entry rule) — and only then runs a re-review. Two silent no-op fix rounds in a row: the next fix should state per major what changed, so absence of change is detectable at a glance.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R3_DONE

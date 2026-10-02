# wave-awt-media-capture-seam — 02 spec review r2 (adversarial re-review after fix-r1)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md` (post fix-r1).
Basis: every load-bearing cite re-measured from the working tree (HEAD `76868cc8`) and from `feat/awt-memories-post-save-empty` (code tip `ae313142`, verified; branch tip is now `5ab15c3f` — the 02-open-pr report sits on top of the code, consistent with §0.2). Each passage r1 quoted was located verbatim in the current spec text before judging. The brief (`00-brief.md`) **is still absent** at r2 time.

**Meta-finding, stated first because it governs everything below: the fix pass left no trace.** The review directory contains only `01-spec.md` and `02-spec-review-r1.md` — no fix record, no revision marks — and every passage r1 flagged (the §2.1 parking sentence, §3.1 item 9, §3.2's "one allowed kind leg", §4.6's photo-only framing, §5's fourth-kind sentence, §6.1's nine checkboxes, §6.2's red-first sentence, §7.2's "or both", §8 PR 5's closure claim) is present **word-for-word unchanged**. Re-measurement confirms the code facts beneath all six majors still hold on `ae313142`.

**Verdict: 0 of 6 majors closed. M1–M6 all remain open, in the same strength r1 measured them. The spec is unchanged; the wave cannot proceed to implement on this text.**

---

## Major status (each re-measured, not assumed)

### M1 — Spine kind-leg inventory still incomplete; "one allowed kind leg" still false — **OPEN**

All four kind legs re-measured on `ae313142`:

1. `finishHarvest`'s timed-out wording: `if (timedOut && kind == kPhoto) setToast("Camera stalled")` — `CaptureSession.cpp:594` (feat), inside spine item 3, exactly as r1 measured.
2. `onCaptureTick`'s rescue branch: `if (m_saveKind == kPhoto && !m_stillRetried && m_media && m_media->retryStill())` — `:559–564` (feat; spec still cites `:559–565`), inside spine item 2, with the photo-only `m_stillRetried` member and the `m_saveTicks = 0` reset. **Strengthened by re-measurement:** `QtMediaSource::retryStill` itself refuses non-photo kinds (`QtMediaSource.cpp:818–821`: `kind != MediaKind::Photo → false`) and the virtual defaults `false` (`CaptureSources.h:52`), so the session-side `kPhoto` guard is a *second, redundant* kind encoding of a fact the capability contract already carries — precisely the duplication §3.1 exists to prevent.
3. `commitTake`'s outcome leg: `else if (kind == kVideo && (take.clipCapped || m_clipAutoStopped)) setToast("Clip limit 3 min")` — `:432–433` (feat), inside spine item 4, still contradicting §3.2's own law for `commitTake` video legs ("a filled `tempPath` selects the path — not a `kind ==` test").
4. The voice transcript leg — `:442–443` (feat; the spec's `:438–439` is the working-tree position, see Nit 2) — still the only leg the spec names.

§3.2 still grandfathers exactly one leg; PR 2 still migrates only `extFor`/`mimeFor`/refusal wording/backstop limit. After this wave the spine would still carry three unsanctioned raw kind tests that §6.1's "no kind branch added" checkbox cannot adjudicate. Closure requires r1's fix unchanged: exhaustive §3.2 inventory with per-leg owner or migration row.

### M2 — Red-first still unachievable for both new tests — **OPEN**

Re-measured: `finishHarvest`'s commit-failure leg (`:601–607` feat) still has **no kind test** — a voice commit-failure test written against feat passes on arrival. The default-false rescue path still short-circuits to `abort()` + `finishHarvest({}, true)` (`:559–564`) — pre-fix behavior by definition, passes on arrival. PR 3 is still test-only, so there is no product change for a pin test to be red against. §6.2 step 1 still says "must fail before their seam moves." Closure requires r1's fix: red-against-a-mutation (break the behavior, show red, revert), not red-against-the-base.

### M3 — Parking contract still two-outcome; post-park failure paths still unnamed — **OPEN**

§2.1's sentence is unchanged: a `false` return "is ambiguous between *refused* and *parked*." The third leg — `false` + `pendingStop()==false` (plain refusal) — is still absent from the contract text. (Measured: the **photo sync leg** handles it, `takePhoto` → `setState(kDenied)` + "Need the camera", feat `:712–714` — but the contract doesn't say so, and the **`stop`-finalization paths have no named equivalent**.) None of r1's post-park legs gained a truth table or done-when item: `takePending` false after a resolved park (the `onCaptureTick` else-path, feat `:569–573`, hands an empty take to `finishHarvest`); poster still-grab failure; `durationMs{0}`; EXIF splice failure; `tempPath` relocation failure; `commitFile` partial-failure ordering. **New measured instance under M3:** a voice harvest race (`takePending` → empty) falls into `finishHarvest`'s empty leg and gets `kDenied` + "Need the mic" (feat `:588–602`) — *denied* is a permission state, the take was lost in a race; the sentence and state are miswired, and no spec row names this path. The `durationMs{0}` unsafe default is re-confirmed real: the clamp (WT `:400–403`, feat `:415–418`) bounds only `>180000` and `<0`; 0 sails through to commit.

### M4 — Mid-recording Close asymmetry still missing from the spec — **OPEN**

Re-measured feat `closeCamera` (`:643–679`): photo-saving dismiss with "Capture discarded" (`:645–658`); `kSaving` refuse for video/voice (`:661–662`); then the recording branch (`:663–673`) verbatim as r1 quoted — voice Close mid-recording silently returns (`:665–666`), video Close mid-recording aborts and discards the clip (`:667–671`) and falls through to `setState(kIdle)` with **no `setToast` anywhere in the tail**. §2.5 still has no recording-state Close leg, §4.6 still frames dismiss-during-saving as *the* asymmetry, §7.1 still opens only the finalization question, §6.2 step 3 still exercises only "every saving window." Closure requires r1's fix: a §2.5 recording-Close row per kind (with "no sentence" as an explicit chosen row), a §7 decision or a deliberate-rationale record, and a device-pass extension.

### M5 — PR 5 still closes done-when items §6.1 does not contain — **OPEN**

§6.1 still has exactly nine checkboxes (recounted), all code/test-level. Still missing: a device-pass checkbox (PR 5's claim "Done-when device items" still points at nothing), a rebase/re-measure checkbox (§6.3's highest-severity risk still has no done-when control), a falsifiable kind-table artifact (checkbox 2 still says "reachable from one kind-table location" — a comment satisfies it), and a non-circular §4.6 record ("the seam doc records the asymmetry" is still satisfied by the spec itself, with no owner or artifact). Closure requires r1's fix verbatim.

### M6 — Fourth-kind claim still contradicts the evolution law the spec sets — **OPEN**

§5's sentence is verbatim unchanged ("a `MediaKind` row + table rows + a source-impl section, never a target"), and §2.1 still pins the phase grouping as a fixed comment-documented list with no entry rule for new verbs. The precedent r1 cited is re-measured and stands: `retryStill` arrived as a **new default-false method** (`CaptureSources.h:52` feat), not a row — and nothing mechanically prevents the next capability method landing outside any phase. Closure requires r1's fix: restate the claim honestly ("…+ possible new `MediaSource` verbs") and add the §2.1 entry rule (phase tag in the declaration comment + the failing-behavior test §3.2 already demands; optionally a verify-ui check).

---

## Nits (r1 → r2 status; all seven still open in the text)

1. **Line-cite drift** — still no precision caveat; re-measured: spec's `:559–565` vs actual `:559–564`; spec's `:645` and `:552` and `:594` are **exact** (r1's `:644` nit was itself off by one — the spec was right); WT `QtMediaSource` cites in §2.1 (`startPhoto :542–562`, `startVoice :498–540`, `startVideo :571–598`, `captureStill :753–769`) and §2.5 (`:273–282`, `:133–147/362–370`, `:344–350`, `:677–678`) all re-measured **exact**. The drift is real but confined to feat-side cites.
2. **NEW (nit-grade): §2.5's commit row mixes measuring bases without markers.** `:438–439` (transcript) is the **working-tree** position; on feat the same hook is `:442–443`, and the clamp cite `:397–409` (WT-exact) is `:414–425` on feat. The row carries no `(feat)` markers while neighboring rows do. §0.2's re-measure law absorbs it, but a row that names lines from two trees invites an implementer to "fix" already-moved code — the exact §6.3 top risk.
3. **§3.1 item 9 still calls `retryStill` a query** ("asks the source whether a rescue exists"). Re-measured: it is side-effecting (`imageCapture->capture()` re-issued, `QtMediaSource.cpp:818–831`), with no pinned postcondition. Open.
4. **§7.2's "or both" doc dual-stack** — unchanged; no canonical home named. Open.
5. **FakeMediaSource parity still untested** — rescue knobs re-measured present on both sources (`CaptureSources.h:113–118` feat); no parity test in §6.1 or PR 3. Open.
6. **§2.5 still has no state column** — and the two auto-stop mechanisms re-measured real: session-side poll in `onCaptureTick` (`:529–539` feat, sets `m_clipAutoStopped`, calls `stopVideo()`) plus source-side `durationChanged` (`:273–282` WT); one trigger sentence (`:432–433`). The column that would have caught M4 is still absent. Open.
7. **Brief still absent** — verified at r2 time; §0.1's honest record remains accurate; the six prompt items remain the only authority and §9's mapping to them remains accurate.

---

## Attack-dimension coverage (same dimensions as r1, re-judged)

| Attack item | Result |
|---|---|
| Missing done-when | **M5 OPEN** (PR 5 closes nonexistent items; rebase + artifact gaps unchanged) |
| Hand-wavy interface | **M6 OPEN**; nits 3, 6 open |
| Picture-only leakage | **M1 OPEN** — all four legs re-measured; redundant-guard claim strengthened |
| Video/voice half-specs | **M4 OPEN** (mid-recording Close still absent from spec); nit 6 open |
| Silent failure paths | **M3 OPEN** (third parking leg + post-park truth table still missing; new measured instance: voice harvest race lands in `kDenied`/"Need the mic"); M4's silent video discard open |
| Test gaps | **M2 OPEN** (red-first still impossible; PR 3 still test-only); nit 5 open |
| Scope creep (MediaStore) | **No issue, re-verified.** §5 fences MediaStore/gallery export, network sync, Spark models, import path, permission work, backstop retuning, perf; all five §8 PRs remain inside the fence |
| Unsafe defaults | **Open, inside M3**: `durationMs{0}` passes the clamp (bounds only `>180000`/`<0`, WT `:400–403`); empty-poster rows still unspecified. `retryStill` default-false remains correctly law'd |
| Dual stacks vs evolving MediaSource | **M6 OPEN**; nits 2 (dual refresh wire — unchanged in §4.4), 4 (doc dual-stack) open |

## What r2 concludes

The spec's citation base survives adversarial re-measurement — most working-tree cites are line-exact, and every (feat) cite r1 depended on is real on `ae313142`. That is what makes the outcome worse, not better: **the text needed only edits, and no edits landed.** All six majors are open with their r1 fixes still pending, unchanged in substance. The wave stops here until a fix pass actually modifies `01-spec.md` — per-major closure evidence (revised §3.2 inventory, mutation-based red-first, §2.1 third leg + failure truth table, §2.5 recording-Close row + §7 decision, §6.1 device/rebase/artifact checkboxes, §5+§2.1 evolution rule) — and only then runs a re-review.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R2_DONE

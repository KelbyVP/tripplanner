# wave-awt-media-capture-seam — 06 code review (adversarial review of the landed stack)

Reviewed: the five stacked branches named in `05-implement.md`, measured with `git show`/`git diff` against basis `feat/awt-memories-post-save-empty` @ `5ab15c3f363f4fec3bda6536448357aa93bd7a7f`. Basis docs: `01-spec.md` (read-only), `03-pr-drafts.md` (r3-cleared), `04-pr-review-r3.md`, `05-implement.md`. The working tree is on an unrelated branch (`docs/awt-memories-capture-v2-amend-r1`); every finding below cites branch tips, not the checkout.

## Gates

| Check | Result |
|---|---|
| Clearing gate | 05 succeeded; `FL_AWT_MEDIA_SEAM_IMPLEMENT_DONE` present (1 occurrence) ✓ |
| Hash gate: `03-pr-drafts.md` | `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035` — exact match ✓ |
| Hash gate: `01-spec.md` | `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504` — exact match, spec never edited ✓ |
| Stack heads | All five heads match 05's table exactly: `60d4340b` / `e2520488` / `8b5381c5` / `71835722` / `644a298d` ✓ |

## Stack topology — PASS

Linear, no gaps, no squashed-together commits: PR 1's parent is `5ab15c3f`; merge-base(PR2, PR1) = PR 1 head; merge-base(PR3, PR2) = PR 2 head; merge-base(PR4, PR3) = PR 3 head; merge-base(PR5, PR4) = PR 4 head. Each branch carries exactly one commit on top of the previous. Full-stack diffstat (`5ab15c3f..644a298d`): 13 files — exactly the drafts' declared touch surface. **Nothing** outside it: no QML files, no `CaptureController.cpp`, no `SessionAttach.cpp` (production), no `QtMediaSource.{h,cpp}`, no index files, no CMake edits.

## Ownership claims from 04/05 — verified on the landed code

### P1 — refusal marker (`capture take refused kind=%s`): CLOSED on the tree

- Photo outcome-3 leg: `CaptureSession.cpp` `takePhoto`, emission added immediately before tip `setState(kDenied)` + "Need the camera" (tip-faithful state kept, per the drafts' :59 pin). The permitted-false / no-source legs deliberately carry **no** marker — correct: row 1 is *park* refusal; no park was attempted there.
- Voice/video stop-refusal legs: emission guarded `if (!done && m_media && !m_media->pendingStop())` — precisely parking outcome 3. Adversarial check: `stopVoice`/`stopVideo` are state-guarded (`!= kRecording` returns), and the fake's park path leaves `pendingStop()==true`, so double-stop and parked takes cannot fire the marker spuriously. Real-source trace (`QtMediaSource::stop`): every non-park `false` return has `pendingStop()==false`, so the marker fires exactly on plain refusals.
- Marker string byte-identical at all three sites; four named tests pin it (`parkRefusalOutcomeThreeNeverSaves`, `parkRefusalOutcomeThreeAtSessionLevel`, `voiceStopRefusalEmitsRefusedMarker`, `videoStopRefusalEmitsRefusedMarker`).

### P2 — rescue pins: CLOSED on the tree

- `setRescueAllKinds` knob; fake `retryStill` gate is now `!m_pendingStop || (!m_rescueAllKinds && m_active != MediaKind::Photo)` — default stays photo-gated ✓ (r1/r2 measure at `CaptureSources.h` ~:207).
- Named video + voice stalled-take tests assert the one-shot (`rescues()==1`), backstop abort, and row-2 marker/wording (`capture take lost kind=%s timedOut=%d` — re-measured at tip `finishHarvest`, byte-identical).
- Same-commit pin moves verified inside PR 2's diff: `tst_capture_session.cpp` ternary pin → `CaptureKindTable::backstopTicks(m_saveKind)` + all-kind `retryStill` message + new `seam-inventory` marker assertions; `tst_capture_video.cpp` :576 ternary pin → table expression.

### P3 — EXIF-splice session-side path + take-flag variant: CLOSED on the tree

- **Take-flag variant taken** (04-r3 nit-1 guidance, carried per 05): `bool spliceFailed{false}` on the one `MediaTake` struct (§2.2 K37). No session-side bytes-prefix scan; no source-side JPEG-shape knowledge duplicated on the spine.
- Session-side emission at the top of `commitTake`: single `qWarning("capture exif splice failed; committing raw")`, byte-identical to spec §2.6 row 5, then the raw commit rides the unchanged success path — take never dropped. `QtMediaSource` untouched (virtuals on `MediaSource` are byte-identical to base — verified by diff of all `virtual` lines).
- Fake honesty holds: `setUnsplicableExif` only sets the payload flag in `fillTake`; the fake never emits the marker (§2.1 fence respected — knobs fabricate inputs, never reach into session commit behavior).
- Both halves pinned in `exifSpliceFailureCommitsRawWithMarker`: marker **and** raw-commit (`readRaw == "PHOTO"`, row present, success sentence). Not deferred to PR 6 — PR 6/7 outlines untouched, no splice residue.

## Seam-law sweep (adversarial)

- **No new raw spine `kind ==`:** grepped PR 5 tip `CaptureSession.cpp` — exactly two raw compares remain (`kind == kVoice` L4, `m_saveKind == kPhoto` L10), both blessed inventory legs with trailing `// seam-inventory` markers, matching the post-PR-2 blessed set. All seven migrations (L2/L3/L5/L6/L7/L8/L9) landed + L1 folded. `mode != kPhoto && mode != kVideo` (:125) is a pre-existing QML-mode validation leg, not a save-kind branch — grandfathered by the inventory's "no *new* legs" rule.
- **Behavior-identity of L3/L7 (the dangerous ones):** traced at tip — voice `harvest()` reads bytes + deletes the temp file and never sets `tempPath` (only the Video branch assigns it); photo `harvestStill` sets bytes only. So `videoPath = !take.tempPath.isEmpty()` and the clip-toast guard `!take.tempPath.isEmpty() && (clipCapped || m_clipAutoStopped)` are truth-table-identical to `kind == kVideo && …` for every real and fake take that reaches `commitTake` (the one non-empty-tempPath voice-file take in tests is a **Video-kind** source-level fixture in `takePendingCoversFakeEdges`, never committed as voice). Voice `clipCapped` (real `harvest()` sets it for audio recorders ≥180 s) still cannot trigger the clip toast — the field guard preserves the tip behavior exactly. Identity claim survives.
- **Byte-identical sentences:** kind-table values diffed against tip literals — "Need the camera"/"Need the mic"/"Camera stalled"/"Voice saved"/"Photo saved"/"Video saved"/"Clip limit 3 min" all verbatim; `backstopTicks` default (unknown → 300) matches the old ternary; `refusalSentence` unknown → mic matches old `cameraKind ? : ` fallback; `stalledSentence` non-photo → empty preserves the timed-out voice/video path through the refusal branch.
- **commit-never-on-source:** no `commit` anything on `MediaSource`; commit path unchanged in ownership; `FileCaptureIndex` untouched.
- **No second stack:** one new production file — `CaptureKindTable.h`, the spec-named artifact (§6.1 names `client/capture/CaptureKindTable.h` verbatim). No per-kind classes, no parallel targets, no new `MediaSource` verbs (entry rule: nothing needed one).
- **QML boundary:** zero QML diffs across the stack; `qmlCarriesNoToastLiterals` sweeps `client/qml`, `app/qml`, `features` for all §2.5 sentences (with a documented, sensible omission of the too-generic "Recording").
- **§2.6 marker fidelity:** all five production strings byte-identical to spec — `capture take refused kind=%s`, `capture take lost kind=%s timedOut=%d`, `capture commit failed kind=%s bytes=%lld`, `capture exif splice failed; committing raw`, `capture committed kind=%s …`.

## Per-PR verdicts

- **PR 1 (`60d4340b`):** 42 insertions across 3 files, comments only — docs-only claim true by construction. The phase table includes `requestPermission(kind)`, which exists at tip (spec §2.1's table omits it; the comment documents reality — accepted). Parking-contract text describes the PR 3 marker/`kDenied` outcome as drafts :38 required.
- **PR 2 (`e2520488`):** migrations conform to spec §3.2 end-state; L4/L10 retained with markers; static-check step 1k added to `verify-ui.ps1`; pins moved same-commit; behavior-identical claim holds per the trace above (one log-line reword — nit 1).
- **PR 3 (`8b5381c5`):** production deltas are exactly the two owned emissions + session splice path; §2.6 rows 1–7 all map to named tests that exist in the tree; mutation-red evidence (wave-report §5) is specific (5 mutations, concrete observed failures incl. the 15.0 s second-window burn and rescues 2≠1).
- **PR 4 (`71835722`):** §2.5 outcome walk per kind, no-toast pins on recording-Close, QML literal sweep, voice-refresh pin extending `memoriesRefreshesOnRecentChangedWithoutQml`. `CameraView.qml`/`SessionAttach.cpp` zero-diff as the drafts predicted. Row-4's "probe" honestly documented as a no-op (client target never links QtMultimedia — K34; nothing invented, clamp runs).
- **PR 5 (`644a298d`):** single-file diff (wave-report.md only) — "closes nothing else" true. §4.6/§4.7 asymmetries recorded as deliberate pointing at §7; §2.6 map auditable; device-pass checklist prepared and marked **PENDING KELBY** — the §6.1 device checkbox is honestly open, not claimed. Hard-lock paragraph and marker intact (raw bytes verified — an apparent text garble in one render was a tooling artifact, not file damage).

## Majors (blockers)

**None.** Attacks that failed: voice-tempPath L7 flip (disproved at source level), spurious refusal markers on double-stop/park (state + pendingStop guards hold), splice marker kind-drift (field-driven, all-kind by design, fake fenced), static-check false positives on the spine's own comments (`//`-strip runs before matching), blessed-marker self-labeling on existing legs (both marked legs are the real L4/L10), PR 5 scope creep (single file), PR 6/7 pre-landing (none), spec hash drift (none), stack-order shortcuts (none — every delta lands with the PR that owns it per the r1/r3-mandated shape).

## Nits (non-blocking)

1. **PR 2 reworded an existing log line without a drafts line item.** `"photo harvest stalled; re-requested the still"` → `"harvest stalled; re-requested the take kind=%s"`. Justified (the L2 all-kind ask makes photo-only wording wrong, and spec §3.1 item 8 wants markers parameterized by kind), no test pinned the old string, and the fence's letter ("no *new* log markers") is intact — but it is an observable delta inside a "behavior-identical" PR. Disclose it in the PR 2 body when the draft PR is opened.
2. **Static check 1k is shape-narrow.** The regex catches only `kind|Kind == k{Voice,Photo,Video}`; a future leg written as `kind != kPhoto`, `kind == QLatin1String("photo")`, or `.compare(...)` sails through, and any line can self-label with the speculatively-accepted `seam-inventory L1-folded` token. "Fails closed" is overstated. Live risk today is nil (spine carries exactly L4/L10, both marked); harden the pattern in a follow-up, not by reopening drafts.
3. **§2.6 row 6's mid-`commitFile` leg keeps the orphan temp.** Session-owned pre-`commitFile` legs (0-byte/missing temp) delete + marker + "Could not save" — pinned by `videoTempRelocateFailureDeletesOrphanTemp`. On a `commitFile` failure the temp survives (landed index law: `commitFile` never deletes the caller's source — the index-side delete was tried and correctly reverted per 05). Row 6's letter ("best-effort delete orphan temp") could be fully satisfied later by a *session-side* delete after a `commitFile` failure without touching index law — good PR 6/7 candidate. Sentence + marker + no-silent-vanish are already pinned, so non-blocking.
4. **Close-during-**saving** refusal cells (video/voice) have no controller-level pin.** The §2.5 Close-during-saving row is pinned for photo discard only; video/voice refuse-close rides pre-existing behavior + wave report + device pass. A cheap state/toast-unchanged assert next to `recordingCloseLegsStaySilent` would close the row symmetrically.
5. **Wall-clock-sensitive pins.** `defaultFalseRetryStillAbortsIdentically` asserts a hard `elapsed < 12000 ms` around a 7.5 s real-time backstop (green margin ~4.5 s), and the 15 s/30 s backstop tests run long. Correct, but flaky-red-prone on a loaded machine. If Dad sees flakes, switch the tick loop to injectable ticks in a follow-up rather than loosening the pins.
6. **Evidence acceptance (recorded, not new).** `verify-ui.ps1` step 1k was validated by a Python mirror, not PowerShell (no PS on this desk — disclosed in 05 and wave-report §6); suite runs (10/10 base, 12/12 stacked) are attested with specifics but were not independently re-executed by this review (no Qt build here). Dad's verify-ui + Kelby's device pass remain the outstanding gates before any un-draft — which is already the flow; nothing in this review weakens those gates.

## §6.1 scoreboard (implement-side items)

Rebase re-measure ✓ (attested, topology verified) · phase/parking/entry-rule docs ✓ · kind-table artifact ✓ (exact spec-named path) · L2/L3/L5/L6/L7/L8/L9 landed ✓ (L1 folded, L4/L10 retained + marked) · §2.6 row tests ✓ (rows 1–7 mapped to existing named tests) · all-kind "Could not save" voice pin ✓ (mutation-red) · `retryStill` default-false pin ✓ (mutation-red) · voice Memories refresh without QML Connections ✓ · cameraToast coverage + QML literal sweep ✓ · recording-Close rows documented ✓ (wave report §7) · **device pass — OPEN (Kelby, honestly unclaimed)** · named binaries green / qmllint 0 ✓ (attested; Dad re-runs).

## Verdict

**0 majors, 6 non-blocking nits.** The landed stack matches the cleared drafts and the closed spec on every ownership claim re-measured: P1 emits on exactly the three named legs with tip-faithful flow; P2's knobs and one-shot pins are real and mutation-red-evidenced; P3's splice marker is session-owned, take-flag-based (the r3-preferred variant), byte-identical, and commits raw without dropping the take; stack order and heads are exact; the seam laws hold with only the blessed L4/L10 legs remaining raw; the §2.6 table is test-mapped end to end; and the only unfinished §6.1 item is the one this wave may not do — Kelby's device pass. Nits 1 and 3 should ride the PR bodies / PR 6; none block opening the draft PRs from the Windows desk.

Hard locks respected: `01-spec.md` untouched (hash re-verified above); PR #102 untouched (still draft, held); no Door jobs filed from this run; no `assigned_model` / `prefer=*`; no GitHub draft PRs opened from this review; no merges/publishes.

FL_AWT_MEDIA_SEAM_CODE_REVIEW_DONE

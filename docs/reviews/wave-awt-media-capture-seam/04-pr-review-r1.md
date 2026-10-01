# wave-awt-media-capture-seam — 04 PR review r1 (adversarial review of the PR drafts)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/03-pr-drafts.md`
Basis: `01-spec.md` (hand rewrite + m1-narrow patch, sha256 `3d6a7a88…`, M1–M6 CLOSED per `02-spec-review-m1-narrow.md`), `00-brief.md` (wave order, step 3), and re-measurement against `feat/awt-memories-post-save-empty` tip — verified locally as `5ab15c3f363f4fec3bda6536448357aa93bd7a7f` via `git rev-parse`, same basis the spec and prior review measured.

## Sync gate: PASS

| Check | Result |
|---|---|
| sha256 of `03-pr-drafts.md` on this tree | `2e51ab6818e0ff369eda0a81e735e6f08e14a3b09e76a0e285932bd690e184cb` (recorded for r2 diffing) ✓ |
| Marker | `FL_AWT_MEDIA_SEAM_PR_DRAFTS_DONE` present (line 102) ✓ |
| Stack shape vs spec §8 (lines 240–248) | PRs 1–5 map 1:1 to the five §8 rows; follow-ons 6/7 are outlines only, video-then-voice per brief step 3 ✓ |
| "Closes §6.1 items N–M" numbering | PR 1→items 1–2 (lines 196–197), PR 2→3–4 (198–199), PR 3→5–7 (200–202), PR 4→8–9 (203–204), PR 5→10–12 (205–207) — all accurate ✓ |
| Cited artifacts exist / don't exist | `tools/verify-ui.ps1` exists; `client/capture/CaptureKindTable.h` absent at tip (correctly proposed as **new** in PR 2); `app/tests/tst_session_attach.cpp` `memoriesRefreshesOnRecentChangedWithoutQml` exists (:51 decl, :420 body) ✓ |

## Verdict

**2 majors, 6 nits.** The five prompt attack vectors were each run; two landed (missing tests, in a specific form: one production behavior **unowned by any PR**, one migration face **unpinned anywhere in the stack**). Stack order, coupling, dual-stack, and scope-creep attacks fail on re-measurement. The majors are drafts-stage text fixes (cheap, no spec reopen), but **03 must be revised (r2) before 05-implement** because PR 3's test plan is unsatisfiable as currently drafted.

---

## Attacks that FAILED (checked, with evidence)

**"Stack order wrong" — FAILS.** The order is spec §8 verbatim: docs → kind-table+migrations → failure pins → QML/refresh pins → device/report. Dependency direction is right: PR 3 pins post-L2 rescue law *on top of* PR 2 (pinning migrated behavior, not pre-migration); PR 2 carries the L5 backstop pin update same-PR (spec §6.3 control honored); PR 2's static gate exists before PR 3–5 add legs. Rebase law (§0.2) is carried in drafts §0 and §3, and the re-measure step sits in PR 1 before any seam edit — matching §6.1 item 1. Rebase-on-merge risk is acknowledged per-PR (drafts §3 row 1).

**"Picture/video/voice coupling" — FAILS.** PR 2's table carries all three kinds from day one (`extFor`/`mimeFor`/`backstopTicks` 150/300/300/`refusalSentence`/`successSentence`/`isCameraKind`), so video/voice never re-platform — this is exactly spec §3.2's end-state partition (lines 132–136): L4 and L10 stay allowed, L1/L6/L8 become table lookups, L2/L3/L5/L7/L9 migrate. The L3 "toast only, L7 owns videoPath+clamp" scoping from the m1-narrow review is preserved in drafts PR 2. Byte-identical wording + diff-verified toasts are stated as PR 2 gates.

**"Dual stacks" — FAILS.** `CaptureKindTable.h` is the spec-named artifact (§6.1 line 198), not a parallel path. The PR 3 `FakeMediaSource` additions are test-double knobs on the existing fake (measured: `CaptureSources.h:91`, `retryStill` override at :207), not a second source. PR 6/7 explicitly inherit §0 laws: rows + default-false entry-rule verbs only, no per-kind classes, static check enforced. One wording hazard → nit 4.

**"Scope creep" — FAILS.** PR 5 "closes nothing else" honors §8's guard (line 248); §7 decisions in PR 6/7 are fenced "only if Kelby rules"; PR 4's `SessionAttach.cpp`/`CameraView.qml` are expected zero-diff with touch-only-if-gap; PR 6's `QtMediaSource` touch is conditional on a proven impl gap. Follow-ons are outlines, not filed PRs (drafts §1 correctly defers branch/PR creation to 05-implement, consistent with the #102 hold).

---

## Majors (must fix in 03 r2 before 05-implement)

### P1 — `capture take refused` marker is required by the spec but owned by NO PR (stack hole)

Spec §2.1 outcome 3 and §2.6 row 1 require the log marker **`capture take refused kind=.`** on plain park refusal. Re-measured at tip `5ab15c3f`: **the marker string exists nowhere** — not in `CaptureSession.cpp`, `CaptureController.cpp`, `QtMediaSource.cpp`, `CaptureSources.h`, nor any `tst_capture_*` file. Tip's outcome-3 handling today is `CaptureSession.cpp:705–713`: `captureStill` false + no `pendingStop()` → `setState(kDenied)` + "Need the camera" — behavior exists, **the log leg does not**.

Yet drafts PR 3 pins "refusal sentence, `capture take refused` marker, state restored" in `tst_capture_photo`, while PR 3's touches are **FakeMediaSource knobs + test files only**, PR 1 is docs-only, and PR 2 is contractually behavior-identical. **No PR in the stack can make that pin green.** As drafted, PR 3 fails on the stacked tree.

Second half of the same hole: §2.1 outcome 3 says "restore **prior** state"; tip restores `kDenied` unconditionally (:712) regardless of prior state (e.g. photo refused from preview lands denied, not preview). Either the implementer reconciles this to spec wording or the spec gets an amend — but the drafts decide nothing and pin nothing either way.

**Fix (drafts r2):** assign the refusal-marker emission (one `qWarning` in the outcome-3 legs, ~:712 and the voice/video stop-refusal legs) to a named PR — PR 3 is the natural home (pins + minimal production change, leaving PR 2's "behavior-identical" claim intact) — and state explicitly whether `kDenied` or prior-state restore is the pinned behavior.

### P2 — L2 all-kind rescue migration's video/voice face is unpinned anywhere, and tip has zero video/voice backstop coverage

PR 2 drops the session `m_saveKind == kPhoto` rescue guard (measured `CaptureSession.cpp:559–561`) and calls `retryStill()` for all kinds. The drafts' own risk table (§3 row 3) names the control: "PR 2 **existing rescue tests** + PR 3 default-false abort pin". Re-measured: the existing rescue/backstop pins are **photo-only** — `tst_capture_session.cpp:182–186` (source-text pins incl. `retryStill()`/`m_stillRetried`) and `tst_capture_photo.cpp:385/:425` ("Camera stalled"); `tst_capture_video.cpp` and `tst_capture_voice.cpp` contain **zero** tick/backstop/abort coverage at tip. So after PR 2, nothing in the stack exercises the question "what happens when a video or voice take stalls?" — the only guard left is `QtMediaSource::retryStill`'s internal kind gate (measured `QtMediaSource.cpp:818–822`, `kind != MediaKind::Photo → false`). Behavior is identical at tip, but the seam law ("session asks all kinds; non-photo sources answer default-false", spec L2/§4.2) is enforced by an untested accident of the impl, not by a pin. `FakeMediaSource::retryStill` is itself photo-gated (`m_active != MediaKind::Photo → false`, `CaptureSources.h` ~:207), so even the fake can't currently ride the all-kind path for video/voice — and PR 3's knob list (refusal injection, commit-failure triggers) doesn't add that capability.

**Fix (drafts r2):** PR 3 gains a knob (fake answers `true` to `retryStill` for a non-photo kind) + named video and voice stalled-take tests asserting: no still re-request, abort at backstop with the §2.6 row-2 wording/marker (`capture take lost kind=. timedOut=.`). PR 2 must also update the :184–185 pin message ("the **photo** backstop must try one bounded re-request") in the same commit that drops the guard — see nit 2.

---

## Nits (non-blocking; fix opportunistically in r2)

1. **Pin mis-cite (PR 2).** Drafts say the pin to move is `"m_saveTicks < 300"` at `tst_capture_session.cpp:182`. Measured: :182 pins `"m_saveKind == kPhoto ? 150 : 300"`; `m_saveTicks` appears only in a *negative* controller assertion at :176. The literal `m_saveTicks < 300` is not in the file. Right intent, wrong string — r2 should quote the real pin.
2. **:184–185 pin message goes stale post-L2.** "the photo backstop must try one bounded re-request" becomes false wording once the ask is all-kind; PR 2's test plan mentions only the ternary pin. Fold into P2's fix.
3. **§2.6 row-to-test map not enumerated (PR 3).** The catch-all "§2.6 rows not covered per-kind above" leaves the commitFile-partial row and the empty-poster failure half implicit. Tip already carries most of it (`tst_capture_index.cpp:255–260` rollback suite; photo stall/commit-fail pins `tst_capture_photo.cpp:385/:425/:444/:456`; PR 3's relocate-failure test covers the video "Could not save" leg; voice commit-failure pin is new). State the seven-row → named-test mapping in PR 3 so §6.1 item 5 is auditable without archaeology.
4. **"commit-failure triggers" knob wording flirts with §2.1.** Commit is never on the source; the FakeMediaSource knobs must fabricate failing *inputs* (unsplicable EXIF, payload/tempPath that fails `commitFile`), never a switch that reaches into session commit behavior. Say so in PR 3's touch description.
5. **Blessed-set wording in the verify-ui check.** After PR 2, the live blessed set is the L1-folded/L4/L10 inventory comments, not "L1–L10" (L2/L3/L5–L9 legs are deleted by the migrations themselves). State the post-PR-2 expectation so the seeded-fake-leg failure demo is well-defined.
6. **PR 4 must not pin recording-Close sentences.** §2.5's recording-Close rows are deliberately sentence-less (§4.7, §7 held); the `tst_capture_controller` toast walk should explicitly assert *no* toast on those legs rather than silently omit them, so a future sentence addition is a visible diff.

## Filer instruction

Revise `03-pr-drafts.md` (r2): close P1 (name the PR that lands the `capture take refused` marker + decide the outcome-3 state restore) and P2 (video/voice rescue/backstop pins + knob; stale :184–185 message), and sweep nits 1–6. The spec (`01-spec.md`, hash `3d6a7a88…`) does **not** reopen — both majors are drafts-side ownership/coverage gaps. After r2 lands, proceed to 05-implement per the wave order; PR/branch creation stays in 05 (drafts §1 confirmed correct against the #102 hold).

FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE

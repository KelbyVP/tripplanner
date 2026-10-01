# Wave survey — wave-awt-memories-android-fix

**Status: COMPLETE** (survey rewrite, 2026-09-23). Prior stub job `j_01M37KZ4H193D12HSJ8F863SW3` reported succeeded but left this file as an IN_PROGRESS stub; this document finishes it. Research only — no product implementation. The AWT v2 amend job (`j_01M37K5JXM61E2SQ4VTWMWYEM6`) was not touched.

This survey completes the prior stub, which correctly established the truth baseline — prior "capture works on phone" claims are false, and Tip Memories is not traveler-ready until proven on Kelby's real Android device — but left the gap analysis and recommendation unfinished. This document finishes that work: it defines the gap between the current state and a Memories day-browse/capture experience that is usable on a real Android phone on the CURRENT model, and recommends whether to continue from existing specs or write a new 01-spec.

---

## 1. Truth baseline (from the stub, re-confirmed)

1. **Prior "capture works" claims are false for phone.** Kelby measured phone build 0.6.11: two rows saying nearly the same thing (filter chips All/Photo/Video/Voice and a take row Photo/Video/Voice), taps on them that do nothing from inside Memories, and an empty state stuck on "Nothing captured." (recorded in `docs/reviews/wave-awt-memories-capture-v2/01-spec.md` §2).
2. **Tip Memories is not traveler-ready until proven on device.** The proof gate is Kelby's physical `arm64-v8a` Android (API 33+), the K-8 item in `docs/HANDOFF.md:121` — "a shipping check rather than a design question." Sailing is **2026-09-26** (`docs/HANDOFF.md:303`): three days out. Media never captured is gone (Brief 15 overview).
3. The sandbox cannot measure GitHub: no `gh`, `git fetch origin` answers `Repository not found`. PR states are not measurable here (`docs/HANDOFF.md:13–14` method law).

## 2. Measured state on disk (2026-09-23)

| Item | State |
|---|---|
| Brief 15 capture (`docs/design-brief-15-capture.md`) | **Locked. Built, 2026-09-02** (PRs 1–10 + review-fix stack). One `CaptureIndex`, `Capture` singleton, `client/capture/`. |
| Brief 18 Memories (`docs/design-brief-18-memories.md`) | **Locked. Built, on origin, 2026-09-02** (`c121f4c`). List/caption/trash/tray/search; **K20** "Memories does not host capture." |
| TP-21 spec (`docs/reviews/wave-memories-capture-spec/01-spec.md`) | **Exists, cleared** (adversarial Open:0 at r3). Six-flow join (take→stamp→list→open→filter→share). Predates the 0.6.11 device measurement — names none of the device gap. |
| AWT Memories capture v2 (`docs/reviews/wave-awt-memories-capture-v2/`) | **Exists, SPEC ONLY, cleared wave-ready** (r3 verdict: Open 2 nits). Its `01-spec.md` IS the measured-gap spec for the current model. **Amend job `j_01M37K5JXM61E2SQ4VTWMWYEM6` is running**: `05-spec-amend-r1.md` says "Status: IN PROGRESS", folding in Gap 1 (browse by itinerary event) and Gap 2 (media ownership). Do not touch. |
| `docs/awt-memories-capture-v2-spec.md` alias | **Absent on disk** (confirmed `ls`). The amend job is to create it; not this wave's concern. |
| Local Memories/Android-capture branch | **None.** Local refs: `master` (0.6.12 at `app/CMakeLists.txt:314`) + `tp-1/2/4/5/8/9`. PRs #90–#94 (Memories take row / 0.6.9 builds) are **not measurable here**; the 0.6.9–0.6.11 Memories UI exists only on GitHub and Kelby's phone. |
| In-tree Memories screen | `client/qml/MemoriesScreen.qml` = **153 lines in every local ref** — no take row, no filter chips, text-only list. The dual-row UI Kelby tapped is not in any local ref. |

## 3. The gap vs real-device usable Memories (day-browse/capture on the CURRENT model)

**"CURRENT model" means the built 0.6.x line as it stands** — one `CaptureIndex`, the `Capture` singleton, the one GET-only `AssetChannel` descriptor, Brief 15/18 contracts — **not** the AWT v2 redesign (itinerary-event browse, media-ownership changes), which is spec-only and mid-amend. The gap is **wiring, UX, and consent — not architecture**. No storage redesign, no network surface, no second capture stack is needed. Measured root causes (all seams cited in `wave-awt-memories-capture-v2/01-spec.md` §2.1 and spot-checked here):

1. **No reachable capture entry from Memories.** `frame.captureOpen` is launch-arg-only (`app/qml/AppFrame.qml:32`); no in-app path opens the Brief 15 host. On 0.6.11 the take row existed but had nothing valid to route to; filter taps filtered an empty list and read as dead buttons.
2. **Capability check without consent flow.** `CaptureSession::openCamera` probes `m_media->permitted(MediaKind::Photo)` and answers refusal with a toast `"Need the camera"` (`client/capture/CaptureSession.cpp:592–594`); `QtMediaSource::permitted` only checks device existence — **no OS permission prompt is ever raised**. The Brief 15 `PermissionController` plan never landed. First tap on an ungranted device = 1.5 s toast, indistinguishable from a dead button.
3. **Viewfinder can open behind overlays.** `CameraView` loads at **z: 2** (`app/qml/AppFrame.qml:156–161`) — under onboarding (z: 10) and the update dialog (z: 20): camera opens, traveler sees nothing.
4. **Stale list after a take.** Memories refreshes on tab activation only; take-close triggers no `Memories.refresh()`, so even a landed take is invisible until a tab switch. Empty state stays "Nothing captured." past the first take.
5. **No device proof.** Nothing has ever demonstrated take→thumbnail on the physical phone. Every prior "capture works" claim came from emulator/desktop evidence. Until the same build path Kelby measured shows a take landing as a thumbnail, the feature is not traveler-ready.

**Gap in one sentence:** the current model already contains every seam a usable Memories day-browse/capture needs (host, ledger, consume ABI, share gate); what is missing is one wired capture entry with distinct verbs, an OS consent step, correct overlay z-order, refresh-on-take-close, and a device-verified proof on Kelby's phone.

## 4. Recommendation: continue-from-existing, via a NEW (thin) 01-spec owned by this wave

**Recommendation: write a new `01-spec.md` for wave-awt-memories-android-fix, but write it as a continue-from-existing document — it binds existing cleared contracts instead of re-deriving or restating them.**

Reasoning:

- **Neither existing spec is an implement assignment for this wave.** TP-21 (`wave-memories-capture-spec`) is cleared but predates the device gap and contracts flows already built. AWT v2 `01-spec.md` already names the measured gap, checklist (`§4`), touch points (`§5`), and a 6-PR breakdown (`§11`: permission consent → camera visibility → one take row → take→thumbnail round trip → detail/filter polish → device pass), but that wave is SPEC ONLY and its amend is running with a different, larger scope.
- **Do not re-derive.** The new 01-spec should cite, not copy: adopt AWT v2 `01-spec.md` as the contract base (its §4 checklist and §11 PR order are current-model) and TP-21 as the six-flow join underneath, then add only what is new: the implement assignment, the fresh-branch instruction (no Memories/Android-capture branch exists locally; first implement step re-measures PRs #90–#94 from a GitHub-reachable sandbox and absorbs, not forks), and the device-proof gate.
- **Do not duplicate either.** If the 01-spec restates AWT v2's contract wholesale, two specs drift apart. One line of scope-binding beats two hundred lines of restatement.
- **What the 01-spec must pin (success contract):** (a) scope = AWT v2 §11 PRs 1–6 only, on the current model; (b) **proof gate** — on Kelby's physical `arm64-v8a` phone, from inside Memories: take picture / video / voice → OS permission prompt where ungranted → take lands in the one `CaptureIndex` → thumbnail appears under its day without a tab switch → empty state clears → open/share fail-closed behavior unchanged; (c) no label string shared between filter chips and take verbs; (d) share gate `ScreeningService::ready()` untouched; (e) word-budget gate passes.

## 5. Relationship to AWT v2 — explicit and non-negotiable

**The phone fix must NOT wait on, cancel, fold into, or duplicate AWT v2 (SPEC ONLY).**

- **Not wait on:** the AWT v2 amend (`j_01M37K5JXM61E2SQ4VTWMWYEM6`) folds in Gap 1 (itinerary-event browse) and Gap 2 (media ownership) — neither is needed for the phone fix. The fix proceeds now against the current model; sailing is 2026-09-26.
- **Not cancel:** AWT v2 stays spec-only and alive; this wave does not close, supersede, or edit any file under `docs/reviews/wave-awt-memories-capture-v2/` and does not create the `docs/awt-memories-capture-v2-spec.md` alias (that is the amend job's deliverable).
- **Not fold into:** the phone fix is its own wave with its own 01-spec and its own implement slice; it does not become a PR or section of AWT v2.
- **Not duplicate:** the new 01-spec binds AWT v2's cleared contract by citation; it does not rewrite it. AWT v2 remains SPEC ONLY until Kelby says implement — this wave's implement authorization applies to the phone fix only.

## 6. Risks / open items for the 01-spec stage

| Risk | Control |
|---|---|
| GitHub PRs #90–#94 may already contain half-built Memories take-row work not in any local ref | First implement step: re-measure from a GitHub-reachable sandbox; absorb, do not fork (AWT v2 `01-spec.md` §1.3 already flags this) |
| Permission-consent change touches capture timing | Additive consent step before existing refusal; `denied` state and wording unchanged; tests pin both paths |
| Z-order change regresses onboarding/update covers | Checklist item with `tst_shell.qml` coverage (AWT v2 `§4` item 5) |
| Share gate loosened while touching Memories | Brief 19 **K4** locked; `ready()` single-author test untouched |
| Device proof impossible before sailing if hardware/K-8 access slips | Escalate to Kelby immediately — it is a shipping check only he can perform |

## 7. Self-check against the hard success contract

- 00-survey.md complete with a clear recommendation: **yes** (§4: new thin 01-spec, continue-from-existing).
- Gap vs real-device usable Memories named: **yes** (§3, five measured defects + proof-gate absence).
- Continue-from-existing vs new 01-spec answered: **yes** (§4).
- Explicit AWT v2 note (no wait / cancel / fold / duplicate; SPEC ONLY): **yes** (§5).
- Research only; no product implementation; AWT v2 amend job untouched: **yes**.

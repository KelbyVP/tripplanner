# wave-awt-memories-android-proof — 01-spec

## Problem

Memories' Android capture path is claimed fixed on paper but unproven on the hardware that matters: Kelby's physical arm64-v8a phone, with a sail date making this urgent. The upstream GitHub PRs #90–#94 that carry the fix have only ever been measured from an unreachable context, so the numbers behind the claimed fix are unverified. AWT v2's 01-spec already holds the measured-gap contract — its checklist and PR order for the CURRENT Memories model — and TP-21 / wave-memories-capture-spec already holds the six-flow join underneath. This wave does not re-derive either; it continues from them and adds only what is new for THIS wave: its own assignment (wave-awt-memories-android-proof, not AWT v2), a fresh-branch start whose first implement step re-measures PRs #90–#94 from a reachable sandbox, and a device-proof gate run from inside Memories on the physical phone. Until the phone says the capture flow works, nothing is done.

---

## Assignment

**This is the implement assignment for `wave-awt-memories-android-proof` — not AWT v2.** AWT v2 (`docs/reviews/wave-awt-memories-capture-v2/`) is and stays **SPEC ONLY**; its running amend job `j_01M37K5JXM61E2SQ4VTWMWYEM6` is untouched by this wave (no file under that folder is read for edit, written, or superseded, and the `docs/awt-memories-capture-v2-spec.md` alias it owns is not created here). This wave's implement authorization applies to the phone fix only, on the CURRENT Memories model, scoped to AWT v2 `01-spec.md` §11 PRs 1–6 exactly as written there.

Note kept honest: the completed survey (`00-survey.md`, Status: COMPLETE) is titled with the `-fix` suffix but lives in this folder and its §4 recommendation is addressed to this wave's 01-spec stage; this document is that recommendation executed, under this wave's `-proof` name.

---

## Binding (cite, do not copy)

This spec is **thin by design** — it continues from two cleared contracts instead of restating them:

1. **AWT v2 `01-spec.md` (`docs/reviews/wave-awt-memories-capture-v2/01-spec.md`) is the measured-gap contract base.** Adopted by citation: its §2 measured 0.6.11 failures and §2.1 root-cause classes (entry placement, capability-check-without-consent, z-order, stale list), its §4 done-when checklist, its §5 touch-point table, and its §11 PR order (PRs 1–6: permission consent → camera visibility → one take row → take→thumbnail round trip → detail/filter polish → device pass). This wave inherits all of it as-is and re-derives nothing it already settles.
2. **TP-21 `01-spec.md` (`docs/reviews/wave-memories-capture-spec/01-spec.md`) is the six-flow join underneath.** Adopted by citation: take → stamp → list → open → filter → share (§5), the fail-closed invariants (§6: default-deny writes, `ScreeningService::ready()` as the only author of `shareDayEnabled`, no network on Client, labels never sync, one store / one id), and the bounded filter set (§5.5). This wave changes none of those laws; it makes the flows reachable from inside Memories on a phone.

What is measured here and nowhere else is in the three wave-specific sections below (Assignment above, Fresh-branch instruction, Device-proof gate). Where this document and a bound contract disagree, the bound contract governs scope and the wave-specific sections govern proof.

---

## Non-goals

- **No AWT v2 redesign work.** No itinerary-event browse (Gap 1), no media-ownership change (Gap 2) — both belong to the running amend; this wave waits on neither.
- **No wait on / cancel / fold into / duplicate AWT v2.** Not a PR, section, or amendment of that wave; its files are untouched; the phone fix proceeds now.
- **No architecture change.** No second `CaptureIndex` (Brief 15 seam lock / **K33**; Brief 18 **K14**), no second capture stack (Brief 18 **K20** — the Memories entry routes to the one Brief 15 host), no new channel class or transport verb (Brief 18 **K6/K7**; `tp_forbid_network`), no storage/Drive work (product-spec §14.6 stands; exporter is separate unbuilt work).
- **No share-gate change.** `ScreeningService::ready()` stays the only author of `shareDayEnabled` (Brief 19 **K4**); its single-author test is untouched. No screening change at all (Brief 19 K-laws; TP-21 §6).
- **No shared label strings.** No string is shared between filter chips and take verbs (AWT v2 §7's hard rule); no reintroduction of the 0.6.11 dual-row duplication.
- **No implement in this job.** This document is the contract; implementation is the wave's later stages. No merge, no publish, no spark assign from here.
- **No scope beyond AWT v2 §11 PRs 1–6.** No seventh PR, no promotion-copy pull-forward (TP-21 §9 follow-on stays separate).

---

## Done-when

Each item verifiable from the tree, a test, a build, or the phone — not from intent. AWT v2 §4's checklist is adopted by citation; this list adds only what is new for this wave and the fence items.

- [ ] **All of AWT v2 §11 PRs 1–6 landed on the CURRENT Memories model** (current model = one `CaptureIndex`, the `Capture` singleton, the one GET-only `AssetChannel` descriptor, Brief 15/18 contracts — not the AWT v2 redesign), in the §11 order, each PR landing a testable seam.
- [ ] **Fresh branch taken per the instruction below** — no new work on any `Memories`/`Android-capture`-named local branch (none exists; none is created by forking upstream work), and PRs #90–#94 re-measured from a GitHub-reachable sandbox before code.
- [ ] **PRs #90–#94 re-measured and reconciled**: per-PR measured states (MERGED/CLOSED/OPEN/DRAFT as GitHub answers) and, where answers allow, the tip commit each landed at, recorded; half-built work absorbed **per-hunk** rather than forked — never a merge of upstream history, never a whole-PR lift, and nothing outside §11 PRs 1–6 absorbed even if it rides the same PR; any OPEN/DRAFT upstream PR left to Kelby's call and named in the implement report.
- [ ] **One capture entry with three distinct verbs** reachable from inside Memories (AWT v2 §4 item 1, §7) — take verbs bound on `MemoriesViewModel`, never QML literals; **no label string shared between filter chips and take verbs**, pinned by test.
- [ ] **OS permission prompt on first take where ungranted** — not a toast-only refusal (AWT v2 §11 PR 1); `denied` state and wording unchanged; both prompt-then-grant and prompt-then-refuse pinned.
- [ ] **Viewfinder never obscured** by onboarding (z: 10) or update dialog (z: 20) (AWT v2 §4 item 5); `CaptureScreen` reachable in-app, not launch-arg-only.
- [ ] **Take → thumbnail round trip without a tab switch** (AWT v2 §4 item 7): refresh wired to take-close; empty state clears after the first take.
- [ ] **Share gate untouched**: `ScreeningService::ready()` still the only author of `shareDayEnabled`; not-ready still reads `"Screening is not ready."`; single-author test passes unmodified.
- [ ] **Word budget holds**: `client/tools/word_budget_check.py` passes; `CHROME_BUDGET` not raised.
- [ ] **Device-proof gate passed** (section below): the checklist run from inside Memories on Kelby's physical `arm64-v8a` phone (API 33+, USB, serial in `TP_ANDROID_SERIAL`, `docs/HANDOFF.md:121`) — emulator/desktop evidence does not satisfy this item — **with the run recorded**: build identity (`QT_ANDROID_VERSION_NAME` + fresh-branch commit + serial), artifact/deploy path, and all seven per-step results in the implement report, on pass as on failure.
- [ ] This spec is the only 01-spec this wave writes; no file under `docs/reviews/wave-awt-memories-capture-v2/` is modified; amend job `j_01M37K5JXM61E2SQ4VTWMWYEM6` untouched.

---

## Fresh-branch instruction (wave-specific)

The survey measured **no local Memories/Android-capture branch** (00-survey.md §2: local refs are `master` at 0.6.12 plus `tp-1/2/4/5/8/9`; the 0.6.9–0.6.11 Memories UI exists only on GitHub and Kelby's phone; every reachable ref of `client/qml/MemoriesScreen.qml` is the 153-line text-only version). Therefore:

1. **Start fresh.** Branch from the current `master` tip at implement time. Do not resurrect, fork, or continue any branch named for Memories/Android-capture, and do not build on the unmeasured 0.6.9–0.6.11 GitHub lineage as if it were local.
2. **First implement step = re-measure PRs #90–#94 from a reachable sandbox.** This sandbox cannot (no `gh`; `git fetch origin` answers `Repository not found` — 00-survey.md §1; `docs/HANDOFF.md:13–14` method law). The implement slice must run from a sandbox that reaches GitHub and record each PR's real state — MERGED / CLOSED / OPEN / DRAFT as GitHub answers — plus, where the answers allow, the tip commit at which each PR or its payload landed, so the fresh branch's supersede of the 0.6.9–0.6.11 lineage is checkable commit-by-commit rather than narrative. No PR state is assumed from any doc, including this one. The GitHub-reachable sandbox and the phone-attached gate host may be different machines; the build artifact must transfer between them, and the gate record names which host built the artifact and which ran the gate.
3. **Absorb, not fork — mechanically.** Absorb means: a **per-hunk port** — select only the hunks of #90–#94 that reconcile with AWT v2 §11 PRs 1–6 on the CURRENT model, re-apply them onto the fresh branch (cherry-pick or hand-applied diff), and prove them by the wave's own gates (unit/QML tests, label disjointness, word budget). Never a merge of upstream history; never a whole-PR lift. "Sound" is exactly that: the scope test reconciles **and** the wave's gates pass — judged by the implementer from gate results, not intent. Content outside §11 PRs 1–6 is **never absorbed even if it rides the same PR** (e.g. #91's AWT About payload, #94's `AppFrame`/`CameraView` naming — AWT v2 §1.3); hunks outside the six PRs are dropped, not ported. Where a PR is MERGED or CLOSED, or its payload is unsound, the fresh stack supersedes it on the CURRENT model. Where a PR comes back **OPEN or DRAFT**, the fresh branch still supersedes it in code, but the upstream PR itself is left to Kelby's call — no comment, no close, no merge from this job (Non-goals) — and each OPEN/DRAFT PR is named as such in the implement report. The dual-row 0.6.11 defect (duplicate labels, no reachable host) is never absorbed — it is the defect this wave closes (AWT v2 §2, §2.1).
4. **Treat the 0.6.11 phone build, not any local ref, as the artifact Kelby judged** (AWT v2 §1.3). The fresh branch's builds are what the device-proof gate then judges.

---

## Device-proof gate (wave-specific)

**The gate: on Kelby's physical `arm64-v8a` Android phone (API 33+, USB, serial in `TP_ANDROID_SERIAL` — the K-8 hardware item, `docs/HANDOFF.md:121`), from inside Memories, the following script passes on a build of the fresh branch.** This is the same hardware Kelby measured 0.6.11 on; it is the only evidence class that closes his repro. Emulator, desktop, and unit-test evidence are necessary but never sufficient for this gate. Every run of this script is recorded, pass or fail, in the implement report (record rule below). The verb labels written in steps 2–4 (`Take picture` / `Take video` / `Talk`) are AWT v2 §10 decision 1's proposal — Kelby owns the strings; each step reads as its verb, not its label.

1. Open the app on the phone → Memories tab → **the take row is there and distinct** from the filter chips (no word appears in both rows). The chips exist on the gate build per the Touch points base-state rule — introduced within §11 PR 3's scope, never a seventh PR.
2. Tap **Take picture** with CAMERA ungranted → the **OS permission prompt** rises (not the 1.5 s `"Need the camera"` toast alone) → grant → viewfinder opens **above** onboarding and update overlays → shutter → back lands on Memories with the thumbnail under its day **without a tab switch**; empty state no longer reads `"Nothing captured."`
3. Tap **Take video** → grant (RECORD_AUDIO where asked) → shutter starts/stops → poster row lands with `duration_ms` visible (no player).
4. Hold **Talk** → mic prompt path → voice row lands with `durationLine`.
5. Hard-refuse path: deny at a prompt → a stated refusal, not a silent no-op; the take does not vanish.
6. Open a thumbnail → `MemoryDetail` unchanged (caption, trash/restore). Share gate: with screening not ready — on the gate build `ready()` is false by construction (the ONNX backend is app-target-only behind `TP_HAS_ORT`, `app/CMakeLists.txt:330–332`, and needs a screening model present; the gate build runs the null backend) — `Share this day with the trip` stays disabled with `"Screening is not ready."` — unchanged law. If a future gate build ships a ready backend, the not-ready branch is shown by withholding the backend in the gate build.
7. Word budget gate passes on the shipped build.

**Record rule — pass and fail alike.** Every gate run is written to the implement report with the build identity (`QT_ANDROID_VERSION_NAME` at `app/CMakeLists.txt:314` + the fresh-branch commit + the phone serial from `TP_ANDROID_SERIAL`), the artifact and deploy path by which that build reached the phone, and each of the seven steps' observed result. Failure of any step = the wave is not done, and the failure is reported with the step number and that build identity, not paraphrased away. A pass without that record is not a pass: an unattributed "it passed" is the same evidence class this wave exists to kill. If hardware access slips before sailing (**2026-09-26**, `docs/HANDOFF.md:303`), escalate to Kelby immediately — it is a shipping check only he can perform (00-survey.md §6); the implement report says exactly what remains unproven on device.

---

## Touch points (thin — inherited)

The touch-point surface is **AWT v2 §5's table, adopted by citation** — capture entry (`MemoriesScreen.qml`), take-verb labels on `MemoriesViewModel`, `CameraView` z-order and `AppFrame` overlay stack, `CaptureScreen` in-app reach, `CaptureController`/`Capture` singleton, `CaptureSession`/`QtMediaSource` consent seam, `Platform.hasCamera` gating, the one `CaptureIndex`/`FileCaptureIndex` ledger, `MemoriesViewModel` refresh/detail, shell routing, word-budget tool. This wave adds no new seam beyond that table. Fences inside it, restated as law:

- `client/screening/ScreeningService.h` and `MemoriesViewModel::shareDayEnabled` authorship: **untouched** (Brief 19 **K4**).
- `client/capture/CaptureIndex.h` consume ABI: **unchanged** — takes append, Memories reads.
- Filter-chip strings and take-verb strings: **disjoint by test**; the chips keep the existing kind-label binds (`photoLabel`/`videoLabel`/`voiceLabel`, `MemoriesViewModel.h:105–107`). **Base-state rule (wave-specific):** on the fresh base (local `master`, the 153-line text-only screen — 00-survey.md §2) no chips row exists; the chips are (re)introduced inside §11's own scope — absorbed per-hunk from #92 if sound, otherwise built as part of PR 3 — bound to those existing kind strings and the TP-21 §5.5 bounded set (All / Photo / Video / Voice). PR 3's "filter chips untouched" fence (adopted exactly as written) therefore binds to the kind-label strings and the bounded set, not to pre-existing chips QML, and the device gate's chips step is in-scope work, not a seventh PR.
- No capture logic in QML: taps call the `Capture` singleton only (Brief 15 **K16**).

---

## Risks

| Risk | Severity | Control |
|---|---|---|
| PRs #90–#94 contain half-built take-row work that tempts a fork or a merge of the 0.6.11 defect | High | Fresh-branch instruction above: re-measure first, absorb **per-hunk** only what reconciles with AWT v2 §11 PRs 1–6 on the CURRENT model — never a merge of upstream history; the dual-row label duplication is never absorbed |
| Permission-consent change perturbs capture timing | High | Additive consent step before the existing refusal; `denied` state and wording unchanged; both prompt paths pinned by test (AWT v2 §11 PR 1) |
| Z-order change regresses onboarding/update covers | Medium | Explicit checklist item; `tst_shell.qml` overlay-stack cases (AWT v2 §4 item 5) |
| Share gate loosened while touching Memories | High | `ScreeningService::ready()` single-author test untouched; fence restated in Touch points and Done-when |
| Label strings drift back to shared literals in a later pass | Medium | Disjointness pinned by test, not by convention (Done-when) |
| Device proof impossible before sailing if hardware access slips | High | K-8 escalation path (`docs/HANDOFF.md:121`; 00-survey.md §6): Kelby is told immediately; the report names what stays unproven — it does not claim desktop evidence as device proof |
| This wave drifts into AWT v2's scope (or its amend drifts into this one) | High | Non-goals + fences: this wave touches nothing under `wave-awt-memories-capture-v2/`; scope = §11 PRs 1–6 on the CURRENT model, nothing else |
| Sandbox time pressure vs sailing 2026-09-26 | Medium | PR order already device-gap-first (AWT v2 §11); the gate only needs PRs 1–6, not polish beyond them |

---

## Test plan

Inherited from the bound contracts, executed on the fresh branch; the device column is what makes this wave different from AWT v2's plan.

| Layer | What runs | Source |
|---|---|---|
| Unit (C++) | `tst_memories_view_model.cpp` — take-verb strings ≠ filter strings; refresh-on-take-close; `emptyLine` clears; `shareDayEnabled` authored only by `ready()` | AWT v2 §4; TP-21 §4 |
| Unit (C++) | `tst_capture_index.cpp` — takes append to the one ledger; consume ABI unchanged | TP-21 §4 |
| Consent seam | `client/tests/tst_capture_session.cpp` — prompt-then-grant and prompt-then-refuse paths; `denied` state and wording pinned; no toast-only refusal | AWT v2 §11 PR 1 |
| QML shell | `tst_shell.qml` — viewfinder above onboarding/update; `CaptureScreen` reachable in-app; take-close triggers `Memories.refresh()`; take-row visibility gated on `Platform.hasCamera` (no dead verbs without a camera) | AWT v2 §4 items 5, 12 |
| Gates | `client/tools/word_budget_check.py` (budget not raised); label-disjointness sweep; `tp_forbid_network` still holding (`kit/CMakeLists.txt:31,40,53,66`) | AWT v2 §9; TP-21 §6 |
| **Device (gate)** | The seven-step Device-proof gate script above, on the physical `arm64-v8a` phone, from inside Memories | This spec; K-8 (`HANDOFF.md:121`) |

---

## Coverage of the wave's must-cover items

1. **Assignment for wave-awt-memories-android-proof (not AWT v2)** — Assignment section; fences in Non-goals and Done-when.
2. **Fresh-branch instruction with the #90–#94 re-measure + absorb-not-fork first step** — Fresh-branch instruction.
3. **Device-proof gate on Kelby's physical arm64-v8a phone from inside Memories** — Device-proof gate; Test plan device row.
4. **Thin continue-from-existing binding** — Binding section cites AWT v2 `01-spec.md` (§4/§5/§11) and TP-21 (§5/§6/§9); nothing re-derived.
5. **Hard fences** — CURRENT model (Assignment, Done-when); no wait/cancel/fold/duplicate AWT v2, amend `j_01M37K5JXM61E2SQ4VTWMWYEM6` untouched (Non-goals, Done-when); scope = §11 PRs 1–6 (Assignment, Non-goals); `ScreeningService::ready()` untouched (Non-goals, Touch points, Done-when); no shared label string (Non-goals, Done-when, Touch points).
6. **Spec only** — no product implementation, no merge, no publish, no spark assign in this job.

**Status: COMPLETE** (spec stage, 2026-09-23; r1 fix applied same day — majors M1–M3 cleared and nits folded per `02-spec-review-r1.md`, change note `03-spec-fix-r1.md`). Real content, not a stub; the survey's §4 recommendation executed under wave name `wave-awt-memories-android-proof`.

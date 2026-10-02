# Spec fix r1 — wave-awt-memories-android-proof

This fix pass amends `01-spec.md` in place to clear the three majors raised in `02-spec-review-r1`: (M1) replacing the informal absorb guidance with a mechanical per-hunk port procedure that never absorbs PRs outside section 11's PRs 1–6 and leaves OPEN/DRAFT absorb decisions to Kelby; (M2) resolving the contradiction between the filter-chips gate and the fresh-base / PR3-untouched fence by picking one coherent rule; and (M3) requiring the proof-run log to record build identity, deploy path, and per-step results on success, not only on failure. Cheap nits in touched sections are folded in. AWT v2 amend docs are not edited, no product code is implemented, and nothing here is folded into AWT v2 — this pass is spec-only. The change note below records each edit as it lands.

## Source material

Inputs: `01-spec.md` (target), `02-spec-review-r1.md` (3 major, 7 nit), `00-survey.md` (context). AWT v2 `01-spec.md` was read for verification only (§7, §10, §11) — no file under `wave-awt-memories-capture-v2/` was modified.

## Tree checks taken before editing (method law)

- `app/CMakeLists.txt:314` — `QT_ANDROID_VERSION_NAME "0.6.12"` exists; safe to cite as the build-identity anchor (M3).
- `client/tests/tst_capture_session.cpp` exists on disk; safe to name as the consent-seam test target (N2).
- `photoLabel`/`videoLabel`/`voiceLabel` are real `MemoriesViewModel` properties (`client/memories/MemoriesViewModel.h:105–107`) — the chips rule binds to strings that exist (M2).
- AWT v2 `01-spec.md:230` — §11 PR 3 reads "…calling the `Capture` singleton only; filter chips untouched and label-sharing forbidden by test", exactly as the review quoted; the M2 rule interprets that fence rather than editing it.
- `TP_HAS_ORT` / `OnnxScreenBackend` are app-target-only (`app/CMakeLists.txt:330–332`, `client/tests/tst_screen_prompts.cpp:3`), with a `NullScreenBackend` in the tree — grounds for gate step 6's "not ready by construction" wording (N3).

## Majors cleared (where and how)

**M1 — Absorb-not-fork is now mechanical (Fresh-branch instruction item 3, Done-when item 3, Risks row 1).** Absorb is defined as a **per-hunk port**: select only the hunks of #90–#94 that reconcile with AWT v2 §11 PRs 1–6 on the CURRENT model, re-apply onto the fresh branch (cherry-pick or hand-applied diff), prove by the wave's gates; never a merge of upstream history, never a whole-PR lift. "Sound" = the scope test reconciles AND the gates pass, judged by the implementer from gate results. Content outside §11 PRs 1–6 is never absorbed even if it rides the same PR (#91's AWT About payload, #94's `AppFrame`/`CameraView` naming named as examples). OPEN/DRAFT upstream PRs: the fresh branch supersedes them in code, but the PR is left to Kelby's call (no comment/close/merge from this job) and each is named OPEN/DRAFT in the implement report. Done-when item 3 restates the per-hunk rule, the OPEN/DRAFT disposition, and the tip-commit recording; Risks row 1 now says "per-hunk … never a merge of upstream history".

**M2 — One coherent chips rule (Touch points fence bullet, gate step 1).** The **base-state rule**: on the fresh base no chips row exists (00-survey.md §2, 153-line text-only screen); the chips are (re)introduced inside §11's own scope — absorbed per-hunk from #92 if sound, otherwise built as part of PR 3 — bound to the existing `photoLabel`/`videoLabel`/`voiceLabel` kind strings and the TP-21 §5.5 bounded set (All / Photo / Video / Voice). PR 3's "filter chips untouched" fence (adopted exactly as written) therefore binds to the kind-label strings and the bounded set, not to pre-existing chips QML. Gate step 1 now points at the rule: chips on the gate build are in-scope work, never a seventh PR. The contradiction the review traced (base has no chips / gate demands chips / fence says untouched / absorb conditional on GitHub) resolves to one rule instead of four competing readings.

**M3 — The gate is recorded on pass as on failure (gate record rule, Done-when item 10, gate preamble).** The failure clause is replaced by a **record rule covering both outcomes**: every gate run is written to the implement report with the build identity (`QT_ANDROID_VERSION_NAME` at `app/CMakeLists.txt:314` + fresh-branch commit + serial from `TP_ANDROID_SERIAL`), the artifact and deploy path by which the build reached the phone, and each of the seven steps' observed result. "A pass without that record is not a pass" is stated in the gate, closing the unattributed-pass hole the review called the same evidence class this wave exists to kill. Done-when item 10 carries the same requirement.

## Nits folded

- **N4** — gate preamble: step labels `Take picture`/`Take video`/`Talk` marked as AWT v2 §10 decision 1's proposal; each step reads as its verb, not its label.
- **N5** — gate preamble + record rule name where the run is recorded on success (implement report), so "script passes" has an artifact either way.
- **N6** — Fresh-branch item 2: sandbox and phone-attached gate host may be different machines; the artifact must transfer, and the gate record names which host built and which ran.
- **N7** — Fresh-branch item 2: re-measure also records, where GitHub answers allow, the tip commit each PR/payload landed at, making the supersede of the 0.6.9–0.6.11 lineage checkable commit-by-commit.
- **N3** — gate step 6 states `ready()` is false by construction on the gate build (null backend; ONNX app-target-only behind `TP_HAS_ORT`, `app/CMakeLists.txt:330–332`) and names the fallback if a gate build ever ships a ready backend.
- **N1** — Test plan QML shell row gains the `Platform.hasCamera` take-row visibility case (AWT v2 §4 items 5, 12).
- **N2** — Consent-seam test row now names its target file: `client/tests/tst_capture_session.cpp`.

## What was deliberately not done

- No file under `docs/reviews/wave-awt-memories-capture-v2/` edited (read-only verification of §7/§10/§11); amend job `j_01M37K5JXM61E2SQ4VTWMWYEM6` untouched.
- No product code, tests, or tooling changed; spec-only.
- Nothing folded into AWT v2; scope stays §11 PRs 1–6 on the CURRENT model.
- The spec's Status line notes the r1 fix and points here.

## Verification

- Hard success met: `01-spec.md` amended in place (13 edits, mtimes 17:14 local) and this change note is non-empty.
- Every new citation was measured in the tree before writing (section above); no PR state is assumed from any doc, including this one.
- AWT v2 fence proven by mtime: the newest file under `wave-awt-memories-capture-v2/` predates this session (`05-spec-review-after-amend-r1.md`, 14:42); this job's only writes are the two files in `wave-awt-memories-android-proof/` (17:14–17:20). The git-modified state of `05-spec-amend-r1.md` and other paths belongs to the running amend job and other work, not this fix pass.
- `client/tools/word_budget_check.py` still passes (`24` chrome words, PASS) — client chrome untouched by this spec-only pass.

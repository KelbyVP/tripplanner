# Spec Review r2 — wave-awt-memories-android-proof (adversarial, post 03-spec-fix-r1)

This round re-audits the amended spec (`01-spec.md`) against the three majors raised in `02-spec-review-r1.md` and the fixes claimed in `03-spec-fix-r1.md`. The verdict below is per-major: cleared or not cleared, each backed by a path:line citation into the amended spec or the fix note, with anything unconvincing split into majors vs nits. Scope stays fenced to the AWT v2 SPEC ONLY artifacts; this file records findings only — no code and no spec edits are made here.

## Verdict

**0 major, 3 nit. M1: CLEARED. M2: CLEARED. M3: CLEARED.** All three r1 majors now have the exact machinery the review demanded, restated consistently in every place the r1 findings touched (Fresh-branch instruction, Done-when, Touch points, gate preamble, Risks), and no new contradiction was introduced by the fixes. The residual findings are nits: a wave-side gloss on a bound fence that is declared rather than derived (R2-N1), implementer-owned "soundness" for absorbed hunks (R2-N2), and build identity that stops one field short of distinguishing two binaries of the same commit (R2-N3). Every citation used below was re-measured in the tree this round (see Citations re-verified).

## M1 — Absorb-not-fork: CLEARED

All four r1 sub-points are answered in the amended spec:

1. **Mechanical procedure** — absorb is now defined as a "per-hunk port … re-apply them onto the fresh branch (cherry-pick or hand-applied diff)"; "Never a merge of upstream history; never a whole-PR lift" (`docs/reviews/wave-awt-memories-android-proof/01-spec.md:64`). The same rule is restated in Done-when item 3 (`01-spec.md:46`) and Risks row 1 (`01-spec.md:100`), so the fix note's claim of three-location coverage (`03-spec-fix-r1.md:19`) is accurate.
2. **"Sound" defined with an owner** — "the scope test reconciles **and** the wave's gates pass — judged by the implementer from gate results, not intent" (`01-spec.md:64`), with the gates enumerated in the same sentence. Owner and test both stated (residual self-judgment softness noted as R2-N2 below).
3. **OPEN/DRAFT disposition** — "the fresh branch still supersedes it in code, but the upstream PR itself is left to Kelby's call — no comment, no close, no merge from this job (Non-goals) — and each OPEN/DRAFT PR is named as such in the implement report" (`01-spec.md:64`); mirrored in Done-when item 3 (`01-spec.md:46`). This also closes the r1 gap that Non-goals fenced only this job: the fence is now explicitly cited as the reason the implement stage must not touch GitHub PR state.
4. **Non-Memories payload** — "Content outside §11 PRs 1–6 is **never absorbed even if it rides the same PR** (e.g. #91's AWT About payload, #94's `AppFrame`/`CameraView` naming …); hunks outside the six PRs are dropped, not ported" (`01-spec.md:64`), with the #92 take-row/filter case carried separately under the M2 rule (`01-spec.md:91`). The exact examples r1 flagged are named in the spec itself.

The r1 fix demand was precisely these sentences in one place plus restatement; both landed. No channel from #90–#94 into merge-of-history, whole-PR lift, or out-of-scope payload remains open in the text.

## M2 — Chips contradiction: CLEARED

The four competing readings r1 traced (base has no chips / gate demands chips / PR 3 fence says untouched / absorb conditional on GitHub) now resolve to one rule:

- **Base-state rule stated once, referenced by the gate.** Touch points: on the fresh base "no chips row exists" (00-survey §2, 153-line screen); chips are "(re)introduced inside §11's own scope — absorbed per-hunk from #92 if sound, otherwise built as part of PR 3 — bound to those existing kind strings and the TP-21 §5.5 bounded set" (`01-spec.md:91`). Gate step 1 now defers to it: "The chips exist on the gate build per the Touch points base-state rule — introduced within §11 PR 3's scope, never a seventh PR" (`01-spec.md:73`).
- **PR 3's fence gets a determinate referent.** "PR 3's 'filter chips untouched' fence (adopted exactly as written) therefore binds to the kind-label strings and the bounded set, not to pre-existing chips QML" (`01-spec.md:91`). The strings the referent binds to are real: `photoLabel`/`videoLabel`/`voiceLabel` at `client/memories/MemoriesViewModel.h:105–107` (re-verified this round; first measured in `03-spec-fix-r1.md:13`).
- **No scope-bleed side effect.** The rule does not open a seventh PR: Non-goals still forbid it (`01-spec.md:36`) and gate step 1 closes the same loophole it opens (`01-spec.md:73`). The dual-row 0.6.11 duplication stays never-absorbed (`01-spec.md:64`).

**R2-N1 (nit):** the resolution is a wave-side gloss on a bound fence. The Assignment pins scope to §11 PRs 1–6 "exactly as written there" (`01-spec.md:11`), while the base-state rule reinterprets what PR 3's "untouched" refers to and locates chips construction inside a PR whose §11 title is "one take row" (`01-spec.md:21`, `01-spec.md:73`). That is coherent — Binding already gives wave-specific sections the proof layer (`01-spec.md:24`) — but the gloss is declared, not derived, and if the running AWT v2 amend rewrites §11 PR 3, nothing forces this gloss to follow. Nit: the implement report should note the gloss when PR 3 lands; the strings and bounded set it binds to are tree-pinned, so nothing rides on QML that does not exist.

## M3 — Gate record on pass: CLEARED

- **Record rule covers both outcomes with all three elements r1 demanded.** "Every gate run is written to the implement report with the build identity (`QT_ANDROID_VERSION_NAME` at `app/CMakeLists.txt:314` + the fresh-branch commit + the phone serial from `TP_ANDROID_SERIAL`), the artifact and deploy path by which that build reached the phone, and each of the seven steps' observed result" — and "A pass without that record is not a pass" (`01-spec.md:81`). The gate preamble states "Every run of this script is recorded, pass or fail, in the implement report" (`01-spec.md:71`).
- **Done-when item 10 carries it.** "with the run recorded: build identity (…), artifact/deploy path, and all seven per-step results in the implement report, on pass as on failure" (`01-spec.md:53`). Wording matches the gate record rule; no drift between the two statements.
- **The unattributed-pass hole is closed in the spec's own terms.** The failure clause keeps its step-number-plus-identity requirement (`01-spec.md:81`), and the new rule applies the identical evidence standard to success — the same class the Problem section says this wave exists to kill (`01-spec.md:5`).
- **Tree anchor verified.** `QT_ANDROID_VERSION_NAME "0.6.12"` is at `app/CMakeLists.txt:314` as cited (`03-spec-fix-r1.md:11` claimed it; re-measured this round).

**R2-N3 (nit):** the record rule names build identity, artifact, and deploy path but not the build configuration of the artifact (debug/release, backend variant). Two binaries can share a commit while differing in configuration; on this spec's own construction the gate build runs the null backend (`01-spec.md:78`), so one more recorded field — the backend/config the artifact shipped with — would make the identity airtight against a mis-built gate build. Nit: commit + version name + serial pin identity well enough that no run can be unattributed today.

## Nits from r1 — all folded, verified

- **N1** `Platform.hasCamera` take-row visibility case present in the QML shell row (`01-spec.md:120`).
- **N2** Consent-seam row names its target: `client/tests/tst_capture_session.cpp` (`01-spec.md:119`; file exists).
- **N3** Gate step 6 states `ready()` false by construction on the gate build with the `TP_HAS_ORT` app-target citation and names the fallback if a ready backend ever ships (`01-spec.md:78`; `app/CMakeLists.txt:330–332` shows `TP_HAS_ORT` defined only on the `TripPlannerApp` target — re-measured).
- **N4** Verb labels marked as AWT v2 §10 decision 1's proposal, Kelby owns the strings, steps read as verbs (`01-spec.md:71`).
- **N5** Success-path record location named (implement report) in preamble and record rule (`01-spec.md:71`, `01-spec.md:81`).
- **N6** Sandbox/gate-host split pinned: machines may differ, artifact must transfer, record names which host built and which ran (`01-spec.md:63`).
- **N7** Tip-commit recording added, "where the answers allow," making the supersede checkable commit-by-commit (`01-spec.md:63`, `01-spec.md:46`).

## New finding from this round

**R2-N2 (nit):** "Sound" for absorbed hunks is judged "by the implementer from gate results, not intent" (`01-spec.md:64`). That names an owner and a test, clearing r1's demand, but the enumerated gates (unit/QML tests, label disjointness, word budget) check scope and invariants, not port fidelity — a hunk can pass all gates while dropping behavior #90–#94 carried that §11 PRs 1–6 required only implicitly. Nit, not major: the scope test plus per-hunk selection bounds the blast radius, and the device gate independently judges the assembled whole.

## Citations re-verified this round

- `app/CMakeLists.txt:314` — `QT_ANDROID_VERSION_NAME "0.6.12"` — exact (M3 anchor).
- `app/CMakeLists.txt:330–332` — `TP_HAS_ORT` compile definition scoped to the `TripPlannerApp` target — exact (N3 grounding for "false by construction").
- `client/memories/MemoriesViewModel.h:105–107` — `photoLabel`/`videoLabel`/`voiceLabel` properties — exact (M2 referent exists).
- `client/tests/tst_capture_session.cpp` — exists (N2 target real).
- AWT v2 fence by mtime: newest file under `docs/reviews/wave-awt-memories-capture-v2/` is `05-spec-review-after-amend-r1.md` (14:42), predating the r1 fix writes (17:14–17:22) — the SPEC ONLY fence holds; no file in that folder was touched by the fix or by this review.
- Amended-spec internal consistency: gate record rule (`01-spec.md:81`) vs Done-when item 10 (`01-spec.md:53`) — same three elements, same both-outcomes rule, no drift; OPEN/DRAFT disposition (`01-spec.md:46`, `01-spec.md:64`) — consistent between Fresh-branch and Done-when.

## Status

Review round 2 complete: **0 major, 3 nit (R2-N1–R2-N3).** Explicit per-major verdict: **M1 CLEARED, M2 CLEARED, M3 CLEARED**; all seven r1 nits folded and verified in place. No finding requires editing AWT v2 or TP-21; the three new nits are all closable with one recorded field or one reported sentence inside this wave's own sections and none blocks the spec stage. No code, no spec edits, AWT v2 fence intact.

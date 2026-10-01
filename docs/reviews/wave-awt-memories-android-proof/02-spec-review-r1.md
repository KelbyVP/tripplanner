# Spec Review R1 — wave-awt-memories-android-proof 01-spec

Reviewer: adversarial pass per job prompt, scope limited to the wave spec (Memories Android capture device-proof); AWT v2 amend and TP-21 are context only. Findings are classified major (blocks the wave goal: device proof unrunnable, gate incomplete, CURRENT-model fence soft, scope bleed into AWT v2 amend/itinerary browse/ownership, weakened ScreeningService invariants, absorb-not-fork hand-waving) or nit (wording, ordering, test granularity). The review below is populated from a close read of the spec plus verification of every bound citation against the tree (AWT v2 `01-spec.md`, TP-21 `01-spec.md`, `00-survey.md`, `docs/HANDOFF.md`, `kit/CMakeLists.txt`, `client/tools/word_budget_check.py`, the three cited test files).

## Verdict

**3 major, 6 nit.** The fences hold — CURRENT-model pin, AWT v2 amend isolation, `ScreeningService::ready()` single-author, label disjointness, scope = §11 PRs 1–6, and phone-only proof are all stated hard in multiple places and every checked citation is accurate. The majors are concentrated where the prompt aimed: the absorb-not-fork instruction is mechanically undefined, the gate requires a filter-chips row that the fresh-branch base does not have while the scope fence says PR 3 leaves chips "untouched", and the device gate records evidence only on failure — an unattributed "it passed" is exactly the evidence class this wave exists to kill.

## Findings at a glance

| # | Severity | Finding | Where in spec |
|---|---|---|---|
| M1 | **Major** | Absorb-not-fork is hand-wavy: no mechanical procedure, no definition of "sound", no disposition for OPEN/DRAFT upstream PRs, no rule for non-Memories payload riding #90–#94 | Fresh-branch instruction ¶3; Done-when item 3 |
| M2 | **Major** | Gate step 1 requires filter chips; the fresh base (local `master`) has no chips row and PR 3's fence says "filter chips untouched" — the gate can demand work the scope fence forbids | Device-proof gate step 1; Fresh-branch ¶3; AWT v2 §11 PR 3 (bound) |
| M3 | **Major** | Device gate records build identity and per-step results only on failure; success requires no artifact identity or deploy path — unverifiable pass is possible | Device-proof gate, failure clause; Done-when item 10 |
| N1 | Nit | Test plan drops the `Platform.hasCamera` entry-visibility case (AWT v2 §4 item 12 names it; no row here carries it) | Test plan |
| N2 | Nit | Consent-seam test row names no test target — every other unit row names a file | Test plan row 3 |
| N3 | Nit | Gate step 6's "with screening not ready" precondition depends on the Android build's backend state; not stated | Device-proof gate step 6 |
| N4 | Nit | Gate steps hardcode verb labels (`Take picture`/`Take video`/`Talk`) that AWT v2 §10 decision 1 leaves open to Kelby | Device-proof gate steps 2–4 |
| N5 | Nit | "The following script" is a prose checklist; nothing names where its run is recorded on success | Device-proof gate preamble |
| N6 | Nit | No single named environment where the GitHub-reachable implement sandbox and the phone-attached gate coincide; build transferability unpinned | Fresh-branch ¶2; Device-proof gate |
| N7 | Nit | "PRs #90–#94 re-measured" treats PR state as the unit; the 0.6.9–0.6.11 **commit lineage** behind them is never re-measured, though the fresh branch must supersede it | Fresh-branch ¶2, ¶4 |

---

## Major findings

### M1 — Absorb-not-fork is hand-wavy (major)

Fresh-branch ¶3 says: absorb "what is sound" where #90–#94 contain half-built work; supersede "where they are closed or unsound". Four things are undefined, and this is the wave's first implement step, on a three-day clock (sailing 2026-09-26, `HANDOFF.md:303`):

1. **No mechanical procedure.** "Absorb" never says cherry-pick upstream commits, re-apply diffs onto the fresh branch, or re-implement to the same contract. Those three have different review and provenance outcomes; an implementer under time pressure will pick merge, which is exactly the fork-by-other-means the instruction forbids.
2. **"Sound" has no definition or owner.** The only stated test is "reconciles with AWT v2 §11 PRs 1–6 on the CURRENT model" — a scope test, not a quality test. Who judges soundness (implementer unaided? a review gate? Kelby?) is unstated.
3. **No disposition for OPEN/DRAFT upstream PRs.** If #90–#94 come back MERGED/CLOSED the supersede rule reads fine. If one is OPEN or DRAFT on GitHub, the spec is silent: does the fresh branch supersede it silently, does anyone comment/close it, does Kelby decide? Non-goals fence this job ("no merge, no publish") but say nothing about the implement stage's GitHub relationship to those PRs.
4. **Non-Memories payload is unaddressed.** AWT v2 §1.3 titles #91 "Memories take/browse/share + **AWT About** + 0.6.9" and #94 touches `AppFrame`/`CameraView` naming. Absorbing whole PRs drags in work outside §11 PRs 1–6 — a scope-bleed channel the prompt explicitly worries about. The reconcile clause would catch it only if "absorb" is read as per-hunk selection, which M1 point 1 says is not defined.

**Fix:** one sentence in Fresh-branch ¶3: absorb means *selectively port changes that reconcile with §11 PRs 1–6 on the CURRENT model*, per-hunk, never a merge of upstream history; any OPEN/DRAFT upstream PR is left to Kelby's call and named in the implement report; content outside §11 PRs 1–6 is never absorbed even if it rides the same PR.

### M2 — Gate step 1 requires filter chips the fresh base does not have, while the bound PR 3 says "chips untouched" (major)

Chain of measured facts:

- The fresh branch starts from **local `master`** (Fresh-branch ¶1), whose `MemoriesScreen.qml` is the 153-line text-only version — survey §2 and AWT v2 §1.3 (#92 row) both measure **no filter row exists in any local ref**.
- The device gate's **step 1** requires "the take row is there and **distinct from the filter chips**" — chips must exist on the gate build.
- AWT v2 §11 PR 3, adopted "exactly as written" (Assignment), closes with "**filter chips untouched** and label-sharing forbidden by test."
- The absorb clause (¶3) names "take-row / **filter** / build work" as absorbable — but only from #90–#94, and only "where sound".

So: the base has no chips, the gate demands chips, the PR fence says chips are untouched, and the absorb route exists but is conditional on what GitHub answers. If #92 is closed/unsound, the implementer must either add a chips row as new work (arguably a seventh item of scope — forbidden by Non-goals) or ship without chips and fail gate step 1 (wave not done). The spec never says which. AWT v2 §7's target-state language ("Filters **remain** a separate row") papers over this by speaking as if chips pre-exist, which AWT v2's own §1.3 measurement contradicts.

**Fix:** one sentence in Fresh-branch or Touch points: on the fresh base the filter chips row does not exist; the chips are (re)introduced bound to the existing `photoLabel`/`videoLabel`/`voiceLabel` kind strings — absorbed from #92 if sound, otherwise as part of PR 3 — and PR 3's "untouched" binds to the kind-label strings and the TP-21 §5.5 bounded set, not to pre-existing QML.

### M3 — Device gate records evidence only on failure; a pass can be unattributed (major)

The failure clause is strict: "reported with the step number and the build identity, not paraphrased away." The success clause is silent: no build identity, no serial, no date, no per-step record is required anywhere in Done-when item 10 or the gate. This wave's Problem section opens by calling the prior state "claimed fixed on paper... the numbers behind the claimed fix are unverified" — an "it passed, trust me" from the implement slice is the same evidence class. Related: the gate says "on a build of the fresh branch" but pins neither the artifact type nor the deploy path (which build config, `adb install` vs otherwise), so two runs of "the gate" can judge different binaries.

**Fix:** in the gate's preamble or Done-when item 10: on pass, the implement report records the build identity (`QT_ANDROID_VERSION_NAME` + fresh-branch commit + serial from `TP_ANDROID_SERIAL`), the artifact/deploy path, and each of the seven steps' observed result. The seven-step checklist then becomes a recorded script, not a memory.

---

## Nit findings

### N1 — `Platform.hasCamera` gating test dropped from the test plan (nit)

AWT v2 §4 item 12 (adopted by citation) names "entry visibility gating on `Platform.hasCamera`" as a covered case; the wave's Test plan enumerates concrete cases per row and none carries it, even though it is PR 3's visibility gate and a device-gate precondition (a phone without camera support must not show dead verbs). Inherited-by-citation technically covers it; the explicit enumeration should not drop it. Add it to the `tst_memories_view_model.cpp` row or the QML shell row.

### N2 — Consent-seam row names no test target (nit)

Test plan rows 1–2 name `tst_memories_view_model.cpp` / `tst_capture_index.cpp`; row 3 ("Consent seam") names only behaviors. Name the file (the capture-session test target that pins prompt-then-grant/prompt-then-refuse and the `denied` state) so "pinned by test" has an address.

### N3 — Gate step 6 assumes screening is not ready on the device build (nit)

Step 6 verifies the disabled share gate "with screening not ready". `ScreeningService::ready()` is true only with a real backend (`IScreenBackend`; Onnx is app-only `TP_HAS_ORT`). If the Android build ships a screening backend, the not-ready branch may be unobservable on the phone and the step cannot run as written. State the expected `ready()` state of the device build (null backend ⇒ false) so the step is runnable by construction.

### N4 — Gate steps hardcode verb labels Kelby owns (nit)

Steps 2–4 say "Tap **Take picture** / **Take video** / **Talk**", but AWT v2 §10 decision 1 leaves the verb strings open to Kelby ("the strings themselves are open"). If he renames a verb, the gate text no longer matches the screen. Word the steps as "the take-picture verb" etc., or note the labels are the proposal, not the contract.

### N5 — "The following script" is a prose checklist (nit)

Nothing executable is cited and no success-path record location is named (see M3). Harmless once M3's fix lands; until then "script passes" has no artifact behind either outcome.

### N6 — Implement environment and gate environment are not the same machine, and nothing says so (nit)

Fresh-branch ¶2 requires the implement slice to run "from a sandbox that reaches GitHub"; the gate requires the build running on Kelby's phone over USB. Nothing states the build must be transferable between the GitHub-reachable machine and the phone-attached machine, or which machine runs the gate. The K-8 escalation clause covers access slips, not build logistics. One sentence pins it.

### N7 — Re-measure covers PR states, not the 0.6.9–0.6.11 commit lineage (nit)

¶2 says "record each PR's real state"; ¶4 treats "the 0.6.11 phone build" as the artifact Kelby judged. But the fresh branch must supersede a build **lineage** (0.6.9→0.6.12), and PR state alone does not identify which commits produced it. Recording the tip commit each PR/merge landed (when GitHub answers allow) makes the supersede claim checkable instead of narrative.

---

## Citations verified (all accurate)

- `HANDOFF.md:13–14` method law (measure, never read PR states) — exact.
- `HANDOFF.md:121` **K-8** row (physical `arm64-v8a`, API 33+, USB, `TP_ANDROID_SERIAL`) — exact.
- `HANDOFF.md:303` sailing 2026-09-26 — exact.
- AWT v2 `01-spec.md` §2 / §2.1 / §4 items 1, 5, 7 / §5 / §7 hard rule / §11 PR order 1–6 — all match; §11 is titled "Suggested later PR breakdown", correctly promoted to binding by this spec's Done-when item 1.
- TP-21 `01-spec.md` §5 six flows / §5.5 bounded filters / §6 invariants (default-deny, `ready()` sole author, no network, labels never sync, one store one id) / §9 follow-on — all match.
- `00-survey.md` §1 (no `gh`, fetch refused) / §2 (no local Memories branch; 153-line screen) / §4 (this wave's recommendation) / §6 (escalation) — all match; the `-fix`/`-proof` title mismatch is already handled by the Assignment's "Note kept honest".
- `kit/CMakeLists.txt:31,40,53,66` — four `tp_forbid_network` calls where cited.
- `client/tools/word_budget_check.py` — `CHROME_BUDGET = 24` at line 25 (AWT v2 §9's number is current; TP-21's `23` is stale; this spec wisely pins "not raised", not a number).
- Test targets exist: `client/tests/tst_memories_view_model.cpp`, `client/tests/tst_capture_index.cpp`, `app/tests/qml/tst_shell.qml`.

## Attacked and clean

- **Missing done-when** — present, all eleven items verifiable; AWT v2 §4 adopted by citation and the wave-specific additions (fresh branch, re-measure, device gate) each have their own item.
- **Scope bleed into AWT v2 amend / itinerary browse / ownership** — fenced four ways (Assignment, Non-goals, Done-when item 11, Risks row); alias `docs/awt-memories-capture-v2-spec.md` explicitly not created here; Gap 1/Gap 2 named as amend's, "this wave waits on neither".
- **Unsafe defaults / silent weakening** — `ScreeningService::ready()` single-author stated in Non-goals + Touch points + Done-when with "test passes unmodified"; label disjointness pinned by test in three places; `CaptureIndex` consume ABI unchanged; no capture logic in QML; `tp_forbid_network` re-checked in the test plan.
- **CURRENT-model fence** — defined parenthetically in Done-when item 1 (one `CaptureIndex`, `Capture` singleton, one GET-only descriptor, Brief 15/18 contracts) and enforced by "not the AWT v2 redesign" in the same breath. Hard, not soft.
- **Phone-only proof skipped** — not skippable: emulator/desktop/unit evidence "necessary but never sufficient"; hardware slip ⇒ escalate + report what stays unproven; the done-when item stays unchecked. No escape hatch found.
- **Seventh-PR creep** — Non-goals forbid it; the only leak channel found is the M2/M1 chips/absorb tension above.

## Status

Review round 1 complete: **3 major (M1–M3), 7 nit (N1–N7)**. No finding requires editing AWT v2 or TP-21; all three majors are fixable inside this wave's own sections.

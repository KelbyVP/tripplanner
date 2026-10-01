# wave-awt-media-capture-seam — 04 PR review r3 (adversarial re-review of the r3-revised drafts)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/03-pr-drafts.md` (r3 revision)
Basis: `01-spec.md` (hand rewrite + m1-narrow patch, sha256 `3d6a7a88…`, **not reopened, not edited by this review**), `04-pr-review-r2.md` (P3 + nits 1–2), and re-measurement at `feat/awt-memories-post-save-empty` tip `5ab15c3f363f4fec3bda6536448357aa93bd7a7f`. Working tree is on `docs/awt-memories-capture-v2-amend-r1`, so all code cites below were measured with `git show 5ab15c3f:…`, not the checkout.

## Hash gate: PASS

| Check | Result |
|---|---|
| sha256 of `03-pr-drafts.md` on this tree | `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035` — matches the r3 job's hard gate ✓ |
| r2 hash (for diff reference) | r3 revises in place from `10b47a1b…` (the r2-cleared text); diffs below cite r3 line numbers |
| Marker | `FL_AWT_MEDIA_SEAM_PR_DRAFTS_DONE` present (line 132) ✓ |
| r3 header claims (line 7) | "P3 closed here … P1/P2 closures survive verbatim. Two r2 nits swept" — verified true in full, below |
| Spec hash | `01-spec.md` still `3d6a7a88…` — not reopened, not edited ✓ |
| Stack shape | Unchanged: PRs 1–5 per spec §8, follow-ons 6/7 outlines only; PR 6/7 outlines claim **no** splice marker (deferral rejected) ✓ |

## Focus verdict: P3 CLOSED (Ren option a — owned by PR 3, session-side path, no deferral) — 0 majors

### P3 — §2.6 row 5 `capture exif splice failed; committing raw`: CLOSED

- **Owner named (PR 3, as expected).** Drafts :55 ("owns … **§2.6 row 5 EXIF-splice-failure marker** (r2 P3)"), :66 ("**EXIF-splice-failure marker owner = PR 3** … Silence is wrong; deferral to PR 6 is rejected"), and the risk table row :117 — literally titled "EXIF-splice marker promised but unowned (r2 P3)" with control "PR 3 owns session-side emission … + raw commit; photo EXIF pin requires both". This is r2's fix option (a) taken, not the (b) deferral wording; PR 6's outline (:127) claims no splice work, so no deferral residue hides in the follow-ons.
- **Session-side path makes the pin satisfiable — both halves.** Re-measured at tip: the marker exists nowhere (`git show 5ab15c3f:client/capture/CaptureSession.cpp | grep "exif splice"` → no match; same for `CaptureSources.h`), and there is no session-side splice handling; splice is source-side (`appendExifOrientation`, `QtMediaSource.cpp:97`, bad-prefix branch :99–100 silently `return jpeg;` unchanged — exactly as the drafts state at :66). Drafts :67–68 and :71 (production item 2) put the detection **on the session photo commit path, before the write**: payload/field-driven ("a take flag or fabricated bytes shape from the fake's 'unsplicable EXIF' knob — never a raw spine `kind ==` that would trip the PR 2 static check"), emit one `qWarning("capture exif splice failed; committing raw")`, then commit the raw JPEG exactly as today's success path (`capture committed` re-measured at feat :422; sentence stays success). "Do **not** drop the take" matches spec §2.6 row 5's session behavior verbatim. Marker half **and** raw-commit half are both owned by PR 3's own production touch; no `QtMediaSource` production touch needed this wave. The pin is green-able on the stacked tree.
- **Seam-law conformance of the new path (attacked hard, survives).** §2.1 (commit never on the source): the path is session-side; the fake only fabricates failing **inputs** ("never a switch that reaches into session commit behavior (§2.1)", :72). Second-stack: no parallel commit path — the raw commit rides today's success path; source-impl splice untouched. New-kind-branch check: field/payload-driven, explicitly not a raw spine `kind ==` (:67, :71), i.e. the same field-driven law spec §3.2 L3/L7 blesses. Fake honesty: "Fake does **not** emit the production splice marker — session does" (:72) — the knob fabricates the input, the session owns the audible marker; no fake-witness theater.
- **Touches / test plan / mapping updated so an implementer can go green.** Touches: `CaptureSession.cpp` production item 2 (:71), fake knob (:72), named test in `tst_capture_photo` (:73 — "raw-JPEG commit **+** marker"). §2.6 row-5 mapping (:84) now promises both halves and names the owner "(PR 3 owns emission + session-side path)". Mutation-red (:87) covers both halves independently: "drop the EXIF-splice-failure `qWarning` (or skip the session-side path) → photo EXIF pin red → revert". §6.1 item 5's auditable map is no longer drifted — the row-5 cell r2 flagged is fixed.
- **Marker string fidelity:** every occurrence (:66, :67, :71, :84, :87, :117) is byte-identical to spec §2.6 row 5's Log cell (`capture exif splice failed; committing raw`). No paraphrase drift.

### P1 / P2 closures survive verbatim — verified

- P1: "Refusal-marker owner = PR 3. Emit one `qWarning` … on plain park refusal — outcome-3 legs (~`CaptureSession.cpp:712`) and the voice/video stop-refusal legs" (:58) and "Outcome-3 state = `kDenied` … deferred this wave" (:59) are intact; the :712 cite re-measured (tip `setState(kDenied)` + "Need the camera", feat :712). `capture take refused` still exists nowhere at tip (grep → no match), so the emission remains real owned work. Photo/session park-refusal pins (:73, :76), mutation step (:87), risk row (:116), PR 2's behavior-identical fence (:44 "refusal-marker emission is PR 3") all survived the r3 edit.
- P2: knob (:62, :72 — `retryStill` answers-true-for-non-photo; fake photo-gate re-measured at `CaptureSources.h` ~:207), named video/voice stalled-take tests (:63, :74, :75 — backstop marker `capture take lost kind=%s timedOut=%d` re-measured at feat :584), same-commit :184–185 message rule and measured ternary pin (:49), §2.6 row-2 mapping (:81), risk row (:115). Unchanged from the r2-cleared text.

### r2 nits — swept (optional check requested; both confirmed)

1. **Named voice/video stop-refusal marker tests** — :74 ("named voice stop-refusal marker test (r2 nit 1)") and :75 ("named video stop-refusal marker test"), both wired into row-1 of the §2.6 mapping (:80). ✓
2. **PR 3 branch title surfaces the production markers** — §2 row 3 (:27) is now `awt capture seam: failure-table + rescue pins, refusal + EXIF-splice markers, mutation-red`. ✓

---

## Attack vectors re-run (weighted on whether the P3 unsatisfiability hole remains)

**"Stack order wrong" — FAILS.** PR 3 now carries two production deltas (refusal-marker emission; splice-failure session-side path), still the r1-mandated shape: additive log/detection lands with the pins that require it, PR 2 stays behavior-identical with the fence intact (:44), and the splice path lands in PR 3 — not smuggled into PR 2, which would have broken PR 2's claim. PR 1's forward references remain docs-only.

**"Picture/video/voice coupling" — FAILS.** The splice detection is payload/field-driven, not a `kind ==`, so video/voice takes simply never carry the failing shape; no per-kind session branch, no fourth-kind risk. The P3 path is photo-path-scoped by *payload*, not by kind test.

**"Missing tests" — FAILS (hole closed).** The r2 hole was: marker promised by pin/map, owned by no PR. Now: emission owned by PR 3's production touch (:71), fake supplies only the failing input (:72), named test home (:73), both halves in the mapping (:84), both halves mutable red (:87). Re-measured tip confirms the marker is absent today — so the pin requires and gets real owned work.

**"Dual stacks" — FAILS.** The splice path rides the existing session commit path (raw commit = "exactly as today's success path"); the fake fabricates inputs only and is fenced ("No other production behavior change on the fake", :72); no per-kind classes, no parallel marker emitters; `CaptureKindTable.h` remains the spec-named artifact.

**"Scope creep" — FAILS.** PR 3's growth is exactly r2's fix option (a); the deferral option (b) was correctly rejected per the filer instruction. PR 6/7 outlines untouched in scope; branch title updated rather than grown.

---

## Residual nits (non-blocking, 1)

1. **Splice-detection mechanism is either/or** (:67 — "a take flag or fabricated bytes shape"). Both satisfy the pin and both respect the static check + §2.1 fence, so this cannot strand the implementer; but at 05-implement prefer the **take-flag** variant (a bool on the one `MediaTake` struct is spec-clean per §2.2 K37) — a session-side bytes-prefix scan would duplicate source-side JPEG-shape knowledge on the spine. Decide once, note it in the PR body. No drafts revision required.

## Verdict

**0 majors, 1 non-blocking nit. P3 is closed (Ren option a), P1 and P2 closures survive verbatim, both r2 nits are swept, and the spec stays shut.** The r3 revision did exactly what the filer instruction asked: the §2.6 row-5 marker is owned by PR 3 via a session-side path that makes both halves of the pin satisfiable on the stacked tree, with the mapping, touches, and mutation-red protocol updated to match. The drafts are internally consistent and tip-faithful on every point re-measured.

**Filer instruction:** no further drafts revision needed. Proceed to 05-implement per the wave order (branch/PR creation stays in 05 per drafts §1; carry the nit-1 guidance — take-flag variant — into PR 3's implement step). Draft PRs get opened per-PR in 05; #102 hold untouched.

Hard locks respected: `01-spec.md` read-only (hash `3d6a7a88…` untouched); no `05-implement` artifacts written; no Door jobs filed; no Door 03-pr-drafts-r3 filed; PR #102 untouched (still draft, held); no `assigned_model` / `prefer=*`.

FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE

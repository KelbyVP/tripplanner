# TP-21 Wave 2 Spec Adversarial Review — r2

| Field | Value |
|---|---|
| **Subject** | `docs/reviews/wave-memories-capture-spec/01-spec.md` (TP-21 Memories: capture, browse, share), **amended per option B** |
| **Reviewed against** | The amended `01-spec.md` body, `02-spec-fix-r1.md` (change record), `02-spec-fix-r1-apply.md` (apply confirmation), and the r1 findings M1/N2/N3/N4/N5/N6/N7 |
| **Verdict** | **Open: 0 — wave-ready.** No major or minor remains. |
| **Date** | 2026-09-22 |

## Summary

This r2 pass re-checks the r1 findings against the **amended `01-spec.md` body** (not the fix notes),
verifies the amendments are truly **in** the spec file, confirms M1 was closed via **option B**, and
re-grades N2/N4. The result: M1 is resolved in the file body, N2 and N4 are corrected in the file body,
and all nits (N3, N5, N6, N7) are applied in the file body. There is **no major or minor remaining**;
only the most pedantic reading of the follow-on could invite a nit, and it is not worth raising.
**Open: 0. Wave-ready.** Do not implement; do not touch TP-19.

---

## 1. Amendments are IN the spec body (not only in the fix notes) — verified

The apply note `02-spec-fix-r1-apply.md` claims every edit landed in `01-spec.md` with line
references. I re-read `01-spec.md` directly and confirm each — the line numbers in the apply note
drift by at most one line because the file is amended in place and subsequent edits were applied to
the working tree. The substance is present in the file:

| Finding | Amendment in `01-spec.md` body (read this r2) | Verified |
|---|---|---|
| M1 option B | §5.6 step 6 (line ~226): "**On TP-21 nothing is promoted on exit**; the day stays in the personal scope." §5.6 lead-in (line ~201): "**TP-21 ends at the reviewed gallery + the `ready()` gate.**" §9 PR 6 ships column (line ~306): "Fail-closed share gate + gallery, stays disabled when not ready." — no "promotion copy". | **YES** |
| Follow-on | §9 "**Follow-on (NOT in TP-21): Memories promotion copy**" (line ~310) with `promoteDay(dayDate, scopeId)` seam (line ~318) and §7.4 copy contract (line ~319). | **YES** |
| N2 | done-when item 2 (line ~73): "`coords` is written when the fix is fresh and the permission granted, and omitted otherwise (**K23**)." | **YES** |
| N4 | done-when item 6 now testable; old item 7 replaced by follow-on promotion statement (line ~87-89, ~321). | **YES** |
| N3/N5/N6/N7 | `port_at` (line ~142), bulk-override locked (line ~286), one-scope search (line ~196), installer-vs-author (line ~208) all in body. | **YES** |

The prior fix note `02-spec-fix-r1.md` is unchanged (as documented in the apply note) and the apply
note exists. So the "in the file body" property holds.

---

## 2. M1 — closed via option B (confirm)

M1 required either naming the promotion seam or explicitly scoping the copy to a later PR.
**Option B is applied and correct**, and the r1 objection is fully met:

- The spec now states TP-21 ends at the reviewed gallery + `ready()` gate (01-spec.md:201).
- PR 6 ships column no longer says "promotion copy" (01-spec.md:306) — no silent scope cut, the
  reader is told explicitly.
- The follow-on names the seam (`promoteDay(dayDate, scopeId)`, 01-spec.md:318), the copy contract
  (§7.4 `published_media` with its own file token, 01-spec.md:319), and a done-when
  (01-spec.md:321).

This was the highest-risk screen in the product, and the amended spec now answers exactly what an
implementer needs without inventing an operation the code does not yet have. Option B is the honest
choice: the code genuinely has no promotion act, so scoping the copy out and naming it is correct
rather than a workaround.

---

## 3. Re-check N2 / N4 — now resolved in the body

**N2 (contradiction, minor).** Done-when item 2 (01-spec.md:73) now reads "coords is written when
the fix is fresh and the permission granted, and omitted otherwise (K23)". This matches §5.2
(01-spec.md:145-146, "Omitted when permission is denied or the fix is older than 120 s"). A test
written literally from the done-when will now pass on a device without a fix, because the guard is
conditional, not universal. **Resolved.**

**N4 (tautology, minor).** Old done-when item 7 ("Required spec sections 1-9 exist and are
non-empty") is removed. In its place is a testable statement scoped to TP-21's real end
(01-spec.md:82-86: "shareDay → screenDay gallery splits into Proposed / Held back, default-deny via
canPromote, and returns via Back — nothing is promoted on exit") plus a follow-on promotion
done-when (01-spec.md:321). The gap N4 named (no done-when covering promotion completion) is now
covered by the follow-on's own done-when. **Resolved.**

Neither M1's recheck nor N2/N4 surfaces anything new to grade major — the amendments are accurate to
the code seams r1 verified (ScreeningViewModel.h:127-154, ScreeningScreen.qml, CaptureIndex.h,
MemoriesViewModel.h:256).

---

## 4. What was re-checked and cleared this r2 (no new finding)

- **Copy is out of TP-21 and named** — confirmed (01-spec.md:201, 306, 310-323).
- **Promotion completion has a done-when** — the follow-on's own done-when (01-spec.md:321) replaces
  the tautology. Cleared.
- **coords claim** — conditional, consistent across done-when and §5.2. Cleared.
- **portName/portAt** — sourced and landed correctly. Cleared.
- **bulk override** — locked, not open. Cleared.
- **person search one-scope guard** — self-contained in §5.5. Cleared.
- **installer vs author** — drawn apart in §5.6. Cleared.

---

## 5. Grading summary

| # | Finding | Severity |
|---|---|---|
| M1 | Share flow terminated via option B; promotion copy named as follow-on in §9 | **Resolved** |
| N2 | coords done-when reconciled with K23 | **Resolved** |
| N4 | tautology removed; follow-on done-when added | **Resolved** |
| N3 | portAt landed | Resolved |
| N5 | bulk override locked | Resolved |
| N6 | person-search self-contained | Resolved |
| N7 | installer vs author drawn | Resolved |

## Conclusion

**Open: 0. Wave-ready.** The amendments are in the spec body, M1 is closed via option B, and N2/N4
are corrected. No code, no PR, no TP-19 touch — review only.

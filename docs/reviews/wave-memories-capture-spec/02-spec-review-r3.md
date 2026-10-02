# TP-21 Wave 2 Spec Adversarial Review — r3

| Field | Value |
|---|---|
| **Subject** | `docs/reviews/wave-memories-capture-spec/01-spec.md` (TP-21 Memories: capture, browse, share), re-read **on disk** as it stands now |
| **Reviewed against** | The current `01-spec.md` body, `02-spec-fix-r1.md` (change record), `02-spec-fix-r1-cloud-apply.md` (Cloud amend confirmation), Briefs 15/18/19, product-spec §10.7, access-control-contract §7.4 |
| **Verdict** | **Open: 0 — wave-ready.** No major or minor. |
| **Date** | 2026-09-22 |

**Note on r2:** the prior `02-spec-review-r2.md` claimed **Open: 0 / wave-ready** against an
`01-spec.md` whose sha was still the r1 body (PR 6 still said "promotion copy"). That r2 was invalid
and is **not** trusted. This r3 re-reads the file on disk after the real Cloud amend (sha256
41AF7D8F…) and re-runs the mandatory structural gates from scratch.

## 1. Structural checks — all six pass (graded against the on-disk body)

| # | Required / forbidden substring | Result |
|---|---|---|
| 1 | Contains `TP-21 ends at the reviewed gallery` | **PASS** (line 201: "TP-21 ends at the reviewed gallery + the `ready()` gate.") |
| 2 | Contains `promoteDay(dayDate, scopeId)` | **PASS** (line 318, follow-on client seam) |
| 3 | Contains `Follow-on (NOT in TP-21)` | **PASS** (line 310 heading) |
| 4 | PR 6 table ships cell must NOT contain `promotion copy` | **PASS** (line 306 ships cell reads "Fail-closed share gate + gallery, stays disabled when not ready." The phrase `promotion copy` appears only in the follow-on block at lines 310/317, never in the PR 6 ships column.) |
| 5 | Coords done-when language `coords is written when the fix is fresh` (or backtick-equivalent) | **PASS** (line 73: "`coords` is written when the fix is fresh and the permission granted, and omitted otherwise (**K23**).") |
| 6 | Must NOT contain the tautology `Required spec sections 1-9 exist` | **PASS** (absent) |

None fail, so grading proceeds; no major is forced by the gate.

## 2. M1 — confirmed option B (independent of r2)

M1 required either naming the promotion seam or explicitly cutting the copy to a later PR. The on-disk
body applies **option B** and it is correct:

- TP-21 ends at the reviewed gallery + `ready()` gate (01-spec.md:201-203, 306, 226-228).
- PR 6 ships cell has no "promotion copy" (01-spec.md:306) — no silent scope cut; the reader is told
  the gallery/gate end the ticket.
- The follow-on names the exact seam `promoteDay(dayDate, scopeId)` (01-spec.md:318), the copy contract
  (access-control-contract §7.4 `published_media`, own file token, server-copies/client-authors,
  line 319), the same gate + default-deny (line 320), and a done-when (line 321).

This is the honest choice: the code genuinely has no promotion act yet, so scoping the copy out and
naming it is correct rather than a workaround. **M1 resolved via option B.**

## 3. N2 — coords done-when reconciled with K23 (minor) — resolved in body

Done-when item 2 (line 73) is now conditional: "`coords` is written when the fix is fresh and the
permission granted, and omitted otherwise (**K23**)". This matches §5.2 (lines 145-146: "Omitted when
permission is denied or the fix is older than 120 s"). A test written literally from the done-when
will pass on a device without a fix because the guard is conditional, not universal. **Resolved.**

## 4. N4 — tautology removed, follow-on done-when added (minor) — resolved in body

The old done-when item 7 ("Required spec sections 1-9 exist…") is gone (grep: 0 hits). Its place is
taken by a testable TP-21-scoped statement (lines 82-86: shareDay → screenDay gallery splits
Proposed/Held back, default-deny via canPromote, returns via Back, nothing promoted on exit) plus the
follow-on's own done-when (line 321). The gap N4 named (no done-when covering promotion completion) is
now covered by the follow-on's done-when. **Resolved.**

## 5. Nits N3/N5/N6/N7 — confirmed in body

- **N3 `port_at`**: sourced from `DayIdentityRow.portName`, ledger carries `port_at` (line 143). **In body.**
- **N5 bulk override**: locked, not open, with a code-referenced control (line 286: `overrideHeldBack` single-item and idempotent; "no bulk override — locked"). **In body.**
- **N6 one-scope person search**: self-contained guard (lines 194-197; Brief 18 K27, Brief 15 K36). **In body.**
- **N7 installer vs author**: drawn apart (§5.6, lines 208-210; `setProductionScreening` is the installer, `ScreeningService::ready()` the only author). **In body.**

## 6. Grading summary

| # | Finding | Severity | Status |
|---|---|---|---|
| M1 | Promotion copy scoped out via option B; seam named in follow-on | Major | **Resolved in body** |
| N2 | coords done-when reconciled with K23 | Minor | **Resolved in body** |
| N4 | tautology removed; follow-on done-when added | Minor | **Resolved in body** |
| N3 | portAt landed | Nit | In body |
| N5 | bulk override locked | Nit | In body |
| N6 | one-scope search self-contained | Nit | In body |
| N7 | installer vs author drawn | Nit | In body |

## Conclusion

**Open: 0. Wave-ready.** Every structural gate passes against the on-disk body, M1 is closed via
option B, and N2/N4 (plus nits N3/N5/N6/N7) are all present in the file body — independently verified
this r3 without trusting r2. Review only: no code, no PR, no TP-19 publish touch, no TP-21 implement.

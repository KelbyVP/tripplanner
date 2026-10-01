# TP-21 Wave 2 Spec Fix r1 — Applied (M1 option B + nits)

| Field | Value |
|---|---|
| **Subject** | `docs/reviews/wave-memories-capture-spec/01-spec.md` (TP-21 Memories: capture, browse, share) |
| **Source** | `02-spec-fix-r1.md` (option B), `02-spec-review-r1.md` (M1/N2/N3/N4/N5/N6/N7) |
| **Scope** | Spec only. No code, no PR, no QML/C++, **no TP-19** touch. |
| **Date** | 2026-09-22 |

The option (B) fix note is now verified as landed **in the body of `01-spec.md`** — not just
described in the fix note. Each checklist item below quotes the amended `01-spec.md` (with line
references) proving the edit. The prior fix note (`02-spec-fix-r1.md`) is left untouched as the
change record; this note is the apply-confirmation.

---

## Checklist (each with a quoted line from the amended `01-spec.md`)

1. **M1 option (B)** — §5.6 share flow ends at the Screening gallery + `ready()` gate; no
   promote/confirm act in TP-21.
   - `01-spec.md:201` — "**TP-21 ends at the reviewed gallery + the `ready()` gate.**"
   - `01-spec.md:226` — "6. **Exit:** the gallery returns via `Back` (…) On TP-21 nothing is
     promoted on exit; the day stays in the personal scope. The promotion act is the follow-on in §9."
   - `01-spec.md:203` — "later ticket will use is sketched in §9 so nothing is re-derived."

2. **§9 PR 6 ships column** must not say "promotion copy"; scope is gate + gallery only.
   - `01-spec.md:306` — ships column reads "**Fail-closed share gate + gallery, stays disabled
     when not ready.**" (no "promotion copy").

3. **Named follow-on TP** stated for `promoteDay(dayDate, scopeId)` / access-control §7.4
   `published_media` copy.
   - `01-spec.md:310` — "**Follow-on (NOT in TP-21): Memories promotion copy**"
   - `01-spec.md:318` — "**Client seam** | `promoteDay(dayDate, scopeId)` on `ScreeningViewModel`
     or `MemoriesViewModel`, operating on the day's `Proposed` (+ overridden `Held back`) rows, each
     confirmed by `CaptureIndex::canPromote(id)`."
   - `01-spec.md:319` — "Access-control-contract §7.4: the promotion **copies** into
     `published_media` (T1); the copy carries its own file token."

4. **N2** — done-when coords claim reconciled with K23.
   - `01-spec.md:73` — "`coords` is written when the fix is fresh and the permission granted, and
     omitted otherwise (**K23**)."

5. **N4** — tautological done-when removed; testable gallery end + follow-on promotion statement
   added.
   - `01-spec.md:82-86` item 6 now carries the testable share end ("shareDay → screenDay gallery
     splits into Proposed / Held back … returns via Back — nothing is promoted on exit").
   - `01-spec.md:87-89` item 7 replaces the tautology with the follow-on statement (below).
   - `01-spec.md:321` — follow-on done-when: "A screened day's proposed (+ overridden) set can be
     promoted to a named scope, and each promoted copy carries its own file token…"

6. **N3 (portAt), N5 (bulk override locked), N6 (person-search self-contained), N7 (installer vs
   author)** applied.
   - **N3** `01-spec.md:142` — "`port_at` sourced from `DayIdentityRow.portName` (the ledger
     carries `port_at`, not `portName`; CaptureIndex.h:38)."
   - **N5** `01-spec.md:286` — "**no bulk override — locked** (matches the code:
     `overrideHeldBack` is single-item and idempotent) | No — locked".
   - **N6** `01-spec.md:196` — "Person search reads **one scope's matches and one scope's media**
     — results never merge across scopes, so a face match cannot report a person appearing in a
     scope the searcher cannot open (**Brief 18 K27**, **Brief 15 K36**)."
   - **N7** `01-spec.md:208` — "`ScreeningService::ready()` is the **only author** of
     `shareDayEnabled`; `setProductionScreening` (MemoriesViewModel.h:256) is the composition-root
     *installer*, not a second opinion (§6 rule 2)."

---

## Confirmation

All six checklist items are true in the file body of `01-spec.md` (lines quoted above), and this
apply note exists. No QML/C++ product edits were made; TP-19 publish/verify is untouched.

**Done.**

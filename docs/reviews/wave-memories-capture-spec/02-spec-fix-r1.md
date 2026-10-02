# TP-21 Wave 2 Spec Fix — r1

| Field | Value |
|---|---|
| **Subject** | `docs/reviews/wave-memories-capture-spec/01-spec.md` (TP-21 Memories: capture, browse, share) |
| **Resolves** | MAJOR **M1**; MINOR **N2**, **N4**; nits **N3**, **N5**, **N6**, **N7** |
| **Approach** | Review option **(B)**: promotion copy is cut out of TP-21 into a named follow-on. The gallery + `ScreeningService::ready()` gate is the TP-21 end; the shared-scope copy is a later, explicitly named ticket. |
| **Date** | 2026-09-22 |

## What changed and why

**M1 (major) — the share flow now terminates with a named end, and the copy is a named follow-on.**
Verified against the built seams: the gallery `ScreeningViewModel` exposes `screenDay` /
`screenAll` / `clear` / `overrideHeldBack` / `undoOverride` and a single way out, `backLabel`
(ScreeningViewModel.h:127-154); `ScreeningScreen.qml` returns only via `backRequested`
(ScreeningScreen.qml:18,62). There is no promote/confirm anywhere on the client, and the
`published_media` / trip-scope copy (access-control-contract §7.4, T1) is server-side work the
client would still have to author. Rather than invent an operation the code does not yet have,
option (B) is applied:

- §5.6 is rewritten so the flow ends at the reviewed gallery — the day is screened, split into
  `Proposed` / `Held back`, override is available one item at a time, and the traveler leaves via
  `Back`. No act promotes on TP-21.
- §9 PR 6's scope is narrowed to the gate + gallery: `shareDay` → `screenDay` gallery,
  `canPromote` / `setScreenVerdicts`, default-deny, gate on `ScreeningService::ready()`. The word
  "promotion copy" is struck from the PR's ships column.
- A new line in §9 (and a named follow-on) makes the copy an explicit, separate TP so it is not a
  silent scope cut and an implementer never re-derives the contract. The follow-on names the
  seam the review asked for (M1 option A's shape): a `promoteDay(dayDate, scopeId)` on the gallery
  or Memories VM driving `CaptureIndex::canPromote` over the day's `Proposed` (+ overridden)
  rows, the access-control §7.4 copy into the target scope, and its own file token.

**N2 — done-when coords claim reconciled with K23.** Item 2 no longer asserts `coords` on every
take; it says "`coords` when the fix is fresh and permission is granted, omitted otherwise" so a
gate written literally does not fail on a device without a fix.

**N4 — the tautology is gone and promotion completion is testable.** Item 7 (doc asserts its own
existence) is removed. It is replaced with a testable share statement scoped to TP-21's end (the
gallery reaches a reviewed day and returns) plus a follow-on promotion statement, so the 
promotion-completion gap M1 named is covered without claiming the copy lands in TP-21.

**N3 — `portName` → `portAt`.** §5.2 now says `setDayStamp` sources `DayIdentityRow.portName`
and lands it in the ledger's `port_at` field (`CaptureIndex.h:38`), since no `portName` field
exists on `CaptureRecord`.

**N5 — "no bulk override" is locked, not open.** The §8 risk table's "Override becomes a habit"
row no longer invites Kelby to revisit bulk override; it is marked locked (matching the code and
§5.6's never-argue-twice), so PR 6 is not planned against a revisable policy.

**N6 — the person-search guard is now self-contained.** §5.5 states that search reads the one
scope's matches and the one scope's media, so a merged face match cannot leak a row from a scope
the searcher cannot open, without requiring the reader to open Brief 18 K27.

**N7 — installer vs author line drawn.** §6 rule 2 and §4 now note `setProductionScreening`
(MemoriesViewModel.h:256) is the composition-root *installer* and `ScreeningService::ready()`
remains the *only author* of `shareDayEnabled`; the null-check is not a second opinion.

No product code was touched. TP-19 publish/verify is untouched.

## Files
- `docs/reviews/wave-memories-capture-spec/01-spec.md` — amended in place (wave convention).
- `docs/reviews/wave-memories-capture-spec/02-spec-fix-r1.md` — this change note.

## Done-when status
- [x] M1 resolved via option (B): the copy is cut out of TP-21 and named as a follow-on.
- [x] N2, N4 fixed; N3, N5, N6, N7 applied.
- [x] Both files exist; no QML/C++ product edits; no invented diary events.

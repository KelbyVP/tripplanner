# Memories UX Wave — Plan (01-plan.md)

**Kind:** research / plan. **No QML or C++ behavior changed in this job.** This report
records, for each finding 1–20, which governing document (after this wave's doc
amendments on `fix/memories-ux-0627`) owns the rule, whether the old living plan or the
adversarial review wins, and which implement step owns it. Findings 17, 18, 19 have no
implement job. The amendments live in `docs/awt-memories-capture-v2-spec.md` (the living
plan for this wave) with short supersede notes on the conflicting K-rows in
`docs/design-brief-15-capture.md` and `docs/design-brief-18-memories.md`.

**Doc edits committed and pushed** on `fix/memories-ux-0627` (tip `5d84886a`, a fast-forward
create off `origin/fix/memories-grid-0622` at `b0aa8015`): the dated amendment table and
body notes in `docs/awt-memories-capture-v2-spec.md`, plus short supersede notes on
`docs/design-brief-15-capture.md` **K18** and `docs/design-brief-18-memories.md` **K17**.
The report lives in the main working tree (`docs/reviews/memories-ux-wave/01-plan.md`) and
is not committed. No QML or C++ file was touched.

## Finding-by-finding decisions

Each row: **governing doc** (after this wave's edits) · old-plan-vs-review · implement step.

| # | Governing doc (after edit) | Followed | Implement step |
|---|---|---|---|
| 1 | `awt-memories-capture-v2-spec.md` (amended §3) · supersede note on Brief 18 K17 | Review | 1 |
| 2 | `awt-memories-capture-v2-spec.md` (amended §6.1) · supersede note on Brief 15 K18 | Review | 2 |
| 3 | `awt-memories-capture-v2-spec.md` (amended §6.1) · supersede note on Brief 15 K18 | Review | 2, 3 |
| 4 | `awt-memories-capture-v2-spec.md` (amended table) · Brief 15 K37 (follow) · Brief 18 K20 (follow) | Mixed: review wins on landing/privacy-bind/Add photos; old plan on K37 private storage and K20 closed import sheet | 4 |
| 5 | `awt-memories-capture-v2-spec.md` (amended table) | Review | 3, 5 (no own job) |
| 6 | `awt-memories-capture-v2-spec.md` (amended §6.4) · Brief 18 detail sheet | Review | 5 |
| 7 | `awt-memories-capture-v2-spec.md` (amended table) | Review | 5 |
| 8 | `awt-memories-capture-v2-spec.md` (amended table) · trash/`backLabel` | Review | 6 |
| 9 | `awt-memories-capture-v2-spec.md` (amended table) · Brief 15 K18 (removed camera mode words) · tests (must change) | Review wins on `libraryLabel`/shape/tap areas/mode words; old plan kept on distinct take verbs | 7 |
| 10 | `awt-memories-capture-v2-spec.md` (amended table) · Brief 18 K20 (closed import sheet, follow) · Brief 15 K18 (Today hold-to-talk removed) | Mixed: old plan on closed import sheet; review wins on tray and Today camera photo-only | 8 |
| 11 | `awt-memories-capture-v2-spec.md` (amended table) · `MemoriesViewModel.cpp` `captionLabel` = "Add a label" | Review | 5 |
| 12 | `awt-memories-capture-v2-spec.md` (amended table) | Review | 5 |
| 13 | `awt-memories-capture-v2-spec.md` (amended table) · supersedes Brief 15 K18's second voice gesture | Review | 8 |
| 14 | `awt-memories-capture-v2-spec.md` (amended table) | Review | 2 |
| 15 | `awt-memories-capture-v2-spec.md` (amended table) | Review | 2, 3 |
| 16 | `awt-memories-capture-v2-spec.md` (amended table) · day header | Review | 1 |
| 17 | `awt-memories-capture-v2-spec.md` §6.6 (share fail-closed, kept) | Review — **no implement job** | — |
| 18 | Brief 18 K27 (person search) superseded | Review — **no implement job** | — |
| 19 | Brief 27 voyage-stats (not embedded) | Review — **no implement job** | — |
| 20 | `awt-memories-capture-v2-spec.md` (amended §6.1) · Brief 15 K18 | Review | 3 |

## The living-plan amendments (what changed)

`docs/awt-memories-capture-v2-spec.md` gained a dated 2026-06-27 amendment block (table
mapping every finding to old-plan-vs-review and the implement step) plus body notes on §3
and §6.1 and §6.4. The supersede notes on Brief 15 K18 and Brief 18 K17 point back to that
block. Word budget stays 24; every new sentence is a `MemoriesViewModel` bind registered
in `client/tools/word_budget_check.py`, never a QML literal.

## Findings 17–19 (no implement job)

- **17:** Share stays off the grid until a future gallery shows the pictures. Do **not** add
  the sentence "Screening is not ready." (the `shareDayBlockedLine` bind stays off the grid).
- **18:** Person search stays off the library. **Enroll** stays off the library.
- **19:** Voyage stats stay off the library. Do **not** embed the Brief 27 card.

## Verification

The three doc edits were made on the branch worktree and committed (`5d84886a`), then
fast-forward pushed to `origin/fix/memories-ux-0627` (no force). No QML or C++ behavior was
changed, so no Qt UI tests were run; this is a research job and the word-budget count was
not touched.

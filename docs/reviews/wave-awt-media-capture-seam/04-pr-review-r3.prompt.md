# 04-pr-review-r3 — adversarial re-review of r3-revised media-seam PR drafts

## Read
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\03-pr-drafts.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\04-pr-review-r2.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md (read-only; do NOT edit)

## Hash gate (hard)
Before reviewing, compute sha256 of `03-pr-drafts.md`. It MUST equal:
`42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035`
If it does not match, stop, write the mismatch into ResultPath, and do not invent a review of stale text.

## Scope
Adversarial re-review of the **r3-revised** drafts. Focus: is **P3** from `04-pr-review-r2.md` / job `j_01M3BWANQ7K7B9YBESEQFJW99H` closed in the drafts text?

### P3 must be closed (Ren option a — own in PR 3; do NOT accept deferral to PR 6)
- Marker `capture exif splice failed; committing raw` emission owned by a named PR (expected: PR 3).
- Session-side path so the pin is satisfiable (not source-side silent-only; tip has no marker and no session-side splice handling).
- PR 3 touches / test plan / §6.1 / §2.6 row-5 mapping updated so an implementer can make the pin green.
- P1 and P2 closures from r1/r2 must survive verbatim.
- Spec must **not** reopen.

Optional: confirm the two r2 nits were swept (named voice/video stop-refusal marker tests; PR 3 branch title surfaces the production markers).

## Attack
Same five vectors as r1/r2 where still relevant: stack order wrong, picture/video/voice coupling, missing tests, dual stacks, scope creep — weighted on whether the P3 unsatisfiability hole remains (marker promised by pin/map but owned by no PR).
Classify major vs nit. Write ResultPath.

## Hard locks
- Do NOT reopen or edit `01-spec.md` (stays CLOSED, sha256 `3d6a7a88…`).
- Do NOT write `05-implement` or any implement artifact.
- Do NOT File further Door jobs.
- Do NOT File Door 03-pr-drafts-r3.
- Hold PR #102.
- No `assigned_model` / `prefer=*`.

## ResultPath
D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\04-pr-review-r3.md

Succeed when ResultPath exists.
End with: FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE

# 04-pr-review-r2 — adversarial re-review of revised media-seam PR drafts

## Read
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\03-pr-drafts.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\04-pr-review-r1.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md (read-only; do NOT edit)

## Hash gate (hard)
Before reviewing, compute sha256 of `03-pr-drafts.md`. It MUST equal:
`10b47a1b1883720c5702f68cc34bad7257961762f0d6cb25d12adf747fa0393f`
If it does not match, stop, write the mismatch into ResultPath, and do not invent a review of stale text.

## Scope
Adversarial re-review of the **r2-revised** drafts. Focus: are **P1** and **P2** from `04-pr-review-r1.md` / job `j_01M3BTCN00V35AAGG8GH943EAP` closed in the drafts text?

### P1 must be closed
- Refusal-marker `capture take refused kind=…` emission assigned to a named PR (expected: PR 3).
- Outcome-3 state restore decided: tip-faithful `kDenied` pin (spec "restore prior state" deferred; do NOT reopen `01-spec.md`).

### P2 must be closed
- PR 3 has FakeMediaSource knob (`retryStill` true for non-photo) + named video AND voice stalled-take tests (no still re-request; abort at backstop with §2.6 row-2 wording/marker).
- PR 2 updates :184–185 pin message in same commit that drops L2 guard; quotes real pin `"m_saveKind == kPhoto ? 150 : 300"` (not `"m_saveTicks < 300"`).

Nits 1–6 from r1 are optional to re-check (swept opportunistically in r2).

## Attack
Same five vectors as r1 where still relevant: stack order wrong, picture/video/voice coupling, missing tests, dual stacks, scope creep — but weighted on whether P1/P2 holes remain.
Classify major vs nit. Write ResultPath.

## Hard locks
- Do NOT reopen or edit `01-spec.md`.
- Do NOT write `05-implement` or any implement artifact.
- Do NOT File further Door jobs.
- Hold PR #102.

## ResultPath
D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\04-pr-review-r2.md

Succeed when ResultPath exists.
End with: FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE
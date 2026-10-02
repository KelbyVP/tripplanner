# 02-spec-review-r4 - adversarial re-review after fix-r3 (hash-gated)

## Context
- Reviews r2 and r3: **0 of 6 majors closed**; fix-r1 and fix-r2 left no trace.
- Overnight watch deleted `01-spec.md` before fix-r3 and kept baseline at `01-spec-pre-fix-r3.md` (SHA256 `3933C224434133319489EE9B6804B89157D29F4A9522CFE9B0E8F7BEB328C95F`) so a silent no-op cannot Door-succeed on a pre-existing file.

## Read (required)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec-pre-fix-r3.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r3.md
- Re-measure contested cites from working tree + `feat/awt-memories-post-save-empty` (do not trust prior line numbers).

## Job
Adversarial re-review. Write ResultPath.

### Hard fail (do not score majors if any of these fail)
1. `01-spec.md` missing or empty.
2. SHA256 of `01-spec.md` equals `3933C224434133319489EE9B6804B89157D29F4A9522CFE9B0E8F7BEB328C95F` (byte-identical to pre-fix) — verdict **NO-OP AGAIN**.
3. Missing end marker `FL_AWT_MEDIA_SEAM_SPEC_FIX_R3_DONE`.
4. Missing Fix-r3 change log with M1–M6 bullets.

### Then
For each Major M1–M6: OPEN or CLOSED with fresh measurement (cite current lines). Nits optional. Verdict line: `N of 6 majors closed`.

If all six closed: say wave may advance to `03-pr-drafts`. If any open: list the exact text still wrong; do not invent a new fix ticket (overnight watch files that).

End with: `FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R4_DONE`

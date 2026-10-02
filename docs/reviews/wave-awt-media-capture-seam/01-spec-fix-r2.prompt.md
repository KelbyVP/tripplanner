# 01-spec-fix-r2 - ACTUALLY revise media capture seam spec (r1 fix left no trace)

## Critical context (read first)
- `02-spec-review-r2.md` verdict: **0 of 6 majors closed**. Meta-finding: fix-r1 left no trace — every flagged passage in `01-spec.md` is word-for-word unchanged; result marker is still `FL_AWT_MEDIA_SEAM_SPEC_DONE` (not FIX). Do not claim success without real edits.
- Re-measure cites from working tree and from `feat/awt-memories-post-save-empty` (code tip `ae313142`; branch tip may be `5ab15c3f`). Do not trust prior line numbers.

## Read (required)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r1.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r2.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\00-brief.md (may be absent; note honestly)

## Job
**Overwrite** `01-spec.md` in place so every **Major** M1–M6 from review-r1/r2 is closed. Proof of work: the text of each flagged passage must change; nits may be fixed when cheap; do not expand scope past the brief / six must-define items.

### Must close
- **M1** Exhaustive kind-leg inventory in the common spine; each allowed or migrated; rescue kind-test not left as unsanctioned leakage.
- **M2** Red-first restated as red-against-mutation (achievable), not red-against-base that already passes.
- **M3** Third parking leg (false + not parked) + harvest/commit failure truth table with done-when tests (empty takePending, empty poster, 0 duration, relocation failure) — take never vanishes without a sentence.
- **M4** Mid-recording Close asymmetry (video discard vs voice refuse) in lifecycle table + device pass; sentence policy explicit.
- **M5** Done-when checkboxes that actually close PR 5 device items, rebase/base re-measure, named kind-table artifact, asymmetry recorded in wave report.
- **M6** Resolve §5 fourth-kind / MediaSource interface-evolution contradiction; phase tags + failing-behavior tests as review Fix asks.

## Non-goals
No product code edits. No MediaStore/gallery export. No Spark model changes. No surprise channel publish. No draft PR open/merge.

## Self-check before finishing
1. `Select-String` / diff: at least the six major passages differ from the pre-fix file.
2. Result file ends with exactly: `FL_AWT_MEDIA_SEAM_SPEC_FIX_R2_DONE`
3. Do not end with `FL_AWT_MEDIA_SEAM_SPEC_DONE` alone — that marker means the fix failed again.

## Output
Overwrite ResultPath with the revised full spec.

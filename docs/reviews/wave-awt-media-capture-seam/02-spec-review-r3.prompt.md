# 02-spec-review-r3 - adversarial re-review after 01-spec-fix-r2

## Read
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md (must show fix-r2 edits; marker FL_AWT_MEDIA_SEAM_SPEC_FIX_R2_DONE)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r1.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r2.md (prior: 0/6 majors closed; fix left no trace)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\00-brief.md

## Attack
Same dimensions as r1/r2: missing done-when, hand-wavy interface, picture-only leakage, video/voice half-specs, silent failure paths, test gaps, scope creep (MediaStore), unsafe defaults, dual stacks vs evolving MediaSource.
Re-measure load-bearing cites. Confirm each prior Major M1–M6 is closed or still open.
If the spec is still word-for-word unchanged from r2's baseline, say so first and keep all majors OPEN.

## Output
Write findings to ResultPath. Classify **major** vs **nit**. Succeed when the file exists, including a clean "no major issues" review if clear.
End with: FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R3_DONE

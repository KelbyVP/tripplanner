# 02-spec-review-r2 — adversarial re-review after 01-spec-fix-r1

## Read
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec.md (post fix-r1)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r1.md (prior majors M1–M6)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\00-brief.md

## Attack
Same dimensions as r1: missing done-when, hand-wavy interface, picture-only leakage, video/voice half-specs, silent failure paths, test gaps, scope creep (MediaStore), unsafe defaults, dual stacks vs evolving MediaSource.
Re-measure load-bearing cites. Confirm each prior Major is closed or still open.

## Output
Write findings to ResultPath. Classify **major** vs **nit**. Succeed when the file exists, including a clean "no major issues" review if clear.
End with: FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R2_DONE

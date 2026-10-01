# 02-spec-review-hand — adversarial review after Cody hand rewrite

## Hard gates (any fail → verdict NO-OP / incomplete; do not soft-pass)
1. `01-spec.md` exists and is non-empty.
2. SHA256 of `01-spec.md` MUST equal `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` (Cody hand rewrite). Must NOT equal baseline `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f`.
3. File must contain `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE` and a Change log naming M1–M6.
4. Re-score M1–M6 from `02-spec-review-r1.md` against the NEW text. For each major: CLOSED with cite, or still OPEN with exact remaining gap.

## Attack
Same axes as r1: kind-leg inventory, mutation-red for pins, parking trio + failure table, recording Close, done-when/device checkbox honesty, fourth-kind / MediaSource verb evolution.

## Output
Write findings to ResultPath. Classify major vs nit. Succeed when the file exists (including clean "no major issues").
If any of M1–M6 remain OPEN as major: say so clearly — filer must STOP (no auto fix job).
End with: FL_AWT_MEDIA_SEAM_SPEC_REVIEW_HAND_DONE

# 02-spec-review-hand-r2 - adversarial review after Cody hand rewrite + Spark sync

## Sync gate (do this FIRST; fail closed)
1. Measure SHA256 of `docs/reviews/wave-awt-media-capture-seam/01-spec.md` with `sha256sum` on THIS project_exec tree (`/home/kelby/projects/TripPlanner`).
2. MUST equal `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` (Cody hand rewrite).
3. Must NOT equal baseline `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f`.
4. File must contain `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE` and a Change log naming M1-M6.
5. If any sync gate fails: verdict NO-OP / incomplete; STOP; do not soft-pass. Write that clearly to ResultPath.

## Hard gates after sync PASS
Re-score M1-M6 from `02-spec-review-r1.md` against the NEW text. For each major: CLOSED with cite, or still OPEN with exact remaining gap.

## Attack
Same axes as r1: kind-leg inventory, mutation-red for pins, parking trio + failure table, recording Close, done-when/device checkbox honesty, fourth-kind / MediaSource verb evolution.

## Output
Write findings to ResultPath. Classify major vs nit. Succeed when the file exists (including clean "no major issues").
If any of M1-M6 remain OPEN as major: say so clearly - filer must STOP (no auto fix job).
End with: FL_AWT_MEDIA_SEAM_SPEC_REVIEW_HAND_DONE

Context: prior `02-spec-review-hand` was a false NO-OP caused by Dad2023↔Spark sync skew (Spark still had baseline). Hand rewrite was scp'd to Spark and hash-proven before this refile. Do not treat archived `02-spec-review-hand-r1-skew-noop.md` as the current review.

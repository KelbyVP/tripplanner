# 02-spec-review-m1-narrow - targeted re-review of §3.2 / §3.2b only (M1)

## Sync gate (fail closed)
1. `sha256sum docs/reviews/wave-awt-media-capture-seam/01-spec.md` on THIS project_exec tree MUST equal `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504`.
2. Must NOT equal prior hand-rewrite `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` or baseline `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f`.
3. File must contain `FL_AWT_MEDIA_SEAM_SPEC_M1_NARROW_PATCH` and L7-L10 rows.
4. If sync gate fails: verdict NO-OP / incomplete; STOP.

## Scope (targeted)
Re-score **M1 only** against the NEW §3.2 / §3.2b text. Do **not** reopen M2-M6 unless the patch regresses them (say so if so).

Hand-r2 residual to close:
- Five spine branches inventoried as L7-L10: `commitTake` :326/:398-409, :434-438; `finishHarvest` :580; `closeCamera` :645.
- §3.2b video-commit law cites L3+L7 (L3 toast-only).
- §3.2 end-state sentence lists post-PR-2 intentional legs honestly.

For M1: CLOSED with cites, or still OPEN with exact remaining gap.

## Output
Write findings to ResultPath. If M1 remains OPEN as major: say clearly - filer must STOP (no auto fix). Succeed when the file exists.
End with: FL_AWT_MEDIA_SEAM_SPEC_REVIEW_M1_NARROW_DONE

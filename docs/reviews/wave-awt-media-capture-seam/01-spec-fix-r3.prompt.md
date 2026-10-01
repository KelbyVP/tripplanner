# 01-spec-fix-r3 - WRITE a real revised seam spec (r1+r2 were silent no-ops)

## Why this round is different (read first)
- `02-spec-review-r2.md` and `02-spec-review-r3.md` both verdict **0 of 6 majors closed**.
- Meta: fix-r1 and fix-r2 both Door-succeeded while leaving `01-spec.md` byte-identical (marker stayed `FL_AWT_MEDIA_SEAM_SPEC_DONE`). Root cause: ResultPath pointed at an already-large file, so close-out treated the pre-existing file as success without any edit.
- Overnight watch **deleted** `01-spec.md` before this job. Baseline is only at `01-spec-pre-fix-r3.md` (SHA256 `3933C224434133319489EE9B6804B89157D29F4A9522CFE9B0E8F7BEB328C95F`, 26982 bytes). If you do not write ResultPath, this job **fails** (missing result). That is intentional.

## Read (required)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\01-spec-pre-fix-r3.md  (the unbroken baseline)
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r1.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r2.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\02-spec-review-r3.md
- D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\00-brief.md (may be absent; note honestly)
- Re-measure cites from working tree and from `feat/awt-memories-post-save-empty` (code tip `ae313142`; branch tip may be `5ab15c3f`). Do not trust prior line numbers.

## Job
**Create** ResultPath `01-spec.md` as a full revised seam spec that closes every Major M1-M6 from review-r1/r2/r3. Proof of work is required — see Self-check.

### Must close (same six; r3 re-confirmed open)
- **M1** Exhaustive kind-leg inventory in the common spine; each allowed or migrated; rescue kind-test not left as unsanctioned leakage.
- **M2** Red-first restated as red-against-mutation (achievable), not red-against-base that already passes.
- **M3** Third parking leg (false + not parked) + harvest/commit failure truth table with done-when tests (empty takePending, empty poster, 0 duration, relocation failure) — take never vanishes without a sentence.
- **M4** Mid-recording Close asymmetry (video discard vs voice refuse) in lifecycle table + device pass; sentence policy explicit.
- **M5** Done-when checkboxes that actually close PR 5 device items, rebase/base re-measure, named kind-table artifact, asymmetry recorded in wave report.
- **M6** Resolve §5 fourth-kind / MediaSource interface-evolution contradiction; phase tags + failing-behavior tests as review Fix asks.

Near the top of the revised spec, include a short **Fix-r3 change log** with one bullet per major stating what text changed (section + one-line summary). Review-r4 will fail the round if that log is missing or generic.

## Non-goals
No product code edits. No MediaStore/gallery export. No Spark model changes. No surprise channel publish. No draft PR open/merge. Do not restore the pre-fix text unchanged.

## Self-check before finishing (all required)
1. ResultPath exists and is a full markdown spec (not a stub note).
2. SHA256 of ResultPath **differs** from `3933C224434133319489EE9B6804B89157D29F4A9522CFE9B0E8F7BEB328C95F`.
3. File ends with exactly: `FL_AWT_MEDIA_SEAM_SPEC_FIX_R3_DONE`
4. Do **not** end with `FL_AWT_MEDIA_SEAM_SPEC_DONE` alone — that marker means another no-op.
5. Fix-r3 change log present with M1–M6 bullets.

## Output
Write the revised full spec to ResultPath only.

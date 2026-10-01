# 07-video-adapter - follow-on after picture+seam 06 CLEAR (brief step 3)

## Clearing gate
- 06-code-review job `j_01M3C4R0P1B4S2ZH2530F5DTYQ` succeeded with **0 majors, 6 non-blocking nits**.
- Marker: `FL_AWT_MEDIA_SEAM_CODE_REVIEW_DONE` in `06-code-review.md`.
- Picture seam stack (PRs 1-5) landed on spark; tips from 05/06: `60d4340b` / `e2520488` / `8b5381c5` / `71835722` / `644a298d` on base `feat/awt-memories-post-save-empty` @ `5ab15c3f`.
- Spec stays CLOSED. Do not reopen or edit `01-spec.md`.

## Read (required)
- `docs/reviews/wave-awt-media-capture-seam/01-spec.md` (read-only)
- `docs/reviews/wave-awt-media-capture-seam/03-pr-drafts.md` section **4. Follow-on PRs** — **PR 6 only**
- `docs/reviews/wave-awt-media-capture-seam/05-implement.md`
- `docs/reviews/wave-awt-media-capture-seam/06-code-review.md`
- `docs/reviews/wave-awt-media-capture-seam/wave-report.md` (append device/video notes here; do not claim Kelby device pass)

## Hash gate (hard)
Before implementing, compute sha256:
- `03-pr-drafts.md` MUST equal `42bd004ee316df973f25b077aada1c82d8bb20c49d2e1d34e2e335ab0c2f5035`
- `01-spec.md` MUST equal `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504`
- `06-code-review.md` MUST contain `FL_AWT_MEDIA_SEAM_CODE_REVIEW_DONE` and report **0 majors**
If a hash/marker mismatches, stop, write the mismatch into ResultPath, and do not invent work against stale text.

## Do (PR 6 only — video adapter completion)
Per drafts §4 PR 6:
- Branch: `feat/awt-capture-seam-6-video-adapter` stacked on PR 5 tip `644a298d` (do not rebase onto master; #102 still HOLD).
- Commit style: `awt capture seam: video adapter completion`
- Video rides the PR-2 field-driven commit end to end; complete any video kind-table / session / source gaps that are **already specified** and proven by existing pins or a concrete Impl hole.
- Touch only as drafts allow: `CaptureKindTable.h`, `CaptureSession.cpp`, `QtMediaSource.{h,cpp}` **only if an impl gap is proven**, `tst_capture_video.cpp`; append video evidence to `wave-report.md`.
- New verbs only via the entry rule (default-false). No raw spine `kind ==` reintroduction (static check 1k must stay green). No per-kind class split. No import/permission surface edits (§5 non-goals).
- Tests first; mutation-red for any new production behavior. Named suites green on the stacked tip.
- **§7 decision 2** (video Close-mid-recording sentence): **only if Kelby already ruled it in writing in these review docs**. If not ruled, leave behavior as-is and record that in the result — do not invent product wording overnight.
- Do **not** implement PR 7 (voice) in this job.

## Carry non-blocking nits from 06 (optional, only if they land cleanly inside PR 6 scope)
- Nit 1: disclose PR 2 log-line reword in any video PR body notes if you touch related harvest logs.
- Nit 3: session-side orphan-temp delete after `commitFile` failure is a PR 6/7 candidate — take it **only** if it stays session-side and preserves index law (`commitFile` never deletes caller's source).
Otherwise leave nits for desk PR bodies.

## Hard locks
- Do NOT edit `01-spec.md`.
- Do NOT merge or publish PR #102 (remains draft / held); do not move its tip.
- Do NOT File further Door jobs from this run (no voice job from here).
- No `assigned_model` / `prefer=*`.
- Do NOT open GitHub draft PRs from this box if `gh` is absent — same desk-side PR ops as 05.
- Do NOT claim Kelby device pass.

## ResultPath
`docs/reviews/wave-awt-media-capture-seam/07-video-adapter.md`
(Windows mirror: `D:\Projects\TripPlanner\docs\reviews\wave-awt-media-capture-seam\07-video-adapter.md`)

Succeed when ResultPath exists with branches/tips, tests, and what was intentionally deferred.
End with: FL_AWT_MEDIA_SEAM_VIDEO_ADAPTER_DONE
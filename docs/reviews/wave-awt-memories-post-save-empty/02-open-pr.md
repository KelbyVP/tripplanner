# wave-awt-memories-post-save-empty — 02 open PR

Date: Fri Sep 25 2026 (PT). Box: spark (`/home/kelby/projects/TripPlanner`, Linux aarch64).

## Outcome (one line)

Branch `feat/awt-memories-post-save-empty` is **pushed to origin** at code tip `ae313142`
(exactly 1 commit on `origin/master` `1ef2edef` = 0.6.13) — but the **draft PR could not be
opened from this box**: no `gh`, no HTTPS token, unauthenticated GitHub API 404s the private
repo, and spark has no route to Dad2023 (where `gh` exists). Everything else the PR needs —
exact title, body, and the one-paste command — is below. This report rides the branch as a
docs-only commit per house convention (cf. post-capture-hang `ca95bec0`).

## Branch + push proof

- Branch: `feat/awt-memories-post-save-empty`. Code tip (implement commit)
  `ae313142b23ffe5909c5deb5659b7b77657d5ad8` — "awt memories post-save empty: one bounded
  still re-request before the backstop, rendered toasts, direct memories refresh".
- Base re-verified: `git merge-base` with `origin/master` = `1ef2edef222bcb05b01de674a2b8b340359b5b83`
  (0.6.13); `git rev-list --count 1ef2edef..branch` = 1. Diff: 15 files, +514/−3, including
  `docs/reviews/wave-awt-memories-post-save-empty/01-implement.md` on the branch.
- Push proof (from spark, straight to origin):
  ```
  To github-tripplanner:KelbyVP/tripplanner.git
   * [new branch]        feat/awt-memories-post-save-empty -> feat/awt-memories-post-save-empty
  ```
  GitHub answered with the create-PR URL:
  `https://github.com/KelbyVP/tripplanner/pull/new/feat/awt-memories-post-save-empty`
- Post-push `git ls-remote origin`:
  ```
  ae313142b23ffe5909c5deb5659b7b77657d5ad8  refs/heads/feat/awt-memories-post-save-empty
  1ef2edef222bcb05b01de674a2b8b340359b5b83  refs/heads/master
  ```
  Master untouched — no force-push anywhere, nothing merged, no version bump.

## Deviation from the job text (step 1)

Step 1 read "On Dad2023 TripPlanner clone: fetch spark, check out …, push to origin." spark
cannot reach Dad2023 (`~/.ssh/config` has only spark@127.0.0.1, spark-b-cx7@10.200.0.2 and
GitHub aliases; `~/projects-fleet/machines.toml` lists only spark-a/spark-b), and the branch
already lived on spark — so the equivalent was done from spark: the branch was pushed to
origin under the same name as a fast-forward new branch. Nothing on Dad2023 was touched; the
Dad-side `fetch spark` + checkout remains available to Kelby whenever needed.

## PR — blocked here, ready to paste from Dad2023

Blocker evidence (all measured just now):

- `gh` is not installed on spark (nothing at `/usr/bin/gh`, `/usr/local/bin/gh`, snap,
  `~/go/bin`; no `hub`). Also absent on spark-b (`ssh spark-b-cx7 'command -v gh'` → nothing).
- No `~/.config/gh`, no `~/.netrc`, no `~/.git-credentials`, no `GITHUB_TOKEN` in the env.
- `curl https://api.github.com/repos/KelbyVP/tripplanner` and `…/pulls` → **HTTP 404**
  (private repo, unauthenticated). The credentials that work here are SSH deploy keys
  (`tripplanner_ro` — it just pushed the branch; `fleet_ro` / `spark-fleet-write` — other
  repos), and an SSH key cannot call the REST API.
- `.github/workflows/ci.yml` only *reacts* to `pull_request`; nothing in the repo or fleet
  automation opens PRs (PRs #98–#101 were opened from Kelby's side, where `gh` exists —
  fleet prompts there use `gh pr view`).

One paste from Dad2023 (or any box with `gh` + repo access):

```
git fetch origin
gh pr create --draft --base master --head feat/awt-memories-post-save-empty \
  --title "awt memories post-save empty: rescue a stalled still, render every capture outcome, refresh Memories directly" \
  --body-file docs/reviews/wave-awt-memories-post-save-empty/02-open-pr-pr-body.md
```

(The body file text is at the end of this report; save it as
`docs/reviews/wave-awt-memories-post-save-empty/02-open-pr-pr-body.md` on Dad or paste with
`--body`.)

### Draft PR body (exact text)

> **Draft until:** `tools/verify-ui.ps1` is green on Dad2023 and the device pass below is done.
>
> ## Root cause (details: `docs/reviews/wave-awt-memories-post-save-empty/01-implement.md`, on this branch)
>
> Shutter → "Saving…" → ~5–8 s freeze → Memories still empty, nothing in Android Photos =
> **a write failure: the take's bytes and index row were never committed.** Two silent
> writers at 0.6.13:
>
> 1. **Harvest stall → backstop discard (primary).** `captureStill` parks the take on
>    `pendingStop`; on the device `imageCaptured`/`errorOccurred` occasionally never fire.
>    `onCaptureTick` waited 150 ticks (7.5 s), then aborted and discarded the take **by
>    design** (`CaptureSession.cpp:551-553`) — preview plus a "Camera stalled" toast
>    **nothing rendered** (zero QML consumers of `Capture.toast`). The observed ~5–8 s
>    window is the backstop window; the lost photo is exactly this discarded take.
> 2. **Silent commit failure (secondary, same symptom).** `finishHarvest`'s failed
>    `commitTake` returned to preview with no toast and no log
>    (`CaptureSession.cpp:583-586`); `FileCaptureIndex::commitFile` early failure legs
>    returned `false` before any `qWarning` (`CaptureIndex.cpp:550-588`).
>
> The reload path was never the bug — commit success already refreshed Memories — but only
> through the QML `Connections` block in `AppFrame.qml:387-396`, alive only because the
> camera opens from Memories. Gallery/MediaStore absence stays out of scope
> (`backup=local_only`, Brief 15).
>
> ## Fix
>
> A stalled still is **re-requested once** before it is discarded, and **every terminal
> capture outcome is visible** on device and in logcat:
>
> - `MediaSource::retryStill()` seam; `QtMediaSource` re-requests `imageCapture->capture()`
>   on the same impl only while a take is parked and the camera is still alive; one-shot
>   (`m_stillRetried`) — the second stall aborts as before. Voice/video keep the 300-tick
>   window; the pinned `m_saveKind == kPhoto ? 150 : 300` expression is unchanged.
> - New logcat markers: `capture committed kind=… id=… path=… bytes=…`, `capture commit
>   failed kind=… bytes=…`, `capture take lost kind=… timedOut=…`, `commitFile refused/failed: …`
>   (the blocked-index silent killer now logs every attempt).
> - Toasts rendered at last (`cameraToast` label in `CameraView.qml`): "Photo saved",
>   "Camera stalled", "Could not save" (new wording distinguishes commit failure from a
>   stall), "Capture discarded", "Storage is low", "Saved to you only." No literals in QML;
>   bare `Skin.kraft`.
> - `SessionAttach::pointMemoriesAt` adds a direct C++ `CaptureController::recentChanged` →
>   `g_memories->refresh()` (disconnected on null-session, re-pointed on re-attach); the
>   AppFrame QML path stays as the second route. A commit now reaches Memories with no tab
>   switch and no QML delegate alive.
>
> ## Test evidence (TDD; full detail in 01-implement.md)
>
> - Tests written first: **6 failures reproduced red** (the two rescue tests timed out at
>   the old discard behavior); all green after the fix.
> - Touched binaries: `tst_capture_photo` 25/25 (33.9 s — includes both backstop windows),
>   `tst_capture_session` 9/9, `tst_qt_capture_sources` 21/21, `tst_memories_view_model`
>   21/21, `tst_session_attach` 26/26, `tst_qml_client` 56/56, `tst_capture_video` green,
>   `tst_qml_app` + `tst_qml_width_matrix` green.
> - Full ctest **133/135** (Qt 6.11.1/gcc_arm64, offscreen, Release); the 2 failures
>   (`tst_artwork_pipeline_log`, `tst_qml_today`) reproduce **identically on untouched base
>   `1ef2edef`** — pre-existing, unrelated to capture, untouched here.
> - `all_qmllint` exit 0 (one pre-existing warning in an untouched file).
> - Static verify-ui rules hand-checked on the touched paths: no-network tokens clean, no
>   QML toast literals, multimedia scope untouched, one-colour-owner clean, capture-monotonic
>   clean, pinned backstop expression intact.
>
> ## Device verification (before un-drafting)
>
> 01-implement.md §Device verification: normal path ("Photo saved" rendered + thumbnail
> visible in Memories immediately, no restart/tab switch); stall path (one
> `photo harvest stalled; re-requested the still`, then commit; or "Camera stalled" rendered
> by ~15 s — never a silent empty return); logcat verdict (`capture committed` /
> `capture commit failed` + `commitFile failed/refused` / `capture take lost`); Close stays
> tappable through saving; discard path intact. Android Photos absence is expected and out
> of scope (`backup=local_only`).

Wave folder: `docs/reviews/wave-awt-memories-post-save-empty/` (`01-implement.md` rides this
branch; `00-survey.md` + this report are on spark, this one also on the branch as of its
docs-only commit).

## verify-ui.ps1 — still needs to run on Dad before merge

**Yes — it has not run anywhere for this wave.** It is a Windows PowerShell 5.1 gate
(MSVC/VsDevCmd + OpenCppCoverage, Qt `C:\Qt\6.11.1`); spark is Linux aarch64 with no pwsh
(01-implement.md §Verify). The static rules it enforces were hand-checked on the touched
paths — that does **not** substitute for the gate.

## Remaining merge gates (in order)

1. Open the draft PR — one paste from Dad2023 (command + title/body above), or web UI:
   `https://github.com/KelbyVP/tripplanner/pull/new/feat/awt-memories-post-save-empty`.
2. `tools/verify-ui.ps1` green on Dad2023 (from the repo root, VsDevCmd PATH prepended).
3. Device verification per 01-implement.md §Device verification (channel build from this
   branch; logcat verdict markers are the classification step).
4. Review, un-draft, merge — Kelby only. Do **not** merge, publish the channel, or bump the
   version until 1–3 are done.

## Hard locks respected

No merge, no channel publish, no version bump; no push to main/master (master re-verified at
`1ef2edef` after the push); no force-push; no Dad2023 / USB / ADB / live-UI contact; no
Spark model switches; no `assigned_model`/`prefer` edits; TripPlanner only; feat branch only.

FL_AWT_POST_SAVE_PR_OPENED

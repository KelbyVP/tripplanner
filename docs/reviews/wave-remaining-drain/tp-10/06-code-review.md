# TP-10 Code Review

This is the code review for TP-10, part of the wave-remaining-drain review series. It follows the implementation pass recorded in `05-implement.md` in this folder and reviews the work on the associated branch: what was actually implemented, whether it matches the stated intent, correctness and edge-case concerns found while reading the diff, test coverage, and the verification commands run for this review. The report below is written incrementally as the review proceeds, so later sections are grounded in the actual code, commits, and command output rather than the implementer's summary alone.

## What the implement doc claims

`05-implement.md` (Status: IN_PROGRESS) commits to a narrow slice: an outbound serializer allow-list for `CaptureRecord` inside `client/capture/CaptureIndex`, such that `screen`, `screen_state`, and `screened` never leave the device, unknown fields fail closed, and the inbound half already present in `FileCaptureIndex::ingestRemote` stays as is. It records one deviation — basing on the local branch `tp-4-sync-pull` (tip `672b22de`, review PASSed in `docs/reviews/tp-4-review.md`) because `origin/master` is unreachable (`git@github.com:KelbyVP/tripplanner.git` → Repository not found), a decision consistent with the earlier blocked report `docs/reviews/tp-10-capture-serializer.md`. Scope is stated as `client/capture/`, `client/tests/`, and review docs only, with host routes explicitly out.

## Method

Because the prior TP-10 attempt ended BLOCKED with "no code written", this review treated the first question as *does any TP-10 code exist to review at all*, before any qualitative judgment. I checked every place implementation work could plausibly live:

- Branches and history: `git branch -a`, `git log --all --oneline --grep="TP-10"` (empty), reflog search for tp-10/capture (empty).
- Worktrees: `git worktree list` shows tp-1 (`_work/wt-tp1`), tp-5 (`_work/wt-tp5`), and three tp-4 trees (`/tmp/opencode/tp4` at the declared base tip `672b22de`, plus baseline and master). No tp-10 worktree exists.
- The declared base tree `/tmp/opencode/tp4`: `git status` → working tree clean, zero modified, zero untracked.
- The main working tree (`tp-2-emergency-sheet`): its unstaged changes are all TP-2 emergency-sheet work (`PortEmergencyViewModel.*`, `client/qml/emergency/`, `client/tests/qml/tst_port_emergency_sheet.qml`, `client/CMakeLists.txt` QML additions) plus unrelated host/kit edits; `git diff HEAD -- client/capture/ client/tests/` is empty.
- Cross-branch diff: `git diff master tp-4-sync-pull -- client/capture/ client/tests/` is empty; the TP-4 commit `672b22de` touches only `host/` and docs, exactly as its own stat shows (`SyncPullChannel.*`, `pb_hooks/*`, host tests).
- File freshness: `client/capture/CaptureIndex.cpp` mtime is Sep 20 01:07 and `CaptureIndex.h` Sep 12 19:49, both predating the wave's start (Sep 22, per `00-inventory.md`).

## Findings

**F1 (blocking): No implementation exists to review.** Every probe above came back negative. There is no tp-10 branch, no TP-10 commit on any branch, no tp-10 worktree, no uncommitted change to `client/capture/` or `client/tests/` in any of the six worktrees, and no file in scope with an mtime after the wave began. The declared base tree (`/tmp/opencode/tp4`, exactly the `672b22de` tip the implement doc names) is pristine. The implementation pass described by `05-implement.md` was never started — or was fully reverted — and the doc itself still reads `Status: IN_PROGRESS` with no "what was done" section, only "What this slice is" and "Why it exists".

**F2 (verifies as claimed): the inbound half is real and matches the doc's description.** `FileCaptureIndex::ingestRemote` (`client/capture/CaptureIndex.cpp:792`) rejects empty bytes and empty `remote_id`, enforces owner match against the authed user (`:801`), drops tombstoned and trashed rows (`:804-:821`), and — the part §8 row 4.7 depends on — force-clears `screened`/`screenState` (`:824-:825`), resets the `screen` verdict with the Brief 19 K10 rationale (`:826-:828`), and pins `backup = kLocalOnly`, `scopeKind = kPersonal` (`:829-:830`). So the doc's premise that only the outbound half is missing is accurate.

**F3 (confirms the gap the slice targets): the only `CaptureRecord` serializer is the local ledger writer.** `recordToJson` (`client/capture/CaptureIndex.cpp:111-161`) emits all 30+ fields including `screened` (`:151`), `screen_state` (`:152`), and the full `screen` verdict (`:153-:154`). That is correct for the on-disk ledger under Brief 15 K13 (every row backup = local_only), and there is no wire serializer, allow-list, or unknown-field fail-closed check anywhere under `client/capture/` (grep for wire/allow-list symbols finds only unrelated `CaptureController::wireProduction` UI wiring). The TDD gate `OPEN["4.7"]` at `host/tests/docs/phase4_capture.test.js:68` is still open, exactly as the implement doc quotes.

**F4 (process): the basis decision itself is sound but was never exercised.** Basing on local `tp-4-sync-pull` instead of blocking matches the wave inventory's directive and the remote is indeed unreachable from this box, so the *plan* in `05-implement.md` is legitimate; the failure is purely that nothing was executed against it.

## Verdict

**FAIL — nothing to review.** TP-10's implementation was not delivered: zero code changes in the declared scope, zero tests, zero commits, zero worktrees. This is a stronger form of the same outcome as the earlier `docs/reviews/tp-10-capture-serializer.md` BLOCKED report — last time the job stopped on policy because the precondition was unverifiable; this time the precondition was satisfied (local TP-4 base exists and was correctly identified) and the job still produced no code.

## What unblocking actually requires

The slice is small and fully specified, so a re-run should be quick and is purely execution, not re-planning:

1. Branch from `672b22de` (or reuse `/tmp/opencode/tp4`, which is clean at that tip).
2. Add the outbound serializer allow-list beside `recordToJson` in `client/capture/CaptureIndex.{h,cpp}` — a `wireJson(const CaptureRecord &)`-style function that names allowed fields explicitly, omits `screen`/`screen_state`/`screened`, and fails closed on unknown fields.
3. Add cases to `client/tests/tst_capture_index.cpp` (existing target, already carries the `screen_state` fixtures at `:81` and `:802-:810`): wire round-trip excludes screening fields, unknown-field input is rejected not passed through, `ingestRemote` behavior unchanged.
4. Flip `OPEN["4.7"]` to verified in `host/tests/docs/phase4_capture.test.js`.
5. Only then write `05-implement.md`'s "what was done" section and re-run this review against a real diff.

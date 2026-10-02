# TP-4 Finish: Sync pull GET for the synced set

Task: complete TDD 3.6 "pull half" — GET /api/tp/sync/pull returning the
twinned synced set. Draft PR #69 may hold work; rebase on origin/master tip,
finish the endpoint, add host/ tests, write this report.

## State discovered

- The draft work exists on local branch `tp-4-sync-pull` (commit `672b22de`,
  title "TP-4 Sync pull GET for the synced set") with a completed TDD report at
  `docs/reviews/tp-4-sync-pull.md`. It is based directly on master
  (`b41449e9` = local `master` = the origin tip reachable here), so no rebase
  is needed: it already sits on the tip. PR #69 is that branch.
- This box is Linux; the Windows gates (`tools/verify.ps1`, `verify-ui.ps1`)
  cannot run here, and `git push`/`gh` are unreachable (no SSH access to the
  repo, `gh` absent) — same environment constraints the draft recorded.
- Therefore this run's job is to RE-VERIFY the finished implementation against
  the current tip (red/green, no new regressions) and confirm the deliverable,
  not to re-implement. Anything that no longer holds is corrected below.

## Verification (current tip, this run)

JS suites (node 22.14, host/tests non-live) on the worktree at `672b22de`:
- `routes_lib.test.js` 48/0 — `getSyncPull` registered, auth fail-closed,
  per-collection answers, mayPull gate.
- `sync_lib.test.js` + `stored_json.test.js` 55/0 — pullConjuncts refusals,
  shared ruleConjuncts, collectionFieldNames reader.
- `hook_entry_shape.test.js` + entry suites 110/0; `phase4_capture` 9/0.
- `synced_collections_twin.test.js` is RED on this branch for the SAME
  pre-existing cause the draft recorded: migration `020` UP throws
  "TEMPLATE_OF names taste_profiles, which does not exist" because `022_intown`
  runs after `020`. Verified this is unrelated to TP-4 (no TP-4 file touches
  migration order); it is a pre-existing, Kelby-owned tree defect.

C++ verification and full-suite delta follow below.

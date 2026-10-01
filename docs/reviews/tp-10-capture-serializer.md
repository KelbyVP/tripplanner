# TP-10 Capture serializer allow-list — BLOCKED

Status: BLOCKED (no code written, no files edited)

## Blocker

TP-10's precondition is that TP-4 (`GET /api/tp/sync/pull` for the synced set) is on `origin/master`. It is not, and cannot be verified to be:

- `git fetch origin master` and `git ls-remote origin` both fail: `ERROR: Repository not found. fatal: Could not read from remote repository.` The remote `git@github.com:KelbyVP/tripplanner.git` is unreachable from this environment.
- No `origin/master` ref exists locally (`git log origin/master` → unknown revision; `git branch -a` shows only `master`, `tp-1-viewmodel-phrases`, `tp-5-voyage-stats-vm`).
- Local `master` (at `b41449e9`, latest is brief-20 work) contains no `sync/pull` route under `host/` and no TP-4 commits (`git log master --oneline --grep="TP-4"` is empty; `git grep "sync/pull" master -- host/` is empty).

Since the dependency cannot be confirmed on `origin/master`, per the brief the job stops here. The outbound serializer work in `client/capture/CaptureIndex.cpp` / `.h` was NOT started, and no repository file was modified.

## What is needed to unblock

1. Land TP-4 (the 3.6 pull path, `GET /api/tp/sync/pull`) on `origin/master`, or
2. Restore access to the remote so `origin/master` can be fetched and re-verified.

## Notes for whoever picks this up

- Contract files are present locally: `docs/tdd-01-architecture.md` §8 step 4.7 and `host/tests/docs/phase4_capture.test.js` (OPEN["4.7"]).
- The intended scope was: outbound serialize allow-list in `client/capture/CaptureIndex.cpp` / `.h`, keeping `ingestRemote`'s drops of `screen` / `screen_state`, fail-closed on unknown fields, TDD with an existing test target under `client/tests/`.
- Out of scope per brief: `host/pb_hooks/routes.pb.js`, `SyncPullChannel`, `PortEmergency*`, `client/qml/emergency`, PortsScreen, TodayScreen, MemoriesViewModel, PrepareScreen, InTownScreen; no migrations on `:8091`, no phone attach.

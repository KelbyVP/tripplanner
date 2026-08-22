# Phase A depth 2 restore log — 2026-08-21

Wave 3 A4. tdd-01-architecture.md §8 A.5 and §11 A4: the three A.5 outputs plus operator. This is the restore log, not a content manifest. Do not pass it to `verify-prod.ps1`.

| Field | Value |
|---|---|
| Date | 2026-08-21 |
| Host | SERVER-2019 |
| Operator | grok-execute-plan |
| Restore acceptor (K2) | Kelby. Still owns stop, dated `pb_data` copy, and accept. |
| Backup path | not present. `Z:\` unmapped. |
| A.5 JSON (`--out`) | not written |
| Restore executed | no |
| Rollback | `pb_data` restore, never `migrate down` |

## A.5 restore checks

Blank until a rehearsal serve against a dated copy. Copying the A.2 manifest numbers here would invent a restore.

| A.5 check | Result |
|---|---|
| Row count per collection | not measured |
| Id hash per collection | not measured |
| `check-foundation.ps1` healthy on `:8091` and `:8090` still answers | not measured |

## Live health (not restore-A.5)

Recorded 2026-08-21 from dad2023 over Tailscale. Production was not stopped. No `pb_data` copy. No third-port serve. `check-foundation.ps1` was not run: it superuser-logins, probes `127.0.0.1:8090`, and reads the scheduled task, all of which belong on SERVER-2019.

| Probe | Result |
|---|---|
| `GET http://100.102.12.105:8091/api/health` | HTTP 200 `{"message":"API is healthy.","code":200,"data":{}}` |
| `GET http://100.102.12.105:8090/api/health` | HTTP 200 `{"message":"API is healthy.","code":200,"data":{}}` |
| `GET http://127.0.0.1:8090/api/health` from dad2023 | did not answer |

## Tooling landed (this branch)

`tools/restore-rehearsal.ps1` and `tools/restore-rehearsal.mjs` exist. Proven by `tests/tools/restore_rehearsal.test.js`, not by a production copy.

- Rehearsal port 8090 refused (Health Tracker).
- Rehearsal port 8091 refused (production).
- Copy path `Z:\Dad\Coding\TripPlanner\pb\pb_data` refused even when `Z:\` is unmapped.
- Serve `--dir` is `%TEMP%\tp-rehearsal-*`. `--migrationsDir` is an empty scratch `_rehearsal_migrations`, so worktree `009_packing_plans` / `011_captions` cannot apply.
- Dated copy is never served in place. WAL cannot dirty the backup.
- Default manifest `docs/phase-a-depth2-2026-08-21.md` (31 collections; `packing_plans` and `captions` absent).
- `--out` writes A.5 JSON when a copy is actually served.

`tools/verify-prod.ps1` exists (A3 / A.6). Read-only. Refuses `:8090`. Not run against production in this log (no admin env in this worktree).

## Depth 2 exit

Not met. Remaining, operator only:

1. Stop TripPlanner only (`:8091`). Leave Health Tracker (`:8090`) running.
2. Copy `Z:\Dad\Coding\TripPlanner\pb\pb_data\` to a dated folder.
3. Rehearse:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\restore-rehearsal.ps1 -CopyPath <dated-copy> -Port 18093 -OutPath <a5.json>
```

4. Accept A.5. Record the JSON counts, hashes, foundation, and `:8090` into this log (or a new dated file). Then depth 2 can exit.

Do not start Phase 3 / step 3.1.

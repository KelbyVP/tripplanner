# Phase A depth 2 restore log — 2026-08-21

Wave 3 A4. tdd-01-architecture.md §8 A.5 and §11 A4: the three A.5 outputs plus operator. This is the restore log, not a content manifest. Do not pass it to `verify-prod.ps1`.

| Field | Value |
|---|---|
| Date | 2026-08-21 |
| Host | SERVER-2019 (copy + live). Rehearsal served on dad2023. |
| Operator | grok-execute-plan |
| Restore acceptor (K2) | Kelby still owns accept. Stop, dated copy, and A.5 rehearsal were run this session. |
| Backup path | `Z:\Dad\Coding\TripPlanner\pb_data-2026-08-21` (UNC `\\server-2019\Z\Dad\Coding\TripPlanner\pb_data-2026-08-21`) |
| Copy `data.db` sha256 | `736105f413e0f108057cfd834c80615b83e099326aafdf224fbb1d203d02a941` |
| A.5 JSON (`--out`) | measured below. Scratch `_verify\a5-2026-08-21.json` (gitignored) matches this table. |
| Restore executed | yes. Rehearsal port **18093**. Line: `PASS  a5 counts 31/31  foundation :8091  health-tracker :8090` |
| Rollback | `pb_data` restore, never `migrate down` |

Copy method: `Z:` remapped dad2023 session (`net use Z: \\server-2019\Z /persistent:no`; prior mapping `\\192.168.1.137\config` was Unavailable). Stopped scheduled task `TripPlannerPocketBase` over SSH, then killed the `:8091` listener. `robocopy /E` of live `pb\pb_data` to the dated folder (222.57 MB, 185 files). WAL/SHM (`data.db-wal`, `data.db-shm`, `auxiliary.db-wal`, `auxiliary.db-shm`) vanished after the stop (SQLite checkpoint); robocopy exit 9 on those four files only. Restarted `TripPlannerPocketBase` via `Start-ScheduledTask` (not `register-and-start.ps1 -Restart`; this was a data copy, not a hook deploy). `:8090` stayed up the whole time. Live `:8091` returned HTTP 200 after restart.

`tools/restore-rehearsal.ps1` copied that dated tree to `%TEMP%\tp-rehearsal-*` and served it on `127.0.0.1:18093` with an empty `_rehearsal_migrations` dir. Live production path was not the `--dir`.

## A.5 restore checks

Measured 2026-08-21 against the dated copy on port 18093. Manifest `docs/phase-a-depth2-2026-08-21.md` (31 collections). `packing_plans` and `captions` were not in the copy, not in the manifest, and were not invented here.

| A.5 check | Result |
|---|---|
| Row count per collection | 31/31 matched the A.2 manifest. Table below. |
| Id hash per collection | 31/31 matched (`sha256-utf8-lf-sorted-ids`). Table below. |
| `check-foundation.ps1` healthy on `:8091` and `:8090` still answers | yes. Foundation exit 0, collections 31, tripplanner health present. Health Tracker probe HTTP 200 on `:8090`. |

### Row counts and id hashes (rehearsal `127.0.0.1:18093`)

| Collection | Rows | ids sha256 |
|---|---|---|
| activities | 7 | `81fd90e3dc0559962bdb2d5d574abf6ac07badb3c864c68a474aa8f4c6fd36b2` |
| album_media | 2 | `a5d043da80dda4fb8a55fd2c3bb57eb0b3a7e52d498dc3a5f4d48831b3e1e503` |
| albums | 2 | `02361a61ffdc2a6d06cd2d6ba6487b85fddafc3b862ce852db0a63cf6aaf4fcc` |
| artworks | 88 | `046a72738ca618a513c41caf72198851a8de3bca408ab5528f9b20afb4bea76d` |
| attribute_packs | 2 | `6301d2ef21a5ce4e91d67670e0a6cc468d07856c86c17f294dc877ead8754291` |
| cash_plans | 6 | `4ac85e9d14752f5ae762ea31084914cfce73be4dd2a46df17255a3c5fe06a9b2` |
| conflicts | 2 | `22a7fafe635b39d7984c7604c3083cc85009eeeb5690f7732979fdb5c3d43e27` |
| days | 17 | `8034e9411d2782d5c5610974fb7b34dcec6286ace5ca03cbce8490595385c2c1` |
| device_clocks | 2 | `718f75431698d4b5101fd8f29821fa61c07cc029c64282dba183b0c5d2d82500` |
| devices | 3 | `47ac15012c71c7dfce0abadcce0b61e4dc051e777637ff580ac45b2a2d1534b3` |
| documents | 3 | `5c9adc0a527b151d72c05750ed679851be6188b695b49834c73e4c3d9ac14f84` |
| expenses | 3 | `d7a6fded1932d682082c8224863951ccab6dde8a2d19c5335313a573631cc3c5` |
| facts | 2 | `2bc2601789167aba9446a7c12c8f8ab7ce9ca4b74111e4f7eaa41ca47d1f2793` |
| items | 4 | `e73264bbb85bcca9ef8f802c17ff14ad52b31e49eccb609fbb478919211e9a71` |
| med_plans | 2 | `1029dd6b35c7842334b5b81afd1af3b86a6cdbe3ee1f2c0ada5f07b0b7c9658b` |
| memories | 6 | `ddf0eb464a9a38e6cf7288969c1498674c78ca04f3155521f6c6853ae2cdcc89` |
| notice_log | 106 | `8724ffc9c3d8b7c1e13798b9ff63afe9dc76262715ec94f603b3df457ba47dbb` |
| occasions | 78 | `b76984c1dff4266d2ea07e6611d8d32adbad0dcb864ca80f31fb53c3ca66e950` |
| outfits | 2 | `5fd08199f85eb6c92bcd7953db296972b6805c7dc0ec8135b92bc09313340453` |
| places | 2 | `1ebfe3b840be4844a0372e07c9833c69efed25b2a1bbed91c4fb187219259dc8` |
| push_tokens | 2 | `9d0b2750688145a39b6a842f48c9b20bbd0a18066107cc9a10ddf5e5197849ad` |
| quota_targets | 2 | `080ef44c23f68e42bc3525cb5d787c105ede40df09f40ed9edbeb58e4b31e8f2` |
| scopes | 5 | `82491bf6632b5b5f57679b8204f0ba36a6859c152427c283007c401abae4bd3d` |
| segments | 2 | `505fadefdaceb05594ee0ad4b446646dfcfe9a59abbee6132399f8e49ed3e7f3` |
| share_proposals | 2 | `f883d4c59a2ff27f5e80cfd55f307ca9095db8d45adf278150fb24dc61a0f17a` |
| sources | 2 | `56004beec4cdc9e6a03b640beea2ddfab4ad1c20b953a4fcf73b522ab8f4c137` |
| sync_log | 2 | `ff2400d91254ba79bb0695312954221461d485e12e91bf16640bfb0e2f275136` |
| tasks | 19 | `5ac0b5a4c241548b9d99faaae1949e1d7d251c487055f281ec1e15d5021fcdb6` |
| travelers | 4 | `7c35bc96bf7d2d72e90957e23e4683a496d43680f44a119c059d27aeaed2d0d3` |
| trips | 1 | `4ba56b2d378c2c8f757b4a278c9bb5dba074c373661030eb6242d45673db30c9` |
| users | 7 | `058427e2f9f8800214502213765025be97173f36df650e9dec27261a98265ec6` |
| packing_plans | not present | not measured |
| captions | not present | not measured |

## Live health after copy and rehearsal

`:8091` was stopped only for the file copy, then restarted. Rehearsal never bound 8090 or 8091. After `PASS`, both live ports still answered:

| Probe | Result |
|---|---|
| `GET http://100.102.12.105:8091/api/health` | HTTP 200 `{"message":"API is healthy.","code":200,"data":{}}` |
| `GET http://100.102.12.105:8090/api/health` | HTTP 200 `{"message":"API is healthy.","code":200,"data":{}}` |
| `GET http://127.0.0.1:8090/api/health` from dad2023 | HTTP 200 via SSH local-forward `8090:127.0.0.1:8090` to server2019 (needed so `check-foundation.ps1` can probe loopback). Direct dad2023 loopback without the forward does not host Health Tracker. |
| `GET http://127.0.0.1:18093/api/health` after rehearsal | not answering (scratch PocketBase stopped) |

`check-foundation.ps1` during rehearsal: exit 0, `collections 31`, tripplanner health on `:8091`. Scheduled-task listing is local to the machine that runs the script (dad2023); that line is not required for the A.5 pass.

## Tooling landed (this branch)

`tools/restore-rehearsal.ps1` and `tools/restore-rehearsal.mjs` exist. Now also proven against a production-dated copy, not only `tests/tools/restore_rehearsal.test.js`.

- Rehearsal port 8090 refused (Health Tracker).
- Rehearsal port 8091 refused (production).
- Copy path `Z:\Dad\Coding\TripPlanner\pb\pb_data` refused.
- Serve `--dir` is `%TEMP%\tp-rehearsal-*`. `--migrationsDir` is an empty scratch `_rehearsal_migrations`, so worktree `009_packing_plans` / `011_captions` cannot apply.
- Dated copy is never served in place. WAL cannot dirty the backup.
- Default manifest `docs/phase-a-depth2-2026-08-21.md` (31 collections; `packing_plans` and `captions` absent).
- `--out` wrote A.5 JSON when the copy was served.

`tools/verify-prod.ps1` exists (A3 / A.6). Read-only. Refuses `:8090`. Not run against production in this log.

## Depth 2 exit

A.1 dated full `pb_data` copy: yes. A.2 content manifest: yes (`docs/phase-a-depth2-2026-08-21.md`). A.4/A.5 restore rehearsal: yes, this file. A.3 `verify-prod.ps1` green against production: not recorded here. K2 accept remains Kelby.

Do not start Phase 3 / step 3.1.

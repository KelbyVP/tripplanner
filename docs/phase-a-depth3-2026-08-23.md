# Phase A depth 3 - content manifest - 2026-08-23

**Superseded by `docs/phase-a-depth4-2026-08-25.md`**, taken after migrations `013`/`014`/`015` were deployed to production on 2026-08-25; three collections moved between the two snapshots (`walks` is new from `015`; `captions` 0 -> 17 because the timeline seed's day writes fired the newly deployed `derive.pb.js` enqueue; `notice_log` 130 -> 154, append-only delivery), and nothing else did. Kept, not deleted, for its historical measurements.

Dated production content snapshot taken immediately after the `012_autodate` migration.
Supersedes `docs/phase-a-depth2-2026-08-21.md` as the manifest `tools/verify-prod.ps1` asserts against.
Per collection: row count and sha256 of ids sorted (UTF-8, LF-joined, no trailing newline).

| Field | Value |
|---|---|
| Date | 2026-08-23 |
| Host | SERVER-2019 |
| Operator | claude-code (Opus 5) |
| Source | live `http://100.102.12.105:8091` (read-only capture) |
| Encoding | SHA-256 of UTF-8 sorted ids joined by LF (`sha256-utf8-lf-sorted-ids`) |
| Empty collection hash | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| Backup before migration | `pre-012-autodate-2026-08-23.zip` (223,187,457 bytes, PocketBase native backup) |
| Health Tracker `:8090` | healthy 200 throughout |

## Why this supersedes the 2026-08-21 manifest

Three things moved, none of them from the migration touching data:

1. `notice_log` grew 106 -> 130. It is append-only and production kept logging delivery
   notices for two days after the depth-2 snapshot. Unrelated to `012`. It now carries
   Growth `append-only`, so the pinned pair above is its baseline prefix - the 130 oldest
   rows by `(created, id)`, which are exactly the rows this capture saw - and not its
   total. `artworks` and `captions` carry the same class on the same evidence: a create
   site, no delete site. No capture instant is recorded because none is needed: the
   prefix is this table's own row count, not a wall-clock cutoff.
2. `packing_plans` and `captions` now exist, empty. Migrations `009` and `011` predate
   this deploy but had never been applied to production; the restart created them.
3. Every collection gained `created`/`updated`. That is `012` itself, and it moves no
   id hash - `verify-prod` hashes ids only, so autodate is invisible to it.

Verified at migration time: all 31 pre-existing collections identical in row count AND
ids_sha256 before and after the restart. Schema changed; data did not.

## Collections

| Collection | Rows | ids sha256 | Growth |
|---|---|---|---|
| activities | 7 | `81fd90e3dc0559962bdb2d5d574abf6ac07badb3c864c68a474aa8f4c6fd36b2` | pinned |
| album_media | 2 | `a5d043da80dda4fb8a55fd2c3bb57eb0b3a7e52d498dc3a5f4d48831b3e1e503` | pinned |
| albums | 2 | `02361a61ffdc2a6d06cd2d6ba6487b85fddafc3b862ce852db0a63cf6aaf4fcc` | pinned |
| artworks | 88 | `046a72738ca618a513c41caf72198851a8de3bca408ab5528f9b20afb4bea76d` | append-only |
| attribute_packs | 2 | `6301d2ef21a5ce4e91d67670e0a6cc468d07856c86c17f294dc877ead8754291` | pinned |
| captions | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` | append-only |
| cash_plans | 6 | `4ac85e9d14752f5ae762ea31084914cfce73be4dd2a46df17255a3c5fe06a9b2` | pinned |
| conflicts | 2 | `22a7fafe635b39d7984c7604c3083cc85009eeeb5690f7732979fdb5c3d43e27` | pinned |
| days | 17 | `8034e9411d2782d5c5610974fb7b34dcec6286ace5ca03cbce8490595385c2c1` | pinned |
| device_clocks | 2 | `718f75431698d4b5101fd8f29821fa61c07cc029c64282dba183b0c5d2d82500` | pinned |
| devices | 3 | `47ac15012c71c7dfce0abadcce0b61e4dc051e777637ff580ac45b2a2d1534b3` | pinned |
| documents | 3 | `5c9adc0a527b151d72c05750ed679851be6188b695b49834c73e4c3d9ac14f84` | pinned |
| expenses | 3 | `d7a6fded1932d682082c8224863951ccab6dde8a2d19c5335313a573631cc3c5` | pinned |
| facts | 2 | `2bc2601789167aba9446a7c12c8f8ab7ce9ca4b74111e4f7eaa41ca47d1f2793` | pinned |
| items | 4 | `e73264bbb85bcca9ef8f802c17ff14ad52b31e49eccb609fbb478919211e9a71` | pinned |
| med_plans | 2 | `1029dd6b35c7842334b5b81afd1af3b86a6cdbe3ee1f2c0ada5f07b0b7c9658b` | pinned |
| memories | 6 | `ddf0eb464a9a38e6cf7288969c1498674c78ca04f3155521f6c6853ae2cdcc89` | pinned |
| notice_log | 130 | `afa9ae98ddf9ec03e56cc3f0d3fb8aff67adc148f4332f1e1211beada4a64a52` | append-only |
| occasions | 78 | `b76984c1dff4266d2ea07e6611d8d32adbad0dcb864ca80f31fb53c3ca66e950` | pinned |
| outfits | 2 | `5fd08199f85eb6c92bcd7953db296972b6805c7dc0ec8135b92bc09313340453` | pinned |
| packing_plans | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` | pinned |
| places | 2 | `1ebfe3b840be4844a0372e07c9833c69efed25b2a1bbed91c4fb187219259dc8` | pinned |
| push_tokens | 2 | `9d0b2750688145a39b6a842f48c9b20bbd0a18066107cc9a10ddf5e5197849ad` | pinned |
| quota_targets | 2 | `080ef44c23f68e42bc3525cb5d787c105ede40df09f40ed9edbeb58e4b31e8f2` | pinned |
| scopes | 5 | `82491bf6632b5b5f57679b8204f0ba36a6859c152427c283007c401abae4bd3d` | pinned |
| segments | 2 | `505fadefdaceb05594ee0ad4b446646dfcfe9a59abbee6132399f8e49ed3e7f3` | pinned |
| share_proposals | 2 | `f883d4c59a2ff27f5e80cfd55f307ca9095db8d45adf278150fb24dc61a0f17a` | pinned |
| sources | 2 | `56004beec4cdc9e6a03b640beea2ddfab4ad1c20b953a4fcf73b522ab8f4c137` | pinned |
| sync_log | 2 | `ff2400d91254ba79bb0695312954221461d485e12e91bf16640bfb0e2f275136` | pinned |
| tasks | 19 | `5ac0b5a4c241548b9d99faaae1949e1d7d251c487055f281ec1e15d5021fcdb6` | pinned |
| travelers | 4 | `7c35bc96bf7d2d72e90957e23e4683a496d43680f44a119c059d27aeaed2d0d3` | pinned |
| trips | 1 | `4ba56b2d378c2c8f757b4a278c9bb5dba074c373661030eb6242d45673db30c9` | pinned |
| users | 7 | `058427e2f9f8800214502213765025be97173f36df650e9dec27261a98265ec6` | pinned |

## Autodate

All 33 collections carry `created` and `updated` after `012`. Before it, only
the built-in `users` did - including `artworks`, which `CLAUDE.md` had described as
already patched by the retired `1786677406_updated_artworks.js`. It was not; that migration
had never reached production. `012` added the fields to `artworks` like everywhere else,
and its skip-if-already-present branch simply did not trigger.


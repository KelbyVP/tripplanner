# Phase A depth 4 — content manifest — 2026-08-25

**Superseded by `docs/phase-a-depth5-2026-08-25.md`**, taken after migration `016` was deployed
to production on 2026-08-25. `checkins` is the new empty collection. Kept for its historical
measurements.

Dated production content snapshot that gates Phase 1 (tdd-01-architecture.md §8 A.2 / A.5). Per collection: row count and sha256 of ids sorted (UTF-8, LF-joined, no trailing newline).

| Field | Value |
|---|---|
| Date | 2026-08-25 |
| Host | SERVER-2019 |
| Operator | claude-code (Opus 5) |
| Source | live `http://100.102.12.105:8091` (read-only) |
| Encoding | SHA-256 of UTF-8 sorted ids joined by LF (`sha256-utf8-lf-sorted-ids`) |
| Empty collection hash | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| Health Tracker `:8090` | not contacted |

## Why this supersedes the 2026-08-23 manifest

Three collections moved between depth 3 and this capture. Nothing else did — every other
row carries the same count and the same `ids_sha256`, which is the assertion this document
exists to make after a schema-only deploy.

1. `walks` is new, empty. Migration `015` created it (template T1). A new collection is
   the one difference a depth-3 probe cannot absorb, and it is exactly what the depth-3
   run reports: `FAIL  collection walks live but not in manifest`.
2. `captions` 0 -> 17. The timeline seed's day writes fired the newly deployed
   `derive.pb.js` enqueue, so each of the 17 days enqueued its caption request. Append-only:
   the depth-3 pair (0 rows, empty hash) is still asserted as the baseline prefix and still
   holds, which is why depth-3 does not fail on it.
3. `notice_log` 130 -> 154. Append-only; production kept logging delivery notices in the two
   days since depth 3. Unrelated to any migration.

`days` stayed at 17 rows with an unchanged `ids_sha256` even though `013` added seven columns
and the seed rewrote all 17 rows: the probe hashes ids, so a field write is invisible to it.
That is the same reading `012` got, and it is a statement about ids, not about field values —
those are read off a live capture, never off this file.

## Collections

| Collection | Rows | ids sha256 | Growth |
|---|---|---|---|
| activities | 7 | `81fd90e3dc0559962bdb2d5d574abf6ac07badb3c864c68a474aa8f4c6fd36b2` | pinned |
| album_media | 2 | `a5d043da80dda4fb8a55fd2c3bb57eb0b3a7e52d498dc3a5f4d48831b3e1e503` | pinned |
| albums | 2 | `02361a61ffdc2a6d06cd2d6ba6487b85fddafc3b862ce852db0a63cf6aaf4fcc` | pinned |
| artworks | 88 | `046a72738ca618a513c41caf72198851a8de3bca408ab5528f9b20afb4bea76d` | append-only |
| attribute_packs | 2 | `6301d2ef21a5ce4e91d67670e0a6cc468d07856c86c17f294dc877ead8754291` | pinned |
| captions | 17 | `42a7061c6eb8a70a36464a278f121025148dd259280812a9326f88128ede0316` | append-only |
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
| notice_log | 154 | `f5752cbbc899b039475621f527cf928605c5780952b3f7a405df9a86917e9cc5` | append-only |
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
| walks | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` | pinned |

Depth 4 A2 is this manifest. Next is `tools/verify-prod.ps1` (A3) and restore rehearsal (A4/A5). Do not treat a generator-only run as a production snapshot.

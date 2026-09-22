# TP-4 Sync pull GET for the synced set

Status: DONE (committed locally; push/PR blocked by the environment)

## Task

Implement TDD Phase 3 step 3.6 remainder: a `GET /api/tp/sync/pull` route serving the twinned synced set (not packing-only), plus widening `host/SyncPullChannel::pull()` beyond `ensurePack()`. Previously `host/pb_hooks/routes.pb.js` had POST `/api/tp/sync/push` and no pull; the measured gap blocked 4.7, which waits on a real pull. PR title: `TP-4 Sync pull GET for the synced set`.

## Environment findings (measured)

- This box is Linux; `tools/verify.ps1` and `verify-ui.ps1` are Windows gates (PocketBase exe, OpenCppCoverage) and cannot run here. Node was missing entirely; a Node v22.14.0 linux-arm64 toolchain was installed under `/tmp/opencode/node` so the JS suites actually run locally. Baseline `sync_lib` + `routes_lib`: 84 pass / 0 fail before any change.
- A Linux Qt test tree exists at `_work/build-linux-tests` (Qt 6.11.1, gcc-13, Debug); the full ctest baseline is 127/130 with exactly the three pre-existing Windows-only failures recorded in `docs/reviews/magic-number-hunter.md:131` (`tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app`).
- Pre-existing tree defect, NOT touched by this task: `host/tests/access/rule_freeze.test.js` (and every suite that replays migrations - `derive_fields`) is red on pristine `master` (`b41449e9`) and on the tp-8 branch head. Cause: migration `020` UP's `collectionNames()` guard throws "TEMPLATE_OF names taste_profiles, which does not exist" because brief-20 added `taste_profiles` to `TEMPLATE_OF` while defining the collection in `022_intown.js`, which runs after 020. Verified identical on both pristine trees before attributing anything to TP-4. Kelby's call to fix.
- Push/PR likely blocked like sibling jobs (`git@github.com:KelbyVP/tripplanner.git` not reachable; `gh` absent) - attempted and recorded below.

## Design (as implemented)

- `routes.pb.js` stays registration-only (the 40-executable-line cap): `routerAdd("GET", "/api/tp/sync/pull", ...)` -> `routes_lib.getSyncPull`.
- `sync_lib.js`: `pullConjuncts(template)` parses the row's own **listRule** out of `RULES` - a pull is a read, and the read a template publishes is its list rule. The conjunct parser is now ONE function (`ruleConjuncts`) shared with `pushConjuncts` (updateRule/deleteRule), so the write gate and the read gate cannot drift; `pushAtoms` renamed `ruleAtoms` for the same reason. Fail-closed: no template, "special", or no list rule answers `null` = refuse. `pushableCollections` renamed `syncedCollections` (direction-neutral: the pull route walks the same twinned set the push route and the client registry read); `isPushable` unchanged.
- `routes_lib.js`: `getSyncPull` (auth fail-closed, then one answer per pack collection), `pullCollection` (lists with server privilege, gates every row through `mayPull` = `pullConjuncts(TEMPLATE_OF[collection])` evaluated against the same `callerFacts` push uses; a row whose scope cannot be read is omitted - empty standing satisfies no rule), `pullRow` (`uuid`, server `rev`, and the row's values through `pack_lib.recordValue` - the one reader, so a json column arrives as the value a client sent, not the bytes it is stored as). No query narrows the pull: everything the caller may read; the client keeps what it knows. List bounded at 500 like the other route lists.
- `pack_lib.js`: `collectionFieldNames` is the one reader of a collection's field names (the `fields[i].name` reading `after_write_lib` measured on the live JSVM); `after_write_lib.collectionFieldNames` now delegates to it instead of being a second copy.
- Contract: `GET /api/tp/sync/pull` named in `access-control-contract.md` 7.5 (required both directions by `hook_entry_shape.test.js`).
- Client: `SyncPullChannel` now makes TWO pulls in one `pull()`: the pack fetch it always delegated to (`ensurePack()` - the Pack screen keeps its descriptor-driven path unchanged), and a route GET of `/api/tp/sync/pull` through its own `AssetReplyRouter`, under the bearer asked at send time (packing channel's token, as push does). No bearer yet = no route GET and no error recorded (nothing was owed; the next pull - push settle, pack refresh - sends it). The answer is kept per collection (`pulledCollections()` in wire order, `pulledRows(collection)`), fail-closed: non-200, a 200 that names no collection, and a line without a rows list are refusals with `pullLastError()` set and nothing stored - a 200 that says nothing is not "nothing to pull". `setPulledHook` reports one landed answer; `inFlight()` covers pack and route; `lastError()` semantics unchanged (guards + pack) since nothing consumes them today. Nothing is APPLIED to a store here - that is 4.7's application half.

## TDD trail

- RED (JS, measured): `routes.getSyncPull is not a function`, `sync.pullConjuncts is not a function`, `sync.syncedCollections is not a function` - 10 failing subtests across the two suites.
- The tests caught a wrong assumption before implementation: T3's list rule is `AUTH && SM` (members read backup targets), only its WRITE rules are owner-gated. Tests corrected to RULES, not vice versa.
- GREEN: `sync_lib.test.js` 46/0; `routes_lib.test.js` 48/0; `hook_entry_shape.test.js` 7/0; `stored_json.test.js` 9/0; `phase4_capture.test.js` 9/0.
- RED (C++): with `SyncPullChannel.{h,cpp}` implementation stashed, the new tests fail to compile demanding `pullLastError` / `pulledRows` / `pulledCollections` / `setPulledHook`.
- GREEN: `tst_sync_pull_channel` **17/17** (10 pre-existing + 7 new).
- Mutations: JS - dropping the `mayPull` gate red 2; answering packing-only red 2. C++ - accepting a junk 200 red 1 (`aJunkTwoHundredIsAnErrorNotSilence`). All restored to green after.

## Gates actually run

- JS (Node 22, local): full non-live verify list (159 files, live-PB suites excluded) = **2656 pass / 65 fail / 31 cancelled**, versus pristine-master baseline on the same list **2648 / 64 / 31**. The only NEW red was contract 7.5 naming (fixed); every other failure is the pre-existing `020`/`taste_profiles` replay defect and is byte-identical between the two runs (diff of failing test names: only the contract line).
- C++: full `cmake --build` clean; **ctest 127/130** - the same three pre-existing Windows-only failures as the tp-5 baseline, none touching this change.
- `tools/verify.ps1` (99% line / 94% branch) and `verify-ui.ps1` are Windows-only: NOT run here. Coverage outlook: every new JS branch has a case (both pullConjuncts refusals, mayPull refusals, per-template rows, unreadable scope, empty collection, anonymous+superuser, wire shape); every new C++ branch is exercised (no token, no url, in-flight skip, non-200, junk 200, malformed line, hook, wire order). The Windows gate remains for Kelby.
- `routes.pb.js` is at 20 executable lines (cap 40).

## Files changed

- `host/pb_hooks/routes.pb.js` - register `GET /api/tp/sync/pull`.
- `host/pb_hooks/routes_lib.js` - `getSyncPull` / `pullCollection` / `pullRow` / `mayPull`.
- `host/pb_hooks/sync_lib.js` - `pullConjuncts`, shared `ruleConjuncts`, `ruleAtoms` rename, `syncedCollections` rename.
- `host/pb_hooks/pack_lib.js` - `collectionFieldNames`.
- `host/pb_hooks/after_write_lib.js` - delegates its field-name copy to pack_lib.
- `host/SyncPullChannel.h/.cpp` - the route pull beside the pack pull.
- `host/tests/access/routes_lib.test.js` - route suite + fake-app schema/empty-filter support.
- `host/tests/access/sync_lib.test.js` - pull-conjuncts suite + rename.
- `host/tests/schema/stored_json.test.js` - `collectionFieldNames` cases.
- `host/tests/tst_sync_pull_channel.cpp` - 7 new route tests.
- `docs/access-control-contract.md` - 7.5 names the pull route.
- `docs/tdd-01-architecture.md` - 3.6 row updated; still NOT Done (4.7's blocker per `phase4_capture.test.js`).

## Scope guards honored

No `PortEmergency*`, no `PortsScreen`/`TodayScreen`, no QML, no migrations touched, no live `:8091` writes (nothing here speaks to a server at all; the only PocketBase instances are the gate's temp ones, and none ran on this box).

## PR status

- **Committed**: `db60769f` "TP-4 Sync pull GET for the synced set" on branch `tp-4-sync-pull` (off local master `b41449e9`), 14 files. The working tree holds no other change from this task; `docs/reviews/tp-10-capture-serializer.md` is TP-10's untracked report and was left alone.
- Final check on the committed tree: the four key JS suites 110/0; `tst_sync_pull_channel` 17/17.
- **Push and PR-open are blocked in this environment**: `git push origin` answers `Repository not found` (no SSH access to `git@github.com:KelbyVP/tripplanner.git` from this sandbox) and `gh` is not installed. When green on Kelby's Windows gate (`tools/verify.ps1`, `verify-ui.ps1`), push the branch and open the PR titled `TP-4 Sync pull GET for the synced set`, filed `Travel, Cursor Cloud`:
  - `git push -u origin tp-4-sync-pull`
  - `gh pr create --base master --head tp-4-sync-pull --title "TP-4 Sync pull GET for the synced set"`

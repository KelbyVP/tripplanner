# Session handoff 2026-08-31 — Brief 18 Memories committed

Give the next session this file. Do not deploy. Do not open a PR unless Kelby says so.

**Pushed 2026-08-31 on Kelby's instruction ("Push 17-18 and rest of the branch").** `brief-14/group-positions` is on origin at `c121f4c`; local and origin are level (0/0). The standing "do not push" is spent for this branch state - a *later* push still waits for him.

`docs/SESSION-HANDOFF-2026-08-30.md` is the PR 4 stamp. The rest of this file still holds Brief 15 and the capture review-fix loop. Brief 16 Ports landed as `c876f67` and is on origin. Root `handoff.md` is kelby-mode council; `docs/keel-leftover-map.json` already `allow`s it — do not stage `handoff.md`.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **level with origin** (Briefs 17 and 18 pushed 2026-08-31). No remaining product brief in the 15–18 wave.

| What | State |
| --- | --- |
| Work | Brief 18 Memories committed. Briefs 15–18 are in the tree. |
| Origin tip | Moves with each push; `c121f4c` was the last **product** commit (Brief 18). `c876f67..c121f4c` carried Briefs 17 and 18 on 2026-08-31; doc-only commits followed. Check `git log --oneline -1 origin/brief-14/group-positions` rather than trusting this cell. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. Still migration `016`. `017_face_enrollment.js` is in the tree only. |

**`origin/master` is `ce15818`, not `38f86e6`** - it moved while this branch was local, absorbing Brief 14 through merged PRs #64, #65 and #66. The merge base with master is `27d12ef` (the Brief 14 docs commit), so master already has Brief 14 and the branch carries **62 commits master does not**: Brief 15, the `36b0bb76` capture review-fix stack, and Briefs 16–18. PR #66 is **MERGED**, and pushing to the branch afterwards did not reopen it - there is **no open PR** for those 62 commits. Opening one is Kelby's call. Ignore draft GitHub PRs 25–33.

## Ownership sweep 2026-08-31 (Claude is now the only worker)

Kelby: "You're the only worker that is now working on Tripplanner." Sweep result:

**Nothing was lost.** Working tree clean (only the allowlisted untracked `handoff.md`), no
stashes, one worktree, branch level with origin. Every `execute-plan/*` and sibling branch was
checked with `git cherry` against `brief-14/group-positions`: `phase-1/author-admission`,
`fix/verify-prod-append-only`, `recovery/i3-rewire-2026-08-22` and `phase-1/model-hooks` all
report **zero** unique commits, so they are fully absorbed and are stale refs, not lost work.
The one exception is `fix/comfy-keep-resident` (`3868745`), a single commit with no
patch-equivalent anywhere on the live line - left alone, it predates this wave.

**Both gates re-run at the tip.** These are this session's own runs, not quotes from an older one:

```
PASS  migrations 17/17  collections 35/35 ruled  assertions 2426/2426  coverage line 99.63 branch 95.32  clones 0
PASS verify-ui  tests 78/78  coverage line 99.19 floor 99  branch n/a (MSVC reports no branch number)
```

**One real defect found and fixed.** `PortsViewModel::create()` allocated a fresh instance on
every call and never set object ownership. Ports is a `QML_SINGLETON`, so each QML engine got
its own model, re-ran `g_createAttach` against the shared `ArtworkSession`, and left the engine
holding JavaScript ownership of an object C++ still pointed at. It now caches one instance and
sets `QQmlEngine::CppOwnership`, matching `PackViewModel` and `MemoriesViewModel`. TDD: the new
`createCallsAttachOnce` failed first with `Compared QObject pointers are not the same`, then
passed. **Declare it before `createWithoutAttachStaysEmpty`** - that test builds the same cached
singleton with no attach installed, and once the instance exists the attach can never be
observed. `TodayViewModel::create` and `LeaveByViewModel::create` still carry the old shape;
they are shipped Feature code and were deliberately left alone. That is an open decision.

**Practicum.** `work-20260831-4b823d4b-a1` (Cursor Grok 4.6, Briefs 16-17) had closed
`abandoned` with zero commits and had never been graded. Its two commits were attached by hand
and `praxis/review.ps1` was run on it: 5 findings, 9 of 9 disciplines graded, 4 at D or F. Two
of its findings were **false** and are retired (`rv-0f134f94`, `rv-00e9fa85`): both claimed
`JournalGrain` is unresolvable in `PortsScreen`/`PackScreen`. It is not - `JournalGrain.qml` is
a `QML_FILE` of the module whose URI is `TripPlanner.Skin`, and every screen imports exactly
that. `qmllint` and `tst_ports_screen.qml` pass. The finding that PortsViewModel's `create()`
misbehaves (`rv-ebe935c1`) was **correct** and is what led to the fix above.

**16 commits remain unattributable** - the `36b0bb76` capture stack, `efac1a7`, and `c121f4c`
(Brief 18) were committed by grok-cli sessions that opened no attempt at all, so no row exists
to grade. Filed `rv-f44000ba` against the session rule: grading is triggered by `session.ps1
end`, so a session that never runs `end` escapes grading entirely, and `session.ps1`'s adopt
path says so in its own comment ("deliberately NOT a review... attribution, not a grade").

## Second pass 2026-08-31: "I want all of it done"

Kelby closed the four open items. Three are done; one is blocked by the network, with evidence.

**PR #67 is open.** `brief-14/group-positions` into `master`, 64 commits.
https://github.com/KelbyVP/tripplanner/pull/67

**Look-lock crops: done.** `capture-look-lock.ps1` now takes `-Page` (`leaveby` default, `ports`,
`pack`, `memories`). Fifteen new plates, five skins each, **all fifteen distinct by sha256**. Two
traps are now closed in the script and in `CLAUDE.md`: the skin assertion samples a **navy** pixel
on every page and never kraft, because Port and Plain are both kraft `#ffffff` and a kraft sample
cannot separate them — mislabelled plates being the exact defect the script exists to end; and
only `leaveby` writes `leaveby-fixture.json`, because the tab pages paint an empty plate off no
fixture day. The exe now resolves from repo-root `_work/build` first: `client/_work/build` held an
**Aug 26** binary that predated Ports, Pack and Memories, so a run against it would have plated
screens that were not in the build.

**Screening: it has an owner.** `docs/design-brief-19-screening.md`, written and unbuilt. It ends
the loop TDD 01 §6.6 records (Brief 15 K10 to Brief 18 K5 to nobody). **It does not ship screening
and does not enable share**, and it is explicit about why. Its K3 is the safety inversion: the null
backend holds everything back and never passes anything, so share is unavailable by construction
rather than by a flag. Its K7 keeps `ready()` false even once Tier 0 (metadata screenshot rule,
OCEC eyes) is present, because neither can see a passport or a nude, and a partial screen filling
the `Proposed` column would be a lie with permanent consequences. The blocking dependency is **K8,
the model choice, and it is Kelby's** — product-spec §10.7 forbids hosted vision, and no on-device
content classifier exists in the tree.

**Today/LeaveBy singleton: closed, not deferred.** They keep the fresh-instance shape.
`app/tests/tst_session_attach.cpp` deletes both and re-creates them in the opposite order to prove
the Brief 14 K26 cross-attach contract, so a static cache would hand back freed memory; and Today
owns its `ArtworkSession` as a child, so it never had the shared-session hazard that made Ports
wrong. Do not "align" the three.

### Production `017` is BLOCKED, and it is a network fact, not a decision

Do not re-litigate this from the repo; it cannot be done from `D:\projects\tripplanner`. Measured
2026-08-31:

| Probe | Result |
|---|---|
| `GET :8091/api/health` | `{"message":"API is healthy.","code":200}` — the API is reachable |
| `Test-Path Z:\Dad\Coding\TripPlanner\pb` | **False**. No `Z:` on this machine; `Get-PSDrive` lists C, D, E only |
| `HKCU:\Network` | **empty** — no persistent mapping to restore |
| TCP 445 to `100.102.12.105` | open |
| `net use \\100.102.12.105\IPC$` | **System error 67, the network name cannot be found** — SMB is not serving over Tailscale |
| `Get-SmbShare -CimSession` | WinRM unavailable (not in TrustedHosts, no HTTPS) |
| `cmdkey /list` | credential is **`TERMSRV/Server-2019`** — Remote Desktop, not file sharing |

The `Z:` in the ops scripts is mapped **on the server**, reached by RDP. From here there is HTTP to
`:8091` and nothing else.

`migrate-up.mjs` takes `--data <pb_data>` as a local path and refuses while a server holds it
(`dataDirIsHeldOpen`), so the deploy needs a file copy, a service stop, and local execution. None
is reachable.

**The migration was deliberately NOT applied over the HTTP API.** PocketBase's superuser API can
add fields, but doing so would leave `_migrations` with no `017` row, diverge production from the
migration history, and break the next legitimate `migrate-up`. That is the
workaround-instead-of-root-cause shape `CLAUDE.md` agreement 6 forbids, on the one system where a
wrong write is expensive.

**To unblock, on SERVER-2019 over RDP** (order from `docs/SESSION-HANDOFF-2026-08-25.md` §2 — the
stop is load-bearing, because WAL admits a second writer):

1. `POST /api/backups` for a `pre-017-face-enrollment` rollback point.
2. Stop the PocketBase service.
3. Copy `host/pb_migrations/017_face_enrollment.js` and the hook set to the production `pb` folder.
4. `node host/tools/migrate-up.mjs --data <pb_data>` (libs-only `pb_hooks`; it fails closed on the
   output, because PocketBase 0.39 exits 0 on a failed migrate).
5. `register-and-start.ps1 -Restart`.
6. **Read the three new `users` fields off a live capture.** `verify-prod.ps1` will pass either
   way: `017` adds fields, and the probe compares only rule strings, row counts and `ids_sha256`,
   none of which move.

## Brief 18 — committed

Locked points held: v1 is local review of Brief 15 captures (K1). No Feature folder; ViewModel lives in `client/memories/`. Honest empty is **“Nothing captured.”** The fixture has no `memories` key. Descriptor `kMemoriesDescriptor` on `AssetChannel` under `host/` — no `MemoriesChannel` class. Creds are `TP_MEMORIES_EMAIL` / `TP_MEMORIES_PASSWORD`; `artwork-client@tripplanner.local` stays idle. `ingestRemote` matches `remote_id` only and never appends. `purgeExpired` writes a tombstone. Destinations `id: "memories"`, `stubLine: ""`. Share stays disabled: **“Screening is not ready.”** Banner at most once per calendar day and only when pending count grew. `create()` parents the singleton to `nullptr` (not the QML engine). Duration lines use `m` not `:`. Overlay QML (`MemoryDetail`, `PersonSearch`, `ReviewTray`, `ReviewBanner`) lives in `app/qml/components/` so the Memories QML module does not pull `app/` into `client/.rcc`. `ArtworkSession::attachTo(MemoriesViewModel*)` stores a `QMetaObject::Connection`; do not wrap the ingest lambda in `Qt::UniqueConnection`.

Seven live PRs landed in one tree. Client gate (quoted from the run):

```
PASS verify-ui  tests 78/78  coverage line 99.18 floor 99  branch n/a (MSVC reports no branch number)
```

`CHROME_BUDGET` stays 23. BIND_RE is `Today|LeaveBy|Ports|Pack|Memories`.

## After this commit

1. Pushed 2026-08-31 (Briefs 17 and 18, `c876f67..c121f4c`). No PR opened.
2. Do not deploy. Production stays at `016`.
3. Screening still has no owner (Brief 15 K10 / Brief 18 K29). Look-lock `--page pack` / `--page ports` / `--page memories` crops are still open if he wants them.
4. Applying `017` to `:8091` is an ops step Kelby must authorize.

## Brief 17 — committed

Locked points held: packing is a **descriptor** on `AssetChannel` (`kPackingDescriptor`, no `PackingChannel` class). `PackViewModel` holds **`ITripRepository` only**. Creds are `TP_PACKING_EMAIL` / `TP_PACKING_PASSWORD`, never artwork-client. Last-good is keyed by sanitized packing email. Honest empty is **“No plan on the server.”** / **“No items in this plan.”** Check-off PATCHes `items.state` only. Why-coverage is in `validatePlanDraft`. No Feature folder.

Server K14 (`reasonMissing` in `host/pb_hooks/packing_validate.js`) was already gate-green this session:

```
PASS  migrations 17/17  collections 35/35 ruled  assertions 2426/2426  coverage line 99.63 branch 95.34  clones 0
```

Client gate after the coverage close (quoted from the run):

```
PASS verify-ui  tests 71/71  coverage line 99.11 floor 99  branch n/a (MSVC reports no branch number)
```

Transport gained `IAssetTransport::patch`. `QNetworkArtworkTransport::exchange` sends PATCH via `sendCustomRequest`. Destructor aborts in-flight replies **before** disconnect so `onReplyFinished` sees `m_dying` and does not emit. `ArtworkReply` has an explicit constructor (`status` 0); the in-class initializer was invisible to OpenCppCoverage.

`setPacked` always PATCHes when `canEdit` is true. `canEdit` is only set after scopes, which only run after a token, so the empty-token early return was unreachable and is gone.

Do not add `PackViewModel.cpp` to the K22 `QRegularExpression` allowlist — it splits reasons with `QString::simplified().split`.

Pack tab is live in Destinations (`page: "pack"`, `stubLine: ""`). `AppFrame.qml` calls `Pack.refresh()` on visit.

## Brief 16 — committed and pushed

`c876f67` Ship Brief 16 Ports: land-day list on `ITripRepository`. On origin. The Ports screen, `PortsViewModel`, and Destinations Ports tab are on that commit.

## Capture review-fix loop (`36b0bb76`) — closed

Grok plan `36b0bb76` (design `f4f80a1c`). Eight execute-plan PRs, each independently reviewed to Open: 0, then stacked. Fast-forwarded onto `brief-14/group-positions` from `bf8bdee` (that commit is an ancestor; 0 unique on the product side). On origin since the 2026-08-31 push.

| PR | Branch tip (before stack merge) | Review |
| --- | --- | --- |
| 1 ScanOffer per member | `33a57f2` | 0 open |
| 2 One EXIF / ORT / commitFile | `9291e93` | 0 open |
| 3 MediaTake harvest | `da1894b` | 0 open |
| 4 DayShortlist on ScanOffer | `c0d60a8` | 0 open |
| 5 CaptureSession / ScanSession | `0255382` | 0 open |
| 6 Composition root | `d3755be` | 0 open (re-review) |
| 7 Speech path, metadata enumerate, face skip | `d8ec9a6` | 0 open (re-review 2) |
| 8 Split 1k test files | `ae1688f` | 0 open (re-review) |

PR 8 merged `--no-ff` onto PR 7 as `0cbd6c6`. `d3755be` and `ae1688f` are both ancestors.

Client gate on the stacked tip (worktree matching ctest + OpenCppCoverage; `verify-ui.ps1` start-menu-shortcut still looks for `client\_work\build` inside a `_work` checkout — do not edit `repair-start-menu-shortcut.ps1`):

```
PASS verify-ui tests 67/67 coverage line 99.04 floor 99 branch n/a (MSVC reports no branch number)
```

Held from that loop:

- `LibraryScan::open` does not enumerate while `trip.days` is empty. `TodayViewModel::notifyAll` plants `tripWindowFrom(m_repo->days())` through `setTripWindow`; the first non-empty window opens scan. Fixture `days().size()==17`.
- `wireProduction` in `app/main.cpp` plants no `Fake*`. Null speech backend when `available()` is false.
- Folder enumerate reads a 256 KiB prefix. JPEG uses `parseJpegExif`. Video stamps `dateTakenMs` only for V1–V3 and stores that `MediaInstant` on `prefixInstant`; boxless files bind V5 mtime, not V4 `forceNeedsDay`. Bytes stay empty until `loadBytes` / approve.
- `FaceIndex` remembers zero-face captures in `m_seenCaptures`; a second `indexVisible` does not reopen them.
- Client must not link `Qt6::Multimedia` (`target_link_libraries(TripPlannerClient …)` after stripping `#` comments). QML `DEPENDENCIES QtMultimedia` is allowed. `QtMediaSource.cpp` stays off Client.
- `tst_ashore_window` skip is repo-relative, not a raw `\_work\` path match.
- PR 8 is test-only. `bareSessionPublishesZeroRankedOffers` stays on `tst_capture_session.cpp`.

## Brief 15 — all ten live PRs built

PR 0 remains struck (Phase P). PRs 1–4 were already on the 08-30 handoff. This session built 5–10.

| PR | Commits | Gate (quoted from the run that closed it) |
| --- | --- | --- |
| 5 video | `392fd58` `fcc51f6` | `PASS verify-ui  tests 48/48  coverage line 99.08 floor 99` |
| 6 faces | `5efe04e` `070b4c3` | client `51/51` line 99.1; server `PASS  migrations 17/17  collections 35/35 ruled  assertions 2417/2417  coverage line 99.63 branch 95.31  clones 0` |
| 7 speech | `1256024` `09b9208` | `PASS verify-ui  tests 53/53  coverage line 99.09 floor 99` |
| 8 import | `602d469` `ae500d0` `806a7a6` | `PASS verify-ui  tests 54/54  coverage line 99.01 floor 99` |
| 9 scan | `b6b0ad5` `3f10071` | `PASS verify-ui  tests 59/59  coverage line 99.07 floor 99` |
| 10 clocks | `e6b75bf` `fccdde9` `87d53c5` `4d520e7` | `PASS verify-ui  tests 61/61  coverage line 99 floor 99` |

Each PR: TDD first-red, implementer, independent review, fix until Open: 0. Reviews in `_work/brief-15-prN-review.md`.

Locked orchestrator decision: the brief named the face migration `015_face_enrollment.js`. `015_walks.js` and `016_checkins.js` already exist. The tree has **`017_face_enrollment.js`**. Do not reuse 015.

## Shipped this session (keep true)

- **PR 5.** `QtMediaSource::start(Video)` 1080p60 HEVC else H.264, AAC, 180 s cap, poster JPEG + `duration_ms`, hold-to-video on CameraView, `CaptureStorage` K24. `cameraOpen` stays through `recording`/`saving`. Video stills fill poster only (never harvest JPEG as `video/mp4`). Offscreen fail-closed. No 4K. No Settings.
- **PR 6.** `EnrollmentPhoto` ≠ capture. Five vectors, not averaged, best cosine. Idle-only `faces/<scopeId>/index.json`. `OnnxFaceBackend` app-only (YuNet/SFace under `TP_HAS_ORT` on Android). No UI. `017` adds `enrollment_photos` / `face_signature` / `face_signature_model` on `users`. Collections still 35.
- **PR 7.** `TripPlannerSpeech` static lib. Null backend default. File + index + clock before recognizer. Failures keep audio, empty `transcript`. Do not retarget pending while listening.
- **PR 8.** Copy-whole import. Android `PICK_IMAGES` + `DISPLAY_NAME`. Windows folder picker. Duplicate toasts `Already imported`. No stored URL. K29 live fake transport count stays zero.
- **PR 9.** Scan proposes; traveler approves. `blockhash.c` on thumbnails. Eye preselects, never hides. Watermark after index commit. No device-zone reads in `MediaInstant`/`DayBinder`. V4 low permanently. `OcecEyeBackend.cpp` app-only.
- **PR 10.** Anchors extend `clocks[]`. `QueryInterruptTime` / `elapsedRealtimeNanos` through `IPlatformServices`. Windows R1/R2/R5 off. R0 before GPS session 5b. Failed OS boot-id query caches one process-static id. C45 tests name 2026-10-12 and 2026-10-13.

Capture still under `client/capture/`, `client/faces/`, `client/speech/`, `client/qml/capture/`. Memories is `client/memories/` plus `client/qml/MemoriesScreen.qml`. **No Feature folder.** Multimedia on the **app** target and `tst_qt_capture_sources` only. Client QML may `DEPENDENCIES QtMultimedia`. Client must **not** link `Qt6::Multimedia`. Brief 16 set Ports to `page: "ports"`. Brief 17 set Pack to `page: "pack"`. Brief 18 set Memories to `page: "memories"`.

## Brief 16 — Ports, all five PRs (committed as `c876f67`)

`docs/design-brief-16-ports.md`. No Feature folder. ViewModel under `client/`. `AshoreWindow` moved `features/today/ashore/` → `kit/` so Client does not include a Feature header. `JournalGrain.qml` moved `features/today/qml/` → `client/qml/` (`TripPlanner.Skin`) so PortsScreen does not import `TripPlanner.Today`.

| PR | What landed |
| --- | --- |
| 1 | `PortsScreen` replaces the stub. Empty plate `Ports.emptyLine` = `No ports yet`. `--page ports` opens it. |
| 2 | Land-day filter: `kind` in `{port,embark,disembark}` with non-empty `portName` (11 Escape rows). Roles `name` / `dateLine` / `window` / `isLive` / `date`. |
| 3 | `setTripRepository` from `ArtworkSession::attachTo`. Fixture/Idle → empty plate (K8). Overlay only LastGood/Live. `refresh()` paints snapshot then `repo->refresh()`. |
| 4 | Tap → `Ports.activateRow` → `rowActivated(QDate)` → AppFrame `destination = "today"` + `Today.selectDate`. |
| 5 | Third line `AshoreWindow::format(gangwayOpenMin, allAboardMin)`. Omit when empty. |

Adaptations from the 2026-08-14 brief (tree had already moved):

- Rows are `DayRow` / `ITripRepository::days()`, not `DayIdentityRow` / `identityState()`.
- `ITripRepository::selectDate` already existed. Today wrapper calls it then `notifyAll()`.
- No `TodayViewModel::instance()`. Share the repo via `CreateAttach` / `app/SessionAttach.cpp` (Leave-by pattern). `create()` never plants `FixtureRepository`.
- `DayTripRepository::days()` returns fixture rows when identity is idle. Ports early-returns empty when `source() == Fixture` **or** `state() == Idle`.

Look-lock crops (`--page ports`) from the brief were **not** captured.

Client gate after Brief 16:

```
PASS verify-ui  tests 68/68  coverage line 99 floor 99  branch n/a (MSVC reports no branch number)
```

`tst_ports_screen.qml` pins `showingEmpty` and `empty.text === Ports.emptyLine`. It does not assert `empty.visible` (offscreen Qt has no font directory; `Text.visible` stays false).

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`.

## Gates (quoted)

Latest client (Brief 18):

```
PASS verify-ui  tests 78/78  coverage line 99.18 floor 99  branch n/a (MSVC reports no branch number)
```

Stacked `36b0bb76` tip `0cbd6c6` (before Brief 16):

```
PASS verify-ui tests 67/67 coverage line 99.04 floor 99 branch n/a (MSVC reports no branch number)
```

PR 10 close, before the review-fix stack:

```
PASS verify-ui  tests 61/61  coverage line 99 floor 99  branch n/a (MSVC reports no branch number)
```

Latest server (PR 6; later PRs client-only):

```
PASS  migrations 17/17  collections 35/35 ruled  assertions 2417/2417  coverage line 99.63 branch 95.31  clones 0
```

Coverage skip **and** OpenCppCoverage exclude (exact name): `QtMediaSource.cpp`, `OnnxFaceBackend.cpp`, `OcecEyeBackend.cpp`, vendored `blockhash.c`. Do not exclude `CaptureStorage.cpp`, `MediaInstant.cpp`, `MediaImport.cpp`.

keel-check needs **pwsh**. Wrapper: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`.

## Next session

1. **Briefs 15–18 are committed locally.** Screening still has no owner (Brief 15 K10 / Brief 18 K29): `Share this day with the trip` ships disabled. Look-lock `--page pack` / `--page ports` / `--page memories` crops are still open if he wants them.
2. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
3. Do not deploy. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`. Applying `017` to `:8091` is an ops step Kelby must authorize; migrations apply through `migrate-up.mjs` with a libs-only `pb_hooks` **before** hooked start.
4. Root `handoff.md` stays untracked (leftover-map `allow` already present).

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Capture is `client/capture/`. Faces `client/faces/`. Speech `client/speech/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Multimedia must not land on Client/Core — app target + `tst_qt_capture_sources` only.
- Host → Client is legal. Client → Host is not. CaptureController must not include `ArtworkSession`.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only. K21 never writes `device_local.json`.
- BIND_RE is `Today|LeaveBy|Ports|Pack|Memories`. Toasts bind `Capture.toast`. Scan `PortsScreen.qml` / `PackScreen.qml` / `MemoriesScreen.qml` only — do not glob all of `client/qml` (Capture literals blow the chrome budget). Do not put `app/` QML in the Memories QML module. Do not use `':'` in `MemoriesViewModel` (K22). Do not wrap the memories ingest lambda in `Qt::UniqueConnection`. `create()` must not plant AppData; tests inject `FakeCaptureIndex`.
- Halifax walk brief pin **18** vs live manifest **17**: do not “fix”.
- `probe()` stays false offscreen. No `QEventLoop` / `processEvents`.
- `CameraView` Loader follows `cameraOpen`, not `state === "preview"`.
- Video `finishStill` fills poster only. Hang toasts: photo/video `Need the camera`; voice `Need the mic`.
- Indexing faces is idle only. A take records zero detector calls.
- Scan never auto-imports. Eye never hides a frame. Grouping never full-decodes.
- Windows clock rungs R1/R2/R5 stay disabled until W4.
- Do not delete `ESCAPE_SHIP_TIME_OFFSET_MIN` row **2026-10-13**.
- Do not enumerate the library while the trip window is empty. C45 closer is binder-only; do not add `2026-10-13` as a Today swipe page.
- Folder video prefix must not write V5 mtime into `dateTakenMs`. `open()` keeps V1–V3 via stored `MediaInstant`.
- `git worktree` checkouts belong under `TripPlanner\_work\`, never as `D:\Projects\TripPlanner-<suffix>`.

## Progress files (gitignored `_work/`)

`_work/brief-15-pr5-review.md` through `_work/brief-15-pr10-review.md` — 0 open at close. Matching `*-summary.md` and `*-progress.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.

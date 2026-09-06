# TripPlanner — Handoff

**Working branch:** `brief-14/group-positions`. `origin/master` is `ce15818` and carries waves
1–10 (Briefs 10–14) through PRs #55–#66. This branch carries every wave above 10. What those are
is `CLAUDE.md`'s ledger, not a second list here: this line named waves 11–17 by brief until
2026-09-04, and was stale the day after it was written.

**Where the wave ledger lives:** `CLAUDE.md`, one table, one home. It used to be duplicated here
and the copy fell ten waves behind — it still named wave 7 as current on 2026-09-03, while
`CLAUDE.md` ran to 17. `host/tests/docs/state_truth.test.js` now fails the server gate if a second
wave table appears in this file.

**Do not read a commit count or a PR state out of this file, or out of `CLAUDE.md`.** Both change
under you, and both were false on 2026-09-03. Measure them:

```
git rev-list --count origin/master..HEAD                     # commits master lacks
git rev-list --count origin/brief-14/group-positions..HEAD   # commits origin lacks
gh pr list --state open                                      # open PRs, draft flag included
git merge-base --is-ancestor <ref> origin/master             # exit 0 = that ref is on master
```

PR **#67** was opened on 2026-08-31 for this branch into `master`; `gh pr view 67` answers what
state it is in now. Nine draft PRs, **#25–#33**, sit on abandoned `execute-plan/*` stacks — ignore
them as current work; closing them is on Kelby's list below.

**Production** is on migration `016`, 35 collections. Migrations `017_face_enrollment.js` through
`021` exist in the tree only; the tree is at 21 migrations and 43 ruled collections. Applying them
is `K-4`-class ops. Rollback points, deploy order, manifest and probe live in
`CLAUDE.md` under "Production instance (SERVER-2019)"; `docs/SESSION-HANDOFF-2026-08-25.md` §2
owns the deploy order and it is not the 2026-08-24 order.

**Owner:** Kelby (`kelbyvp@gmail.com`)

This page owns the PR contract, the gate table, ops, the blocked-on-Kelby list, and the next-work
queue. The plan lives in `docs/tdd-01-architecture.md` §8. The wave ledger and the working
agreements live in `CLAUDE.md`. Do not copy any of them here.

---

## Authority

| Document | Owns |
|---|---|
| `docs/tdd-01-architecture.md` | Invariants, gap register, plan/waves, definition of done, decisions |
| `docs/product-spec.md` | Product |
| `docs/app-spec.md` | Client UI |
| `docs/access-control-contract.md` | Who may read or write each row |
| `CLAUDE.md` | Working agreements, TDD, coverage floor, gate commands, **the wave ledger**, production instance state |
| A design brief `## PR Plan` | Remaining screen steps for that brief |
| this file | PR contract, gate table, ops, blocked-on-Kelby list, next-work queue |

---

## State

The wave ledger is `CLAUDE.md`'s single table, Phase P onward. It is not duplicated here, and
`host/tests/docs/state_truth.test.js` fails the server gate if a second copy appears, or if a
blank line severs a row from that table. Read it there, and read its last row for where the work
has reached — a wave number written here is a copy, and copies here have gone stale in a day.

What this page adds:

- `origin/master` `ce15818` carries waves 1–10 (Briefs 10–14). This branch carries the rest.
- Out-of-wave TDD steps **1.2** (autodate, with its C46 comparator tail), **1.5**, **2.1**, **2.2**
  and **2.4** are done and on `master`. Splitting `recovery/i3-rewire-2026-08-22` into PRs is
  **closed, not owed**: `git cherry brief-14/group-positions recovery/i3-rewire-2026-08-22` reports
  no unique commit, and the same holds for `phase-1/model-hooks` and `phase-1/author-admission`.
  This page asked for that split until 2026-09-03, months after it had happened.
- Gap **C46**, the **S1** registration tail and definition-of-done item **9** (`jscpd`) are closed.
  **I3** is closed. `CLAUDE.md`'s "Server architecture" owns the detail.
- Production migrations `012` through `016` are applied; `017` through `021` are tree-only (**K-4**).
  `CLAUDE.md`'s "Production instance (SERVER-2019)" owns the rollback points, the deploy order and
  the current content manifest `docs/phase-a-depth5-2026-08-25.md`.
- Gate numbers belong to the run that produced them. `CLAUDE.md`'s "Current tree" block carries the
  tip numbers; never copy an older one forward.

### Gates

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Paste the `PASS` line from your own run. Do not copy an older number.

| Phase or wave | Gate |
|---|---|
| Phase 0, 1, 2, 2b, G | Server |
| Phase 3, 4, briefs 10–19 | Client |
| Phase A | Neither. Exits on TDD §11 conditions A1–A5. |
| Phase P | Neither. Exits on `app/tools/build-android.ps1` pass lines. |
| Phase 5 | Both, plus the consuming application's own gate. |

A change that touches both halves runs both. Floor: server 99 line / 94 branch (branch on the
deterministic merge `host/tools/coverage-branches.mjs` computes; see `CLAUDE.md` agreement 2);
client line 99. Lower the floor on the command line to measure. Never lower the defaults in the
file.

---

## Blocked on Kelby

The table holds twelve ids. Closed rows stay so the numbers do not move. Remaining ops:
**K-3** push, **K-4** migrations `017`–`021` on `:8091`, **K-5** walks, **K-6** draft PRs,
**K-8** phone, **K-11** council. Each of those needs a **decision only he can take**, a
**push / PR / GitHub write**, something that touches `Z:\Dad\Coding\TripPlanner\pb\` or port
**8091**, or **hardware nobody here has**. Nothing else on this page is blocked. Compiled
2026-09-03, `K-12` added 2026-09-04; K-1, K-2, K-7, K-9, K-10 and K-12 have closed since.
The long form, with file and line citations, is `_work/logs/2026-09-03/outstanding-inventory.md`.
The decision each item asked for, and the command or PR step that follows it, is
`docs/decisions-2026-09-03.md`.

| # | Item | Why it stops here |
|---|---|---|
| ~~**K-1**~~ | **CLOSED 2026-09-05. Brief 19 PR 2 — the screening model (K8).** `docs/design-brief-19-screening.md` | **Decided and built** (`f8af903`, I-3). Zero-shot CLIP ViT-B/32 int8, MIT, fetched under a pinned sha256 and gitignored. `OnnxScreenBackend` is app-target behind `TP_HAS_ORT` and `TP_HAS_SCREEN_MODEL`. `ready()` is true only when the weights on disk hash to the prompt table's `model_sha256`. Sweep 1 (`773ffc4`) wired ONNX Runtime for Windows, so a desktop build with the weights can classify. Write-up `_work/logs/2026-09-04/I-3.md`. |
| ~~**K-2**~~ | **CLOSED 2026-09-05. Brief 19 PR 6 — flip the share gate.** | **Decided and built** (`c4d5419` the gate, `1811210` the plates). `MemoriesViewModel::shareDayEnabled()` is `m_screening && m_screening->ready()` (`client/memories/MemoriesViewModel.cpp`). `shareDayBlockedLine()` is empty once ready and otherwise still "Screening is not ready." The control opens the gallery on one day through `screenDay()`; `--page screening` remains the developer route. Verdicts persist keyed on `model_id` + `model_sha256` + `prompts_version`. `QtScreenMedia` decodes clips on the app target. Six look-lock pages including screening, five skins. Write-up `_work/logs/2026-09-04/I-4.md`. |
| **K-3** | **Push the local commits; decide the open PR for this branch.** | Push and PR opening/merging wait for Kelby unless he says otherwise for a given piece of work. PR #67 covers what was pushed on 2026-08-31; measure what it is missing with the commands at the top of this page. Until a push, Brief 19 exists only on this machine. |
| **K-4** | **Apply migrations `017_face_enrollment.js` through `021` to `:8091`.** Five migrations are tree-only: `017` faces, `018` (B-5), `019_quota_target.js` (B-6), `020_phase1_schema.js` (B-7), `021` the Phase G renames (B-11). `020` and `021` are one window by K6. | A network fact, not a preference: no `Z:` drive here, SMB over Tailscale returns system error 67, WinRM unavailable, HTTP to `:8091` is the only route (`docs/SESSION-HANDOFF-2026-08-31.md` probe table). `migrate-up.mjs` needs a local `pb_data` path and refuses while the service holds it. Needs RDP to SERVER-2019. Deliberately **not** done over the superuser HTTP API — that leaves `_migrations` with no `017` row and breaks the next legitimate migrate. |
| **K-5** | **Populate `walks` on production.** | The collection is live and **empty**. Populating it is a deliberate `host/tools/walk-request.mjs` pass against `:8091` — a production write. The client already ships nine approved ports in `client/assets/leaveby/walk_manifest.json`, so the fixture path is unaffected; the live path has no walk rows. |
| **K-6** | **Close draft GitHub PRs #25–#33.** | Nine stale drafts on abandoned `execute-plan/*` stacks. Every doc says ignore them. Closing them is a GitHub write. |
| ~~**K-7**~~ | **CLOSED 2026-09-06. W4 — the app records its own clock-jump evidence.** `docs/design-brief-15-capture.md`, section 9 "W4, as closed" | The documented half was settled on 2026-09-03: `QueryInterruptTime` **includes** sleep, which is what K39 needs; the brief asked it backwards in three places and `5e5ab76` corrected them. The measured half returned a null — this machine has never slept (96.25 h uptime, zero `Kernel-Power` 42/107 events, hibernation disabled, S0 unsupported) — and waiting for a person with a laptop that had slept was struck. `SleepProbe` now reads both interrupt-time counters at startup and on every resume, records the pair, their difference and the instant in the `sleep_evidence` record of the device store, and keeps the largest divergence this device has ever shown. `clockJumpRungsAvailable()` answers from that recording: **no reading, or one under the 60 s floor, and rungs R1, R2 and R5 stay off**, which is this desktop today and is the same shipped state as before. The brief required the gate removal and the W4 result in one change; the change that removes the hard `false` is the change that reads the recording. `tools/verify-ui.ps1`'s token ban on `QueryUnbiasedInterruptTime` gained a cited, rot-checked one-file allowlist so the measurement can exist at all. |
| **K-8** | **PP1 — attach a physical `arm64-v8a` phone, API 33+, USB, serial in `TP_ANDROID_SERIAL`.** | The emulator prints `PARTIAL`; that is not a toolchain failure. **It now gates nothing in the work list:** K-9 (W3) and K-10 (W5) both closed on 2026-09-06 by decision, and neither could have been decided by a handset. What remains is proving the packaged app runs on real `arm64-v8a` hardware, which is a shipping check rather than a design question. |
| ~~**K-9**~~ | **CLOSED 2026-09-06. W3 — `GENERATION_ADDED` across a Google Photos purge.** Brief 15 §2 | **Decided, not measured, and it needed no device.** The measurement had two possible answers and both ended at the same guard: a hole means §2 needs a second guard, no hole means the second guard costs one integer and one comparison per pass. §2 now states two guards, either alone sufficient — a changed `getVersion()`, or a **non-monotonic `GENERATION_ADDED`** (a live maximum below the `generation_seen` high-water mark). `client/capture/LibraryScanner.cpp` `generationCursorVoid`, `client/capture/ScanState.cpp` `generation_seen`, seven tests in `client/tests/tst_library_scan.cpp`. A void cursor also re-bases `generation_added` to zero — without that the guard bought one full pass and the next one went silent again. A later real purge confirms it. |
| ~~**K-10**~~ | **CLOSED 2026-09-06. W5 — Qt Positioning path to a satellite-derived timestamp on Android.** `docs/design-brief-15-capture.md:1572` | **Decided, not measured, and no device could have decided it.** `QGeoPositionInfo::timestamp()` on Android carries the `Location` object's time field, which the platform fills from the **system clock**; Qt exposes no raw GNSS clock. That is a property of the API surface, so the item had been parked behind hardware (K-8) that could never have resolved it. **The rung is struck.** `trusted_source = gnss` has no producer left: `LocationSource` declares no fix-timestamp accessor, `QtLocationSource` never reads the `Location` time field over JNI, and `writeClockAnchor()` on both sessions takes **no parameters**, so no build can pass one through an argument. Every anchor is `trusted_source = none`, `trusted_ms = 0`, `uncertainty_ms = 0`. The millisecond-exact echo guard went with it: the field it guarded is a snapshot of the system clock taken at fix time and is normally seconds stale, so the guard passed the case it existed to catch. **Evidence 5b stays** - it reads `GPSDateStamp` / `GPSTimeStamp` off the file (rung A2, GPS time by definition) and never touched Qt Positioning; the W5 row conflated the two paths. **R1 has no producer** and a bracket that would have reached it reaches R2, an estimate rather than an exactness claim. The value survives in one cited **reader**, `trustRank` in `client/capture/DayShortlist.cpp`, so a row an earlier build wrote still ranks. `tst_clock_anchor.cpp::noCapturePathCanSetGnssTrust` asserts it off the source: a sweep of every `.cpp` / `.h` under `client/`, `kit/`, `features/`, `app/` and `host/` for the literal and the removed accessor, one allowlisted file, an allowlist-rot check, and a ban on the accessor's name in `QtLocationSource.cpp`. **Review 1 widened that sweep and closed its fail-open half:** the first cut read three directories, so a producer planted in `client/memories/` passed it, and its negative greps were satisfied by a file that simply was not there. An unreadable file, a root matching nothing, and a missing cited file now each fail the test. It comes back only as a **new** row, never a reopened W5: a future Qt release exposing a raw GNSS clock. Decisions and alternatives: `_work/logs/2026-09-04/I-7.md`. |
| **K-11** | **Apply the kelby-mode council findings** (root `handoff.md`). | Not TripPlanner product. Nine findings against the skills corpus at `C:\Users\kelby\.agents\skills\`, idle since 2026-08-27 pending the literal sentence "apply the council findings". That file says do not patch skills until then. It stays untracked and is ignored by `.gitignore:72-78`, which records that it was swept into a product commit twice. Tracking it is a second, smaller decision inside this item. |
| ~~**K-12**~~ | ~~**Where the client reads the ship name after `021`.**~~ **Closed 2026-09-05.** The client reads `segments.vehicle_name` off the segment whose `start`..`end` span the day's date. The name is per DAY now, not per trip: `DayIdentitySnapshot.trip.ship` is gone and `DayIdentityRow::vehicleName` replaced it, so a trip that sails and then flies home names both vehicles instead of one. `DayIdentityProject::vehicleNameFor` is the single author of the covering rule and runs on the live path and the last-good path alike; the last-good file stores the `segments` ROWS, never the resolved answer. No covering segment paints an empty token, never a guess; a half-dated or reversed span covers nothing; a tie resolves to the earlier start, then to the lower id. The descriptor gained one paged `segments` request, and a failed one fails the whole refresh rather than blanking a good cache. Decisions and their alternatives: `_work/logs/2026-09-04/I-1.md`. **Adversarial review round 1 (2026-09-05) closed four more, all fixed and gated** (`_work/logs/2026-09-04/I-1-review-1.md`): a `stay` is not a conveyance and no longer shadows the leg it overlaps with an empty name (a pre-cruise hotel night blanked the token on embarkation day, and `TripSegment::kind` was a persisted field nothing read); both paged identity lists now sort on a total order (`+date,+id`, `+start,+id`), because a pager over a non-unique key can drop a row between pages; a half-wired `AssetIdentityOps` fails with `identity ops incomplete` instead of calling a null slot, pinned by a `static_assert` on the struct size; and **the Escape seed now writes the trip's sailing leg**, because nothing under `host/tools/` ever created a `segments` row and `021`'s MOVE had nowhere to land - the client was right and the collection was empty. |

Standing, unchanged, not new work: rollback points exist for `012`, `013` and `016`; port **8090**
is Health Tracker and is never touched; push tokens stay disabled until Kelby enables one.

---

## Next work — buildable here, in dependency order

Nothing below needs a decision, a push, a production write, or hardware.

| # | Work | Gate |
|---|---|---|
| **B-1** | Correct `CLAUDE.md` and this file to the measured tree state, and gate the class. **Done 2026-09-03**; `host/tests/docs/state_truth.test.js` holds it. | Server |
| **B-2** | Re-run both gates at the branch tip and record the numbers. **Re-done again 2026-09-04 at tip `7078fd4785340058aee9684d597ddf253afbfc81`**, both gates run fresh and sequentially on a clean tree, superseding the `60fa7c4` pair and the 2026-09-03 pair taken at `b318fff`: server `PASS  migrations 21/21  collections 43/43 ruled  assertions 3133/3133  coverage line 99.54 branch 95.09  clones 0`; client `PASS verify-ui  tests 101/101  coverage line 99.16 floor 99  branch n/a (MSVC reports no branch number)`. Both PASS lines are also in `CLAUDE.md`'s "Current tree" block and wave table; logs `_work/logs/2026-09-03/verify-server.log`, `_work/logs/2026-09-03/verify-ui.log`, summarized in `_work/logs/2026-09-03/final-gates.md`. Run the two gates **sequentially** — a concurrent launch on 2026-09-04 once had the client gate exit 1 inside `cmake` configure. Every code change below depends on knowing the tip is green, so re-run rather than trust that line once you have changed code. | Both |
| **B-3** | Brief 15 **W1** — measure the one-in-three figure and the two K38 grouping thresholds from the burst photographs already on `E:\OneDrive`. **Done 2026-09-03** on 413 photographs off Kelby's own camera roll, no new photograph asked of anyone. Brief 15 §6 reads "measured on 41 groups": the score differs from the reference pick 19 times in 41, worse than the estimate. **Code did ship**, against the row's original expectation: §4's scaled 24/40 pair becomes one measured limit of 64, `filenamePrefixMatch` is struck as measured inert, and `OcecEyeBackend::isClosed` stopped returning the model's `prob_open` tensor tested the wrong way. Write-up `_work/logs/2026-09-03/B-3.md`. | Client |
| **B-4** | Reconcile `docs/tdd-01-architecture.md` §8 Phase 4 (steps 4.1-4.7) against shipped Brief 15; mark S15 as owned by Brief 19. **Done 2026-09-04** (`fc0c8f1`, after `230e722` and `63e0f85`). All seven rows re-derived from the tree: 4.1-4.5 done with every cited path on disk, 4.6 and 4.7 open with live probes. One false claim corrected - row 4.5 called all four alarms `Start back`, and Brief 13 K26 locks three `Start back` plus one `Behind.`; `phase4_capture.test.js` now counts the string literals. Write-up `_work/logs/2026-09-03/B-4.md`. | Neither |
| **B-5** | TDD Phase 2 remainder: 2.3 lifecycle out of `*.pb.js` (C9), 2.5 one bootstrap (S5), 2.6 `EXPORT_OF` + mandatory `--scope` (C17a/C17b, an **I6** item), 2.7 content-derived occasion artwork key (C40), 2.8 stamp occasion keys in the exporter (C41), 2.9 likeness consent (C29). **Done 2026-09-03** in eight commits (`0fe4f4e` … `1760b7e`). Open from it: C40's client half in `host/ArtworkEnsure.cpp:163`, and migration `018` is tree-only (**K-4**). Write-up `_work/logs/2026-09-03/B-5.md`. | Server |
| **B-6** | TDD Phase 2b domain rules (`:848-861`): 2b.1–2b.7 plus S35. **Done 2026-09-04**; `docs/tdd-01-architecture.md:848-877` records each step against what landed. Four new twinned packs (vocabulary, timeline, task policy, packing attributes), `pack_lib.js` for the shape cash and entry both had, migration `019_quota_target.js` (`target` → `target_expr`, `assertQuotaTarget` in `AFTER_WRITE`). S35: `assertParentScope` is deleted, `passportMeetsRule` is a cited allowlist entry in `host/tests/schema/rule_exports_called.test.js`, which sweeps every hook library for a rule-shaped export nothing calls. Write-up `_work/logs/2026-09-03/B-6.md`, review `_work/logs/2026-09-03/B-6-review.md`. Phase G (B-11) is unblocked. | Server |
| **B-7** | TDD Phase 1 remainder, tree half only: steps 1.3, 1.4, 1.6-1.20. **Done 2026-09-04** (`82d6db3`, `2e37faa`, `59d2bd5`, plus review `beb8eee`), landing `020_phase1_schema.js`. **Applying `020` to `:8091` is K-4.** The review closed three defects, the largest being `POST /api/tp/sync/push` gating on scope membership alone - the T1 list rule, and no template's update rule - so any scope member could edit or delete another traveler's T2/T4 own-row data; the gate is now the row's own `updateRule`/`deleteRule` parsed out of `RULES`. Still open there: `contested_fields` is unioned and never cleared because no resolution path exists, and the four routes have no live-server test. Write-ups `_work/logs/2026-09-03/B-7.md`, `B-7-review.md`. | Server |
| **B-8** | TDD Phase 3 steps 3.7-3.12: `LayoutService` + dp + text scale, five destinations in C++, `ActionRegistry`, persistent frame, skin collapse, width-class matrix. **Done 2026-09-04** (`d022bd0`, `ab3d213`, `fefd3c3`). 3.8 is a table row per destination; Screening is one of them (Brief 19 PR 6, **K-2**, closed). Two defects fixed under TDD in `fefd3c3`: `JillBottomNav` bound a function call, so all four nav inks kept the previous skin after Ctrl+T; and `LayoutService::setDensity` guarded on `<= 0`, false for NaN. Still open: the 200% text-scale matrix case cannot fail because nothing paints with `Viewport.sp`, the QML colour sweep does not catch a ternary over raw tokens (nine live sites), and most of `LayoutService` has no caller outside tests. Write-ups `_work/logs/2026-09-03/B-8.md`, `B-8-review.md`. | Client |
| **B-9** | TDD Phase 5 shared libraries 5.0-5.3. **Done 2026-09-04.** 5.0 `core-kernel` shipped in wave 18; 5.1 `store` (`dc2e4cc`), 5.2 `auth` (`2176fd1`) and 5.3 `sync` (`6bd331b`) landed this run, with the review `026a6fe`, across three repositories - `D:\Projects\kvp-shared` and `D:\Projects\Diet` each gate-green. Diet's generic seams moved out as shims; no SQLite repository was touched. Adopting `store` and `sync` is B-10. Write-up `_work/logs/2026-09-03/B-9.md`. | Both |
| **B-10** | Phase 3.5 / 3.6 - adopt `store` and `sync`. **3.5 done, 3.6 partial** 2026-09-04 (`c5a739c`, `a30ceb5`, `1f1ee97`). 3.5: all four ad-hoc last-good stores (calendar, leave-by, diary, caption) are records in `kvp_store`, and the diary and caption ones were still truncate-then-write, the F2 defect. 3.6: the synced set is a twinned pack, derivation-gated both ways, and the client registry reads it; the queue landed **unwired** that day - no rev on the wire, `020` tree-only (**K-4**), and nothing at all to carry an envelope. K1 is ruled on at the end of this row, not here. Finding, **fixed 2026-09-04 as defect D-1**: Pack's write PATCHed `items.state`, which `020` deletes; it is on the queue now, against `packing_plans.item_states`, and `AssetChannel::m_packPending` is gone. The transport landed 2026-09-05 as **I-2**: `host/SyncPushChannel` drains the queue to `POST /api/tp/sync/push` under the writing channel's own user token (not a device token - `postSyncPush` gates each row on its collection's rule template, so authorship is the right bearer), `ArtworkSession` wires store, queue and channel, and Pack is editable in the built app. Finishing 3.6 now needs only `020` on a reachable server (**K-4**) and the pull half; **Brief 06b K1 is superseded in part** - one screen's writes leave the device, and there is still no device registration and no full sync. Write-ups `_work/logs/2026-09-03/B-10.md`, `_work/logs/2026-09-04/I-2.md`. | Both |
| **B-11** | Phase G trip generalization, G.1-G.7. **Done 2026-09-04** (`f4a789b`, `baf0c79`, `d82b8c1`, review `d72bf25`). The vocabulary pack gains `trip_kinds`, `place_kinds`, `segment_kinds`, `day_kind_flags` and `trip_kind_defaults`; ten branches in cash, timeline and caption read flags, emptying both C43 allowlist entries; a road-trip fixture rides in the gate beside Escape; migration `021` renames five columns and moves `trips.ship` to `segments.vehicle_name`. Escape behaviour is unchanged and asserted value for value. `021` is tree-only and rides `020`'s window per K6 (**K-4**). The one defect it left open, **K-12**, is closed: the client reads `segments.vehicle_name` per day. Write-ups `_work/logs/2026-09-03/B-11.md`, `B-11-review.md`. | Server |
| **B-12** | C16 residual - `serve` still applied migrations, the shape behind the 2026-08-25 outage. **Done 2026-09-04** (`d22d3fe`, review `6b63578`). `host/tools/serve-guard.mjs` reads `_migrations` read-only and refuses a serve while any migration file is unapplied; both start paths assert before they serve. It refuses, never applies - unattended DDL has no rollback (C26). Deploy note: the four files named under Ops leftovers travel together. Write-ups `_work/logs/2026-09-03/B-12.md`, `B-12-review.md`. | Server |

---

## PR contract

**One step, one pull request. Never bundle.** A step is a numbered row in a TDD §8 phase
table, or a numbered PR in a design brief.

Title form: `<plan unit> <step id> - <one imperative phrase>`

Every PR report has five parts. A missing part is a rejection.

1. **What changed, by file.** Absolute path, one sentence each.
2. **The failing test before the fix, with runner output.** The test must fail before the
   code lands. Documents-only PRs (only `docs/`) have no new production behavior; part 2
   says so.
3. **The verbatim gate `PASS` line after.** Your own run. Documents-only still pastes both
   existing gate lines from a run of the unchanged halves.
4. **What the PR deliberately did not touch.** Name the adjacent defect and the step that
   owns it.
5. **Root cause in one sentence, when the PR is a fix.**

Every part is written under CLAUDE.md agreement 3's phrasing rules — no throat-clearing, no
credibility-signalling, no banned phrase (2026-08-23, extended 2026-08-24), no "I'd rather X now
than Y" staged deliberation. Kelby ignores a report that contains one.

### Acceptance

A PR passes review when all five hold.

1. It satisfies its step's stated test. The test failed first.
2. It breaks no invariant (TDD §4). I1, I5, I6 are the security invariants.
   D11: design against accidents, not adversaries.
3. It weakens no assertion. No test deleted, skipped, loosened, or flagged to turn a gate green.
4. It lowers no coverage floor.
5. It stays inside its step's scope.

### Stop — do not decide

| Condition | Goes to |
|---|---|
| Design, structural, or data-model change the step does not name | **Kelby** |
| Anything that touches `Z:\Dad\Coding\TripPlanner\pb\` or port 8091 | **Kelby** |
| Weaken a test or lower a floor | **Kelby.** Report the real number. |
| Two documents disagree | **The reviewer** |

TDD §8 has its own owner decision points, numbered `K1`–`K10` without a hyphen; they are a
different list from this page's `K-1`–`K-12`. Of those, **K1 is done** (depth 1) and **K2 is done**
(depth 2 copy, manifest, `verify-prod.ps1`, A.5 log).

**Everything currently open for Kelby is K-3, K-4, K-5, K-6, K-8 and K-11 in the table above.**
Do not keep a second copy here; that is how this section came to list two items as open months
after both had shipped — the Brief 11 K10 critical-row rule (done in wave 9) and the production
rollout of migration `013` (applied 2026-08-25). PP1, the physical Android handset, is **K-8**.

Port **8090** is Health Tracker. Do not touch it. Never stop the host.

### Reject on sight

1. No verbatim `PASS` line (documents-only still needs both gate lines).
2. A test changed in the same PR as the code it guards.
3. Scope grew past the step.
4. "Fixed" / "verified" with no output.

A rejected PR returns on the same branch. A repair that needs a design, structural, or
data-model call goes to Kelby, not back to the implementer as a silent widening.

---

## Closed — do not reopen

- Phase P and Phase 0 (through 0.11 / 0.13) are done.
- Brief 15 PR 0 is struck.
- **W1** (the one-in-three figure and the K38 grouping thresholds), **W2** (EXIF offset on traveler
  handsets) and **V4** (video-timestamp phone test) are closed. W1 closed on 2026-09-03 and shipped
  code with it: one measured Hamming limit of 64, the filename-prefix relaxation struck, and the
  inverted eye stage fixed. Residual risk stays in brief 15 K38.
- Gap rows C2, C4, C5, C18, C45, S8 are Resolved in TDD §7. C39 withdrawn.
  C31 is Kelby's D11 ruling.

**No verification item is open.** Every `W` row in
`docs/design-brief-15-capture.md` is closed: W1 measured on 2026-09-03 (413 photographs, and code
shipped with it), W2 and V4 closed by Kelby's 2026-08-15 ruling, W4 on 2026-09-06 when the app
started recording its own clock-jump evidence, and W3 and W5 on 2026-09-06 by decision rather
than by measurement — the closing arguments are in the K-9 and K-10 rows above.

This section holds exactly the `W` rows that brief marks open, which is now none of them.
`host/tests/docs/state_truth.test.js` fails the gate if it lists one the brief has closed, or
drops one the brief still leaves open. It was red from the two commits that closed W3 and W5:
both rewrote the row text here to say "Closed" and left the row standing, and the parser reads
the row's presence rather than its prose, so the gate had been failing since. Sweep 1 lens 0
found it and removed the rows.

---

## Ops leftovers

| Host | Role |
|---|---|
| **SERVER-2019** | PocketBase. Path `Z:\Dad\Coding\TripPlanner\pb\`, port **8091**, Tailscale `100.102.12.105:8091`. Hostname `server-2019.tail5a971b.ts.net`. SSH alias `server2019`. Quadro P2000 cannot run image generation. |
| **dad2023** | Kelby's workstation. RTX 4070. All generative work queues here. |

Ops entry points: `register-and-start.ps1` (`-Restart` after a hook deploy),
`check-foundation.ps1`. Credentials: `TP_ADMIN_*` or `pb-superuser.secrets.json`.
Scheduled task `TripPlannerPocketBase`.

**Both start paths now refuse to serve while a migration is pending** (gap C16's residual).
`register-and-start.ps1` asserts before it kills the listener; `start-pocketbase.ps1` checks
inside its loop before the serve arguments and retries, so applying the migrations is all it
takes to come up. Four files travel together to `Z:\Dad\Coding\TripPlanner\pb\`:
`host/tools/register-and-start.ps1`, `host/tools/start-pocketbase.ps1`,
`host/tools/pb-serve-guard.ps1` and `host/tools/serve-guard.mjs` - the launcher dot-sources the
guard, so a start script deployed without it does not serve. It does say so: the launcher writes
`NOT SERVING: missing ...pb-serve-guard.ps1` to `pb-launcher.log` and retries every 30 s, so
copying the missing file is all it takes to come up. Apply migrations first with
`node migrate-up.mjs --data <pb_data>` on a stopped service.

Shipped ops scripts still on the tree: `host/tools/ops-brief03-closeout.ps1`,
`host/tools/ops-brief04-cash.ps1`, `host/tools/ops-brief05-timeline.ps1`. Production copies live
under `Z:\Dad\Coding\TripPlanner\tools\`.

`host/tools/ops-occasions-artwork.ps1` keeps its filename but now deploys the whole wired hook set,
creates `pb_hooks/pipeline/` on the destination, and **deletes** the seven retired files there.
Leaving them would wire every subject twice. `host/tests/tools/ops_file_list.test.js` walks the
transitive `require` closure and fails the gate if a reached file is not shipped.

Push tokens remain Kelby-only and disabled until he enables a token.
`E:\OneDrive` is machine inventory only; backup destinations are Google Drive
(product-spec §14.6).

Private module: product-spec §7.7. Ask Kelby before working on it.

---

## How Kelby works

- Simplified Technical English. Short sentences. No filler.
- Do not ask him to do what you can do.
- Reproduce. No band-aids. Evidence, not eyeballing.
- He decides. Raise a concern once. If he reaffirms, build it.
- Clean up after yourself. Full paths. Windows 11 + PowerShell.

---

## Open questions (not current work)

Text-fallback API vendor and spend cap. Barcelona one-way flight (outside the app).
Off-tailnet invite front (design settled; ops not). EES/ETIAS timing near 2026-09-26.

---

## Keep this page true

Sailing is **2026-09-26**.

When the plan changes, point at TDD §8. Do not copy the plan. When the wave ledger changes, edit
`CLAUDE.md`'s table. Do not copy it here.

Update on this page only: the blocked `K-n` table when an item closes or a new one appears, the
`B-n` queue when work lands or a dependency moves, and the branch line at the top when the working
branch changes.

Never write a commit count, a push state, a merge state, or a PR state into this page or into
`CLAUDE.md`. Name the command instead. `host/tests/docs/state_truth.test.js` fails the server gate
on a literal ahead-of-master count, on a claim that a branch has reached no pull request, has yet
to reach origin, or has yet to reach `master`, on a second wave table here, on a second blocked
list in `CLAUDE.md`, and on any `docs/` path either file cites that is not on disk. The forbidden
wordings are listed in that file's `ROTTING_CLAIMS`, each with the reason it is there. It reads
prose and cannot tell a quotation from a claim, so name the measured answer rather than restating
the wrong one.

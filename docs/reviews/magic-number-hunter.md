# magic-number-hunter — TripPlanner

Result file. Stage 1 census below, ending `CENSUS_LOCKED`.
Scope: production code only. Out of scope per skill: tests/testdata, HTTP status codes, loop indexes/0-1 flags, unit-conversion literals (60/1000/1024/3600/86400000), vendor, docs. Pack JSON data files are data, not code.
Prior findings cited, not re-filed: `docs/reviews/flash-keep-busy.md`, `docs/overnight-reviews/solid-modular-dsk-high.md`.

## Stage 1 — Census

| id | file:line | symbol or literal | value | kind | exist? | recommended | home | notes |
|----|-----------|-------------------|-------|------|--------|-------------|------|-------|
| D1 | client/capture/CaptureSession.cpp:400 | `180000` | 180000 ms | clip | delete | rewire to shared const | M1 | row clamp |
| D2 | client/capture/CaptureSession.cpp:401 | `180000` | 180000 ms | clip | delete | rewire | M1 | row clamp |
| D3 | client/capture/CaptureSession.cpp:525 | `180` | 180 s | clip | delete | rewire | M1 | remain calc |
| D4 | client/capture/CaptureSession.cpp:672 | `180` | 180 s | clip | delete | rewire | M1 | m_clipRemainS reset |
| D5 | client/capture/CaptureSources.h:171 | `180000` | 180000 ms | clip | delete | rewire | M1 | take projection |
| D6 | client/capture/CaptureSources.h:209 | `180000` | 180000 ms | clip | delete | rewire | M1 | take projection |
| D7 | client/capture/QtMediaSource.cpp:276-277 | `kClipCapS = 180` + `*1000` | 180 s | clip | delete | local const retired | M1 | already named, wrong home |
| D8 | client/capture/QtMediaSource.cpp:333 | `180000` | 180000 ms | clip | delete | rewire | M1 | qBound on harvest |
| D9 | client/capture/QtMediaSource.cpp:334 | `180000` | 180000 ms | clip | delete | rewire | M1 | clipCapped on harvest |
| M1 | client/capture/CaptureSources.h (new) | `kClipCapSeconds` | 180 | clip | move | new const, 9 sites | itself | CaptureSources.h is included by all three files |
| D22 | client/capture/QtMediaSource.cpp:622 | `30 : 60` fps ternary | 30/60 | duplicate | delete | rewire | M4 | quality→fps policy |
| D23 | client/capture/QtMediaSource.cpp:627 | `QSize(1920, 1080)` | 1920x1080 | duplicate | delete | rewire | M4 | profile match |
| D24 | client/capture/QtMediaSource.cpp:638 | `QSize(1920, 1080)` | 1920x1080 | duplicate | delete | rewire | M4 | profile match |
| D25 | client/capture/QtMediaSource.cpp:647 | `QSize(1920, 1080)` | 1920x1080 | duplicate | delete | rewire | M4 | recorder resolution |
| D26 | client/capture/CaptureSources.h:124-126 | `1920` `1080` `30 : 60` | 1920x1080, 30/60 | duplicate | delete | fixture rewires to same consts | M4 | FakeMediaSource mirrors real policy by hand |
| M4 | client/capture/CaptureSources.h (new) | `kVideoWidthPx` `kVideoHeightPx` `kStandardFps` `kSmoothFps` | 1920/1080/30/60 | duplicate | move | new consts, 5 sites | itself | one home for the quality→resolution/fps policy |
| R1 | client/capture/CaptureController.cpp:283 | `15000` | 15000 ms | app-default | rename | `kFaceIdleIntervalMs` | file | single site; timeout must be named |
| R2 | client/capture/CaptureIndex.cpp:735 | `addDays(7)` | 7 d | app-default | rename | `kTrashRetentionDays` | file | trash retention policy |
| R3 | client/PackViewModel.cpp:22 | `i < 12` | 12 words | ui | rename | `kReasonLeadWords` | file | lead/rest split of packing reason |
| R11 | client/capture/QtMediaSource.cpp:142 | `writer.setQuality(92)` | 92 | app-default | rename | `kPosterJpegQuality` | file | poster encode quality |
| R4 | client/CurrencyConverterService.cpp:29-31,35-37 | `1.10` `1.25` `1.35` (6 sites) | 1.10/1.25/1.35 | card | rename | `kUsdPerEur` `kUsdPerGbp` `kUsdPerCad` | file | Brief 21 K6 pins the values; bare today |
| R5 | client/CurrencyConverterService.cpp:57-63 | `0.10` `0.18` `0.15` | 10/18/15 % | card | rename | `kTipDiningEurGbp` `kTipDiningUsd` `kTipTaxiUsd` | file | Brief 21 etiquette rates |
| R6 | client/money/money_view_model.cpp:111-119 | `100` `75` `120` | GBP/EUR/CAD daily | card | rename | `kDailyCashGbp` `kDailyCashEur` `kDailyCashCad` | file | Brief 21 pins; server `kit/data/cash_defaults` pack models per-category unit amounts instead (CAD taxi 40/day vs client 120*0.25=30) — two subsystems, divergence flagged for a brief decision, not rewired here |
| R7 | client/money/money_view_model.cpp:152-154 | `0.5` `0.25` `0.125` | 50/25/12.5 % | card | rename | `kTourSplit` `kTaxiSplit` `kTipSplit` | file | Brief 21 K2 4-part breakdown |
| K5 | client/capture/CaptureSession.cpp:103,542 | `setInterval(50)` + `m_saveTicks < 300` | 15 s = 300x50 ms | app-default | keep | — | — | source-text-pinned by client/tests/tst_capture_video.cpp:570 (`ctrl.contains("m_saveTicks < 300")`); renaming the expression reds the gate without changing behavior |
| K1 | client/capture/DuplicateGrouper.cpp:51 | `kMaxHammingDistance` | 64 | duplicate | keep | — | — | named, derivation comment on site |
| K2 | client/capture/DuplicateGrouper.cpp:70 | `<= 3000` in `within3s` | 3 s | app-default | keep | — | — | named by its function |
| K3 | client/capture/MediaInstant.cpp:308-313 | `15`, `14*60`, `% 15` in `zoneShaped` | quarter-hour skew shape | protocol | keep | — | — | device-tz protocol shape, function-named |
| K4 | client/capture/SleepEvidence.cpp:33 | `60'000` in `sleepDivergenceFloorMs()` | 60 s | app-default | keep | — | — | named accessor is the home |
| K6 | client/LeaveByNotifier.cpp:88-95 | trigger set `120/30/0/+1` | minutes | protocol | keep | — | — | Brief 13 K26 locked alarm bodies (docs/tdd-01-architecture.md:944) |
| K7 | client/PortAgentDirectory.cpp:5-27 | 10-port agent/emergency table | — | card | keep | — | — | Brief 23 §24 sanctions the offline client directory; walks.port_agent carries the walk-specific agent only |
| K8 | client/pack/PortClimateAdvisoryService.cpp:26+ | per-port temps/rain/wind/advisory | — | card | keep | — | — | TASK-CORE-11 October baselines; `kit/data/packing_climate` is per-DATE bands — different meaning, not a duplicate |
| K9 | client/capture/CaptureStorage.cpp:8-11 | `kMinFree` `kHeadroom` `kSmoothBudget` `kStandardBudget` | 50MB/200MB/360000000/202500000 | app-default | keep | — | — | already named |
| K10 | client/screening/VideoSampler.h:19-27; kit/SlackLadder.h:8; kit/FrameChrome.cpp:11; kit/LeaveByTypes.h:76; features/leave-by/GroupLine.h:27 | named constexprs | — | — | keep | — | — | already one home each |
| K11 | client/faces/OnnxFaceBackend.cpp:234-322; client/screening/OnnxScreenBackend.cpp:22; app/FaceProbe.cpp:282-362; client/screening/ScreenImagePrep.* | 224/512/128/320/112 + CLIP mean/std | — | protocol | keep | — | — | model input shapes, commented |
| K12 | client/screening/MetadataScreenRule.cpp:18-33 | device resolution table | — | protocol | keep | — | — | curated allowlist, commented |
| K13 | client/capture/CaptureSources.h:92 | `encodedDurationMs{1000}` | 1000 ms | app-default | keep | — | — | FakeMediaSource fixture default |
| K14 | features/today/qml/JournalPhoto.qml:28,49; features/today/qml/TodayScreen.qml:110 | `0.516` `0.585`; ToolTip.delay 300 | — | ui | keep | — | — | single-site visual ratios / Qt delay |
| K15 | client/qml/Theme.qml | sheet durations | 280/230 | ui | keep | — | — | the named home for sheet durations; features/today/qml/CaptureBar.qml:115 `duration: 160` and :125 `interval: 1500` are toast-specific (fade, re-show), distinct meaning from sheet durations — left as-is |
| D10 | host/tools/restore-rehearsal.ps1:17 | `$ProdUrl = "http://100.102.12.105:8091"` | — | duplicate | delete | param default → "", mjs fallback applies | M3 | restore-rehearsal.mjs:23 `DEFAULT_PROD_URL` is the pinned home (host/tests/tools/restore_rehearsal.test.js:93); mjs:249 already falls back env→default |
| D11 | host/tools/restore-rehearsal.ps1:18 | `$HealthTrackerUrl = "http://127.0.0.1:8090"` | — | duplicate | delete | same treatment | M3 | mjs:258 `DEFAULT_HEALTH_TRACKER_URL` |
| M3 | host/tools/restore-rehearsal.mjs:23,21 | `DEFAULT_PROD_URL` / `DEFAULT_HEALTH_TRACKER_URL` | — | duplicate | move | already the homes | — | no edit needed; ps1 stops mirroring them |
| K16 | host/tools/check-foundation.ps1:7 | `$base = "http://100.102.12.105:8091"` | — | duplicate | keep | — | — | sanctioned production health entrypoint (line 1); PowerShell cannot import the .mjs marker; pb_bootstrap's HOST_LITERAL_ALLOW sweeps .mjs only — gap noted, ps1 layer keeps the literal by design |
| K17 | host/tools/register-deliver-task.ps1 | prod-host env fallback | — | duplicate | keep | — | — | test-pinned by host/tests/tools/generated_code.test.js:114-123 (fallback, not literal-set) |
| K18 | host/tools/lib/pb-connect.mjs:34 | `PRODUCTION_URL_MARKER` | — | protocol | keep | — | — | declared home; swept by pb_bootstrap.test.js over host/tools/**/*.mjs |
| K19 | host/tools/pb-local.ps1 loopback binds; tools/verify.ps1:33 `$Port = 18091` | loopback / gate port | — | live-argv | keep | — | — | gate-pinned (local_instance.test.js:287-299) |
| D12 | host/tools/artwork-worker-lib.mjs:73 | `leaseMinutes: 20` | 20 min | duplicate | delete | import shared default | M2 | |
| D13 | host/tools/walk-worker-lib.mjs:74 | `leaseMinutes: 20` | 20 min | duplicate | delete | import shared default | M2 | |
| D14 | host/tools/walk-worker-lib.mjs:88 | reset `leaseMinutes = 20` | 20 min | duplicate | delete | import shared default | M2 | second copy inside one file |
| M2 | host/tools/asset-lease-lib.mjs:46 | export `DEFAULT_LEASE_MINUTES = 20`; `fallbackMinutes = 20` becomes it | 20 min | duplicate | move | new export, engine is the home | — | caption keeps its own 10 (Brief 09 divergence, documented at caption-worker-lib.mjs:106-109) |
| R9 | host/tools/caption-worker-lib.mjs:60,77,112 | `10` x3 | 10 min | duplicate | rename | one `kCaptionLeaseMinutes` in file | file | three copies of the caption divergence in one file |
| D15 | host/tools/provider-ollama-http.mjs:17 | `timeoutMs == null ? 15000` | 15000 ms | duplicate | delete | reuse `DEFAULT_TIMEOUT_MS` | M5 | file design says decisions live in provider-ollama.mjs; a default timeout is a decision. If import creates a cycle, fall back to named const + cross-ref (decide at apply time) |
| M5 | host/tools/provider-ollama.mjs:30 | `DEFAULT_TIMEOUT_MS` | 15000 ms | duplicate | move | already the home | — | no edit needed |
| R10 | host/tools/artwork-providers/sdxl-comfyui.mjs:56,91 | `600000` x2 | 10 min poll timeout | duplicate | rename | one `kDefaultPollTimeoutMs` in file | file | two copies in one file |
| K22 | host/tools/comfy-lifecycle.mjs:18; host/tools/generate-escape-captions.mjs:31 | `READY_TIMEOUT_MS` `TIMEOUT_MS` | 120000/60000 | app-default | keep | — | — | named |
| D19 | host/pb_hooks/entry_rules_lib.js:20 | `DETAIL_LIMIT = 1000` | 1000 chars | duplicate | delete | use packLib.DETAIL_LIMIT | M6 | file already requires pack_lib.js:10 |
| D20 | host/pb_hooks/packing_lib.js:13 | `DETAIL_LIMIT = 1000` | 1000 chars | duplicate | delete | use packLib.DETAIL_LIMIT | M6 | same |
| D21 | host/pb_hooks/cash_planner_lib.js:16 | `DETAIL_LIMIT = 1000` | 1000 chars | duplicate | delete | use packLib.DETAIL_LIMIT | M6 | same |
| M6 | host/pb_hooks/pack_lib.js | export `DETAIL_LIMIT = 1000` | 1000 chars | duplicate | move | pack_lib owns truncate (:97), it owns the limit | — | pack_lib.js:10 already documents "a 1000-character detail limit"; migrations pin detail text max 1000 (003_reminders.js:118, 005_entry_requirements.js:67) — schema layer stays |
| R8 | host/pb_hooks/caption_lib.js:792 | `timeout_ms: 15000` | 15000 ms | duplicate | rename | `kEngineTimeoutMs` + cross-ref comment | file | PocketBase VM cannot import host/tools/provider-ollama.mjs:30 — cross-runtime rewire impossible; named + cross-referenced instead |
| K21 | host/pb_hooks/invite_lib.js:155 `.slice(0, 120)`; walk_method_pack.js:190 `default_buffer_min: 15` | 120 / 15 | — | card | keep | — | — | 120 mirrors schema label max (003_reminders.js:99); 15 is pack data |
| C1 | client/memories/VoyageStatsService.cpp:15-29 (berth table), :31-44 (haversine) | per-port coords, earthRadiusKm | — | duplicate | cite | — | — | already filed: flash-keep-busy.md:131-136 ("second home for berth data already versioned in the twinned pack"); haversine clone of RouteMetricsService |
| C2 | features/leave-by/RouteMetricsService.h:16-19 (4.5/25.0/4) + haversine copy | walk/taxi paces, rank overhead | — | duplicate | cite | — | — | already filed: flash-keep-busy.md D1 (dead code, deletion is the remedy) + solid-modular-dsk-high.md:78 finding 7 |

Not census items (checked, clean): `client/store/`, `client/sync/`, `client/platform/` (unit conversions only), `app/` (protocol numbers only), `host/pb_migrations/` (schema maxes only, K15/K21 layer), `features/leave-by/LeaveByEngine.cpp`, `kit/` libs, pack JSON files.

CENSUS_LOCKED

Counts: total 62 — delete 23, move 5 (M1, M2, M4, M5, M6), rename 11, keep 21, cite 2.
First five deletions: client/capture/CaptureSession.cpp:400, :401, :525, :672, client/capture/CaptureSources.h:171.

## Stage 2 — Homes (apply order)

1. Clip cap: add `kClipCapSeconds = 180` to `client/capture/CaptureSources.h`; delete D1-D9 (CaptureSession.cpp x4, CaptureSources.h x2, QtMediaSource.cpp x3).
2. Video policy: add `kVideoWidthPx/kVideoHeightPx/kStandardFps/kSmoothFps` to `CaptureSources.h`; delete D22-D26.
3. C++ renames: R1, R2, R3, R11, R4-R7 (file-local constexprs).
4. Lease: export `DEFAULT_LEASE_MINUTES = 20` from `asset-lease-lib.mjs`; delete D12-D14; collapse R9.
5. Timeout: delete D15 (import or named-const fallback per cycle check); collapse R10.
6. Rehearsal URLs: delete D10-D11 (ps1 params default to "", pass through; mjs env/default fallback already test-pinned).
7. pb_hooks: export `DETAIL_LIMIT` from pack_lib.js; delete D19-D21; rename R8.

Tests: C++ via cmake/ctest with `-DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64`. JS gates (`node --test host/tests/...`, incl. pb_bootstrap, restore_rehearsal, walk/artwork/caption worker tests) and the PowerShell gates cannot run on this Linux box — no node, no pwsh. Recorded per-item in Stage 3.

## Stage 3 — Replace

### Applied on this box (Linux, cmake/ctest verified)

Apply 1-2 (clip cap + video policy) — DONE:
- `CaptureSources.h`: added `kClipCapSeconds = 180`, `kVideoWidthPx/kVideoHeightPx = 1920/1080`, `kStandardFps/kSmoothFps = 30/60` after the includes (M1 + M4 homes).
- Deleted D1-D9: CaptureSession.cpp:400,:401 (`row.durationMs` clamp), :525 (`qMax(0, 180 - ...)`), :672 (`m_clipRemainS = 180`); CaptureSources.h:183,:221 (`t.clipCapped` / `take->clipCapped`); QtMediaSource.cpp duration-throttle lambda and stop-clamp (dropped local `kClipCapS`).
- Deleted D22-D26: QtMediaSource.cpp fps ternary + `>= 60.0` checks + two `QSize(1920, 1080)` + recorder resolution; CaptureSources.h FakeMediaSource video branch now mirrors via the same consts.
- Found during apply (not in locked census): QtMediaSource.cpp:649 bit rates `9000000/16000000` — same policy family, added `kStandardVideoBitRate/kSmoothVideoBitRate` to the same home. Addendum row R12, count now 63 (rename 12).

Apply 3 (C++ renames) — DONE:
- R1 `CaptureController.cpp`: `m_faceIdle.setInterval(kFaceIdleIntervalMs)` (file anon-ns constexpr, 15000).
- R2 `CaptureIndex.cpp`: `now().addDays(kTrashRetentionDays)` (file anon-ns, 7; tst_capture_index.cpp:617 behavior pin unchanged).
- R3 `PackViewModel.cpp`: `kReasonLeadWords` (12) in splitReason.
- R11 `QtMediaSource.cpp`: `kPosterJpegQuality = 92`; function `encodeJpeg92` renamed `encodePosterJpeg` (no external references; quality literal now in the const).
- R4/R5 `CurrencyConverterService.cpp`: file-top constexpr block `kUsdPerEur/kUsdPerGbp/kUsdPerCad = 1.10/1.25/1.35`, `kTipDiningEurGbp/kTipDiningUsd/kTipTaxiUsd = 0.10/0.18/0.15` (Brief 21 K6 comment).
- R6/R7 `money_view_model.cpp`: anon-ns `kDailyCashGbp/kDailyCashEur/kDailyCashCad = 100/75/120`, `kTourSplit/kTaxiSplit/kTipSplit = 0.5/0.25/0.125` (Brief 21 comment).

Apply 4-5 (JS lease/timeout) — DONE (syntax-review only, no node):
- M2 `asset-lease-lib.mjs`: exported `DEFAULT_LEASE_MINUTES = 20`; `leaseExpiry` fallback uses it.
- D12/D13/D14: artwork-worker-lib.mjs and walk-worker-lib.mjs import it (both already imported from the engine); `flags.leaseMinutes` reset uses it.
- R9 caption-worker-lib.mjs: file-level `CAPTION_LEASE_MINUTES = 10` with Brief 09 divergence comment; three `10` sites read it.
- D15 provider-ollama-http.mjs: `DEFAULT_TIMEOUT_MS = 15000` now DEFINED there (leaf file; provider-ollama.mjs imports it, so importing back would be a cycle — fallback chosen per census note), used in `postGenerate`. provider-ollama.mjs imports + re-exports it, keeping the public name host/tests/walk/provider_ollama.test.js:36 pins.
- R10 sdxl-comfyui.mjs: `DEFAULT_POLL_TIMEOUT_MS = 600000`, both sites read it (provider.test.js:369-373 behavior edge unchanged).

Apply 6 (rehearsal URLs) — DONE (syntax-review only):
- D10/D11 restore-rehearsal.ps1: param defaults now `""`; comment points at restore-rehearsal.mjs homes. Verified fall-through: mjs arg parser skips `--prod-url` with empty next (`a === "--prod-url" && next`), empty env is falsy, chain `f.prodUrl || bag.TP_PROD_URL || DEFAULT_PROD_URL` reaches DEFAULT_PROD_URL/DEFAULT_HEALTH_TRACKER_URL; port validation (8090/8091 guards) unchanged. No test pins the ps1 defaults (local_instance.test.js forbids only PB_LOCAL/RUN_LOCAL/SEED files).

Apply 7 (pb_hooks) — DONE (syntax-review only):
- M6 pack_lib.js: `var DETAIL_LIMIT = 1000` above `truncate` with gap-S18 comment; added to `module.exports`.
- D19/D20/D21: entry_rules_lib.js, packing_lib.js, cash_planner_lib.js local copies deleted; four call sites use `packLib.DETAIL_LIMIT`.
- R8 caption_lib.js: `var ENGINE_TIMEOUT_MS = 15000` near the pack-version consts with cross-runtime cross-ref to provider-ollama.mjs `DEFAULT_TIMEOUT_MS`; defaultParams reads it.

### Verification

- C++ (this box): full cmake configure at repo root (`-G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64`), full build clean (one pre-existing vendor deprecation warning in kit/vendor/auth). Full ctest: 120/122 passed. Regressions fixed during run:
  - `tst_qt_capture_sources::videoSourcePinsEncodeAndFailClosed` pins source text `1920/1080/60/180` in QtMediaSource.cpp; updated the pin to read CaptureSources.h literals (`kVideoWidthPx = 1920` etc.) plus const-name presence in the .cpp — same intent, honors the one-home rewire. Passes.
  - `tst_artwork_pipeline_log::defaultPathIsRoamingTripPlannerLogs` and `tst_qml_today::test_injected_cache_file_is_the_image_source` FAIL here for Windows-only reasons: the first hard-pins `AppData/Roaming/...` (Linux QStandardPaths differs); the second hard-codes `file:///D:/projects/tripplanner/...webp` (D:\ path absent on Linux). Neither touches a file edited by this task — pre-existing environment failures on this box, must pass on Kelby's Windows gate.
- JS/PowerShell gates NOT RUN — no node, no pwsh on this box. Edits in host/tools, host/pb_hooks, restore-rehearsal.ps1 are syntax-review-only. Exact commands for the Windows box:
  - `node --test host/tests/tools/pb_bootstrap.test.js host/tests/tools/restore_rehearsal.test.js host/tests/tools/local_instance.test.js host/tests/tools/generated_code.test.js`
  - `node --test host/tests/walk/provider_ollama.test.js host/tests/artwork/provider.test.js` (and the worker-lib suites)
  - `pwsh tools/verify.ps1` (restore-rehearsal.ps1 is ASCII-checked by its gate; mjs coverage-exclude list in verify.ps1 unchanged)

MAGIC_NUMBERS_BLOCKED — C++ applies verified green on this box; the node and PowerShell gates cannot run here (no node, no pwsh), and two pre-existing Windows-only test failures are noted above.

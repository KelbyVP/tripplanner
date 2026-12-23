# Master Tasks Board: TripPlanner v1.0.2 Ship Record

| Field | Value |
|---|---|
| **Project** | TripPlanner ("Are We There Yet") — Windows + Android (Qt `6.11.1` / C++20 / QML), PocketBase `0.39.5`, Offline-First |
| **Release** | `1.0.2` (`TP_VERSION_CODE = 10002`, 26 migrations `001`-`026`, 51 ruled collections, 26 design briefs `03`-`27` + `06b`) |
| **Target** | Complete Shippable Multi-Trip v1.0.2 Release (Cruises, Flights + Hotels, Road Trips, Rail) |
| **Last Updated** | 2026-12-23 |

## Phase Execution Summary

| Phase | Focus | Sub-Phases | Status |
|---|---|---|---|
| **Phase 1** | Repo hygiene, `qmlcachegen` fix, brittle regex test pruning, cross-platform `verify:server` & cached CI | `1A`, `1B`, `1C` | **DONE** |
| **Phase 2** | P0 runtime bugs (`SessionAttach`, `LateGate`, `OrtSession`, Qt6 `AudioOutput`, `UpdateService`) & server crash fixes | `2A`, `2B`, `2C` | **DONE** |
| **Phase 3** | Real invite JWT auth, `X-TP-Device`, migration `025` (`T3O` owner-only `backup_targets`) & WAL SQLite two-way sync | `3A`, `3B`, `3C` | **DONE** |
| **Phase 4** | Multi-trip calendar synthesis, `CatalogRemote`, trip-isolated `TravelItemStore`, `ExpenseStore` ledger & persistent `Prepare`/`Pack` | `4A`, `4B`, `4C` | **DONE** |
| **Phase 5** | Memories JWT auth, `Tier0Screen` + late-init races, multi-photo SFace cosine search, YuNet->OCEC eye crops & Drive v3 hardening | `5A`, `5B`, `5C` | **DONE** |
| **Phase 6** | Android v2/v3 release keystore signing, Windows x64 packager, dual-platform OTA manifest, post-Keel DPAPI ops & v1.0.0 cut | `6A`, `6B` | **DONE** |
| **Phase 7** | Responsive full-viewport desktop/tablet shell, reachable Settings & 5-skin switcher, Ports->InTown + Back, per-row Prepare `?`, Brief 27 `VoyageStatsCard` & full-repo C++/QML/server verification | `7A`, `7B` | **DONE** |
| **Phase 8** | Migration `026` fail-closed security & device hardening, auth-refresh & conflict/delete sync, loopback PKCE Drive OAuth, encrypted Drive backup, Inno Setup installer, runtime `clip_vision_int8.onnx` fetcher, Gemini zero-overage `/api/tp/ask`, & full `Prepare`/`Money`/`Plan`/`Memories` modules (`v1.0.2`) | `8A`–`8E` | **DONE** |

## Completed Engineering Backlog

### Phase 1 — Repo Hygiene, Gate Pruning & Fast CI (DONE)
- [x] **P1-01**: Removed broken `.cursor/skills/{fleet,wave}` symlinks, portable `.claude/settings.json` hook paths, and 299 unreferenced historical logs.
- [x] **P1-02**: Fixed `Skin`/`Theme` bindings in [`features/onboarding/qml/OnboardingOverlay.qml`](../features/onboarding/qml/OnboardingOverlay.qml) and `modelData` in [`features/travel/qml/TravelItemSection.qml`](../features/travel/qml/TravelItemSection.qml); re-enabled `qmlcachegen`.
- [x] **P1-03**: Pruned 30 brittle AST/prose-policing JS tests, fixed cross-platform Node suites, aligned [`client/tools/word_budget_check.py`](../client/tools/word_budget_check.py) to 40 words/screen, and included `AppServices.cpp` + `OrtSession.cpp` in C++ coverage.
- [x] **P1-04**: Added cross-platform [`host/tools/verify-server.mjs`](../host/tools/verify-server.mjs) and split/cached GitHub Actions in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml).

### Phase 2 — P0 Runtime & Backend Crash Hotfixes (DONE)
- [x] **P2-01**: Wired `PlanViewModel` and `MoneyViewModel` in [`app/SessionAttach.cpp`](../app/SessionAttach.cpp), enforced `QQmlEngine::CppOwnership`, added `AppServices` RAII + `LateGate` shutdown safety, unified `QSettings`, and attached `AudioOutput` to voice `MediaPlayer` instances.
- [x] **P2-02**: Matched exact resource filenames in `ortLoadModelBytes` ([`client/vision-onnx/OrtSession.cpp`](../client/vision-onnx/OrtSession.cpp)), added Android API 33+ `POST_NOTIFICATIONS` permission helper, and made `UpdateService` dual-platform (`windows-x64` + `android-arm64`).
- [x] **P2-03**: Replaced uncaught `unmapped country` errors in [`host/pb_hooks/entry/entry_rules_lib.js`](../host/pb_hooks/entry/entry_rules_lib.js) with graceful advisories + per-trip isolation + past-trip cutoff, isolated `T2` passport scope prompts, and fixed `/api/tp/intown/commit` schema fields.

### Phase 3 — Real Auth, Migration `025` & Unified Scoped SQLite Sync (DONE)
- [x] **P3-01**: Issued real user bearer JWT + `home_scope` on `POST /api/tp/register`, persisted onboarding credentials in `ISecretStore`, and propagated `X-TP-Device` across all PocketBase requests with revocation enforcement.
- [x] **P3-02**: Shipped migration `025_sync_rev_and_rules.js` (`rev`, `contested_fields`, tombstones on post-020 collections, `T3O` owner-only `backup_targets`, `published_media` relations, and `conflicts` tracking).
- [x] **P3-03**: Built WAL-mode SQLite persistence (`SqliteConnection`, `SqliteKeyValueStore`, `SqliteRecordStore`, `ScopedCatalogStore`) and wired two-way `SyncPushChannel` (create/update/tombstone) + `SyncPullChannel` (`WriteQueue::applyRemote()`).

### Phase 4 — Generalized Multi-Trip Core Product Loops (DONE)
- [x] **P4-01**: Synthesized non-*Escape* active-trip day calendars from `TripCatalogRecord` + `SegmentCatalogRecord` + `DayEventStore`, and wired `CatalogRemote` PocketBase sync for `trips`, `segments`, and `occasions`.
- [x] **P4-02**: Isolated `TravelItemStore` SQLite catalogs per active trip (`travel_items:<tripId>`) and wired onboarding JWT + `home_scope` fallback in `TravelItemsRemote`.
- [x] **P4-03**: Added synced `ExpenseStore` + `ExpenseLedgerCard` in Money with live currency quote overrides, persistent `PrepareViewModel` passport/nationality + land destination climate stops, and custom multi-trip `PackViewModel` items.

### Phase 5 — Memories, Screening, Face/Eye Pipeline & Drive Backup Hardening (DONE)
- [x] **P5-01**: Supported passwordless JWT bearer sessions in `AssetChannelMemories`, wired `Tier0Screen` into production `ScreeningService`, fixed late-init `Memories`/`Screening`/`FaceIndex` startup races, and scoped `FaceIndex` per onboarded user.
- [x] **P5-02**: Stored all up to 5 valid 128-d enrollment vectors in `PeopleVM::enrollPerson`, added SFace cosine similarity search (`>= 0.363f`) in `PeopleVM::findPerson`, and decoded YuNet `kps_8/16/32` eye landmarks into clamped eye crops for `ocec.onnx`.
- [x] **P5-03**: Added `expires_at` tracking + proactive refresh and 1-time `HTTP 401` retry in `DriveUploadTransport`, switched uploads to `/upload/drive/v3/files`, omitted empty `parents` metadata, added async `storageQuota` lookup, and emitted live `backupChanged` updates.

### Phase 6 — Release Tooling, DPAPI Ops & v1.0.0 Cut (DONE)
- [x] **P6-01**: Added `TP_RELEASE_KEYSTORE_*` v2/v3 APK signing to [`app/tools/android-sign.ps1`](../app/tools/android-sign.ps1), Windows x64 Release packager [`app/tools/package-windows.ps1`](../app/tools/package-windows.ps1), and dual-platform `latest.json` publishing in [`app/tools/publish-release.ps1`](../app/tools/publish-release.ps1).
- [x] **P6-02**: Fixed post-Keel `host/tools` resolution in [`host/tools/ops-common.ps1`](../host/tools/ops-common.ps1), added DPAPI `password_dpapi` support in [`host/tools/secrets.ps1`](../host/tools/secrets.ps1), bumped `CMakeLists.txt` to `1.0.0` (`TP_VERSION_CODE = 10000`), and reconciled all project documentation.

### Phase 7 — Responsive Desktop/Tablet Shell, Reachability, Retrospective Card & Full-Repo Verification (DONE)
- [x] **P7-01**: Removed the `400x852` desktop phone-bezel clamp in [`app/qml/AppFrame.qml`](../app/qml/AppFrame.qml) and [`app/qml/main.qml`](../app/qml/main.qml) (`1120x820` desktop default), centered content columns at `Theme.contentMaxWidth` (`840`) across `TodayScreen`, `PlanScreen` (`4`-column desktop grid), `PortsScreen`, `PrepareScreen`, `InTownScreen`, `MemoriesScreen`, and `SettingsScreen`, and constrained modal sheets to `Theme.dialogMaxWidth` (`520`).
- [x] **P7-02**: Added live 5-skin chip switcher (`aboutSkinChoices`) and `"Theme map"` Settings launcher (`aboutThemeSettings`) to [`client/qml/trip/AboutSheet.qml`](../client/qml/trip/AboutSheet.qml), wired `"In Town"` (`portInTownAction`) on [`client/qml/PortsScreen.qml`](../client/qml/PortsScreen.qml) into `AppFrame.openInTownForPlace` plus `intownBack` + unblocked `Can't`/`Skip` buttons on [`client/qml/InTownScreen.qml`](../client/qml/InTownScreen.qml), wired per-row Prepare `?` explainability into centered [`client/qml/prepare/WhySheet.qml`](../client/qml/prepare/WhySheet.qml), and embedded Brief 27 [`client/qml/memories/VoyageStatsCard.qml`](../client/qml/memories/VoyageStatsCard.qml) in [`client/qml/MemoriesScreen.qml`](../client/qml/MemoriesScreen.qml).
- [x] **P7-03**: Fixed C++ gate & teardown invariants (`SqliteConnection` `qAddPostRoutine` shutdown before `QtSql` static teardown, `FixtureTrip::applyCatalogTrip` Escape fixture preservation, `OnboardingProduction` `CppOwnership`, `TimeDomain` single-clock rule, `CaptureController.cpp` `< 500` line limit, `ServerSession` single-trip env refresh guard, and POSIX `tst_artwork_pipeline_log` path assertion); verified `158/158` C++ Qt6 test binaries, `4/4` live offscreen `QtQuickTest` QML suites (`233/233` QML tests), `663` Node tool tests, all UI/static/contrast/word-budget gates, and `3,313` live PocketBase `0.39.5` server tests (`0` clones).

### Phase 8 — Security Hardening, Installer, Vision/Capture Polish & Full Product Modules (`v1.0.2`, DONE)
- [x] **P8-01 (Server & Security)**: Shipped migration `026_tripplanner_security_hardening.js` (`T8R` scoped `conflicts`, `T1` worker rules, owner/creator rules on `published_media`, `likeness_consents`, `location_shares`), fail-closed `assertActiveDevice` (`X-TP-Device`) across custom routes and CRUD hooks, `onRecordDeleteRequest` denorm pruning, transactional `/api/tp/invite` and `/api/tp/register` rollback, `POST /api/tp/ask` & `POST /api/tp/journal/draft` with strict public-context sanitization and persistent UTC-month Gemini zero-overage lock (`allowPaidOverage = false`), `tryon-worker.mjs` enforcing `likeness_consents`, 29-country Schengen `entry_rules` pack, corrected English-speaking Nova Scotia `port_phrases` pack, and [`docs/LOCKED_DECISIONS.md`](LOCKED_DECISIONS.md) + [`host/tests/locked_decisions.test.js`](../host/tests/locked_decisions.test.js).
- [x] **P8-02 (Sync, Auth, Drive, OTA & Windows Installer)**: Shipped `host/ProductionEndpoints.h` (`https://tripplanner-pb.rock-my-retirement.com`), Win32 DPAPI-encrypted `tp_auth_token`, automatic `HTTP 401` `/api/collections/users/auth-refresh` retry across all REST channels, two-way `CatalogRemote` + `TravelItemStore` remote-delete propagation and `ContestedSheetModel` conflict reporting, Windows `127.0.0.1` loopback PKCE Google Drive OAuth, authenticated 256-bit per-scope Drive backup encryption + `index.json` manifest + `verifyRestore`, runtime SHA-256-verified `ScreenModelFetcher` for `clip_vision_int8.onnx`, `PushTokenChannel`, Inno Setup installer [`app/installer/TripPlannerSetup.iss`](../app/installer/TripPlannerSetup.iss), and silent OTA upgrade applier.
- [x] **P8-03 (Vision, Speech, Today, Leave-By, InTown & Shell)**: Shipped EXIF upright decode (`UprightImage.h`), YuNet nose-landmark SFace alignment, `FaceIndexScreenOracle` wired into `OnnxScreenBackend`, thread-safe `FileCaptureIndex` (`promoteShared`/`revokeShared`), full `ScreeningScreen` poster/flagged-frame/audience/approve/unshare flow, Windows `System.Speech.Recognition` voice-note transcription, rank-chip `InTown` voting + Escape port options + ashore subtraction breakdown + party split banner, multi-conflict `ContestedFieldSheet` queue & discussion thread, interactive `PersistentFrame` scope switcher, and device management/invite minting in `SettingsScreen` & `OnboardingOverlay`.
- [x] **P8-04 (`Prepare`, `Money`, `Plan`, `Memories` & Android Services)**: Shipped `TaskInboxService`, `DocumentVaultService`, `MedPlanService`, `WardrobeService`, and offline `PackViewModel` plan generator + prohibited-items guard; `MoneyRates`, `MoneySettleService`, and `CruiseBudgetService` break-even calculator; `GroupCoordinationService` (proposal voting, dining matrix, transport clusters, location shares), `FlightSandboxService` (pinned fare delta + layover floor), `CabinScorerService` (deck/noise/motion scorer), and Android `VoiceCaptureForegroundService` / `MediaPermissionHelper` / `PushTokenBridge`; and `JournalService`, `MediaPurgeService` (enforcing unbacked-scope withholding), `AlbumExportService` (`QPdfWriter` 300-DPI Blurb/Lulu/Printique PDFs, Shutterfly/Mixbook/Artifact Uprising folders, and revocable web albums), and `RetrospectiveService`.

## Physical Machine & Production Cutover Sign-Off Checklist

All in-repository engineering tasks are complete. Only physical hardware and production host cutover steps remain:

- [ ] **Workstation Packaging (`Dad2023`)**: Run `pwsh -NoProfile -File .\tools\keel-check.ps1`, `.\tools\verify.ps1`, and `.\tools\verify-ui.ps1`, package `TripPlanner-1.0.2-windows-x64.zip` and `TripPlanner-1.0.2-Setup.exe` via `.\app\tools\package-windows.ps1`, and merge the `ship/complete-v1` pull request after review.
- [ ] **Physical ARM64 Android Handset (`Dad2023` + USB Phone)**: Set `TP_RELEASE_KEYSTORE_PATH`, `TP_RELEASE_KEYSTORE_PASSWORD`, `TP_RELEASE_KEY_ALIAS`, and `TP_ANDROID_SERIAL`, build and sign the release APK via `.\app\tools\build-android.ps1`, and run `.\app\tools\verify-android-device.ps1` on a connected Android 13+ phone.
- [ ] **Production Server Cutover (`SERVER-2019` `:8091`)**: Back up `Z:\Dad\Coding\TripPlanner\pb\pb_data` (never touch `:8090`), stop `:8091`, apply migration `026_tripplanner_security_hardening.js` (`node host/tools/migrate-up.mjs --data Z:\Dad\Coding\TripPlanner\pb\pb_data`), deploy `pb_hooks/` + `serve-guard.mjs`, provision `Scope A` invites (`host/tools/provision-travelers.mjs`) and scoped worker credentials (`host/tools/worker-provision.ps1`), upload `app/assets/models/clip_vision_int8.onnx` to `updates-tripplanner/models/clip_vision_int8.onnx`, configure Cloudflare Tunnel `https://tripplanner-pb.rock-my-retirement.com` (`host/tools/configure-cloudflare-tunnel.ps1 -RestartService`), restart via `host/tools/register-and-start.ps1 -Restart`, verify via `host/tools/verify-prod.ps1`, and publish OTA artifacts via `app/tools/publish-release.ps1`.

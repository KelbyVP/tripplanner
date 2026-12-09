# TripPlanner — Engineering Handoff (v1.0.0, December 2026)

**Owner:** Kelby (`kelbyvp@gmail.com`)
**Release:** `1.0.0` (`TP_VERSION_CODE = 10000`) — Qt `6.11.1`, C++20, ONNX Runtime `1.21.0`, PocketBase `0.39.5`, 25 migrations (`001_access_spine.js` through `025_sync_rev_and_rules.js`), 51 ruled collections, 26 design briefs (`03`-`27` plus `06b`).

## 1. Authority & Document Map

| Document | Owns |
|---|---|
| [`docs/product-spec.md`](product-spec.md) | Product requirements, multi-trip data model, privacy & offline invariants |
| [`docs/app-spec.md`](app-spec.md) | Client UI layout, 5 skins, responsive desktop/tablet breakpoints, and screen rules |
| [`docs/access-control-contract.md`](access-control-contract.md) | Row-level access templates (`T1`-`T8R`) and scope membership rules |
| [`docs/tdd-01-architecture.md`](tdd-01-architecture.md) | System invariants (`I1`-`I6`), pack twinning, and sync protocol |
| [`CLAUDE.md`](../CLAUDE.md) | Working agreements, TDD/coverage rules, and `SERVER-2019` deploy sequence |
| [`docs/tasks-board.md`](tasks-board.md) | Completed 7-phase v1.0 ship record and physical hardware/deploy sign-off checklist |

## 2. Verification & Release Packaging

```bash
# Cross-platform server gate (Linux / macOS / Windows)
npm run verify:server

# PowerShell 7 Keel + server + Windows Qt/QML client gates
pwsh -NoProfile -File ./tools/keel-check.ps1
pwsh -NoProfile -File ./tools/verify.ps1
pwsh -NoProfile -File ./tools/verify-ui.ps1

# Package Windows x64 Release zip & publish dual-platform Windows + Android OTA release
powershell -NoProfile -ExecutionPolicy Bypass -File ./app/tools/package-windows.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File ./app/tools/publish-release.ps1
```

GitHub Actions (`.github/workflows/ci.yml`) runs `server-gate` (`keel-check.ps1` + `verify.ps1`) on `ubuntu-latest` and `client-gate` (`verify-ui.ps1` with cached Qt `6.11.1` and ONNX Runtime) on `windows-2022` on every `push` and `pull_request`.

## 3. v1.0 Ship Roadmap Status

| Phase | Milestone | Status |
|---|---|---|
| **Phase 1** | Repo Hygiene, Brittle-Gate Pruning, `qmlcachegen` Enablement & Fast Cached CI | **Complete** |
| **Phase 2** | P0 Runtime (`SessionAttach`, `OrtSession`, Qt6 `AudioOutput`, `LateGate`) & Backend Crash Hotfixes | **Complete** |
| **Phase 3** | Real Invite JWT Auth, `X-TP-Device` Revocation, Migration `025` (`T3O`) & Unified WAL SQLite Sync | **Complete** |
| **Phase 4** | Generalized Multi-Trip Core Loops (`CatalogRemote`, Scoped `TravelItemStore`, `ExpenseStore`, `Prepare`/`Pack`) | **Complete** |
| **Phase 5** | Memories JWT Auth, Tier 0 + Late-Init Wiring, Multi-Photo SFace Search, YuNet->OCEC Eye Crops & Drive v3 Hardening | **Complete** |
| **Phase 6** | Android v2/v3 Release Keystore Signing, Windows x64 Packager, Dual-Platform OTA Manifest, DPAPI Ops & v1.0.0 Cut | **Complete** |
| **Phase 7** | Responsive Full-Viewport Desktop/Tablet Shell, Reachable Settings/Skins/InTown/WhySheet, Brief 27 `VoyageStatsCard` & Full-Repo Verification | **Complete** |

## 4. Operator Deploy & Guardrails (`Dad2023`, `SERVER-2019` & Physical Handset)

1. **Workstation Gate & Push (`Dad2023`)**: Apply the 19-commit `tripplanner-v1.0.0.bundle` onto `master`, run `pwsh -NoProfile -File .\tools\verify-ui.ps1` (covering Windows MSVC `QtMultimedia` `tst_qt_capture_sources` and live ONNX `tst_screen_runtime`), package Windows x64 via `app/tools/package-windows.ps1`, and push `master` to `origin`.
2. **Android Production Signing & Handset Sign-Off (`K-8`)**: Export `TP_RELEASE_KEYSTORE_PATH`, `TP_RELEASE_KEYSTORE_PASSWORD`, `TP_RELEASE_KEY_ALIAS` (and optional `TP_RELEASE_KEY_PASSWORD`) plus `TP_ANDROID_SERIAL` on `Dad2023`, then run `app/tools/build-android.ps1` to sign with v2 + v3 schemes and validate physical camera/voice capture and Airplane-Mode ONNX inference on an ARM64 Android 13+ phone.
3. **Production Server (`SERVER-2019`)**: Never touch port `8090` (Health Tracker). Back up `Z:\Dad\Coding\TripPlanner\pb\pb_data`, stop the `:8091` listener, apply migration `025_sync_rev_and_rules.js` offline via `node host/tools/migrate-up.mjs --data Z:\Dad\Coding\TripPlanner\pb\pb_data`, deploy `pb_hooks/` and `serve-guard.mjs`, restart via `host/tools/register-and-start.ps1 -Restart`, verify with `host/tools/verify-prod.ps1`, and publish dual-platform OTA artifacts via `app/tools/publish-release.ps1`.

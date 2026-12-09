# TripPlanner — Engineering Handoff (v1.0.0, December 2026)

**Owner:** Kelby (`kelbyvp@gmail.com`)
**Release:** `1.0.0` (`TP_VERSION_CODE = 10000`) — Qt `6.11.1`, C++20, ONNX Runtime `1.21.0`, PocketBase `0.39.5`, 25 migrations (`001_access_spine.js` through `025_sync_rev_and_rules.js`), 51 ruled collections, 26 design briefs (`03`-`27` plus `06b`).

## 1. Authority & Document Map

| Document | Owns |
|---|---|
| [`docs/product-spec.md`](product-spec.md) | Product requirements, multi-trip data model, privacy & offline invariants |
| [`docs/app-spec.md`](app-spec.md) | Client UI layout, 5 skins, 3-pane desktop breakpoints, and screen rules |
| [`docs/access-control-contract.md`](access-control-contract.md) | Row-level access templates (`T1`-`T8R`) and scope membership rules |
| [`docs/tdd-01-architecture.md`](tdd-01-architecture.md) | System invariants (`I1`-`I6`), pack twinning, and sync protocol |
| [`CLAUDE.md`](../CLAUDE.md) | Working agreements, TDD/coverage rules, and `SERVER-2019` deploy sequence |
| [`docs/tasks-board.md`](tasks-board.md) | Completed 6-phase v1.0 ship record and hardware/deploy sign-off checklist |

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

## 4. Operator Deploy & Guardrails (`SERVER-2019` & Physical Handset)

1. **Android Production Signing**: Export `TP_RELEASE_KEYSTORE_PATH`, `TP_RELEASE_KEYSTORE_PASSWORD`, `TP_RELEASE_KEY_ALIAS` (and optional `TP_RELEASE_KEY_PASSWORD`) on `Dad2023` before running `app/tools/build-android.ps1` or `app/tools/publish-release.ps1` so `apksigner` signs with v2 + v3 schemes instead of the debug keystore fallback.
2. **Physical Handset Sign-Off (`K-8`)**: Connect an ARM64 Android 13+ handset over USB and run `app/tools/build-android.ps1` with `TP_ANDROID_SERIAL` set to validate camera/voice capture and Airplane-Mode ONNX inference on hardware.
3. **Production Server (`SERVER-2019`)**: Never touch port `8090` (Health Tracker). Take a pre-migration backup, stop the `:8091` listener, apply migration `025_sync_rev_and_rules.js` offline via `node host/tools/migrate-up.mjs --data Z:\Dad\Coding\TripPlanner\pb\pb_data`, deploy `pb_hooks/` and `serve-guard.mjs`, restart via `host/tools/register-and-start.ps1 -Restart`, and verify with `host/tools/verify-prod.ps1`.

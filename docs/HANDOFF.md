# TripPlanner — Engineering Handoff (December 2026)

**Owner:** Kelby (`kelbyvp@gmail.com`)
**Baseline:** `master` at `0.6.41` — Qt `6.11.1`, C++20, PocketBase `0.39.5`, 24 migrations (`001_access_spine.js` through `024_asset_workers.js`), 51 collections, 26 design briefs (`03`-`27` plus `06b`).

## 1. Authority & Document Map

| Document | Owns |
|---|---|
| [`docs/product-spec.md`](product-spec.md) | Product requirements, multi-trip data model, privacy & offline invariants |
| [`docs/app-spec.md`](app-spec.md) | Client UI layout, 5 skins, 3-pane desktop breakpoints, and screen rules |
| [`docs/access-control-contract.md`](access-control-contract.md) | Row-level access templates (`T1`-`T8R`) and scope membership rules |
| [`docs/tdd-01-architecture.md`](tdd-01-architecture.md) | System invariants (`I1`-`I6`), pack twinning, and sync protocol |
| [`CLAUDE.md`](../CLAUDE.md) | Working agreements, TDD/coverage rules, and `SERVER-2019` deploy sequence |
| [`docs/tasks-board.md`](tasks-board.md) | 6-phase v1.0 ship plan, workstreams, and definition of done |

## 2. Verification Gates

Run verification directly before opening or merging any PR:

```bash
# Cross-platform server gate (Linux / macOS / Windows)
npm run verify:server

# PowerShell 7 Keel + server + Windows Qt/QML client gates
pwsh -NoProfile -File ./tools/keel-check.ps1
pwsh -NoProfile -File ./tools/verify.ps1
pwsh -NoProfile -File ./tools/verify-ui.ps1
```

GitHub Actions (`.github/workflows/ci.yml`) runs `server-gate` (`keel-check.ps1` + `verify.ps1`) on `ubuntu-latest` and `client-gate` (`verify-ui.ps1` with cached Qt `6.11.1` and ONNX Runtime) on `windows-2022` on every `push` and `pull_request`.

## 3. v1.0 Ship Roadmap Status

| Phase | Milestone | Status |
|---|---|---|
| **Phase 1** | Repo Hygiene, Brittle-Gate Pruning, `qmlcachegen` Enablement & Fast Cached CI | **Complete** |
| **Phase 2** | P0 Runtime (`SessionAttach`, `OrtSession`, Qt6 `AudioOutput`) & Backend Crash Hotfixes | **Next** |
| **Phase 3** | Real Invite JWT Auth, `X-TP-Device` Revocation, Migration `025` & Unified Scoped SQLite Sync | Queued |
| **Phase 4** | Core 5-Destination Flows & Removal of *Norwegian Escape* Hardcoding | Queued |
| **Phase 5** | Windows 3-Pane Responsive Shell, True Dark Skins (`Deck`/`Night`/`Plain`) & 200% Text Scale | Queued |
| **Phase 6** | Production Android Signing Keystore, Windows Installer, TLS & Restore Rehearsal (`K-8`) | Queued |

## 4. PR Contract & Guardrails

1. **Evidence first**: Every code fix begins with a failing test reproducing the bug and pastes the verbatim `PASS` gate output after the fix.
2. **No silent fallbacks or fake screens**: Per `docs/app-spec.md` §12, unbuilt v1.1+ features remain explicitly disabled rather than wired to fake data or fixture stubs.
3. **Production safety**: Never touch port `8090` (Health Tracker). Never apply PocketBase migrations against a running `SERVER-2019` listener; follow the stop-migrate-restart sequence in `CLAUDE.md`. Ask Kelby before touching `Z:\Dad\Coding\TripPlanner\pb\` or `product-spec.md` §7.7.

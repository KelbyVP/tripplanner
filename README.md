# TripPlanner

Windows and Android trip app (Qt/QML/C++), PocketBase backend, offline-first.
Norwegian Escape sailing 2026-09-26 → 2026-10-12 (New York → Barcelona).

## Status

Branch `master`, HEAD `9d9cc56` (PR #53, split TripPlannerNetwork).

| Wave | State |
|---|---|
| 1 | Done. Phase P (PRs 16–24): Android package + models in `app/assets/models/`. Phase A depth 1: `docs/phase-a-depth1-2026-08-20.md`. |
| 2 | Done. Phase 0 steps 0.1–0.7, 0.9–0.13 (PRs 34–45). Generated `run-deliver-notices.ps1` lands in `%ProgramData%\TripPlanner`. |
| 3 | Done. Phase A depth 2 (PRs 46, 47, 50, 52): dated copy, content manifest, `host/tools/verify-prod.ps1`, A.5 restore log. |
| 4 | Done. Phase 3 steps 3.1–3.4 (PRs 48, 49, 51, 53): `ITripRepository`, async transport, `AssetChannel`, Network split. |
| **Next** | **Wave 5 — brief 10.** |

`host/tools/verify-prod.ps1` and `ITripRepository` exist. Ignore draft GitHub PRs 25–33.

Plan and waves: `docs/tdd-01-architecture.md` §8. Remaining screens: design briefs 10–18 PR Plans.

## Layout

| Path | Role |
|---|---|
| `docs/` | Product, access-control, TDD, HANDOFF, design briefs |
| `host/pb_migrations/` | Schema and API rules (git source; production copy dest stays `Z:\...\pb\`) |
| `host/pb_hooks/` | Membership, denorm, reminders, entry, cash, packing, artwork, captions |
| `kit/data/*/packs/` | Curated JSON packs (source of truth; JS twins under `host/pb_hooks/`) |
| `host/tests/` | Server `node:test` suite |
| `tools/verify.ps1` | Server gate |
| `tools/verify-ui.ps1` | Client gate |
| `host/tools/` | Host CLI (seed, sync, asset, ops, verify-prod, pb-local) |
| `client/` | Durable device stores, Skin, fixtures. See `client/README.md` |
| `features/` | Today and Leave-by screens and ViewModels |
| `kit/` | TimeDomain, SlackLadder, packs, shared types |
| `app/` | Startup, QML shell, Android, app-owned Qt tests, `app/tools/launch.ps1` |

## Gates

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Server floor: 99% line, 95% branch. Client floor: 99% line (MSVC has no branch number).
Do not lower the defaults in those scripts.

## Production (SERVER-2019)

| Item | Value |
|---|---|
| Path | `Z:\Dad\Coding\TripPlanner\pb\` |
| Port | **8091** (8090 is Health Tracker — do not touch) |
| Bind | Tailscale only (`100.102.12.105:8091`) |
| Superuser | `TP_ADMIN_EMAIL` / `TP_ADMIN_PASSWORD`, or `pb-superuser.secrets.json` |

Ops: `register-and-start.ps1` (add `-Restart` after a hook deploy), `check-foundation.ps1`.
Scheduled task: `TripPlannerPocketBase` (SYSTEM, AtStartup).
FCM service account: `pb/firebase-service-account.json` (gitignored). Lock-screen text is
always "Something needs your attention".

## Specs

- `docs/product-spec.md` — product
- `docs/app-spec.md` — client UI
- `docs/access-control-contract.md` — row rules
- `docs/tdd-01-architecture.md` — architecture and wave plan
- `docs/HANDOFF.md` — handoff
- `docs/design-brief-*.md` — screen design + PR Plans (03–18)
- `client/` — fixture Qt/QML core; look-lock `client/docs/look-lock/`

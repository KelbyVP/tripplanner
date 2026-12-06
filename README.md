# TripPlanner

Windows and Android trip app (Qt/QML/C++), PocketBase backend, offline-first.
Norwegian Escape sailing 2026-09-26 → 2026-10-12 (New York → Barcelona).

## Status

The wave ledger lives in `CLAUDE.md`. A commit count, an open PR, and whether a ref is merged are commands, not sentences in this file:

```
git rev-list --count origin/master..HEAD
gh pr list --state open
git merge-base --is-ancestor <ref> origin/master
```

Plan: `docs/tdd-01-architecture.md`. Screen steps: `docs/design-brief-*.md`.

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

The coverage floors are the defaults of those two scripts. Do not lower the defaults to turn a red gate green.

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

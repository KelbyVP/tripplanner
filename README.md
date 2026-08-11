# TripPlanner

Android trip planner (Qt/QML/C++), PocketBase backend, offline-first. Built for the
Norwegian Escape sailing 2026-09-26 → 2026-10-12 (New York → Barcelona).

## Current slice — Build Brief 01: Foundation

Server-only access control: PocketBase collections, API rules, membership hooks, and
the isolation test suite. **No phone app in this slice.**

| Path | Role |
|---|---|
| `docs/` | Product + access-control specs |
| `pb/pb_migrations/` | Schema and rules as code |
| `pb/pb_hooks/` | Membership + denormalization hooks |
| `tests/access/` | Isolation suite (contract §9) |
| `tests/fixtures/` | Reference-trip seed |
| `tools/verify.ps1` | One-command build gate |

### Verify

```powershell
pwsh -NoProfile -File D:\projects\tripplanner\tools\verify.ps1
```

Expected:

```
PASS  migrations N/N  collections N/N ruled  assertions 15/15
```

### Production instance (SERVER-2019)

| Item | Value |
|---|---|
| Path | `Z:\Dad\Coding\TripPlanner\pb\` |
| Port | **8091** (8090 is Health Tracker — do not touch) |
| Bind | Tailscale only (`100.102.12.105:8091`) |

## Specs

- `docs/product-spec.md` — master product document
- `docs/access-control-contract.md` — who may read/write each row
- `docs/build-brief-01-foundation.md` — this slice's work order
- `docs/HANDOFF.md` — project handoff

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

### Schema layout

| Path | Role |
|---|---|
| `pb/pb_migrations/001_access_spine.js` | users, scopes, devices |
| `pb/pb_migrations/002_collections.js` | All other collections; **one** `RULES` + `define()` factory |
| `pb/pb_hooks/catalog.js` | Parent → scope map only |
| `pb/pb_hooks/denorm.pb.js` | Auto-discovers collections with a `scope` field |
| `pb/pb_hooks/scopes.pb.js` | Membership invariant + `visible_peers` |

### Verify

```powershell
pwsh -NoProfile -File D:\projects\tripplanner\tools\verify.ps1
```

Expected (Brief 01+02):

```
PASS  migrations 3/3  collections 30/30 ruled  assertions 34/34
```

The gate fails closed if the test summary cannot be parsed. It never invents pass counts.

### Reminders (Brief 02)

| Path | Role |
|---|---|
| `pb/pb_migrations/003_reminders.js` | watch_rule, task fields, push_tokens, notice_log |
| `pb/pb_hooks/reminders_lib.cjs` | Pure `evaluate(today, ...)` |
| `pb/pb_hooks/reminders.pb.js` | Daily cron evaluation |
| `pb/pb_hooks/reminders_deliver.pb.js` | Delivery + confirm stamps |
| `tools/fcm-send.mjs` | Real FCM HTTP v1 send (service account) |
| `tools/seed-escape-deadlines.mjs` | Load Escape deadlines as tasks |

FCM: put service account at `Z:\Dad\Coding\TripPlanner\pb\firebase-service-account.json`
(gitignored). Notification text is always generic: "A document needs attention".

### Production instance (SERVER-2019)

| Item | Value |
|---|---|
| Path | `Z:\Dad\Coding\TripPlanner\pb\` |
| Port | **8091** (8090 is Health Tracker — do not touch) |
| Bind | Tailscale only (`100.102.12.105:8091`) |
| Superuser | `TP_ADMIN_EMAIL` / `TP_ADMIN_PASSWORD`, or `pb-superuser.secrets.json` (gitignored) |

**Ops entrypoints (humans):**

| Script | Role |
|---|---|
| `register-and-start.ps1` | Superuser + scheduled task + start |
| `register-and-start.ps1 -Restart` | Reload after hook deploy |
| `check-foundation.ps1` | Health + collection list + task state |

`start-pocketbase.ps1` is the task body only. Credentials: `TP_ADMIN_*` or
`pb-superuser.secrets.json` (via `secrets.ps1`).

```powershell
# On SERVER-2019 (or via ssh server2019)
powershell -NoProfile -ExecutionPolicy Bypass -File Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1 -Restart
powershell -NoProfile -ExecutionPolicy Bypass -File Z:\Dad\Coding\TripPlanner\pb\check-foundation.ps1
```

Scheduled task: `TripPlannerPocketBase` (SYSTEM, AtStartup).
Tailscale URL: `http://100.102.12.105:8091` (dashboard `/_/`).

## Specs

- `docs/product-spec.md` — master product document
- `docs/access-control-contract.md` — who may read/write each row
- `docs/build-brief-01-foundation.md` — this slice's work order
- `docs/HANDOFF.md` — project handoff

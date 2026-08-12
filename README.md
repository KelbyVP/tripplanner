# TripPlanner

Android trip planner (Qt/QML/C++), PocketBase backend, offline-first. Built for the
Norwegian Escape sailing 2026-09-26 → 2026-10-12 (New York → Barcelona).

## Current slice — Build Briefs 01–05

Server foundation, reminders, entry checklists, cash planner, and **trip/day/occasion
timeline** (17-day Escape graph, private outfits denorm fix).
**No phone UI in this slice** beyond receiving a generic FCM notice.

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\` | Product + access-control specs + build briefs |
| `D:\projects\tripplanner\pb\pb_migrations\` | Schema and rules as code |
| `D:\projects\tripplanner\pb\pb_hooks\` | Membership, denorm, reminders, entry rules |
| `D:\projects\tripplanner\data\entry_rules\` | Curated entry pack JSON (source of truth) |
| `D:\projects\tripplanner\data\cash_defaults\` | Curated cash pack JSON (source of truth) |
| `D:\projects\tripplanner\tests\access\` | Isolation suite (contract §9) |
| `D:\projects\tripplanner\tests\reminders\` | Pure evaluator + integration |
| `D:\projects\tripplanner\tests\entry\` | Entry pack pure tests |
| `D:\projects\tripplanner\tests\fixtures\` | Reference-trip seed |
| `D:\projects\tripplanner\tools\verify.ps1` | One-command build gate |

### Schema layout

| Path | Role |
|---|---|
| `D:\projects\tripplanner\pb\pb_migrations\001_access_spine.js` | users, scopes, devices |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | All other collections; **one** `RULES` + `define()` factory |
| `D:\projects\tripplanner\pb\pb_migrations\003_reminders.js` | watch_rule, task fields, push_tokens, notice_log |
| `D:\projects\tripplanner\pb\pb_migrations\004_reminder_delivery.js` | tasks.last_sent_at |
| `D:\projects\tripplanner\pb\pb_migrations\005_entry_requirements.js` | nationality, issued_on, source=entry, authority/detail |
| `D:\projects\tripplanner\pb\pb_migrations\006_unique_concern_key.js` | unique concern_key index |
| `D:\projects\tripplanner\pb\pb_migrations\007_cash_planner.js` | cash_plans / expenses Brief 04 fields |
| `D:\projects\tripplanner\pb\pb_migrations\008_timeline_fields.js` | occasions.label, activities.name |
| `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js` | Pure calendar/occasion helpers |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | Parent → scope map only |
| `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` | Auto-discovers collections with a `scope` field |
| `D:\projects\tripplanner\pb\pb_hooks\scopes.pb.js` | Membership invariant + `visible_peers` |
| `D:\projects\tripplanner\pb\pb_hooks\entry_rules_lib.js` | Pure entry prompts from pack |
| `D:\projects\tripplanner\pb\pb_hooks\entry_rules_pack.js` | JS twin of pack JSON |

### Verify

```powershell
pwsh -NoProfile -File D:\projects\tripplanner\tools\verify.ps1
```

Expected (Briefs 01–05):

```
PASS  migrations 8/8  collections 30/30 ruled  assertions 145/145
```

The gate fails closed if the test summary cannot be parsed. It never invents pass counts.

### Reminders + entry (Briefs 02–03)

| Path | Role |
|---|---|
| `D:\projects\tripplanner\pb\pb_hooks\reminders_lib.js` | Pure `evaluate`, date math, concern keys, trip prompts |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_util.js` | Clock, shouldResend; re-exports pure helpers |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_eval_lib.js` | Cron evaluate + task upsert + entry bundle |
| `D:\projects\tripplanner\pb\pb_hooks\reminders.pb.js` | Daily cron evaluation (06:15 UTC) |
| `D:\projects\tripplanner\pb\pb_hooks\reminders_deliver.pb.js` | Derive status; stamp docs only for `watch:` concerns |
| `D:\projects\tripplanner\tools\deliver-notices.mjs` | Recipients = scope members; FCM; notice_log |
| `D:\projects\tripplanner\tools\fcm-send.mjs` | Real FCM HTTP v1 send (service account) |
| `D:\projects\tripplanner\tools\seed-escape-deadlines.mjs` | Escape absolute + entry seed (party allowlist) |
| `D:\projects\tripplanner\tools\ops-brief03-closeout.ps1` | Production schema/token/seed check on SERVER-2019 |

FCM: put service account at `Z:\Dad\Coding\TripPlanner\pb\firebase-service-account.json`
(gitignored). Notification text is always generic: title and body are both "Something needs your attention".
Absolute Escape calendar dates live only in the seed script; the engine uses relative
start/end prompts only. Entry rules ship as curated pack data (`pack_version` on tasks).

**Next:** Packing recommender (Brief 06). Brief 05 timeline is on production `:8091` (2026-08-12).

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

- `D:\projects\tripplanner\docs\product-spec.md` — master product document
- `D:\projects\tripplanner\docs\app-spec.md` — client UI spec: navigation, skins, screens, app briefs A01–A09
- `D:\projects\tripplanner\client\` — Brief 06 Qt/QML visual core (fixture-only; see `client\README.md`, look-lock `client\docs\look-lock\`)
- `D:\projects\tripplanner\docs\access-control-contract.md` — who may read/write each row
- `D:\projects\tripplanner\docs\build-brief-01-foundation.md` — foundation work order
- `D:\projects\tripplanner\docs\build-brief-02-documents-and-reminders.md` — reminders work order
- `D:\projects\tripplanner\docs\build-brief-03-entry-requirements.md` — entry/visa work order
- `D:\projects\tripplanner\docs\design-brief-03-entry-requirements.md` — entry design + PR plan
- `D:\projects\tripplanner\docs\build-brief-04-cash-planner.md` — cash planner work order
- `D:\projects\tripplanner\docs\design-brief-04-cash-planner.md` — cash design + PR plan
- `D:\projects\tripplanner\docs\build-brief-05-trip-day-occasion.md` — occasion work order
- `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` — occasion design + PR plan
- `D:\projects\tripplanner\docs\HANDOFF.md` — project handoff

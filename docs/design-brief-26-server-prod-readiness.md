# Design: Brief 26 — Production Server Deployment & Voyage Seeding

| Field | Value |
|---|---|
| **Document** | Operations & Production Deployment Spec for Build Brief 26 — Production Server Deployment & Voyage Seeding |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner server & ops engineering (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft |
| **Depends on** | `CLAUDE.md` "Production instance (SERVER-2019)", `docs/HANDOFF.md` (K-4, K-5, ops leftovers), `docs/SESSION-HANDOFF-2026-08-25.md` §2, `host/pb_migrations/017`–`021`, `host/tools/verify-prod.ps1`. |
| **Host target** | `SERVER-2019` (`100.102.12.105:8091`), Tailscale hostname `server-2019.tail5a971b.ts.net`, path `Z:\Dad\Coding\TripPlanner\pb\`. |
| **Safety invariant** | Port **8090** is Health Tracker. Never connect to, modify, or stop port 8090. |
| **Numbering** | This brief is **26**. Cross-brief references use the full form, for example **Brief 12 K1** or **Brief 14 K10**. |

---

## Overview

TripPlanner relies on a central PocketBase 0.39.5 server on `SERVER-2019` over Tailscale (`100.102.12.105:8091`) for synchronization, group coordination, artwork generation, and walk timing.

Production previously operated at migration `016` (35 user collections) as of 2026-08-25. On 2026-09-10 (recorded in `docs/HANDOFF.md`), migrations `017_face_enrollment.js` through `021_trip_generalization.js` were applied to production `data.db` (**K-4 closed**), expanding the production schema to 43 ruled user collections (including `invites`, `published_media`, `ships`, `decks`, `cabins`, and generalized `segments`). Additionally, approved walk rows were populated on production `data.db` (**K-5 closed**).

This brief establishes the production readiness, baseline verification, and traveler provisioning specification for:
1. **Documenting the authoritative SERVER-2019 RDP operations protocol**: Network topology constraints dictate that WinRM and SMB are unavailable over Tailscale; all server-local operations must run via RDP on `SERVER-2019`, while remote admin operations execute over HTTP `:8091`.
2. **Deploying updated `pb_hooks/` with `serve-guard.mjs`** and verifying the C16 startup invariant.
3. **Formalizing the Phase A Depth 6 content manifest** (`docs/phase-a-depth6-2026-09-10.md`) covering all 43 collections.
4. **Provisioning traveler accounts** (Kelby, Jill, Clint, Dawnell), Scope A assignments, and onboarding invite codes in `invites`.
5. **Executing `host/tools/verify-prod.ps1`** against the Depth 6 baseline to establish production sign-off.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Strict deploy order on SERVER-2019: backup → stop → migrate-up (libs-only) → deploy hooks → restart.** Migrations must apply using `node host/tools/migrate-up.mjs` with a libs-only `pb_hooks` before wired `*.pb.js` hooks load. Executed locally on SERVER-2019 via RDP. | Prevents boot-loop failure where schema-asserting hooks (`pipeline/contract.js`) reject missing collections at startup (the 2026-08-25 incident). |
| **K2** | **Serve guard deployment is mandatory.** `host/tools/pb-serve-guard.ps1` and `host/tools/serve-guard.mjs` must be deployed to `Z:\Dad\Coding\TripPlanner\pb\` alongside `register-and-start.ps1` and `start-pocketbase.ps1`. | Gap C16: Launcher refuses to serve while any migration is pending, preventing silent desynchronization between schema and hooks. |
| **K3** | **Pre-migration backup is mandatory.** An automated backup named `pre-021-prod-readiness-<timestamp>.zip` must be taken via `POST /api/backups` before stopping the daemon. | Provides immediate point-in-time recovery without manual file manipulation. |
| **K4** | **Rollback is cold `pb_data` restore preserving backups directory.** Never run `migrate down` (down migrations are unverified). Restore must replace `data.db` and `storage/` without deleting `pb_data\backups\`. | Wiping `pb_data\*` destroys historical backup archives; cold replacement of `data.db` preserves backup history (TDD §11 condition A.3). |
| **K5** | **Zero touch on port 8090.** Any tool, probe, or command specifying port 8090 must abort immediately. `verify-prod.ps1` enforces `if ($Url -match ":8090") { exit 1 }`. | Port 8090 runs an independent, mission-critical family health tracking system. |
| **K6** | **Full 17-day timeline seed with explicit call windows.** Days 2026-09-26 through 2026-10-12 seeded with port call windows (`arrival=08:00`, `gangway_open=08:00`, `all_aboard=16:30`) for 9 port days; sea/embark/disembark days remain empty for call columns. | Aligns with Brief 12 ashore window contract and `assertDayAshore` validation hook. |
| **K7** | **Trip generalization migration (`021`) segment backfill in `seed-escape-timeline.mjs`.** The sailing leg (`start=2026-09-26`, `end=2026-10-12`, `vehicle_name="Norwegian Escape"`) is maintained in `seed-escape-timeline.mjs` via `escapeSegmentBodies` (K-12 closed 2026-09-05). | In `021`, `trips.ship` moved to `segments.vehicle_name`. Seeding the sailing leg ensures day identity resolves the ship name. |
| **K8** | **Approved walk manifest verification.** Verified that the `walks` collection (T1) on `:8091` contains approved walk rows for all 9 ports matching `client/assets/leaveby/walk_manifest.json` (K-5 closed 2026-09-10). | Provides authoritative walk timing from gangway to town center for leave-by calculations. |
| **K9** | **Traveler accounts provisioned with personal scopes (T4) and trip scope (T1/Scope A).** Four travelers: Kelby (`kelbyvp@gmail.com`, admin/editor), Jill (editor), Clint (contributor), Dawnell (contributor). | Establishes access control hierarchy per `docs/access-control-contract.md`. |
| **K10** | **Onboarding invite codes generated in `invites` collection.** Four single-use invite tokens created in `invites` (migration 020) tied to Scope A. Tracked via `redeemed: false`, `redeemed_on: null`. (Note: `invites` schema defines no expiration column). | Allows seamless client setup on mobile devices without typing administrative passwords over insecure channels. |
| **K11** | **Depth 6 content manifest baseline.** Baseline manifest to `docs/phase-a-depth6-2026-09-10.md` recording exact collection counts, rule hashes, and append-only growth classes for 43 ruled collections. | Satisfies TDD §11 gate condition A.5. |

---

## Production Architecture & Environment

### Network Topology & Remote Access
- **Developer Workstation:** `dad2023` (Windows 11).
- **Target Server:** `SERVER-2019` (`100.102.12.105:8091`, Tailscale hostname `server-2019.tail5a971b.ts.net`).
- **Network Protocol Reality:**
  - **HTTP/HTTPS to `:8091` is the ONLY available remote network route.**
  - **WinRM is NOT available** (`Invoke-Command -ComputerName server2019` fails).
  - **SMB is NOT available** (`Z:` drive is NOT mounted on `dad2023`; UNC mapping over Tailscale yields error 67).
  - **All server-local filesystem operations must be executed via RDP on SERVER-2019**, where `Z:\Dad\Coding\TripPlanner\pb\` is local storage.
  - CLI tools that connect over HTTP (`verify-prod.ps1`, `seed-escape-timeline.mjs`, `provision-travelers.mjs`) run on `dad2023` using `TP_URL=http://100.102.12.105:8091` and `TP_ADMIN_*` credentials.

### Target Schema State (43 Ruled Collections)
| Migration | Purpose | Collections Added / Modified |
|---|---|---|
| `017_face_enrollment.js` | Face embeddings & enrollment | Adds `face_embeddings` (T4) |
| `018_likeness_consent.js` | Likeness sharing consent | Adds `likeness_consents` (T4) |
| `019_quota_target.js` | Structured quota targets | Modifies `packing_plans` target expressions |
| `020_phase1_schema.js` | Sync spine & metadata | Adds 8 collections: `invites`, `published_media`, `album_exclusions`, `backup_targets`, `claims`, `ships`, `decks`, `cabins`. Moves `devices` → T7, `conflicts` → T6. Adds `rev` & `contested_fields`. |
| `021_trip_generalization.js` | Vehicle & segment generalization | Moves `trips.ship` to `segments.vehicle_name`. Generalizes vocabulary flags. |

Total: **43 ruled user collections**, verified applied in production `data.db`.


---

## Step-by-Step Operations Runbook

### Phase 1: Pre-flight & Rollback Point Creation

1. **Verify Tailscale connectivity:**
   ```powershell
   Test-NetConnection -ComputerName 100.102.12.105 -Port 8091
   ```
2. **Trigger online backup via PocketBase API:**
   ```powershell
   $auth = @{ identity = $env:TP_ADMIN_EMAIL; password = $env:TP_ADMIN_PASSWORD } | ConvertTo-Json
   $token = (Invoke-RestMethod -Method Post -Uri "http://100.102.12.105:8091/api/admins/auth-with-password" -Body $auth -ContentType "application/json").token
   $headers = @{ Authorization = "Admin $token" }
   $backupName = "pre-021-deploy-backup.zip"
   Invoke-RestMethod -Method Post -Uri "http://100.102.12.105:8091/api/backups" -Headers $headers -Body (@{ name = $backupName } | ConvertTo-Json) -ContentType "application/json"
   ```
3. **Confirm backup registration:**
   ```powershell
   $backups = Invoke-RestMethod -Method Get -Uri "http://100.102.12.105:8091/api/backups" -Headers $headers
   $backups.items | Where-Object { $_.key -eq $backupName }
   ```

---

#### Phase 2: Service Cessation & File Staging (RDP on SERVER-2019)

*Note: WinRM and SMB are unavailable over Tailscale; these commands must be executed locally inside an RDP console session on `SERVER-2019`.*

1. **Stop the PocketBase service on SERVER-2019:**
   ```powershell
   Stop-ScheduledTask -TaskName "TripPlannerPocketBase" -ErrorAction SilentlyContinue
   Get-Process pocketbase -ErrorAction SilentlyContinue | Stop-Process -Force
   ```
2. **Stage new migration scripts (017–021):**
   Copy `host/pb_migrations/017_*.js` through `021_*.js` from git repository / transfer folder to `Z:\Dad\Coding\TripPlanner\pb\pb_migrations\`.
3. **Stage runtime launchers & guards:**
   Copy the four synchronized launcher files to `Z:\Dad\Coding\TripPlanner\pb\`:
   - `host/tools/register-and-start.ps1` → `Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1`
   - `host/tools/start-pocketbase.ps1` → `Z:\Dad\Coding\TripPlanner\pb\start-pocketbase.ps1`
   - `host/tools/pb-serve-guard.ps1` → `Z:\Dad\Coding\TripPlanner\pb\pb-serve-guard.ps1`
   - `host/tools/serve-guard.mjs` → `Z:\Dad\Coding\TripPlanner\pb\serve-guard.mjs`

---

### Phase 3: Headless Database Migration (Libs-Only, RDP on SERVER-2019)

Execute migration execution using `migrate-up.mjs` on `SERVER-2019`:
```powershell
Set-Location "Z:\Dad\Coding\TripPlanner\pb"
node tools/migrate-up.mjs `
  --data "Z:\Dad\Coding\TripPlanner\pb\pb_data" `
  --migrations "Z:\Dad\Coding\TripPlanner\pb\pb_migrations" `
  --hooks "Z:\Dad\Coding\TripPlanner\pb\pb_hooks" `
  --pb-exe "Z:\Dad\Coding\TripPlanner\pb\pocketbase.exe"
```
Assert exit code is 0 and output confirms migrations applied cleanly with no schema assertions failing.

---

### Phase 4: Hook Deployment & Service Restart (RDP on SERVER-2019)

1. **Deploy wired hooks and remove retired files:**
   Run `host/tools/ops-occasions-artwork.ps1` targeting `Z:\Dad\Coding\TripPlanner\pb\`.
   Verify destination deletes retired files (`reminders_eval.pb.js`, etc.) per `host/tests/tools/ops_file_list.test.js`.
2. **Restart the PocketBase service on SERVER-2019:**
   ```powershell
   & "Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1" -Restart
   ```
3. **Assert API Health (from dad2023 or SERVER-2019):**
   ```powershell
   Invoke-RestMethod -Uri "http://100.102.12.105:8091/api/health"
   # Must return {"code":200,"message":"API is healthy."}
   ```
4. **Assert Zero Hook Errors in `/api/logs`:**
   Ensure no level 4+ hook registration or compilation errors appear in logs.

---

### Phase 5: Norwegian Escape Voyage Seeding & Verification (dad2023)

1. **Seed 17-Day Timeline, Call Windows, and Segments:**
   ```powershell
   node host/tools/seed-escape-timeline.mjs --url "http://100.102.12.105:8091"
   node host/tools/seed-escape-deadlines.mjs --url "http://100.102.12.105:8091"
   ```
   *Note: `seed-escape-timeline.mjs` already seeds call windows (`arrival=08:00`, `all_aboard=16:30`) and the sailing segment (`vehicle_name="Norwegian Escape"`, `start=2026-09-26`, `end=2026-10-12`) via `escapeSegmentBodies`.*
2. **Seed Cash & Packing Policies:**
   ```powershell
   node host/tools/seed-escape-cash.mjs --url "http://100.102.12.105:8091"
   node host/tools/seed-escape-packing.mjs --url "http://100.102.12.105:8091"
   ```
3. **Verify Approved Walks:**
   Verify all 9 port walk rows exist in `walks` with `status="approved"` matching `client/assets/leaveby/walk_manifest.json` (populated under K-5).

---

### Phase 6: Traveler Accounts & Invite Provisioning (dad2023)

Execute `host/tools/provision-travelers.mjs`:
1. **Upsert Traveler Users in `users`:**
   - `kelbyvp@gmail.com` (Role: `admin`, `editor`)
   - `jill@...` (Role: `editor`)
   - `clint@...` (Role: `contributor`)
   - `dawnell@...` (Role: `contributor`)
2. **Add to Scope A (`trip_escape_2026`):**
   Ensure all 4 user IDs appear in `scopes.members` for Scope A.
3. **Generate Onboarding Invites in `invites`:**
   Populate `invites` collection (migration 020 schema: `code`, `user`, `home_scope`, `granted_scopes`, `redeemed`, `redeemed_on`, `created_by`) with single-use invite tokens (`redeemed: false`). Note: `invites` schema defines no expiration column; tokens remain valid until redeemed.

---

### Phase 7: Verification Probe Execution (dad2023)

Run the official production verification probe against Depth 6 manifest:
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File host/tools/verify-prod.ps1 `
  -Url "http://100.102.12.105:8091" `
  -ManifestPath "docs/phase-a-depth6-2026-09-10.md"
```

Probe must print:
```text
PASS  rules 43/43  counts 43/43  growth 3 append-only  unique-index idx_tasks_concern
```

---

## Rollback Checkpoints & Disaster Recovery

If any step in Phase 3 or Phase 4 fails, execute cold rollback **locally on SERVER-2019**:

1. **Stop the daemon:**
   ```powershell
   Stop-Process -Name pocketbase -Force
   ```
2. **Restore `pb_data` safely preserving backups directory:**
   ```powershell
   $backupZip = "Z:\Dad\Coding\TripPlanner\pb\pb_data\backups\$backupName"
   Expand-Archive -Path $backupZip -DestinationPath "Z:\Dad\Coding\TripPlanner\pb\pb_data_restore" -Force
   # Quarantine failed database rather than wiping pb_data\*
   Move-Item -Path "Z:\Dad\Coding\TripPlanner\pb\pb_data\data.db" -Destination "Z:\Dad\Coding\TripPlanner\pb\pb_data\data.db.corrupt" -Force
   if (Test-Path "Z:\Dad\Coding\TripPlanner\pb\pb_data\storage") {
       Move-Item -Path "Z:\Dad\Coding\TripPlanner\pb\pb_data\storage" -Destination "Z:\Dad\Coding\TripPlanner\pb\pb_data\storage.corrupt" -Force
   }
   Copy-Item -Path "Z:\Dad\Coding\TripPlanner\pb\pb_data_restore\data.db" -Destination "Z:\Dad\Coding\TripPlanner\pb\pb_data\" -Force
   if (Test-Path "Z:\Dad\Coding\TripPlanner\pb\pb_data_restore\storage") {
       Copy-Item -Recurse -Path "Z:\Dad\Coding\TripPlanner\pb\pb_data_restore\storage" -Destination "Z:\Dad\Coding\TripPlanner\pb\pb_data\" -Force
   }
   Remove-Item -Recurse -Force "Z:\Dad\Coding\TripPlanner\pb\pb_data_restore"
   ```
3. **Revert `pb_migrations\` and `pb_hooks\` to previous commit.**
4. **Restart via `register-and-start.ps1 -Restart` and verify `/api/health`.**

---

## PR Plan

### PR 1 — Production Verification Manifest & Tooling Alignment
- **Title:** `brief-26/server-prod PR 1 - depth 6 manifest and verify-prod alignment`
- **Files:** `docs/phase-a-depth6-2026-09-10.md`, `host/tools/verify-prod.mjs`.
- **Changes:** Add Phase A Depth 6 content manifest for 43 ruled collections; ensure `verify-prod.mjs` verifies all 43 collections with 3 append-only collections (`artworks`, `captions`, `notice_log`).

### PR 2 — Traveler Account & Invite Provisioning Tool
- **Title:** `brief-26/server-prod PR 2 - traveler account provisioning and invite generator`
- **Files:** `host/tools/provision-travelers.mjs`, `host/tests/tools/provision_travelers.test.js`.
- **Changes:** Standalone CLI tool to idempotently provision the 4 travelers, wire Scope A membership, and mint single-use invite tokens in `invites` matching `020_phase1_schema.js`.

### PR 3 — Production Runbook & Verification Evidence Record
- **Title:** `brief-26/server-prod PR 3 - production readiness runbook and probe evidence`
- **Files:** `docs/design-brief-26-server-prod-readiness.md`, `docs/HANDOFF.md`.
- **Changes:** Update handoff documentation with the verified Phase A Depth 6 probe pass line and record the final readiness sign-off for the Norwegian Escape voyage server.

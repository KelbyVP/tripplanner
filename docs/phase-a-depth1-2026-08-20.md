# Phase A depth 1 — 2026-08-20

Dated production `data.db` copy that gates Phase 0 (tdd-01-architecture.md §8 A.1).

| Field | Value |
|---|---|
| Date | 2026-08-20 |
| Host | SERVER-2019 |
| Operator | grok-execute-plan |
| Backup path | `Z:\Dad\Coding\TripPlanner\backups\2026-08-20-phase-a-depth1` |
| `data.db` sha256 | `a378bb2357aec91322e40287e09a76dbf1127e1713449b05018a505ccba25bb1` |
| Health Tracker `:8090` | stayed healthy |
| TripPlanner `:8091` | restarted healthy |

Depth 1 is the hook tree plus this `data.db` copy. Restore rehearsal, content manifest, and `tools/verify-prod.ps1` remain depth 2 and still gate Phase 1.

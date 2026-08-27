# Cash defaults pack

Curated per-country cash-carry heuristics for TripPlanner Brief 04.

| Path | Role |
|---|---|
| `packs/{version}.json` | Source of truth (normative `unit_amount` values) |
| `D:\projects\tripplanner\host\pb_hooks\cash_defaults_pack.js` | JS twin loaded by PocketBase hooks |
| `D:\projects\tripplanner\host\tools\sync-cash-defaults.mjs` | Fail closed on JSON/JS drift; `--write` regenerates twin |

Active version is `ACTIVE_CASH_PACK_VERSION` in
`D:\projects\tripplanner\host\pb_hooks\cash_planner_lib.js`.

```powershell
node D:\projects\tripplanner\host\tools\sync-cash-defaults.mjs
node D:\projects\tripplanner\host\tools\sync-cash-defaults.mjs --write
```

Estimates only — not financial advice. Edit plan rows on the device/server after seed;
set `user_edited: true` so pack rebuild does not wipe human intent.

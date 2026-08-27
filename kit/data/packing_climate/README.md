# Packing climate pack

Curated climate bands for TripPlanner Brief 07 packing estimates.

| Path | Role |
|---|---|
| `packs/{version}.json` | Source of truth (normative bands) |
| `D:\projects\tripplanner\host\pb_hooks\packing_climate_pack.js` | JS twin loaded by PocketBase hooks |
| `D:\projects\tripplanner\host\tools\sync-packing-climate.mjs` | Fail closed on JSON/JS drift; `--write` regenerates twin |

Active version is `pack_version` on the twin
`D:\projects\tripplanner\host\pb_hooks\packing_climate_pack.js`.
`packing_lib.js` re-exports that string as `ACTIVE_CLIMATE_PACK_VERSION`.

```powershell
node D:\projects\tripplanner\host\tools\sync-packing-climate.mjs
node D:\projects\tripplanner\host\tools\sync-packing-climate.mjs --write
```

Climate bands for packing estimates only. Not a forecast.
`port_tags` live on each band. Days and occasions have no `port_tags` column.

Maps: `default_band`, `by_date`, `by_kind`.
Resolve order: date, then kind, then `default_band`.
A2 hash keys: `pack_version`, `observed_on`, `disclaimer`, `default_band`, `by_date`, `by_kind`.
`loadClimatePack` validates every band in those maps.

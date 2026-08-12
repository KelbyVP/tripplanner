# Entry rules packs

Versioned curated entry-requirement rule packs for TripPlanner Brief 03.

## Layout

- `packs/{version}.json` - canonical human-editable snapshot
- Twin for PocketBase hooks: `pb/pb_hooks/entry_rules_pack.js` (CommonJS `module.exports`)

## Active pack

`2026.08.1` (Escape v1) - observed 2026-08-11.

Checklist data for planning. **Not legal advice.** Verify official sources before travel.

## Sync

Edit the JSON, then keep the JS twin aligned:

```
node tools/sync-entry-pack.mjs --write
```

`tools/verify.ps1` runs the sync checker (no `--write`) and fails closed on pack_version or content-hash drift.

## Sources (Escape)

- IRCC eTA eligibility (Canada)
- EU EES
- EU ETIAS
- Gibraltar border guidance (official URL may be empty until a curator fills it)

Do not claim US citizens need a Canada eTA for this cruise; use verify/check wording only.

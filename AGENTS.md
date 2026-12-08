# AGENTS.md

Working agreements live in `CLAUDE.md`. Project handoff and the v1.0 ship plan live in `docs/HANDOFF.md` and `docs/tasks-board.md`.

## Enable the local gate

Run once per clone:

```
node tools/enable-githooks.mjs
```

On Windows the gate runs `tools/verify.ps1`, then `tools/verify-ui.ps1` when a Qt `msvc2022_64` kit is installed. On Linux and macOS `tools/local-gate.mjs` and `npm run verify:server` run the structural checks and the live PocketBase `0.39.5` server suite (`host/tools/verify-server.mjs`).

## Deploy

Do not deploy from a cloud agent. The phone publish command is the `publish` value in `.cursor/house.json`. It runs on Dad2023 and calls `app/tools/publish-release.ps1`, which runs `tools/local-gate.ps1` before the Android build. PocketBase on SERVER-2019 restarts with `host/tools/register-and-start.ps1 -Restart` after migrations. The stop-migrate-restart sequence is documented in `CLAUDE.md`.

# AGENTS.md

Working agreements live in `CLAUDE.md`. The wave ledger lives there too.

## Enable the local gate

Once per clone:

```
node tools/enable-githooks.mjs
```

That sets `core.hooksPath` to `.githooks`. On Windows the hook runs `tools/local-gate.ps1` with `System32\WindowsPowerShell\v1.0\powershell.exe`. Elsewhere it runs `node tools/local-gate.mjs --with-skips`. The hook does not look up a shell on `PATH`.

On Windows the gate runs `tools/verify.ps1`, then `tools/verify-ui.ps1` when a Qt `msvc2022_64` kit is installed. Without that kit, and on Linux, the script prints a `SKIP` line for the suite it cannot run. The structural node checks still run. There is no separate eslint or tsc step: those suites are the format, lint, and typecheck.

## Deploy

Do not deploy from a cloud agent. The phone publish command is the `publish` value in `.cursor/house.json`. It runs on Dad2023 and calls `app/tools/publish-release.ps1`, which runs `tools/local-gate.ps1` before the Android build. PocketBase on SERVER-2019 restarts with `host/tools/register-and-start.ps1 -Restart` after migrations. The sequence is in `docs/SESSION-HANDOFF-2026-08-25.md`.

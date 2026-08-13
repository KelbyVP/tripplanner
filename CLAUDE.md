# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

TripPlanner is an offline-first trip app for the Norwegian Escape sailing 2026-09-26 → 2026-10-12
(New York → Barcelona). Two halves live in one repo:

- **Server** (`pb/`, `tools/`, `tests/`, `data/`) — PocketBase 0.39.5, schema and rules as
  migrations, business logic as JS hooks. Briefs 01–05 plus 07–08 ship here.
- **Client** (`client/`) — Qt 6 / QML / C++ phone UI. Brief 06 is a **fixture-only visual core**.

`docs/product-spec.md` is the master product document. `docs/access-control-contract.md` is
authoritative for who may read or write each row. `docs/HANDOFF.md` gives project state.
Each slice has a numbered `build-brief-NN-*.md` (work order) and often a `design-brief-NN-*.md`.

## Working agreements

These rules override convenience. They are not advice.

### 0. BLUE orchestrates; agents do the work

The main session is BLUE. BLUE is an orchestrator, not a worker.

- Give any significant work to an agent or a workflow. BLUE does not do it directly.
- BLUE chooses the model and the skills for each agent, from the task.
- BLUE keeps its own context clean. Do not read files in detail, replay build logs, or
  inspect output that an agent can inspect and summarize.
- Run agents in parallel whenever the tasks do not depend on each other. Send them in one
  message so they start together.
- BLUE keeps the decisions: scope, design calls, what "done" means, and the report to Kelby.

Small work stays with BLUE: a one-line edit, a single command, a direct answer.

Model tiers for agents:

| Tier | Use for |
|---|---|
| Opus | Coding, planning, review, design judgment, open-ended root-cause work. The default. |
| Fable | Novel derivation, adversarial review, subtle multi-system debugging, long autonomous runs. |
| Sonnet | Prescriptive implementation: cause pinned, design dictated, stop conditions explicit. |
| Haiku | Mechanical sweeps. |

The Agent tool has no effort parameter. Put the effort in the brief: "think hard, weigh
alternatives" for deep work, "execute directly" for mechanical work. Pass known `file:line`
context so an agent does not re-investigate what BLUE already knows. Cap agent reports at
about 400 words of raw findings.

### 1. Test-driven development, always

Write the failing test first. Run it and see it fail. Then write the code that makes it pass.
Then refactor with the test green. This holds for hook logic, tools, migrations, and client
ViewModels alike.

- A new behavior starts as a new test case, never as new production code.
- A bug fix starts as a test that reproduces the bug. The test must fail before the fix lands.
- Do not write the test after the code and call it TDD.
- If a change is genuinely untestable, say why in the same message, and say what you did instead.

### 2. Coverage floor

- **99% line coverage.**
- **95% branch coverage.**
- **Integration coverage of every seam** — each seam gets expected cases, edge cases, and
  error and boundary cases. All three, every seam. A seam is any boundary the code crosses:
  hook to PocketBase, tool to hook, pack JSON to JS twin, fixture to ViewModel, ViewModel to QML.

Measure it; do not estimate it. **`tools\verify.ps1` enforces the floor.** It runs the suite
under `--experimental-test-coverage`, parses the `all files` row, and fails with the list of
files under the floor. The floor lives in the `-MinLineCoverage` and `-MinBranchCoverage`
parameters. Lower them on the command line to measure without gating; never lower the defaults
in the file to turn a red gate green.

To check one area while you work:

```powershell
node --test --experimental-test-coverage --test-coverage-exclude=tests/** tests/<area>/<file>.test.js
```

Coverage counts every file the run loads, not only the file under test. Judge the floor against
the full suite, not against one test file.

Report the real numbers. If you land under the floor, say the number and name the uncovered
lines and branches. Never round up and never call a partial result "good coverage".

### 3. Finish the job

When Kelby asks for something, take it all the way to done.

- Do not stop at a natural-looking pause and hand back partial work.
- Do not stop because the remaining part is repetitive or slow.
- Run the gate. A change is not done until the gate passes.
- If one part is truly blocked, finish every other part in full. Then state exactly what is
  left, and why it is blocked.
- Report what happened. If a test fails, show the output. Never report "fixed" without evidence.

### 4. Run every shell command through PowerShell

Do not call an executable directly from the Bash tool. Each new command shape asks Kelby for
permission. A long agent run produces many prompts and interrupts him repeatedly.

Wrap every shell command instead:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "<command>"
```

This form matches one standing permission rule, so it never prompts. Two syntax rules apply:

- Use the call operator `&` when the path of the executable is quoted:
  `... -Command "& 'C:/Qt/6.8.3/msvc2022_64/bin/qml.exe' Concept.qml"`
- Set an environment variable inside the command, not as a Bash prefix:
  `... -Command "$env:QT_QPA_PLATFORM='offscreen'; & './tst_qml.exe' Theme"`

Run a script file with `-File`:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
```

The `PowerShell` tool itself is unavailable. The Windows Terminal AI launcher disables it. Never
tell Kelby that a build, a script, or a launch needs manual work for this reason. Run it through
the Bash tool with the wrapper above.

Read, Glob, and Grep tool calls need no wrapper. This rule covers shell commands only.

## Commands

### Server gate — one command, always run before you claim done

```powershell
pwsh -NoProfile -File D:\projects\tripplanner\tools\verify.ps1
```

It starts a temp PocketBase on port 18091, runs the pack-twin checks and the node test list,
enforces the coverage floor, audits every collection for open API rules, then prints one line:

```
PASS  migrations 10/10  collections 32/32 ruled  assertions 147/147  coverage line 99.2 branch 95.4
```

The gate fails closed. If it cannot parse the `node:test` TAP summary or the coverage
`all files` row, it fails; it never invents counts. On failure it keeps logs in `_verify\`; on success it deletes that directory.

### One test file

```powershell
node --test tests/timeline/timeline.test.js
```

Integration tests need a live PocketBase and the env vars `TP_URL`, `TP_ADMIN_EMAIL`,
`TP_ADMIN_PASSWORD`. Pure tests (`tests/reminders/evaluate.test.js`, `tests/entry/`,
`tests/cash/cash_planner.test.js`) run with no server.

**When you add a test file, add it to the explicit list in `tools/verify.ps1`.** The gate does
not glob `tests/**` on purpose.

### Client gate

```powershell
client\tools\verify-ui.ps1
```

It asserts no-network, checks the fixture label, runs `word_budget_check.py` and
`contrast_check.py`, then configures and builds with Ninja. Keep it separate from
`tools\verify.ps1`; do not fold UI checks into the server gate.

### Client build by hand

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S client -B client/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build client/build --config Release
client\build\TripPlannerApp.exe
```

Qt kit is `C:\Qt\6.8.3\msvc2022_64`. Other kits are installed; note it in `client/README.md`
if you switch. `TripPlannerApp.exe --page leaveby` opens the look-lock page. **Ctrl+T** cycles skins.

### Production instance (SERVER-2019)

Path `Z:\Dad\Coding\TripPlanner\pb\`, port **8091** over Tailscale only (`100.102.12.105:8091`).
Port 8090 is Health Tracker — do not touch it. Ops entry points are
`register-and-start.ps1` (add `-Restart` after a hook deploy) and `check-foundation.ps1`.

## Server architecture

**Schema is code.** `pb/pb_migrations/` is the only place collections and API rules are defined.

- `001_access_spine.js` — `users` (with `visible_peers`) and `scopes` only.
- `pb/pb_hooks/collection_rules.js` — `RULES` and `define()`. Templates T1–T5 map to
  access-control-contract §4. Add a collection by calling `define()`, never by hand-writing rules.
- `002_collections.js` — remaining Brief 01 collections, including `devices`, via `define()`.
- `003_reminders.js` — document watches, task reminder fields, `push_tokens`, `notice_log` via `define()`.
- `004`–`008` — delivery, entry requirements, unique concern key, cash, timeline fields.
- `009_packing_plans.js` — `packing_plans` (Brief 07) via `define()`.
- `010_artworks.js` — `artworks` (Brief 08) via `define()`.

PocketBase 0.39 multi-relation rules need `.id ?=` (`members.id ?= @request.auth.id`). The bare
form used in contract prose matches zero rows.

**Hooks split pure from wired.** Files named `*_lib.js` hold pure functions and are unit-tested
directly. Files named `*.pb.js` register PocketBase callbacks and stay thin. Load a lib inside
the callback with ``require(`${__hooks}/scope_lib.js`)``, not at module top level.

**Scope denormalization is discovered, not listed.** `denorm.pb.js` applies to any collection
that has a `scope` field. `catalog.js` holds three tables: `PARENT_OF` (child field → parent
collection, so scope copies down), `AFTER_WRITE` (collection → check function name),
and `ARTWORK_OF` (subject collection → facts, roles, subject key, style). Size comes from
the style-pack role, not from `ARTWORK_OF`. Add a feature check by naming it in
`AFTER_WRITE`, not by branching in denorm. Check bodies for packing and artwork live in
`after_write_lib.js`. denorm runs those checks on the request, before `e.next()`.
Add a subject type by naming it in `ARTWORK_OF`. Do not add `artworks` to `PARENT_OF`.
Scope is immutable after create, including for the superuser. Superuser is break-glass for seed,
not a second access model.

**Curated packs are twinned.** Entry rules, cash defaults, packing climate, and artwork styles
exist as JSON under `data/*/packs/` (source of truth) and as a JS twin under
`pb/pb_hooks/*_pack.js` that hooks require. The gate runs `tools/sync-entry-pack.mjs`,
`tools/sync-cash-defaults.mjs`, `tools/sync-packing-climate.mjs`, and
`tools/sync-artwork-styles.mjs`, which compare `pack_version` and a content hash and exit
nonzero on drift. Use `--write` to regenerate the twin after editing the JSON.

**Absolute Escape dates live only in the seed scripts** (`tools/seed-escape-*.mjs`). The reminder
engine uses relative start/end prompts. Notification text is always generic — title and body are
both "Something needs your attention" — because push content is not private.

## Client architecture (Brief 06)

**Hard rule: design fixture, not sync.** No PocketBase, no HTTP to `:8091`, no partial sync. All
data comes from `client/fixtures/escape_day6.json`, loaded by `FixtureTrip`. Calling the network
is a defect. `client/CMakeLists.txt` raises `FATAL_ERROR` on any Qt Network/Http/WebSockets module,
and `verify-ui.ps1` greps sources for `QNetwork`, `XMLHttpRequest`, `http://` and `:8091`.

Layering: `FixtureTrip` (JSON, C++ loader, not a QML type) → ViewModels
(`TodayViewModel`, `LeaveByViewModel`, plain `QObject` with `Q_PROPERTY`, no Qt UI
types) → QML singletons `Today`, `LeaveBy`, and `Skin` in `client/qml/`.
QML reads properties; it does not compute.

Skins come from `SkinCatalogue.cpp` and are applied through the `Skin` singleton.
`qml/theme/Theme.qml` holds geometry, motion, and derived alphas only.
Five skins: Programme (Journal default), Port, Deck, Night ashore, Plain.
`SkinController` persists the choice on the device. Look-lock launches force
Programme.

Look-lock screenshots live in `client/docs/look-lock/`. Jill's mockups are in `docs/jill-review/`.

## Conventions

- `tools/verify.ps1` is **ASCII only**. Windows PowerShell 5.1 reads the BOM-less file as ANSI, so
  a UTF-8 em dash breaks parsing.
- Word budget and contrast are enforced gates for client text and color, not style advice. Read
  `client/tools/word_budget_check.py` and `contrast_check.py` before you write UI strings or palettes.
- Node tests use the built-in `node:test` runner. There is no other test framework.
- The FCM service account sits at `pb/firebase-service-account.json` and is gitignored.

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

TripPlanner is an offline-first trip app for the Norwegian Escape sailing 2026-09-26 → 2026-10-12
(New York → Barcelona). Two halves live in one repo:

- **Server** (`pb/`, `tools/`, `tests/`, `data/`) — PocketBase 0.39.5, schema and rules as
  migrations, business logic as JS hooks. Briefs 01–05 plus 07–09 ship here.
- **Client** (`client/`) — Qt 6 / QML / C++ user interface for **Windows and Android**, from one
  codebase. Kelby reversed the Android-only decision on 2026-08-12 and confirmed the reversal on
  2026-08-15. There is no iOS target. Brief 06 is a **fixture-only visual core**.
  Brief 06b adds the artwork and caption channel, the one place the client may use the network.

`docs/product-spec.md` is the master product document. `docs/app-spec.md` covers the client.
`docs/access-control-contract.md` is authoritative for who may read or write each row.
`docs/HANDOFF.md` gives project state. Each slice has a numbered `build-brief-NN-*.md`
(work order) and often a `design-brief-NN-*.md`. `docs/brochure/` and `docs/brochure-share/`
hold the printable brochure. `docs/jill-review/` holds Jill's mockups.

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
- Never size the work in person-days or weeks. Agents run it, so measure by dependency, by
  verification cycles, and by the decisions Kelby must make.

### 4. Run every shell command through PowerShell

Do not call an executable directly from the Bash tool. Each new command shape asks Kelby for
permission. A long agent run produces many prompts and interrupts him repeatedly.

Wrap every shell command instead:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "<command>"
```

This form matches one standing permission rule, so it never prompts. Two syntax rules apply:

- Use the call operator `&` when the path of the executable is quoted:
  `... -Command "& 'C:/Qt/6.11.1/msvc2022_64/bin/qml.exe' Concept.qml"`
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

### 5. Design against accidents, not adversaries

Kelby settled this on 2026-08-15. TripPlanner is a private app for four named people.

A control that stops one traveler from seeing another traveler's private data by mistake earns
its place. `docs/product-spec.md` calls the cost of one such mistake permanent, because a person
cannot unsee a private row. A control that defends against an attacker who already controls a
machine Kelby owns does not earn its place. Weigh every proposed control against that line, and
say which side it falls on.

Two live examples calibrate the line. The update-signing model dropped to four layers on
2026-08-15, because a manifest signature guards only against a compromised GitHub account, and
that same account replaces the shipped public key (`docs/tdd-01-architecture.md` §12, decision
D10). Invariant I6 stayed, because it stops a private scope from reaching an album, an export,
or another person's backup.

**This principle does not weaken I1, I5, or I6.** Scope isolation stays. Fail-closed stays. No
derived artifact crosses a scope boundary. All three prevent accidents.

## Commands

### Server gate — one command, always run before you claim done

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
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

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1
```

It runs these steps in order, and fails closed on the first one that fails:

1. No-network greps over QML, C++, and CMake.
2. The artwork-channel env loader test, `tst_artwork_channel_env.ps1`.
3. The fixture label.
4. The artwork manifest: every fixture `artworkKey` resolves, every file exists, every
   sha256 matches, and `client/assets/artwork/` holds no orphan.
5. The captions manifest. Empty `entries` is legal; populated entries must resolve.
6. Asset references: every plate and manifest is named in `client/CMakeLists.txt`.
7. `word_budget_check.py` and `contrast_check.py`.
8. Configure and build with Ninja, then `all_qmllint`.
9. `ctest`, then the client coverage floor. MSVC reports no branch number, so the client
   gate measures line coverage only.

Keep it separate from `tools\verify.ps1`; do not fold UI checks into the server gate.

### Client build by hand

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S client -B client/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build client/build --config Release
client\build\TripPlannerApp.exe
```

Qt kit is `C:\Qt\6.11.1\msvc2022_64`. The language standard is C++20. The sibling app in
`D:\Projects\Diet` uses the same kit and the same standard, so the two apps can share static
C++ libraries. Other kits are installed; note it in `client/README.md` if you switch.
`TripPlannerApp.exe --page leaveby` opens the look-lock page. **Ctrl+T** cycles skins.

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
- `011_captions.js` — `captions` (Brief 09) via `define()`. The unique index covers pending
  rows only, so a last-good approved caption may sit beside a refresh.

PocketBase 0.39 multi-relation rules need `.id ?=` (`members.id ?= @request.auth.id`). The bare
form used in contract prose matches zero rows.

**Hooks split pure from wired.** Files named `*_lib.js` hold pure functions and are unit-tested
directly. Files named `*.pb.js` register PocketBase callbacks and stay thin. Load a lib inside
the callback with ``require(`${__hooks}/dispatch_lib.js`)``, not at module top level.

**Scope denormalization is discovered, not listed.** `denorm.pb.js` applies to any collection
that has a `scope` field. `catalog.js` holds four tables:

- `PARENT_OF` — child field → parent collection, so scope copies down.
- `AFTER_WRITE` — collection → check function name.
- `ARTWORK_OF` — subject collection → facts, roles, subject key, style. Size comes from the
  style-pack role, not from this table.
- `CAPTION_OF` — subject collection → facts, occasion facts, roles, subject key, voice.
  Captions are day-keyed, artwork is stop-keyed. Do not merge the two tables (Brief 09 K5/K9).

Add a feature check by naming it in `AFTER_WRITE`, not by branching in denorm. Check bodies for
packing, artwork, and captions live in `after_write_lib.js`. denorm runs those checks on the
request, before `e.next()`. Add a subject type by naming it in `ARTWORK_OF` or `CAPTION_OF`.
Do not add `artworks` or `captions` to `PARENT_OF`.
Scope is immutable after create, including for the superuser. Superuser is break-glass for seed,
not a second access model.

**Curated packs are twinned.** Entry rules, cash defaults, packing climate, artwork styles,
caption facts, and caption voice exist as JSON under `data/*/packs/` (source of truth) and as a
JS twin under `pb/pb_hooks/*_pack.js` that hooks require. The gate runs `sync-entry-pack.mjs`,
`sync-cash-defaults.mjs`, `sync-packing-climate.mjs`, `sync-artwork-styles.mjs`,
`sync-caption-facts.mjs`, and `sync-caption-voice.mjs` from `tools/`. Each compares
`pack_version` and a content hash, and exits nonzero on drift. The shared helpers live in
`tools/sync-pack-twin.mjs`. Use `--write` to regenerate the twin after editing the JSON.

**The artwork and caption pipelines share one shape.** A request tool enqueues, a worker leases
and renders, a review tool approves, and an export tool writes the client bundle. The pairs are
`tools/artwork-*.mjs` and `tools/caption-*.mjs`, with providers under `tools/artwork-providers/`
and `tools/caption-providers/`. Hook-side logic sits in `artwork_prompt_lib.js` and
`caption_lib.js`; the wired halves are `artwork.pb.js`, `caption.pb.js`, `days_artwork.pb.js`,
`days_caption.pb.js`, and `occasions_caption.pb.js`.

**Absolute Escape dates live only in the seed scripts** (`tools/seed-escape-*.mjs`). The reminder
engine uses relative start/end prompts. Notification text is always generic — title and body are
both "Something needs your attention" — because push content is not private.

## Client architecture (Briefs 06 and 06b)

**Hard rule: design fixture, not sync.** No PocketBase, no HTTP to `:8091`, no partial sync. All
trip data comes from `client/fixtures/escape_day6.json`, loaded by `FixtureTrip`. Syncing the
trip from the server is a defect.

**One exception: the artwork and caption channel.** Brief 06b lets `client/src/artwork/` use
`QNetwork`. `client/CMakeLists.txt:9` requires the `Network` component, and `TripPlannerCore`
links `Qt6::Network`. The `FATAL_ERROR` at `client/CMakeLists.txt:111-116` fires only on
`Http`, `WebSockets`, and `RemoteObjects`. `verify-ui.ps1` allows `QNetwork` under
`client/src/artwork/` and in `tests/tst_artwork_channel.cpp`. Everywhere else it still fails
`QNetwork`, `XMLHttpRequest`, `WebSocket`, `http://`, `https://`, `PocketBase`, and `:8091`.
Inside the channel it still fails a literal `:8091`, `100.102.12.105`, or `PocketBase`.

The channel classes are `ArtworkChannel`, `CaptionChannel`, `ArtworkSession`, `ArtworkCache`,
and `ArtworkPipelineLog`. `ArtworkTransport` is the seam; `QNetworkArtworkTransport` is the one
real implementation, and the tests substitute a fake. Rendered art and captions reach the app as
two manifests, `client/assets/artwork/artwork_manifest.json` and
`client/assets/captions/captions_manifest.json`, both gated on sha256.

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

Client tests are Qt Test binaries under `client/tests/`, built into `client/build-tests/` and run
by `ctest`. `TpPropertySweep.h` and `TpNoModalDialogs.h` are shared harness headers.

## Conventions

- `tools/verify.ps1` is **ASCII only**. Windows PowerShell 5.1 reads the BOM-less file as ANSI, so
  a UTF-8 em dash breaks parsing.
- Word budget and contrast are enforced gates for client text and color, not style advice. Read
  `client/tools/word_budget_check.py` and `contrast_check.py` before you write UI strings or palettes.
- Node tests use the built-in `node:test` runner. There is no other test framework.
- The FCM service account sits at `pb/firebase-service-account.json` and is gitignored.

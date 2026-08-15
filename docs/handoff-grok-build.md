# Handoff: the build plan for the next session

**Written 2026-08-15. Source: `D:\projects\tripplanner\docs\tdd-01-architecture.md`, sections 4,
8, 11, and 12, plus `D:\projects\tripplanner\CLAUDE.md`.**

---

## 1. What this is, and what you build

TripPlanner is an offline-first trip app for the Norwegian Escape sailing of 2026-09-26. A server
half lives in `D:\projects\tripplanner\pb\`; a Qt client half lives in
`D:\projects\tripplanner\client\`. Section 8 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`
holds an eleven-wave plan that repairs the architecture against six invariants. You build that plan,
one wave at a time, as a series of pull requests. Every step names its failing test first.

**The tree you start from.** Branch `master`, merge commit `1565045`, working tree clean. Both
gates pass:

```
PASS  migrations 12/12  collections 33/33 ruled  assertions 1101/1101  coverage line 99.49 branch 95.69
PASS  verify-ui  tests 11/11  coverage line 99.07 floor 99
```

A session on 2026-08-15 revised sixteen documents, adjudicated 70 review findings, and fixed both
gates.

**The branch number moves slightly between runs.** A re-run of the server gate on the same tree
reported `branch 95.72`. Quote the number your own run printed. Never paste an older line in place
of a fresh measurement.

**Read this warning before you trust the server number.** Section 8 Phase 0 step 0.9 states that
twenty-three production files sit outside the measured set. `D:\projects\tripplanner\tools\verify.ps1`
holds a hand-written include list at line 174. Section 11 item 1 gives the measured start over a
generated list: 84.34 percent line and 61.34 percent branch. The 99.49 above measures the
hand-written list. Step 0.9 generates the list from the tree, and the gate turns red. That is the
intent of the step.

---

## 2. How to verify

Two gates exist. Keep them separate. Never fold a client check into the server gate.

**Server gate:**

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
```

**Client gate:**

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1
```

Section 8 measured both on 2026-08-15. The server gate took 21 seconds. The client gate took 32
seconds against a warm `D:\projects\tripplanner\client\build-tests`. A cold client build tree is
unmeasured. Measure it once, then record the number in section 8.

**A change is not done until the relevant gate passes.** A server change runs the server gate. A
client change runs the client gate. A change that touches both runs both.

**No assertion may be weakened to turn a gate green.** No coverage floor may be lowered either.
The floor lives in the `-MinLineCoverage` and `-MinBranchCoverage` parameters of
`D:\projects\tripplanner\tools\verify.ps1`, at lines 23 and 24. Lower them on the command line to
measure. Never lower the defaults in the file. `D:\projects\tripplanner\CLAUDE.md` section 2
forbids it, and section 8 repeats the ban under Phase 0.

---

## 3. The rules that bind every pull request

These come from `D:\projects\tripplanner\CLAUDE.md`. They override convenience.

1. **Write the failing test first.** Run it. See it fail. Then write the code that makes it pass.
   Then refactor with the test green.
2. **A new behavior starts as a new test case.** It never starts as new production code.
3. **A bug fix starts as a test that reproduces the bug.** The test must fail before the fix lands.
4. **Do not write the test after the code.** That is not test-driven development.
5. **Hold 99 percent line coverage and 95 percent branch coverage.** Measure the numbers. Do not
   estimate them.
6. **Cover every seam with three case classes: expected, edge, and error or boundary.** A seam is
   any boundary the code crosses. Examples: hook to PocketBase, tool to hook, pack JSON to JS twin,
   fixture to ViewModel, ViewModel to QML.
7. **Wrap every shell command.** Use the form
   `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "<command>"`. Use `-File` for a
   script file. Never call an executable directly from the Bash tool. The `PowerShell` tool is
   unavailable, and that fact never blocks a build.
8. **Finish the job.** Do not hand back partial work at a natural pause. Run the gate. If one part
   is blocked, finish every other part, then name the blocked part and its reason.
9. **Report the real numbers.** Show the failing output. Never report "fixed" without evidence.
   Never round a coverage number up.
10. **Add every new test file to the explicit list in `D:\projects\tripplanner\tools\verify.ps1`.**
    The gate does not glob `tests/**` on purpose.
11. **Keep `D:\projects\tripplanner\tools\verify.ps1` ASCII only.** Windows PowerShell 5.1 reads
    the BOM-less file as ANSI, so a UTF-8 dash breaks parsing.

---

## 4. The invariants

Section 4 states six invariants. Check every pull request against all six.

- **I1.** Every scoped row belongs to exactly one scope. The row's rule template decides
  visibility. No template widens past scope membership. Enforcement does not depend on the write
  path.
- **I2.** The local database on the device is the source of truth. The interface never waits on a
  network.
- **I3.** A new subject type is a table row. A new media type is a table row. A new asset type is
  one descriptor module against a fixed contract. A new collection is a `define()` row plus a rule
  template.
- **I4.** Business rules live in pure functions. I/O lives at the edge.
- **I5.** Anything that can fail fails loudly. No path fails open.
- **I6.** No derived artifact crosses a scope boundary. Every export, bundle, album, and backup
  names exactly one scope. An unclassified collection is never exported.

Four clauses qualify them, and section 4 states each one:

- I1 states a ceiling, not an equality. Templates T2, T3, T4, and T7 all narrow below scope
  membership.
- T5 reference data is the one exception to I1's first sentence. A T5 row carries no scope, and
  every T5 rule is null. A collection that carries a scope obeys I1 without exception.
- I5 names a failure channel per context. A hook throws. A tool exits nonzero. A client path shows
  a message the traveler can read. A path that catches, logs, and continues fails I5.
- I6 reads by flow direction, per decision D20. A person attribute may cross a scope boundary. A
  scope-derived artifact may not.

I3 binds the client too. One hand-written channel class per subject is the same defect as one hook
library per subject.

**Design principle D11 - design against accidents, not adversaries.** A control that stops one
traveler from seeing another traveler's private data by mistake earns its place, because a person
cannot unsee a private row. A control that defends against someone who already holds a machine
Kelby controls does not earn its place, because that person owns the credential, the key, and the
binary already.

D11 does not weaken I1, I5, or I6. Scope isolation stays. Fail-closed stays. No derived artifact
crosses a scope boundary. State which side of the line each control you propose falls on.

---

## 5. What to build, in order

Section 8 orders the work in eleven dependency waves. Nothing inside one wave waits for anything
else inside it. No wave starts until the wave above it exits. This section covers waves 1 to 5.
Wave 6 stops on a ruling from Kelby, so this section stops there too.

Wave 1 holds two phases side by side. Phase A depth 1 waits on Kelby. Phase P waits on nothing, so
start there.

### Wave 1 - Phase A, depth 1, beside Phase P

**Purpose: no phase lands until a backup step exists.** Gap C16 states why.
`D:\projects\tripplanner\tools\start-pocketbase.ps1` lines 66 to 68 run `serve` against the data
directory, and PocketBase applies pending migrations automatically on serve. A hook deploy plus a
restart **is** the migration event today, and it runs unattended.

| Step | Failing test | Then | Depends on |
|---|---|---|---|
| A.1 | None. This is an operator action, not code. | Stop the TripPlanner service only. Copy `Z:\Dad\Coding\TripPlanner\pb\pb_data\` whole to a dated folder. Record the `sha256` of `data.db`. Depth 1 needs the hook tree plus a `data.db` copy. | Kelby, decision point K1. He is the only person who may touch that path. |
| A.2 | None. A.2 is the reversibility table, not a step that writes code. | Read it before you plan any revert. It rules Phase 0 fully reversible, and step 1.2 irreversible in substance. | Nothing. |
| A.3 | None. A.3 is a finding about the migration downs. | Treat every `down` as a development-only tool. The production rollback mechanism is the `pb_data` restore, never `migrate down`. | Nothing. |
| A.4 | Two gate assertions: no migration filename sorts after a numbered one, and no migration resolves a collection by a generated id. | Add both assertions. Retire `1786677406_updated_artworks.js` in the same change that introduces migration `012`, which is Phase 1 step 1.5. | Nothing for the assertions. The retirement waits for Phase 1. |

**Note the ordering hazard A.4 names.** PocketBase sorts `pb_migrations` by filename. `0` precedes
`1`, so `1786677406_*` runs last today. That last position is the only reason it finds `artworks`.
Phase 1 step 1.2 claims migration `012`, and `012_*` sorts before `1786677406_*`.

**Note the timing of the A.4 assertion.** Section 11 condition A5 states that the assertion
describes state that step 1.2 creates. The plan asserts it at the Phase 1 exit, not before Phase 1
starts.

**Exit, depth 1:** a dated hook-tree copy exists, a dated `data.db` copy exists, and the `sha256`
of `data.db` is recorded in `D:\projects\tripplanner\docs\`. Phase 0 may start.

### Wave 1 - Phase P, beside Phase A depth 1

**Start here. Nothing gates this phase.** Phase P touches no server, no production data, and no
migration, so no backup protects anything it can damage. It carries no owner decision. It is the
one phase that starts before Kelby rules anything.

**The client must ship to Android, and no Android build has ever run.** Decision D6 makes Android a
first-class target. Gap S30 records the hole. Nothing under `D:\projects\tripplanner\client\` holds
an Android manifest, a gradle file, or a packaging script.

**The toolchain is installed. The gap is configuration.** The Qt `android_arm64_v8a` kit sits at
`C:\Qt\6.11.1\android_arm64_v8a`. `androiddeployqt.exe` ships in the host kit at
`C:\Qt\6.11.1\msvc2022_64\bin\androiddeployqt.exe`. NDK 28, NDK 29, the full SDK, and JDK 17 are
present.

| Step | Failing test | Then | Depends on |
|---|---|---|---|
| P.1 | A build test asserts `D:\projects\tripplanner\client\android\AndroidManifest.xml` exists, and that it declares the package name, the minimum SDK, and the camera and microphone permissions. The directory does not exist. | Seed `D:\projects\tripplanner\client\android\` from the Qt template. Add the manifest and the gradle files. | Nothing. |
| P.2 | A CMake test configures the client for Android and asserts the configure step succeeds. | Add an `if(ANDROID)` block to `D:\projects\tripplanner\client\CMakeLists.txt`, beside the existing `if(WIN32)` block. Set `QT_ANDROID_PACKAGE_SOURCE_DIR`, the ABI, and the deployment settings. | Step P.1. |
| P.3 | A script test runs `D:\projects\tripplanner\client\tools\build-android.ps1` and asserts a nonzero exit on any failed sub-step. The script does not exist. | Write `build-android.ps1`. It configures, builds, and runs `androiddeployqt`. It fails closed on the first failed sub-step. | Step P.2. |
| P.4 | A probe test loads the two face models on the device and asserts the reported embedding dimension. No probe is linked. | Link a probe into the package. It loads the YuNet detector and the SFace recognizer through ONNX Runtime, per decision D21. It prints the embedding dimension. | Step P.3. |

**Pass condition: one command, one line, fails closed.** `build-android.ps1` prints a single line.
The line names the ABI, the package size in bytes, that the Qt runtime loaded on the device or the
emulator, and that both face models answered with the expected embedding dimension. Any failed
sub-step exits nonzero and prints no pass line.

**Proof of the package without proof of the native library proves the wrong half.** An `.apk` that
installs and shows a blank window says nothing about ONNX Runtime, the model files, or the ABI. The
probe is the half that matters.

**Phase P exit:** the pass line prints from one command on a clean checkout. The four artifacts sit
in the tree. Section 11 conditions P1 to P4 state the same thing.

### Wave 2 - Phase 0, no sibling

**Phase 0 is correctness only. No restructuring.** These are bugs in shipped code. Phase A depth 1
runs first. Section 8 re-derived this list from the live tree on 2026-08-15, so every step below
names a defect that is still live.

Two of these a traveler would notice. C15 suppresses every document alert in a scope. C19 tells the
traveler to carry no cash.

| Step | Failing test | Then | Depends on |
|---|---|---|---|
| 0.1 | A test makes the `scopes` fetch throw. It asserts the run aborts rather than caching `[]`. It fails to import, because `deliver-notices.mjs` is top-level `await` and exports nothing. | Give the file an exported `run()` entry point first, which fixes S17. Then fix C15 at `deliver-notices.mjs:49-58`, and the same shape at `:70`, `:107-109`, and `:121`. | Phase A depth 1. |
| 0.2 | A test asserts a failed delivery run exits nonzero. A second asserts a missing `TP_URL` aborts rather than defaults. | Fix C21 at `deliver-notices.mjs:166` and `:24`. | Step 0.1's `run()` entry point. |
| 0.3 | A test makes the `status` derivation throw and asserts the write is rejected. A second test writes a task with no `state` and asserts the stale `status` is not kept. | Fix C22 at `reminders_deliver.pb.js:29,32-34,42,45-47`. | Phase A depth 1. |
| 0.4 | A test adds a country to the cash pack. It asserts the plan reports nonzero port days. | Fix C19. Pass `knownKeys` at `cash_planner_lib.js:85`. Add an `assertCountryMapsConsistent` equivalent to cash. | Phase A depth 1. |
| 0.5 | A test validates a port day whose `country` field is absent. It asserts the validator rejects it. | Fix C20 at `timeline_lib.js:413-420`. Drop the redundant `kind === "port"` conjunct at `:414` and `:417`. | Phase A depth 1. |
| 0.6 | A test feeds an unparsable `deadline`, an unmapped country, and an unknown `deadline_mode`. It asserts each throws. | Fix C23 at `entry_rules_lib.js:153,480,581,629`. | Phase A depth 1. |
| 0.7 | A test drives `runEvaluation` against a fixed date with no module patching. | Fix C34. Thread `today` through `reminders_eval_lib.js:375`, `reminders_util.js:46-47`, `reminders_deliver.pb.js:67`, and `deliver-notices.mjs:38`. | Phase A depth 1. |
| 0.8 | A test asserts no script writes generated code into `D:\projects\tripplanner\tools\`. | Move the generated `run-deliver-notices.ps1` out of the source tree. Fix C10. | Phase A depth 1. |
| 0.9 | A test asserts every production `pb/pb_hooks/*.js` and `tools/*.mjs` file appears in the measured set. It fails for twenty-three files. | Generate `$coverageIncludes` from the tree rather than by hand. Fix C14. Report the real number. | Phase A depth 1. |
| 0.10 | A test drives the pure half of `reminders_eval_lib.js` with no `app` handle, no clock, and no `console`. It fails to resolve. A second test makes the record load raise and asserts the engine raises rather than creates a duplicate task. | Split the file into a pure library and a thin wired half. Fix S16. Close the four empty catches and both fail-open reads in the same change. Fix C32. | Phase A depth 1. This is a design call, so section 12 assigns it Opus. |
| 0.11 | The gate asserts 99 percent line and 95 percent branch over the generated include list. It fails at 84.34 and 61.34. | Cover the newly exposed files to the floor. | Steps 0.9, 0.10, and 0.13. Section 8 states that 0.13 lands before 0.11. |
| 0.12 | A test makes the whole evaluation raise and asserts the hook rejects rather than swallows. A second test gives one traveler two banks in one scope and asserts the cash-order prompt still appears. | Fix C33. Rethrow at `reminders.pb.js:15-17`. Make the ambiguous bank scope at `cash_planner_lib.js:462-463` return a prompt that names the ambiguity, never `null`. | Phase A depth 1. |
| 0.13 | A new test file bootstraps its fixtures from `tests/support/` alone. It fails to resolve, because no such module exists. | Extract the eight copies of the setup into one shared harness. Fix S4. | Phase A depth 1. Section 8 orders it before step 0.11. |

**Step 0.9 turns the gate red, and that is the point.** Do not lower the floor to turn it green.
Report the real number at every checkpoint.

**Steps 0.10 and 0.11 carry most of this phase's cost.** `reminders_eval_lib.js` sits at 33.58
percent line coverage. Gap S16 says why: it carries a `_lib.js` name over a `.pb.js` body. It
cannot be covered until it splits, so the split comes before the climb.

**C1 is the one live defect Phase 0 does not close.** It needs the access kernel, which is
restructuring. Phase 1 step 1.1 closes it.

**One collision is already ruled.** Design brief 13 PR 1 writes a generated `LeaveByWalkPack.cpp`
into `D:\projects\tripplanner\client\src\leaveby\`. Step 0.8's test forbids generated code in a
source directory. The brief takes its own qrc alternative. Step 0.8 does not move.

**Phase 0 exit:** the gate passes with the generated include list at the unchanged floor. A new
test covers each repaired path.

### Wave 3 - Phase A, depth 2

Kelby gates this wave at decision point K2. Section 6 below states so.

- **A.5, restore verification.** Three checks run before the service is advertised. The row count
  matches per collection, all 33. The id hash matches per collection.
  `D:\projects\tripplanner\tools\check-foundation.ps1` returns healthy on `100.102.12.105:8091`
  **and** confirms 8090 still answers.
- **A.6, validation on production.** Three additions close gap S33. Rehearse the phase on a
  restored copy in a scratch instance on a third port. Write
  `D:\projects\tripplanner\tools\verify-prod.ps1` as a read-only probe that exits nonzero on any
  mismatch. Run a canary write in one disposable scope, after Phase 1 only.

**Exit, depth 2:** a dated full `pb_data` copy exists, a content manifest exists,
`tools\verify-prod.ps1` runs green against production, and the restore procedure has run once and
passed the three checks of A.5. Section 11 condition A4 names the evidence: a dated log file under
`D:\projects\tripplanner\docs\`, holding the three check outputs verbatim and the operator's name.
A remembered rehearsal is not evidence. Phase 1 may start.

### Wave 4 - Phase 3, steps 3.1 to 3.4

The four steps run in order. Each one re-runs the client gate. This wave carries no owner decision.

| Step | Failing test | Then | Depends on |
|---|---|---|---|
| 3.1 | ViewModel tests are re-pointed at `ITripRepository` with a fake. They fail to compile. | Extract the interface. `FixtureRepository` implements it. Fix S2: the ViewModel reads the fixture directly at `TodayViewModel.h:161`, and that blocks I2. | Wave 3 exit. |
| 3.2 | A transport test asserts a call returns immediately and delivers by signal. | Make `IAssetTransport` asynchronous. Delete the nested `QEventLoop`. Fix C7 at `QNetworkArtworkTransport.cpp:42-44`. | Step 3.1. |
| 3.3 | A caption test runs against `AssetChannel` plus a descriptor. | Merge `ArtworkChannel` and `CaptionChannel`. | Step 3.2. |
| 3.4 | A link test asserts `TripPlannerCore` does not link `Qt6::Network`. | Split `TripPlannerNetwork`. | Step 3.3. |

**Step 3.1 is the expensive one to get wrong.** Design brief 17 and every later brief write against
`ITripRepository`. A late change to it edits every ViewModel and every brief that shipped against
the old shape.

**Design brief 17 is the first consumer of `ITripRepository`.** Without step 3.1, that brief adds
`PackingChannel` as a third hand-written channel and hand-rolls a write queue in `pendingPatches`.

**Steps 3.5 to 3.12 belong to wave 9, not here.** Steps 3.5 and 3.6 adopt the `store` and `sync`
libraries from Phase 5 steps 5.1 and 5.3, so they wait.

### Wave 5 - design brief 10

The wave table names design brief 10 as wave 5, with no sibling, zero owner decisions, and a client
gate cycle. **Section 8 gives no step list for it.** The brief itself sits at
`D:\projects\tripplanner\docs\design-brief-10-day-identity.md`. Read the brief for the steps.

### Where this section stops

Wave 6 runs Phase 1, Phase 2, and Phase 2b together. Phase 1 needs decision points K3 and K4. Phase
2 needs K5. Section 6 below names both. Phase 2b needs no ruling, so it is the one part of wave 6
that starts as soon as wave 5 exits.

---

## 6. What is blocked on Kelby, and what is not

Section 8 names ten owner decision points. Nine sit inside a phase. The tenth bounds every server
phase.

| # | Where | The ruling | What waits |
|---|---|---|---|
| K1 | Phase A, depth 1 | Stop the TripPlanner service and take the dated copy. | Phase 0, and therefore every phase. |
| K2 | Phase A, depth 2 | Run the restore rehearsal against a copy of production. Accept the three checks of step A.5. | Phase 1 and every later schema phase. |
| K3 | Phase 1, steps 1.1 to 1.3 | Declare the quiet window. Only Kelby knows when no traveler is at sea or in transit. | The whole migration wave. |
| K4 | Phase 1, step 1.15 | Enable `cascadeDelete` per relation. | The delete path stays disabled until he rules. |
| K5 | Phase 2, step 2.2 | Tell the Grok session whether the occasions artwork slice or Phase 2 lands first. | Both plans edit the same three files. |
| K6 | Phase G | Declare a second quiet window, or land the three renames inside migration `012`. | Steps G.3, G.4, and G.5. |
| K7 | Phase 5, entry | Confirm that the Health Tracker gate reports a coverage number, per D3. | All of Phase 5, and through it Phase 3 steps 3.5 and 3.6, and all of Phase 4. |
| K8 | Phase 5, every extraction | Approve each change to a shipping application that has live users. | The extraction in front of it. |
| K9 | Phase 5, step 5.5 | Rule the `speech` model delivery: shipped in the package, or downloaded on first run. | The decoder, and Phase 4 step 4.4 behind it. |
| K10 | Before departure | Set the server freeze date. | Every server phase after that date. |

**K7 is the widest.** One ruling gates three phases across four waves.

**K1 is the earliest, and every phase except Phase P waits for it.** Ask Kelby for the depth-1
backup on your first message. Phase 0 cannot land until that copy exists.

**The work that needs no further ruling from Kelby.** Each of these carries zero owner decisions in
the section 8 phase table:

- Phase 0, all thirteen steps.
- Phase P, all four steps.
- Phase 3, steps 3.1 to 3.4.
- Design brief 10.
- Phase 2b, all seven steps.
- Phase 3, steps 3.5 to 3.12.
- Phase 4, all seven steps.
- Phase 5, steps 5.6 to 5.10.
- Design briefs 11 to 18.

**Start on Phase P today.** It sits in wave 1, beside Phase A depth 1, and nothing gates it. It
touches no server, no production data, and no migration, so no backup protects anything it can
damage. It carries no owner decision. Gap S30 blocks every later client phase until it lands, so it
is both the earliest work and urgent work. Phase 0 starts the moment the K1 copy exists.

---

## 7. What this session must not touch

1. **The occasions artwork slice.** `D:\projects\tripplanner\pb\pb_hooks\occasions_artwork.pb.js`
   and `D:\projects\tripplanner\pb\pb_hooks\occasions_artwork_lib.js` belong to a Grok session,
   per decision D4. **Check whether you are that same session before you edit either file.** If you
   are not, leave both alone and ask Kelby for the K5 ruling. Phase 2 step 2.2 deletes
   `occasions_artwork_lib.js`, so the two plans collide on three files. Whichever lands first, the
   other rebases onto it.
2. **The production instance.** `Z:\Dad\Coding\TripPlanner\pb\` and port 8091 are Kelby's alone.
   Decision point K1 says he is the only person who may touch that path. Never deploy a hook and
   restart the service, because that combination **is** the migration event.
3. **Port 8090.** It runs the Health Tracker, a separate process with a separate data directory.
   Step A.1 says to leave it running and to stop the TripPlanner service only. **Never stop the
   host.** Step A.5 check 3 asserts that 8090 still answers after a restore.
4. **`migrate down` as a production rollback.** Section A.3 shows that most downs are destructive
   and nearly all are silent. `001_access_spine.js:73-84` invents users' rules rather than
   restoring them. `002_collections.js:357-373` deletes twenty-six collections inside bare catches.
   The production rollback mechanism is the `pb_data` restore.
5. **Any phase before the backup step exists.** Section 8 Phase A opens with the rule: no phase may
   land until a backup step exists. Depth 1 gates Phase 0. Depth 1 plus steps A.5 and A.6 gate
   Phase 1.
6. **A migration filename that sorts after a numbered one.** Step A.4 forbids it, and it forbids a
   migration that resolves a collection by a generated id. A recreate under a different name, or
   with an explicit id, breaks `1786677406_updated_artworks.js` at line 3.
7. **The coverage floor.** Do not lower the default in
   `D:\projects\tripplanner\tools\verify.ps1`. Do not weaken an assertion.
8. **The Health Tracker's gate.** Decision D3 gives that work to a Grok session. Section 11 item 22
   states plainly that it is not TripPlanner's work.
9. **The Stock Tracker OAuth secret.** Decision D23 makes it a handoff with owner Kelby. This plan
   does not schedule it and does not perform it.

---

## 8. How to report

Report in four parts, in this order. Keep it short.

1. **State what passed.** Name the gate and the steps it covers.
2. **Paste the verbatim gate line.** Copy the whole `PASS` or `FAIL` line, with its real numbers.
   Never round a number up. Never invent a count.
3. **Name the root cause of every fix in one sentence.** Say what the code did wrong, not what you
   changed.
4. **Say what you left undone, and why.** Name each blocked item and the decision point or the
   dependency that blocks it. A blocked item with no named blocker reads as a deferral.

Section 8 asks for one further number at every phase exit: the wave exit, the verification-cycle
result, and the real coverage number.

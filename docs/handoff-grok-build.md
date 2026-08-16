# Handoff: how a build pull request is proposed, reviewed, and executed

**Rewritten 2026-08-15. Corrected 2026-08-16**, when a Grok session found four document defects
while opening the first pull request. Section 7 carries the corrections. Change-log rows DE to DH
of `D:\projects\tripplanner\docs\tdd-01-architecture.md` record all four. Change-log row DI
records the remaining leftovers this page still held after that pass.

This document is a contract, not a plan. The plan lives in section 8 of
`D:\projects\tripplanner\docs\tdd-01-architecture.md`. Read the plan there. Read the rules here.

This document points at the authoritative documents instead of repeating them. When the plan
changes, most of this page stays true. Section 10 names the few facts that need an edit.

---

## 1. What this is, and the loop

Three parties build TripPlanner.

- **Grok** proposes one pull request against one step of the plan.
- **Claude** reviews that pull request against section 4 of this document.
- **Grok** executes the approved pull request.

Kelby owns every decision. He is not a reviewer and he is not a worker.

**A rejected pull request returns to Grok, on the same branch.** The reviewer names each defect,
and names the acceptance line the defect fails. Grok repairs the defect, re-runs the gate, and
re-reports. A rejection never opens a new pull request, and it never widens the step.

**One exception.** A rejection whose repair needs a design call, a structural call, or a
data-model call does not return to Grok. It goes to Kelby. Section 5 lists those cases.

**The authoritative documents.**

| Document | What it settles |
|---|---|
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` | The invariants (§4), the gap register (§7), the plan (§8), the definition of done (§11), the decisions (§12). |
| `D:\projects\tripplanner\CLAUDE.md` | The working agreements. Test-driven development, the coverage floor, the gate commands. |
| `D:\projects\tripplanner\docs\design-brief-15-capture.md` | The capture pull-request plan, PR 1 to PR 10. PR 0 is struck. |
| `D:\projects\tripplanner\docs\design-brief-18-memories.md` | The memories pull-request plan, PR 1 to PR 7, and its DAG. |
| `D:\projects\tripplanner\docs\channel-pr-tracker.md` | One row per channel item. 49 pull requests across briefs 10 to 18. |

---

## 2. State of the tree

**Branch:** `master`.

**Newest commit:** `c032c87`, "Fix four defects the first build pass found."

**Working tree:** clean.

**The last recorded gate runs.** Both lines come from merge commit `1565045`, per section 8 of
`D:\projects\tripplanner\docs\tdd-01-architecture.md`:

```
PASS  migrations 12/12  collections 33/33 ruled  assertions 1101/1101  coverage line 99.49 branch 95.69
PASS  verify-ui  tests 11/11  coverage line 99.07 floor 99
```

Gap C45 is in commit `fee9965`. Its row in section 7 of
`D:\projects\tripplanner\docs\tdd-01-architecture.md` records the server gate at **1103**
assertions. The last recorded gate lines below still come from merge commit `1565045`.

**The branch number moves between runs.** A re-run on the same tree reported `branch 95.72`. Quote
the number your own run printed. Never paste an older line in place of a fresh measurement.

**The two gate commands:**

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1
```

**Which gate gates which phase.**

| Phase or wave | Gate |
|---|---|
| Phase 0, Phase 1, Phase 2, Phase 2b, Phase G | The server gate. |
| Phase 3, Phase 4, design briefs 10 to 18 | The client gate. |
| Phase A | Neither. It exits on the artifacts of section 11 conditions A1 to A5. |
| Phase P | Neither. It exits on the pass lines of `D:\projects\tripplanner\client\tools\build-android.ps1`. Step P.5 keeps the client gate green through the phase. |
| Phase 5 | Both, plus the consuming application's own gate. |

A change that touches both halves runs both gates.

**Read this warning before you trust the server number.** The 99.49 measures a hand-written
include list at `D:\projects\tripplanner\tools\verify.ps1:174`. Twenty-three production files sit
outside it. Section 11 condition 1 gives the measured reality across every production file: **84.34
percent line and 61.34 percent branch**. Phase 0 step 0.9 generates the list from the tree, and the
gate then turns red. That is the intent of the step. Until step 0.11 exits, read the gate as green
over a subset, never as coverage solved.

---

## 3. The PR contract

**One step, one pull request. Never bundle.** A step is a numbered row in a section 8 phase table,
or a numbered pull request in a design brief. Two steps are two pull requests, even when the second
is one line.

**Title form:**

```
<plan unit> <step id> - <one imperative phrase>
```

Three examples: `Phase P step P.0 - add the model assets and name them in CMake`;
`Phase 0 step 0.4 - pass knownKeys to the cash country map`;
`Brief 10 PR 2 - add the day-identity descriptor and DayTripRepository`.

**Every pull request carries this report.** The report is what a review costs, so write all five
parts. A missing part is a rejection under section 6.

1. **What changed, by file.** List every file with an absolute path. Give one sentence per file.
2. **The failing test before the fix, with its actual output.** Paste the runner output verbatim.
   The test must fail before the code lands. `D:\projects\tripplanner\CLAUDE.md` section 1 requires
   it.
3. **The verbatim gate line after.** Paste the whole `PASS` line from your own run. Do not
   paraphrase it and do not round a number.
4. **What the pull request deliberately did NOT touch.** Name the adjacent defect you saw and left,
   and name the step that owns it.
5. **The root cause in one sentence, when the pull request is a fix.** Name the cause, never the
   symptom.

**Documents-only exception.** A pull request that changes only files under
`D:\projects\tripplanner\docs\` has no new production behavior. It has no red test to paste. Part 2
of the report says so. Part 3 still pastes both existing gate `PASS` lines. The implementer runs
both gates on the unchanged halves. The numbers come from that run. Do not write those numbers into
section 2. Section 2 keeps the last recorded lines, which still come from merge `1565045` until a
later run records new ones under the section 10 rule.

---

## 4. Acceptance

A review is a checklist, not a fresh judgment. A pull request passes review when all five hold.

1. **It satisfies its step's stated test.** The step names the test. The test failed first, and it
   passes now.
2. **It breaks no invariant.** The six sit below.
3. **It weakens no assertion.** No test is deleted, skipped, loosened, or moved behind a flag to
   turn a gate green.
4. **It lowers no coverage floor.** The floor lives at
   `D:\projects\tripplanner\tools\verify.ps1:23-24`, at 99 line and 95 branch. Lower it on the
   command line to measure. Never lower the default in the file.
5. **It stays inside its step's scope.** No file outside the step's own file list changes, unless
   the step names the change.

### The six invariants, from section 4 of the TDD

| # | Invariant |
|---|---|
| **I1** | Every scoped row belongs to exactly one scope. No rule template widens past scope membership, and enforcement never depends on the write path. |
| **I2** | The local database on the device is the source of truth. The interface never waits on a network. |
| **I3** | A new subject type, a new media type, a new asset type, or a new collection is a table row plus a rule template. It is never a new class and never a new branch. |
| **I4** | Business rules live in pure functions. I/O lives at the edge. |
| **I5** | Anything that can fail fails loudly. No path fails open. A hook throws, a tool exits nonzero, and a client path shows the traveler a message. |
| **I6** | No derived artifact crosses a scope boundary. Every export, bundle, album, and backup names exactly one scope. An unclassified collection is never exported. |

I1, I5, and I6 are the security invariants. I3 binds the client as well as the server.

### Design principle D11

**Design against accidents, not adversaries.** A control that stops one traveler from seeing
another traveler's private data by mistake earns its place; a control that defends against a person
who already holds a machine Kelby controls does not. D11 removes work aimed at an attacker, and it
removes no work aimed at a mistake, so I1, I5, and I6 stand unweakened.

---

## 5. Stop conditions - when Grok must not decide

Stop, report, and wait. Do not choose and do not proceed.

| Condition | Where it goes |
|---|---|
| A design change. The step's design differs from the brief or the TDD, and you believe the document is wrong. | **Kelby.** |
| A structural change. A new class, a new module, a new channel, or a moved seam that no step names. | **Kelby.** |
| A data-model change. A new collection, a new field, a renamed field, or a new migration number that no step claims. | **Kelby.** |
| Anything that touches `Z:\Dad\Coding\TripPlanner\pb\` or port 8091. | **Kelby.** He is the only person who may touch the production instance. |
| Anything that would weaken a test or lower a coverage floor. | **Kelby.** Report the real number and stop. |
| Two documents disagree on a value, a count, a step, or a pass line. | **The reviewer.** The reviewer adjudicates and records the ruling. |

**Ten owner decision points already exist.** They are K1 to K10, in section 8 of
`D:\projects\tripplanner\docs\tdd-01-architecture.md`, under "Owner decision points". Each one
names the ruling and what waits on it. K1 gates every phase except Phase P. Read the table before
you start a phase; do not meet a decision point at a pass line.

**Port 8090 is the Health Tracker.** It is a separate process with a separate data directory. Do
not touch it, and never stop the host.

---

## 6. What the reviewer rejects outright

These four need no analysis. The reviewer rejects on sight.

1. **A gate line the reviewer cannot see.** No verbatim `PASS` line in the report, or a paraphrase
   in place of one.
   A documents-only report that pastes both gate `PASS` lines satisfies item 1. A documents-only
   report that omits the gate lines is still a reject. The red-test rule in part 2 does not apply
   to a documents-only change.
2. **A test changed in the same pull request as the code it guards.** A test edit and a production
   edit that cover each other prove nothing.
3. **A scope that grew past its step.** Files the step does not name, or a second step folded in.
4. **A claim of a pass with no evidence.** "Fixed", "verified", or "looks correct" with no output
   behind it.

---

## 7. The order of work

**Take the next unblocked step.** Section 8 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`
holds the whole plan, as eleven dependency waves. This document does not restate it, and it never
will. Read section 8.

**The current wave is wave 1.** It runs Phase A at depth 1 beside Phase P.

Phase A depth 1 is Kelby's work, not a pull request. It stops the TripPlanner service, copies
`Z:\Dad\Coding\TripPlanner\pb\pb_data\` to a dated folder, and records the `sha256` of `data.db`.
That is decision point K1.

**Phase P is the front of the queue, and nothing gates it.** It touches no server, no production
data, and no migration. It carries no owner decision. It therefore starts before Kelby rules K1.

**The first pull request:**

```
Phase P step P.0 - add the model assets and name them in CMake
```

- **Test first.** An asset test asserts that `D:\projects\tripplanner\client\assets\models\` holds
  the three models and the one bundled test image, that each `sha256` matches a recorded value, and
  that `D:\projects\tripplanner\client\CMakeLists.txt` names every one of them. The test fails,
  because the directory does not exist.
- **Then.** Create `D:\projects\tripplanner\client\assets\models\`. Add `yunet.onnx` (YuNet,
  OpenCV Zoo model directory, MIT), `sface.onnx` (SFace, OpenCV Zoo model directory, Apache 2.0),
  and `ocec.onnx` (OCEC, MIT). Add the bundled test image. Add the four `LICENSE` files. Name each
  model **and the image** in `D:\projects\tripplanner\client\CMakeLists.txt`. Fetch the
  `onnxruntime-win-x64-1.20.1` release asset once and record its `sha256`. The zip does not enter
  the tree. Pin `TP_ONNXRUNTIME_VERSION` to `1.20.1` in one CMake variable. A later rebuild reads
  `%LOCALAPPDATA%\TripPlanner\ort-cache` keyed by version and `sha256`. `build-android.ps1` later
  reads that variable. Gradle takes the AAR through its own cache and does not carry a second copy
  of the version.
- **Why the CMake edit is part of the step.**
  `D:\projects\tripplanner\client\tools\verify-ui.ps1:225-231` walks
  `D:\projects\tripplanner\client\assets` and fails on any file the CMake file does not name. An
  unnamed model **or an unnamed test image** breaks the client gate rather than the Android build.
  `verify-ui.ps1:226` skips any file whose name holds `LICENSE`, so a licence file needs no row.
- **The runtime archive never enters the repository.** Do not commit it. The CMake file pins the
  version and records the `sha256`, and the build fetches the archive and verifies that hash before
  it uses one byte. **The fetch caches**, so a rebuild needs no network. Android takes the same
  package through gradle by the same pattern: gradle resolves the pinned coordinate, verifies it,
  and caches it. Step P.1 declares that coordinate.
- **A licence travels with the artifact, not with the repository it was found in.** The OpenCV Zoo
  repository is Apache 2.0, and the YuNet model directory inside it carries its own MIT licence
  file. That is why YuNet is MIT here. Read the artifact's own licence file every time, and store
  that text beside the artifact.

Steps P.1 to P.5 follow, one pull request each, in order. Step P.5 lands in the same change as the
step P.4 probe; section 8 states the reason. Wave 2 starts when the stage-1 `PASS` line prints.

---

## 8. Physical prerequisites, which are not decisions

**A physical prerequisite is a hand on a cable, not a ruling.** It carries no judgment, so it is
not an owner decision point. It still stops work when nobody does it. One exists.

| # | Owner | The act | What waits |
|---|---|---|---|
| **PP1** | Kelby | Attach a physical `arm64-v8a` phone on API 33 or later over USB. Give its `adb` serial to `build-android.ps1` as `TP_ANDROID_SERIAL`. | Phase P stage 2 alone, and through it design brief 15 PR 6 in wave 11. **Nothing in waves 1 to 10 waits for it.** |

**PP1 has a long runway on purpose.** It is named in wave 1 and it binds in wave 11. A reader who
meets it at a pass line has met it too late.

Phase P's wave-1 exit is stage 1. Stage 1 opens the package as an archive and needs no device.
Stage 2 installs the package on a phone and runs the face probe.

**The emulator is a fallback, and it never prints `PASS`.** A Windows x86_64 host cannot boot an
`arm64-v8a` system image. The emulator prints `PARTIAL`, prints `abi x86_64`, and exits nonzero. A
`PARTIAL` line is the expected result of this host. Attach a phone; do not debug the build.

---

## 9. What is closed, so nobody reopens it

**The handset tests are closed by research. Nobody takes a photograph.** Kelby ruled it on
2026-08-15. Two items closed together:

- **W2**, the EXIF offset tag on each traveler handset. The research answers the vendor question.
  Three Pixel 10 Pro XL files carry all seven timing tags, with a GPS cross-check agreeing within
  twelve seconds. Sixteen of sixteen Samsung files with an intact SEF trailer carry the tag, across
  eleven models from the S22 to the S25.
- **V4**, the video-timestamp phone test of brief 15 K38 section 9. **V4 scores `low`
  permanently**, because no measurement is coming. A low rung cannot bind a day alone.

Closing a test moved the uncertainty; it did not delete it. Brief 15 K38 section 8 carries the
residual risk as a design guarantee, under "What stays unknown, and why no test is needed". The
three resolution ladders are unchanged.

**Four verification items stay open. All four sit in
`D:\projects\tripplanner\docs\design-brief-15-capture.md`.**

| # | Work | Done when |
|---|---|---|
| **W4** | Determine whether `QueryInterruptTime()` excludes suspend time on Windows. Sample the call, suspend the machine for a measured interval, resume, and sample again. **Rank it first.** | The answer is recorded. Until it passes, rungs R1, R2, and R5 stay disabled on Windows. |
| **W1** | Measure the one-in-three figure, and the two grouping thresholds of K38 section 4. Use the burst photographs Kelby already keeps on OneDrive. **Ask nobody for a new photograph.** | A number replaces the estimate in K38 section 6, and the section reads "measured on N groups" rather than "engineering estimate". |
| **W3** | Confirm `GENERATION_ADDED` behaviour across a Google Photos purge, and whether `MediaStore.getVersion()` changes. | The behaviour is recorded. If a purge changes generations without changing the version, K38 section 2 has a hole and needs a second guard. |
| **W5** | Find the Qt Positioning path to a satellite-derived timestamp on Android. | The path is recorded, or its absence is. Without it, evidence 5b and `trusted_source = gnss` are unavailable and rung A2 stays the only GPS route. |

**The guard is not optional, and it does not wait on W5.** Reject a GNSS reading whose timestamp
equals the wall clock to the millisecond. It ships with brief 15 PR 10.

**These gap rows are closed. Do not reopen them.** C2, C4, C5, C18, C45, and S8 are Resolved in
section 7 of `D:\projects\tripplanner\docs\tdd-01-architecture.md`. C39 is withdrawn. C31 is
Kelby's ruling under D11 and is not a phase step; do not re-raise it without a new argument.
**Brief 15 PR 0 is struck.** Phase P owns the Android package proof, and no pull request reuses the
number 0.

---

## 10. How to keep this document true

**One rule: when the plan changes, this document points at the plan rather than repeating it.**
Most plan changes therefore need no edit here. Section 8 of
`D:\projects\tripplanner\docs\tdd-01-architecture.md` is the plan. A brief's own PR plan is the
authoritative step list for its screens. Read the source; do not read a summary of it.

Five facts on this page do need updating, and no others:

1. The newest commit, in section 2.
2. The working-tree state, in section 2.
3. The two gate lines, in section 2, whenever a run records new ones.
4. The current wave and the first pull request, in section 7.
5. The open verification items, in section 9, whenever one closes.

Update `D:\projects\tripplanner\docs\channel-pr-tracker.md` when a design review closes or a pull
request lands. That file, not this one, tracks pull-request status.

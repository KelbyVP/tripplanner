# Decisions for Kelby — 2026-09-04

Twelve items. Each is blocked on something no agent here can supply: a decision only Kelby takes, a
push or GitHub write, a write to `Z:\Dad\Coding\TripPlanner\pb\` or port **8091**, or hardware
nobody here has. The queue in `docs/HANDOFF.md` (`B-1`…`B-12`) is otherwise empty of buildable work
as of the wave 19 row in `CLAUDE.md`.

Each section states the decision, the options where there are options, and the exact command or PR
step that follows the answer. Nothing below has been done in anticipation.

Order matters in two places only: **K-1 → K-2** (a model must exist before the gate flips), and
**K-3 → K-4** (push before deploying, so the server runs code that is on origin). Everything else
is independent.

---

## K-1 — Choose the on-device screening model (Brief 19 PR 2)

**Decision:** name one model file, and accept its licence.

`docs/design-brief-19-screening.md:75,103,126` sets the criteria and forbids a model entering the
tree without this answer:

- a redistributable licence you accept;
- runs on-device through the pinned ONNX Runtime **1.21.0**;
- small enough to sit beside `yunet`, `sface` and `ocec` under `app/assets/models/`;
- covers at minimum **Nudity**, **IntimateContext**, **Document**, **Medical**.

This is the only thing between the app and a working `Share this day with the trip`.

**What follows the answer**

1. Place the `.onnx` under `app/assets/models/`, as the other three are.
2. Build PR 2: a real `IScreenBackend` behind `TP_HAS_ORT`, with `ready()` true only when the model
   loaded. The seam it plugs into already exists and is gate-green (`client/screening/`, wave 17).
3. `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1`
4. K-2 becomes unblocked.

**If the answer is "no model":** say so, and PR 2 and PR 6 are struck rather than pending. Share
then stays disabled permanently and `client/memories/MemoriesViewModel.cpp:352` becomes the final
state, not a placeholder. That is a product decision, and it is a legitimate answer.

---

## K-2 — Flip the share gate (Brief 19 PR 6)

**Decision:** none of its own. It is blocked on K-1, and the brief orders it **last**
(`docs/design-brief-19-screening.md:107,109`). Listed so it is not started early.

**What follows K-1 landing** — one PR, in this order:

1. `MemoriesViewModel::shareDayEnabled()` (`client/memories/MemoriesViewModel.h:194`, today a hard
   `return false`) reads `ScreeningService::ready()`.
2. Clear `shareDayBlockedLine()` (`client/memories/MemoriesViewModel.cpp:350-352`).
3. Open the gallery from that control instead of `--page screening`
   (`app/qml/AppFrame.qml:25-26`); add Screening as a row in the B-8 destination table.
4. Call `screenDay(dayDate)`, not `screenAll()`.
5. Decide whether a verdict persists to the Brief 15 `index.json` row. It is deliberately unwritten
   today: a cache has no model version to invalidate against until a model exists. With K-1
   answered, the model's identity is the invalidation key.
6. Supply an app-target `IScreenMediaSource` that decodes video, or clips stay held back.
7. Capture the screening look-lock plates:
   `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\capture-look-lock.ps1 -Page screening`

---

## K-3 — Push, and decide PR #67

**Decision:** push this branch, and say what PR #67 becomes.

Push and PR opening or merging wait for Kelby unless he says otherwise for a given piece of work.
Until a push, Brief 19, all of Phase 1, Phase 2b, Phase 3, Phase 5 and Phase G exist only on this
machine.

Measure the gap first — do not read a number out of any document:

```
git rev-list --count origin/brief-14/group-positions..HEAD   # commits origin lacks
git rev-list --count origin/master..HEAD                     # commits master lacks
gh pr view 67
```

**Options**

| Option | What follows |
|---|---|
| Push and let PR #67 grow | `git push origin brief-14/group-positions`. #67 then covers everything, and it is a very large review. |
| Push, close #67, open per-phase PRs | The PR contract in `docs/HANDOFF.md` says one step, one PR. Phase boundaries are the natural cut: Phase 1, Phase 2, Phase 2b, Phase 3, Phase 5, Phase G, Brief 19. |
| Hold | Nothing further is asked. The work stays local and K-4 stays blocked behind it. |

The cross-repository half of B-9 has the same question and the same answer is needed for
`D:\Projects\kvp-shared` and `D:\Projects\Diet`, whose commits are listed in the wave 19 row.

---

## K-4 — Apply migrations `017` through `021` to `:8091`

**Decision:** authorize the deploy, and do the RDP session — or say it waits.

Five migrations are tree-only: `017_face_enrollment.js` (faces), `018` (B-5), `019_quota_target.js`
(B-6), `020_phase1_schema.js` (B-7), `021` (Phase G renames, B-11). `020` and `021` are **one
window** by TDD K6, because `021` renames columns `020` creates.

**Why it cannot be done from here** (`docs/SESSION-HANDOFF-2026-08-31.md` probe table): no `Z:`
drive on this machine, SMB over Tailscale returns system error 67, WinRM unavailable, and HTTP to
`:8091` is the only route that works. `migrate-up.mjs` needs a local `pb_data` path and refuses
while the service holds it. Deliberately **not** done over the superuser HTTP API: that leaves
`_migrations` with no row for the migration and breaks the next legitimate migrate.

**What follows, on SERVER-2019 over RDP** — the order is
`docs/SESSION-HANDOFF-2026-08-25.md` §2, and it is not the 2026-08-24 order:

1. Take a native PocketBase backup as the rollback point, as `pre-012`, `pre-013` and `pre-016`
   were.
2. **Stop** the service. SQLite in WAL mode admits a second writer, so migrating a data dir the
   service still holds applies DDL under a running instance whose collections cache stays stale.
3. Copy `host/pb_migrations/`, `host/pb_hooks/` (including `pipeline/`), and the four ops files
   below.
4. `node migrate-up.mjs --data <pb_data>` — it builds its own libs-only `pb_hooks`, so no `*.pb.js`
   loads and no boot contract runs against a schema that does not exist yet.
5. `register-and-start.ps1 -Restart`.
6. Re-run `host/tools/seed-escape-timeline.mjs`.
7. Re-baseline: a new `docs/phase-a-depth6-*.md` manifest, then
   `host/tools/verify-prod.ps1 -Url http://100.102.12.105:8091 -ManifestPath <new manifest>`.

**Four files must travel together** (B-12): `host/tools/register-and-start.ps1`,
`host/tools/start-pocketbase.ps1`, `host/tools/pb-serve-guard.ps1`, `host/tools/serve-guard.mjs`.
The launcher dot-sources the guard; deployed without it, it writes
`NOT SERVING: missing ...pb-serve-guard.ps1` to `pb-launcher.log` and retries every 30 s.

**Two consequences to expect, both measured, neither a fault**

- `021` renames the `canonicalSnapshot` key `port_name` to `place_name`, which moves every caption
  `facts_hash`. All 17 captions regenerate on the first derivation pass after it lands.
- `021` drops `trips.ship`. See **K-12**, which must be answered before or with this deploy, or the
  journal ship token paints empty.

Applying `020` also unblocks the rest of B-10 (step 3.6, the sync queue), which cannot be finished
against a server that lacks the schema.

---

## K-5 — Populate `walks` on production

**Decision:** authorize a production write.

The collection is live and **empty**. The client already ships nine approved ports in
`client/assets/leaveby/walk_manifest.json`, so the fixture path and the look-lock plates are
unaffected; only the live path has no walk rows.

**What follows**

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node host/tools/walk-request.mjs"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node host/tools/walk-worker.mjs"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node host/tools/walk-review.mjs --list"
```

Review each row before approving; the `basis` sentence states the arithmetic that ran, so it can be
redone from the sentence alone. Then `host/tools/export-walk-bundle.mjs` and re-run the client gate.

`walks` is a **pinned** collection in `host/tools/lib/append-only.mjs`, so populating it changes its
row count and `ids_sha256` and the probe will go red against the depth-5 manifest until it is
re-baselined. Do this in the same session as K-4's re-baseline, or expect one red probe.

---

## K-6 — Close draft GitHub PRs #25–#33

**Decision:** confirm they are abandoned.

Nine drafts on abandoned `execute-plan/*` stacks. `CLAUDE.md` and `docs/HANDOFF.md` both say ignore
them. Closing them is a GitHub write.

**What follows**

```
gh pr list --state open --draft
gh pr close 25 26 27 28 29 30 31 32 33 --comment "Abandoned execute-plan stack; superseded on brief-14/group-positions."
```

Verify the numbers with the list command first — the range is from the documents, not from a live
read.

---

## K-7 — W4: sample both interrupt-time counters on a machine that has slept

**Decision:** none. It needs one reading on hardware.

The documented half is settled and was corrected in `5e5ab76`: `QueryInterruptTime` **includes**
sleep, which is what K39 needs; the brief asked it backwards in three places.

The measured half returned null here. This machine has never slept — 96.25 h uptime, zero
`Kernel-Power` 42/107 events, hibernation disabled, S0 unsupported — so the two counters cannot
disagree on it.

**Until it closes, `clockJumpRungsAvailable()` stays false and rungs R1, R2 and R5 stay disabled on
Windows.** It is ranked first among Brief 15's remaining work
(`docs/design-brief-15-capture.md:1571`).

**What follows:** on any Windows machine that has slept since boot, ideally Modern Standby, sample
`QueryInterruptTime` and `QueryUnbiasedInterruptTime` before and after a sleep and record the
delta. The brief requires the gate removal and the W4 result to land in the **same** change.

---

## K-8 — PP1: attach a physical `arm64-v8a` phone

**Decision:** none. Hardware.

API 33+, USB, serial exported in `TP_ANDROID_SERIAL`. The emulator prints `PARTIAL`, which is not a
toolchain failure. This gates **K-9** and **K-10**.

**What follows**

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$env:TP_ANDROID_SERIAL='<serial>'; & 'D:\projects\tripplanner\app\tools\build-android.ps1'"
```

---

## K-9 — W3: `GENERATION_ADDED` across a Google Photos purge

**Decision, taken 2026-09-06: add the second guard unconditionally. Do not wait for a purge.**
Brief 15 §2 now treats either a `MediaStore.getVersion()` change **or** a non-monotonic
`GENERATION_ADDED` as full-rescan invalidation, whichever fires first.

**Alternatives, and why they lost.** *Wait for a device and a real purge* — the measurement can
return one of two answers, and both end at the same guard: if generations can move under an
unchanged version, §2 has a hole and needs the guard; if they cannot, the guard costs one integer
in `scan_state.json` and one comparison on a path that runs once per pass. The asymmetry decides it
with no device, so a real purge now confirms the guard rather than unblocking it. *Detect the hole
as "a row below the mark the index does not already hold"* — rejected: K38 lets `enumerate()` return
metadata with empty bytes, so on Android there is often no `sha256` to test the index with, and a
declined row or a row outside the trip window sits below the mark and outside the index forever, so
the rule would fire on every open and make the watermark inert. *Detect it as a falling live
maximum* — taken: an insert only raises the maximum, so a fall is exactly the counter reset that
produces the hole.

**Amended 2026-09-06 by adversarial review: a void cursor re-bases `generation_added` to zero.**
The first cut voided only `generation_seen`, so the guard bought exactly one full pass and then
handed the library back to a watermark standing on the counter that had just reset -- and the pass
after the purge offered nothing at all, in silence, which is the failure W3 named. *Re-base to the
live maximum instead* was rejected: that advances the import watermark with no approval behind it
and drops every row the traveler had not answered, which K38 forbids. *Clamp to `min(mark,
liveMax)`* was rejected: it hides precisely the re-inserted rows the guard exists to surface.
Zero is the honest value, because after a counter reset nothing has been approved on the counter
now running. The same review found that a live maximum of zero would be written over
`generation_seen` and disarm guard two permanently; a zero maximum is now read as no measurement,
like an empty `enumerate()`.

`client/capture/LibraryScanner.cpp` (`generationCursorVoid`), `client/capture/ScanState.cpp`
(`generation_seen`), seven tests in `client/tests/tst_library_scan.cpp`.

---

## K-10 — W5: a satellite-derived timestamp on Android

**Decision:** none. Needs the device from K-8. `docs/design-brief-15-capture.md:1572`.

Evidence 5b and `trusted_source = gnss` both need a timestamp from the satellites, not the system
clock. **If Qt Positioning exposes only the system-filled field, rung A2 stays the only GPS route**
— which is a fallback already in the design, not a blocker.

---

## K-11 — Apply the kelby-mode council findings

**Decision:** say the literal sentence **"apply the council findings"**, or abandon them.

Not TripPlanner product. Nine findings against the skills corpus at
`C:\Users\kelby\.agents\skills\`, idle since 2026-08-27. The locked brief is the untracked root
`handoff.md`, which forbids patching any `SKILL.md` until that sentence is said. Seat notes are
`_work/architect/council-round2-{grok,gemini,synthesis}.md`.

The findings, in the order that file gives for applying them: greenfield `{ Agreed }` unreachable
after a Phase C stop; `freezePublic` acting as a second classifier; the apply sentence having no
classify row; Pickup losing to continue-plus-brief; architect Phase B vs council's
"ContestedDesign only"; `ChildReturn` carrying one path while Ownership is uncapped; two different
skip policies for architect and explain; three model tables; and tests that freeze slogans rather
than classification.

**A second, smaller decision inside this item:** whether root `handoff.md` becomes tracked.
`.gitignore:72-78` now ignores it, recording that it was swept into a product commit twice
(`1f49a77`, then `82d6db3`). It stays untracked and ignored until you say otherwise; if you want it
durable, the place is `docs/`, not the repo root.

---

## K-12 — Where the client reads the ship name after `021`

**Decision:** which segment names the journal ship token.

Phase G's `021` drops `trips.ship` and moves the name to `segments.vehicle_name`.
`kit/DayIdentityProject.cpp:156` still reads the dropped column, so **the journal ship token goes
silently empty on the first server that has `021`.** Escape has one segment and is unaffected until
`021` lands, so nothing is broken today.

This is a data-model call, not a rename: a trip with a sailing and a flight has two segments and
`trips.ship` was one field. It was reported rather than invented (B-11 review).

**Options**

| Option | What follows |
|---|---|
| The day's own segment | `DayIdentityProject` reads `segments.vehicle_name` for the segment covering that day. Correct for a multi-modal trip; needs the day-to-segment relation on the wire. |
| The trip's primary segment | One field again, chosen once per trip. Smallest change, and wrong for a trip whose modes differ by day. |
| Drop the token | The journal stops naming the vehicle. Smallest of all, and a visible product change. |

Whichever is chosen, the change is red-first in `kit/tests/` and must land **before or with** the
K-4 deploy of `021`.

---

## Not blocked, and not a decision

Recorded here so they are not mistaken for Kelby's list. All are buildable and are open findings on
already-landed work:

- ~~`contested_fields` is unioned and never cleared, because no conflict-resolution path exists yet
  (B-7 review).~~ **Fixed 2026-09-04 (defect D-3):** a push reports the fields it wrote with
  knowledge as proposals, `sync_lib.decideConflictClose` applies 6.9 pass 1's rule (agreement of
  all participants, or a scope owner's override), the route stamps `conflicts.resolution` and
  subtracts the settled fields, and a delete closes the conflict rows it would otherwise abandon.
  The client half stays open: nothing paints `contested_fields` yet (TDD step 5.3).
- The four sync routes have no live-server test (B-7 review).
- The 200% text-scale matrix case cannot fail, because nothing paints with `Viewport.sp` (B-8
  review).
- The QML colour sweep bans `Qt.rgba`-family calls but not a ternary over raw tokens — nine live
  sites (B-8 review).
- C40's client half remains in `host/ArtworkEnsure.cpp:163` (B-5).
- Pack's write PATCHes `items.state`, which `020` deletes (B-10).
- Server branch coverage varies in the last two digits over identical code, cause unchased
  (`CLAUDE.md`, Current tree).

---

# Decided 2026-09-04

Kelby's standing order for the 2026-09-04 run, verbatim: *"Nothing stops with me. If you have to
make decisions, make decisions. Fix all defects. I want the whole thing as a shippable,
publishable, completed, fully functioning, fully enjoyable, fully reviewed app. Just get it done."*

Every item above is ruled below. Nothing is left pending a further answer. The full rulings, with
the alternatives weighed and the reasoning, are `_work/logs/2026-09-04/decisions.md`.

| # | Ruling | Class |
|---|---|---|
| **K-1** | **Zero-shot CLIP ViT-B/32 image encoder (OpenAI weights, MIT), int8 ONNX, fetched by a pinned-sha256 `app/tools/fetch-models.ps1` and gitignored** — plus a committed `screen_prompts.json` of pre-computed text prototypes, one set per `ScreenCategory`. An unsafe-content classifier was rejected: it answers 2 of K8's 4 minimum categories, and under **K7** that leaves `ready()` false anyway. MobileCLIP-S0 was rejected on licence. Absent the file: `NullScreenBackend`, share disabled, both gates green — today's state. | Buildable |
| **K-2** (BUILT 2026-09-05) | **Build PR 6 now.** The gate flips on `ScreeningService::ready()`, a runtime question, so PR 6 does not depend on the model file being on disk. Verdicts **do** persist, keyed on `model_id` + `model_sha256` + `prompts_version`. App-target `IScreenMediaSource` decodes video via `QVideoSink`. Built as `c4d5419` + `1811210`; the decoder is `client/capture/QtScreenMedia`, filed under capture because `verify-ui.ps1` step 1d allows Qt Multimedia only there. | Buildable |
| **K-3** | **Push; close #67; open per-phase PRs** (Phase 1, 2, 2b, 3, 5, G, Brief 19, record). One PR carrying all of it is unreviewable, which defeats the PR contract. kvp-shared pushes first. | Ship workflow |
| **K-4** | **Deploy `017`–`021` as one window** on SERVER-2019 over RDP: native backup, **stop the service**, copy hooks + migrations + the four ops files, `migrate-up.mjs` with libs-only hooks, `register-and-start.ps1 -Restart`, re-seed, live capture, `docs/phase-a-depth6-2026-09-04.md`, `verify-prod.ps1`. K-12's fix is in the tree. Expect all 17 captions to regenerate. | Ship workflow |
| **K-5** | **Populate `walks` in the same session as K-4, before the depth-6 capture** — `walks` is pinned, so baselining after the write costs one manifest instead of two. | Ship workflow |
| **K-6** | **Close #25–#33**, after verifying the numbers live. | Ship workflow |
| **K-7** | **Make the app collect W4.** A startup/resume probe records both interrupt-time counters and the delta to the device store; `clockJumpRungsAvailable()` reads the recording. Gate removal and W4 result land in one change, as the brief requires; with no recording it still evaluates false. Waiting on a machine that has slept is struck. | Buildable |
| **K-8** | **Struck as a work item.** No phone exists here; the emulator's `PARTIAL` is not a toolchain failure and Phase P's package proof is done. Recorded as a standing hardware note. K-9 and K-10 are ruled without the device. | Struck |
| **K-9** | **Add the second guard unconditionally.** Either a `MediaStore.getVersion()` change **or** a non-monotonic `GENERATION_ADDED` forces a full rescan, **and the void re-bases `generation_added` to zero** so the repair outlives one open. The measurement could only tell us whether we needed it; the guard costs one comparison per scan. Brief 15 §2 gains it, decided rather than measured. | Buildable |
| **K-10** | **Strike the gnss-timestamp rung on Android.** `QGeoPositionInfo::timestamp()` carries the platform `Location` time, which Android fills from the system clock; Qt exposes no raw GNSS clock. Rung A2 stays the only GPS route — a fallback already in the design. A device could not have changed this answer. | Buildable |
| **K-11** | **Out of scope. The skills corpus is not touched.** The standing order is about TripPlanner; the council brief's lock requires a specific literal sentence, which has not been said, and reading a product order as that sentence is the scope creep the lock exists to prevent. **Root `handoff.md` stays untracked and ignored** — everything durable in it already lives in `docs/HANDOFF.md`, and a second home for project state is the defect `state_truth.test.js` exists to catch. | Out of scope |
| **K-12** (BUILT 2026-09-05) | **The day's own segment, resolved by date span.** No new relation and no new migration: `days` has **no** `segment` relation (`002_collections.js:319` puts it on `device_clocks`), and `segments.start`/`end` already answer the question from dates the client holds. `DayIdentitySnapshot.trip.ship` becomes per-day `DayIdentityRow::vehicleName`; the descriptor gains one `segments` request; no covering segment means an **empty** token, never a guess; a tie resolves to the earlier-starting segment. The fixture key `shipShortName` is left alone so the look-lock plates do not have to be re-captured. Lands **before or with** K-4. | Buildable |

Ordering after this ruling: **K-12 → K-3 → K-4 → K-5** (the client must stop reading `trips.ship`
before a server drops it, and the server must run code that is on origin). **K-1 and K-2 are no
longer ordered** — PR 6 flips on a runtime `ready()`, so it lands whether or not the model file is
on this machine.

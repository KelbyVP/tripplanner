# Session handoff 2026-09-06 — product locally closed; smoke the app, then ops

Give the next session this file. Sit with Kelby. Walk the smoke test below, then the remaining list. Do not push. Do not open or merge a PR. Do not write to `:8091` or `Z:\Dad\Coding\TripPlanner\pb\` unless he names that act in this sitting.

This file supersedes `docs/SESSION-HANDOFF-2026-09-03.md` for “where next”. Older dated handoffs stay historical. Product contract, blocked-on-Kelby table, and next-work queue: `docs/HANDOFF.md`. Wave ledger: `CLAUDE.md`. Root `handoff.md` is kelby-mode council, untracked; do not stage it.

---

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`. Working tree was clean at `cae597f` when this file was written.

Measure, do not copy a count out of this file:

```
git rev-parse --short HEAD
git status -sb
git rev-list --count origin/brief-14/group-positions..HEAD
git rev-list --count origin/master..HEAD
gh pr list --state open
```

At write time: tip `cae597f` (`androiddeployqt wrote into a root android-build that never received the .so.`), branch ahead of `origin/brief-14/group-positions` by 120, ahead of `origin/master` by 187. PR **#67** is the branch-into-master PR from 2026-08-31; `gh pr view 67` answers its state. Ignore draft PRs **#25–#33**.

Production `:8091` is still migration **`016`**. Tree migrations **`017`–`021`** are unapplied there (**K-4**).

### Last gates on this tree (this machine, 2026-09-06)

Run them again if you change code. Run them **sequentially**, never together (a concurrent launch once failed cmake configure with no error text).

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Prepend `C:\Program Files (x86)\Microsoft Visual Studio\Installer` to `PATH` on this machine or `VsDevCmd.bat` cannot find `vswhere.exe`.

Quoted from the close-out logs, not from an older session:

```
PASS  migrations 21/21  collections 43/43 ruled  assertions 3286/3286  coverage line 99.55 branch 94.11  clones 0
PASS verify-ui  tests 108/108  coverage line 99.01 floor 99  branch n/a (MSVC reports no branch number)
PASS  stage 1  abi arm64-v8a  package 151341788 bytes  onnxruntime lib present  models 3/3  manifest ok
```

Logs: `_work/logs/2026-09-06/closeout-verify-server.txt`, `closeout-verify-ui.txt`, `closeout-android-3.txt`.

Android unsigned APK (stage 1 only; no device):

`D:\projects\tripplanner\_work\build-android-arm64\app\android-build\build\outputs\apk\release\android-build-release-unsigned.apk`

Desktop exe: `D:\projects\tripplanner\_work\build\TripPlannerApp.exe`. Launch only through `app\tools\launch.ps1`. Do not double-click the exe.

---

## What the previous session finished

Claude’s completion run died on the usage limit mid-sweep 1-2. The Grok session that followed closed the local product path:

- Sweep 1-2 through 1-3, then hunt rounds until **two consecutive rounds found nothing** (sweeps 6 and 7). Write-ups under `_work/logs/2026-09-04/` (`sweep-1-0.md` … `sweep-1-2.md`) and `_work/logs/2026-09-06/` (`sweep-1-3.md`, `sweep-2-*.md`, `sweep-3.md`, `sweep-4.md`, `sweep-5.md`, `sweep-6.md`, `sweep-7.md`, matching `*-fix.md`).
- Screening model (I-3) and share gate (I-4) were already in the tree from the Claude run. Desktop ONNX Runtime is wired; a Windows build with the fetched weights classifies.
- Import review is reachable: Today banner tap and Memories-tab tap with pending both call `openTray()`. Banner lives in `TodayScreen.bannerSlot`, not over `journalLine`. Separate dismiss calls `dismissBanner()`.
- Needs-a-day chips pass ISO into `chooseDay`. Header is not a `chooseDay` caller. `useForNext` stays hidden until `dayDate.length === 10`. Trash list binds `Memories.trashItems` when `trashOpen`.
- Person search opens from Memories enroll. Null `FaceIndex` is empty, not a crash. No people/scope picker.
- Photo mode: tap still, hold video (Brief 15 K18). Video mode: tap starts/stops. Strip is no longer cosmetic.
- Occasion artwork keys coerce JSVM DateTime to `yyyy-MM-dd`, matching the client.
- `build-android.ps1` finds Qt’s deployment JSON under `app/` and deploys into that `android-build`.

Decisions already made, do not re-open unless Kelby says so:

| Decision | Alternative rejected |
|---|---|
| Scope chip stays empty on this one-trip sailing | Fake label without a scope model |
| Empty-state actions stay words-only | Spec §5.5 “[ Build the trip ]” vs briefs that shipped no action |
| `Today.journalLine` and frame `tripLine` both stay | Dropping one string two specs pin |
| Video-mode tap starts/stops; photo-mode keeps tap/hold | Strip as decoration |

---

## Remaining work

Nothing below is “the app does not run on this desktop.” Everything below is ops, hardware, unbuilt modules, or the unwired pull half of sync.

### Kelby must name the act (do not infer)

| Id | Act | Notes |
|---|---|---|
| **K-3** | Push this branch; say what PR #67 becomes | Standing ban: a goal to “finish” does not authorise push. Quote his words in the record if he says push. |
| **K-4** | Apply `017`–`021` to `:8091` | RDP to SERVER-2019. Stop the service, copy migrations+hooks, `node host/tools/migrate-up.mjs` **before** hooked start, then `register-and-start.ps1 -Restart`. Order is `docs/SESSION-HANDOFF-2026-08-25.md` §2. Do not apply over the HTTP API. `020` and `021` are one window. After `021`, 17 captions regenerate (`facts_hash`). |
| **K-5** | Populate `walks` on production | `host/tools/walk-request.mjs` against `:8091`. Client fixture pack already has nine ports. |
| **K-6** | Close draft PRs #25–#33 | GitHub write. Ignore them as current work until then. |
| **K-8** | Physical `arm64-v8a` phone, API 33+, USB, `TP_ANDROID_SERIAL` | Stage 1 APK exists. Emulator is `PARTIAL`. Install and run the unsigned APK (or sign it first). |
| **K-11** | Kelby-mode council findings | Not this product. Root `handoff.md`. Do not patch skills until he says “apply the council findings”. |

Deploy order, rollback zips, and the live `:8091` probe live in `CLAUDE.md` “Production instance (SERVER-2019)”. Port **8090** is Health Tracker. Never touch it.

### Buildable here, not started this sitting

| Item | Why it is still open | Where to start |
|---|---|---|
| Sync **pull** + `POST /api/tp/register` | 3.6 is push-only. Pack writes enqueue; they do not land on `:8091` until **K-4**. Cross-device Pack on **local** PocketBase with `020` does not need a new route. | `_work/logs/2026-09-06/sync-pull-brief.md`. Smallest slice: `host/SyncPullChannel` GET of `packing_plans` under the packing bearer, apply through `ensurePack`. Tests first, listed in that brief. Register is slice 2. |
| Scope chip | `FrameViewModel` leaves `scopeLabel` empty. app-spec §4.3 calls it the most important control. Decision above: empty on this sailing. Revisit only if Kelby wants a scope model. | `client` / `kit` FrameChrome |
| Money / Plan (except Ports) / Prepare (except Pack) / inbox | Catalogue rows exist; no tab for Money; Plan/Prepare have no screens beyond Ports and Pack. No design briefs for those client modules. Do not start in the same pass as a smoke sit. | `docs/app-spec.md` §7–§9 |

Cosmetic, not ship-blocking: `WriteQueue::pending()` one unreadable file used to produce three receipts — **D-11** already closed it to one receipt. Leave it.

---

## Smoke test — walk Kelby through this

Sit at the desk. You drive; he watches. Do not skip a page. If something fails, stop and fix it before the next page. Screenshots are not the test; the taps are.

### 0. Build and launch

```
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S D:\projects\tripplanner -B D:\projects\tripplanner\_work\build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build D:\projects\tripplanner\_work\build --config Release
```

If `_work\build\TripPlannerApp.exe` already exists from the close-out, skip rebuild unless git is dirty.

Screening weights: `app\tools\fetch-models.ps1` must have put `clip_vision_int8.onnx` (or the CLIP image encoder the prompt table names) under `app/assets/models/`, hashed to `screen_prompts.json`’s `model_sha256`. ONNX Runtime for Windows is `%LOCALAPPDATA%\TripPlanner\ort-cache\win-x64-1.21.0\`. A build that cannot run the weights must not embed them. If the gallery paints `No screening model yet` or stderr prints `Screening unavailable`, the runtime or the weights are missing — that is a setup failure, not a product one. Fix setup, then continue.

Launch:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1
```

Window is the phone-shaped 496×939 frame. **Ctrl+T** cycles five skins: Programme, Port, Deck, Night ashore, Plain. Cycle all five once on Today before anything else; every skin must change the ground, not just the chrome.

### 1. Today (default)

Expect: journal head `Escape - day N of 17`, diary rows, ashore sentence on a port day, leave-by cue `leaveByCue` (objectName). Fixture look-lock day is Halifax / day 3 of 17 when launched with no live overlay.

Tap the leave-by cue → Leave-by overlay. Back returns to Today. Diary last rows sit below the fold; flick the page (one Flickable). Critical row (`DON'T MISS THE BOAT`) is taller even on Plain, where colour collapses.

If a review banner is showing (`New photos to review.`): tap it. Tray must open on Memories, not dismiss. Dismiss control on the banner must hide it without opening the tray. Banner must sit **above** the journal line, not over it.

Windows: no capture bar on Today (Brief 15 K17). `--page capture` still reaches the overlay.

### 2. Leave-by (`--page leaveby` or the cue)

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page leaveby
```

Clock line is 12-hour unpadded, no AM/PM, `… ship time` (Brief 13 K16). Walk minutes come from `client/assets/leaveby/walk_manifest.json`. If YOUR GROUP has rows, they paint; heading over blank space is a defect. Back closes the overlay.

### 3. Ports tab

Bottom nav **Ports**. Offline fixture paints **No ports yet** (Brief 16 K8 — `PortsViewModel` must not read `FixtureTrip::days()`). That empty line is success, not a bug. Do not “fix” it by binding the fixture.

### 4. Pack tab

**No plan on the server.** unless a live packing channel is configured (`TP_PACKING_EMAIL` / `TP_PACKING_PASSWORD`). Distinguish from **No items in this plan.** Check-off, why, leave, why-overlay: tap each if a plan is present. Writes go to `packing_plans.item_states` on the local queue; they will not appear on `:8091` until **K-4**.

### 5. Memories tab

List or **Nothing captured.** Enroll control opens PersonSearch (`Memories.searchOpen`). Trash control binds `trashItems`, not the live list; Restore shows on a trash row; hide when `trashCount` is 0.

Share lives on the **review tray**, not as a floating button on the list. Open the tray (banner, or Memories tab while pending). Dated day: Approve and Share. Share enabled only when `ScreeningService::ready()`; otherwise the blocked line **Screening is not ready.** stays painted (do not hide it). Share opens the gallery for **that day** (`screenDay`), not `screenAll`.

Needs-a-day group: header is Choose-a-day, **not** Approve/Share. Tiles show day chips. Tapping a chip stamps an ISO date. **Use for the next 7** is hidden until the tile has a 10-character date. Header tap must not stamp the string `Needs a day` onto an offer.

### 6. Screening (`--page screening`, and from Share)

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page screening
```

Two groups: proposed and held back. The **page** flicks; the lists do not. Override is per id. Back / close leaves the gallery. If the model is loaded, there is no red `No screening model yet` banner.

### 7. Capture (`--page capture`)

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page capture
```

Windows, no camera: kraft, **Back**, **Import**, and **Nothing captured yet.** until there is a take. Import opens the sheet. A take list must paint; an empty overlay after import is a defect.

If a camera exists (phone, **K-8**): Photo/Video strip. Photo + tap = still. Photo + hold = video. Video + tap = start, tap again = stop. Smooth/Standard must reach `setQuality` on video start.

### 8. Skins and look-lock

On Today, Ctrl+T through all five skins. Then, if plates need a refresh:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\capture-look-lock.ps1 -Page today
```

Pages: `today`, `leaveby`, `ports`, `pack`, `memories`, `screening`. `today` and `leaveby` each write `<page>-fixture.json`. Six pages × five skins on disk under `client/docs/look-lock/`. The script asserts navy, not kraft, so Port and Plain cannot be confused.

### 9. What must stay empty or disabled (do not treat as failures)

| What you see | Why |
|---|---|
| Ports **No ports yet** offline | Brief 16 K8 |
| Pack **No plan on the server.** without packing creds | Honest empty |
| No Money tab, Ctrl+4 off | Money screens unbuilt |
| No capture bar on Windows Today | Brief 15 K17 |
| Leave-by times without am/pm | Brief 13 K16 |
| Scope chip absent | No scope model; one-trip decision |
| Share muted + **Screening is not ready.** when weights/runtime missing | Fail-closed; fix setup |
| Artwork `today-hero idle` / `failed` in stderr with no `TP_URL` | Offline channel |

Unknown `--page` (including `screeening`) must **exit 2**, not paint Today.

### 10. After the sit

If Kelby wants the branch on GitHub, that is **K-3** — get the words, then push. If he wants production, that is **K-4** then **K-5**, on SERVER-2019, never from this laptop’s HTTP. If he wants Pack to round-trip on a local server, that is the pull brief, TDD, both gates sequential.

---

## Commands the next session will need

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page leaveby
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page capture
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\launch.ps1 --page screening
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\app\tools\build-android.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\host\tools\verify-prod.ps1 -Url http://100.102.12.105:8091 -ManifestPath docs/phase-a-depth5-2026-08-25.md
```

TDD, 99% line / 94% branch (server, deterministic merge), 99% line (client). `host/tests/docs/state_truth.test.js` fails the server gate if this file or `CLAUDE.md` grows a second wave table, or if commit counts / PR states / assertion counts are written as living facts in the forbidden places. Measure those. Do not paste them into `CLAUDE.md` outside the one fenced block.

---

## Files to read first

| Path | Why |
|---|---|
| this file | Next sitting |
| `docs/HANDOFF.md` | K table, PR contract |
| `CLAUDE.md` | Agreements, gates, wave ledger |
| `_work/logs/2026-09-06/sync-pull-brief.md` | Remaining 3.6 slice |
| `_work/logs/2026-09-06/sweep-7.md` | Last clean hunt |
| `docs/decisions-2026-09-03.md` | Original K options (several now built) |
| `_work/logs/2026-09-04/decisions.md` | Rulings the completion run actually took |

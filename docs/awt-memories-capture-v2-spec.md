<!-- Alias of docs/reviews/wave-awt-memories-capture-v2/05-spec.md (Gaps 1+2 amend). Keep in sync when amending the wave artifact. -->

# AWT Memories Capture v2 — Spec (05 + Gaps 1–2 amend)

This is the cleared AWT Memories capture v2 spec (`05-spec.md`, wave-ready at r3) plus a **2026-09-23 Kelby amend** that adds two product gaps the 0.6.11 wiring contract did not yet name. Nothing is implemented here. No Drive policy is invented. Fail-closed share and the one-`CaptureIndex` law stay.

**Status: 05 + Gaps 1–2 — wave-ready base (r3: Open 2 nits / 0 majors) amended for event/activity browse and resolution/privacy. Spec only. Implement / merge / publish remain blocked until Kelby says so after reading.**

Provenance: r2 fix pass produced §1–§12; adversarial r3 named this file the house artifact Kelby reads. This amend adds **§13 Gap 1** and **§14 Gap 2**, extends §4 / §10 / §11, and does not reopen the 0.6.11 dual-row / no-op contract.

### Applied from review r2 (0 Major / 1 Minor / 0 Nit — the Minor re-measured on disk 2026-09-23)

| # | Finding | Fix in this document |
|---|---|---|
| 7 (Minor) | §1.1's git-state paragraph (and §1.3 row #91's "`app/CMakeLists.txt:314` pins 0.6.6" parenthetical) went stale hours after fix-r1 verified it — the tree moved the same day (skin-category-map wave published, plus a `version bump: 0.6.12` commit), so five of its measured facts no longer held | §1.1 re-measured and re-pinned: tips (`ea360cf4` on both `master` and `tp-2-emergency-sheet`), version lineage (0.6.12 on those two refs, 0.6.6 on the other five branches; last version-bump commit now 0.6.12), working-tree state (17 modified files + untracked emergency/PB work), and the corrected `bb404a47` label — it carries code (`SkinCategoryMap`, `SettingsModel`, `SettingsScreen.qml`, `AppFrame.qml`, tests), it is not docs-only. §1.3 row #91 repointed. The operative conclusion re-measured true and is restated in §1.1: the 0.6.9–0.6.11 GitHub-side Memories UI is absent from every local ref. No contract text moved. |

Count note: the r2 text says `b41449e9` is "seven commits back"; the re-measure for this document counts **six** (`git rev-list --count b41449e9..master` = 6). The count is recorded as measured, not as the r2 text had it.

### Applied from the memories-ux adversarial review (2026-06-27, wave `fix/memories-ux-0627`)

The adversarial review wins over the old plan text wherever the two disagree. Each row
below is a dated amendment that supersedes the earlier sentence; nothing here pretends
the earlier sentence was never written. The conflicting K-rows carry their own short
supersede notes in `docs/design-brief-15-capture.md` **K18** and
`docs/design-brief-18-memories.md` **K17**. Word budget stays at **24**; every new
sentence is a bind on `MemoriesViewModel` and is listed in `client/tools/word_budget_check.py`,
never a QML literal.

| # | Old plan | Amendment (this wave) | Implement step |
|---|---|---|---|
| 1 | §3 non-goal "No photo playback / video player on Memories" and §6.4 "unchanged" | Play video and voice from the tile and the detail. Show the stored voice `transcript`. A play mark sits on a video tile. Real tap targets on the day title and Add photos. No share sentence in the day header. | 1 |
| 2 | §6.1 `Talk` = hold-to-talk (Brief 15 **K18** on the Memories Talk button) | `Talk` becomes **Stop** with a visible timer and stops when the traveler leaves or the app closes. Wrap the three take buttons so Talk stays on screen; each stays at least as tall as now. Park `Nothing captured.` under the buttons. | 2 |
| 3 | Brief 15 **K18** long-press video; always-on Smooth/Standard and Photo/Video strip | **Take photo forces photo. Take video forces video.** A long press does not start video. Recording is visible, including remaining time. Last-shot thumbnail opens that picture. Hide Smooth and Standard, or replace them with words that say what changes, and only while recording video. Shutter group lower left. Flip drawing only. Close is a large target. A refused camera or mic stays on the library. Toasts expire. Do not open a black viewfinder. | 2, 3 |
| 4 | "After the take the traveler returns to the library" | **After a take, land on that picture in the library.** One bind (not a QML literal) says the pictures live only in this app. An empty library gets a real **Add photos** button that opens the system picker. Import sheet stays closed until someone asks. Do not save to the gallery (**Brief 15 K37** kept: app takes stay in private storage). | 4 |
| 5 | (new) | Fold into steps 3 and 5. Not its own implement job. | 3, 5 |
| 6 | Brief 18 MemoryDetail sheet | Open picture is **full screen**. When, where, and the label sit on it. **Catch every tap.** Do not dismiss on a tap. Keep the neighbor on screen through a swipe. Do not preview a video file as a photo. **Next and previous are binds**, not new literals. Where with no place name says the place is unknown, not coordinates. Label field grows, sits above the keyboard, does not rebuild on each letter. **Done** dismisses the keyboard. System back matches **Back**. | 5 |
| 7 | (new) | Poster for a video neighbor. Next and previous are binds. | 5 |
| 8 | Trash-word toggle | **Library uses the can.** While the bin is open that control says **Back** (existing `backLabel`). **Confirm** stays the second step and can be dismissed without deleting. Deletion day uses the **US weekday** form and says the picture is removed that day. | 6 |
| 9 | Distinct take verbs vs filter nouns (keep) | **Name the filter row with `libraryLabel`.** Change the tests that forbid that bind on this screen. Selected filter uses a shape or underline, not only faded ink. Stop overlapping tap areas. Remove the camera's extra Photo and Video words once the take buttons set the mode. | 7 |
| 10 | Closed import sheet (keep) | **Do not open the review tray from Today** until each row is the picture, a weekday, and Back. No `Cannot tell`, no `Use for the next 7 items`, no `Screening is not ready.` Empty **Add photos** opens the system picker. Today may keep a camera button only if it opens the same camera in photo mode. **No second voice gesture.** | 8 |
| 11 | `captionLabel` "Add a label" | Keep `captionLabel` = `Add a label`. Fix the field behavior (grows, sits above the keyboard, does not rebuild on each letter, **Done** dismisses the keyboard). | 5 |
| 12 | coordinates as where | No coordinates. Where with no place name says the place is unknown. | 5 |
| 13 | Second voice gesture (Brief 15 **K18**) | Same as 10. Supersedes **K18**'s second voice gesture. | 8 |
| 14 | (new) | Step 2. | 2 |
| 15 | (new) | Steps 2 and 3. | 2, 3 |
| 16 | Share sentence in day header (older plan) | Play mark and header tap targets are step 1. Share sentence stays out of the header. | 1 |
| 17 | Proposed-share gallery, screening sentence | No implement job. Share stays off the grid until a future gallery shows the pictures. Do not add the screening sentence. | — |
| 18 | Person search on the library | No implement job. Person search stays off the library. | — |
| 19 | Brief 27 voyage-stats card on the library | No implement job. Voyage stats stay off the library. Do not embed the Brief 27 card. | — |
| 20 | Rear / Front wording | Step 3. **Keep the flip drawing. Do not say Rear or Front.** Camera exit stays **Close**. Photo exit stays **Back**. | 3 |

---

## 1. What we already have

Everything below was measured on disk today, not recalled (the review-r1 amendment citations re-measured 2026-09-23; the review-r2 git-state Minor re-measured the same day — §1.1 and §1.3 row #91 below carry the fresh pins). Where a document is silent, this section says silent. Where two documents disagree, both are quoted and the conflict is named; it is settled only where a later dated Kelby ruling settles it.

### 1.1 How this inventory was measured, and what this sandbox cannot measure

- `gh` is not installed in the sandbox that wrote this document, and `git fetch origin` answers `Repository not found` — GitHub is not reachable from here.
- Local refs tip at `master` `ea360cf4` (2026-09-23, "skin category map: publish report") and branch `tp-2-emergency-sheet` at the same tip `ea360cf4`; the r1-era tip `b41449e9` (2026-09-20) is six commits back (`git rev-list --count b41449e9..master` = 6). The tip chain is `ea360cf4` → `9d848b38` → `0e3e76f0` → `bb404a47`, with `c2c51289` below it — the parent relation r1/f1 measured held. **`bb404a47` is not docs-only** — the label r1 (Nit 4) and fix-r1 both repeated, corrected here per r2 Minor 7: it carries `client/SkinCategoryMap.cpp/.h` (+232/+101), `client/SettingsModel.cpp/.h` (+85/+84), `client/qml/SettingsScreen.qml` (+209), `app/qml/AppFrame.qml` (+17), `client/CMakeLists.txt`, `client/tests/tst_skin_category_map.cpp`, and `app/tests/qml/tst_shell.qml`. The three commits above it are the skin-map wave's docs/review/fix reports (`0e3e76f0`), the version bump (`9d848b38`), and the wave's publish report (`ea360cf4`) — none touches capture or Memories.
- Version lineage: `master` and `tp-2-emergency-sheet` pin `QT_ANDROID_VERSION_NAME "0.6.12"` at `app/CMakeLists.txt:314`, from `9d848b38` "version bump: 0.6.12 (versionCode 612)" (2026-09-23 05:43 −0700; 3 insertions across two CMakeLists files — a version string, not code); the other five local branches (`tp-1-viewmodel-phrases`, `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`) still pin **0.6.6**. The last commit worded as a version bump is now **0.6.12**, not 0.6.3.
- The working tree is no longer clean: **17 modified files** plus untracked emergency/PB work — including `docs/access-control-contract.md` and `host/pb_migrations/020_phase1_schema.js` (the access-control cites still resolve at :328/:329/:340/:361–363 in the modified file; the edits add Brief-20/TP-18 rows around them, no citation drift) — and the TP-1…TP-18 review docs under `docs/reviews/`. The working tree's `app/CMakeLists.txt:314` also reads 0.6.12.
- So PRs **#90–#94** and the 0.6.7–0.6.11 build lineage exist only on GitHub and on Kelby's phone — the local 0.6.12 bump is a version string, not one of those builds. Every PR row below says **not measurable here** instead of a guessed state. `HANDOFF.md:13–14` already rules this way: "Do not read a commit count or a PR state out of this file... Measure them." This page obeys; the measurement attempt is the result.
- **The operative conclusion re-measured true after the tree moved** (r2 Minor 7's "why this is not a Major", re-verified for this document): `client/qml/MemoriesScreen.qml` is 153 lines with zero take/filter rows in all seven local refs, and no OAuth / Google Drive / `google_drive` / `PermissionController` code exists under `client/` (re-grepped 2026-09-23). The three new tip commits are skin-map wave docs, a settings control, and a version-string bump — none touches capture or Memories.
- Kelby's phone build 0.6.11 measurement (§2, his words) is the product evidence for this wave. The code sections below name the seams the 0.6.11 build wired to — those seams are in this tree and are cited file:line.

### 1.2 Documents

| Source | What it covers for Memories | Decision / status (quoted or "silent") |
|---|---|---|
| `docs/design-brief-15-capture.md` | The capture host and the disk ledger. Status line: "Locked. **Built, 2026-09-02.**" Seam lock (line 23): "one `CaptureIndex` at `client/capture/CaptureIndex.h`. No second type under `client/memories/`." **K17** `--page capture` is a stack overlay; **K18** two Today controls (hold-to-talk mic; camera viewfinder, tap shutter = photo, hold = video); **K27** Qt Multimedia only under `client/capture/` and `client/qml/capture/`; **K1** "A toast is not a write." | Decided and built. |
| `docs/design-brief-18-memories.md` | Memories tab: list, caption, confirm-trash, review tray, person search. **K10** empty chrome is `"Nothing captured."`; **K14** one `CaptureIndex` consume, no `client/memories/CaptureIndex.h`; **K17** no Qt Multimedia — video paints `poster`, `duration_ms`; **K6/K7** optional `memories` descriptor on the one `AssetChannel`, GET-only; **K20** "Memories does not host capture." | Decided and built ("Built, on origin, 2026-09-02", `c121f4c`). **Conflict with the 0.6.11 ask — quoted and settled in §1.2-bis.** |
| `docs/design-brief-19-screening.md` | Screening owner; share gate. **K3** null backend holds everything back; **K4** `Share this day with the trip` enables only when `IScreenBackend::ready()`; PRs 1–6 built (`c4d5419` the gate). | Decided and built. Share stays fail-closed. |
| `docs/reviews/wave-memories-capture-spec/01-spec.md` | Cleared TP-21 spec (capture/browse/share end to end). Names the six flows and the seams, **but no 0.6.11 device gap** — it predates Kelby's phone measurement and does not mention dual rows, no-op taps, or thumbnails. | Cleared (adversarial Open:0 at r3). Aligned, not rubber-stamped: §2–§11 of this doc rewrite it for the measured gap. |
| Siblings under `docs/reviews/wave-memories-capture-spec/` | On disk: `02-spec-review-r1.md`, `02-spec-review-r2.md`, `02-spec-review-r3.md`, `02-spec-fix-r1.md`, `02-spec-fix-r1-apply.md` — the adversarial rounds that cleared TP-21. | Present. No other `wave-memories*` folder exists on disk; none is invented. |
| `docs/product-spec.md` | §14.6 offsite backup (see §1.4 below); §10.7 "Sensitive media and share consent" — default-deny; line 984: sharing a passported day "may be the highest-value check in the whole feature." | Decided. Share law stands. |
| `docs/app-spec.md` | §3.5 "The backup offer, straight after redemption" (lines 651–698): two controls **Connect Google Drive** / **Not now**; the app "then writes the `backup_targets` row for their home scope"; the space report "is information, not a gate"; and the Drive-backup vs photo-import table (Drive writes out, Photos is read only through the picker). | Decided 2026-08-15. |
| `docs/access-control-contract.md` | `memories` T4 author-only (line 328); `published_media` T1 — "Approval writes the copy here" (line 329); `backup_targets` T3 owner-only, `provider` (`google_drive`), `token_ref` never the token, "A scope with no row is reported as unbacked" (line 340). Migration `020` added `published_media` and `backup_targets` (lines 361–363). | Decided. Schema exists; the Drive exporter is unbuilt. |
| `docs/HANDOFF.md` | Storage separation, quoted in §1.5. Also the method law (lines 13–14, measure PR states) and **K-8** (line 121): the one open hardware item — attach a physical `arm64-v8a` phone — is "a shipping check rather than a design question." | Decided; K-8 open to Kelby. |
| `docs/awt-memories-about-fix.md` | Named by this wave's prompt as a fix note that walked Memories UX. | **Absent on disk.** The tree is silent under this name; nothing is quoted from it, and nothing is invented for it. |
| `docs/SESSION-HANDOFF-*.md` | Eight files exist (2026-08-23, 24, 25, 27, 30, 31, 09-03, 09-06). **08-27** is the Brief 15 PR 1 stamp: `CaptureIndex` + `CaptureClock`, ledger "tmp-then-rename". **08-30** points at 08-27 as that stamp and lists `client/capture/` incl. `QtMediaSource` not on the Client library. **08-31** records Memories at `client/memories/` + `client/qml/MemoriesScreen.qml`, `page: "memories"`. | Present. **None stamps a Memories take row, a filter row, or a 0.6.9+ build** — the 0.6.9–0.6.11 ship notes Kelby's phone shows are not in this tree. |
| `docs/design-brief-27-voyage-stats-memories.md` | Voyage statistics card anchored at the top of the Memories tab. Its overview (line 27) records: "`MemoriesScreen.qml` currently renders only a list of local captures (`MemoryRowView`) and the trash management view." | On disk. Its line 27 corroborates §2.1: the in-tree Memories screen has no capture row at all. |
### 1.2-bis The one conflict found, quoted both ways and settled

Brief 18 non-goals (line 127): "Hosting `CaptureBar` or `CaptureScreen` on the Memories tab." Its **K20** says: "Memories does not host capture, and it does not host the import picker. ... **The import picker lives on the Brief 15 capture overlay (Brief 15 PR 8), not on this tab.** This tab reads imported rows; it never creates one." Rationale (line 154): "One host for every write keeps one write path."

Kelby, 2026-09-23, measured on phone build 0.6.11 (this wave's prompt, his words): "One clear capture entry: take picture / take video / talk → opens Brief 15 Capture."

**Settled by the later dated Kelby statement, and the two documents are compatible once "host" is read precisely.** K20's law is *one write path*: no second capture stack, no capture implementation on the tab. Kelby's ask is an *entry* on Memories that opens the one Brief 15 host. This spec keeps K20's law whole — the host stays `CameraView` / `CaptureScreen` / the `Capture` singleton (Brief 15 **K4/K16/K17**) — and adds the entry that routes to it. The 0.6.9+ build violated neither half of the correct reading and still failed him: it gave him rows to tap and no reachable host. The failure was placement plus wiring, not the one-host law.

### 1.3 PRs #90–#94 — measured attempt, honest result

`gh pr view` cannot run (no `gh` in this sandbox) and `git fetch origin` is refused (`Repository not found`). No local commit mentions any of #90–#94 (`git log --all --grep` and `-S` sweeps return nothing). Per `HANDOFF.md:13–14` these states are **not measurable here**, so each row says so instead of inventing MERGED/DRAFT/CLOSED:

| PR | Title as given by the wave | State measured here |
|---|---|---|
| #90 | TP-21 Capture from Memories / paint stills | **Not measurable in this sandbox.** If merged on GitHub, its code is not in any local ref: `client/qml/MemoriesScreen.qml` in every reachable ref has no take row (§1.4). |
| #91 | Memories take/browse/share + AWT About + 0.6.9 | **Not measurable here.** No local ref carries a 0.6.9–0.6.11 version bump; `app/CMakeLists.txt:314` pins 0.6.12 on `master`/`tp-2-emergency-sheet` and 0.6.6 on the other five branches — the 0.6.9–0.6.11 builds remain GitHub-and-phone only (§1.1). |
| #92 | Memories filters opacity | **Not measurable here.** No filter row exists in any local ref of `MemoriesScreen.qml`. |
| #93 | Wave review-stack / unrelated? | **Not measurable here.** What #93 actually is cannot be measured from this sandbox; this spec does not guess. |
| #94 | AppFrame Memories page comment / CameraView naming | **Not measurable here.** The in-tree `AppFrame.qml` (441 lines) and `client/qml/capture/CameraView.qml` are measured in §4 as they stand. |
| #25–#33 | Early `execute-plan/*` drafts (incl. early CaptureIndex stacks) | **Closed** — `HANDOFF.md:119` (K-6, closed 2026-09-10): "All nine stale draft PRs closed with comments." Historical; absorbed by Briefs 15/18. |

The implement slice that takes this spec must re-measure #90–#94 from a sandbox that reaches GitHub, and must treat the 0.6.11 phone build — not the local tree — as the artifact Kelby judged.

### 1.4 Storage decisions — measured

1. **On-device ledger: one `CaptureIndex`. Confirmed, brief + code.** Brief 15 seam lock (line 23) and **K33** (line 166): one `CaptureIndex` at `client/capture/CaptureIndex.h`, no second type under `client/memories/`. The ledger path and the no-sidecar law are **K3** (line 136: root `QStandardPaths::AppDataLocation + "/captures/"`, atomic write; line 303: "No per-file sidecar. `index.json` is the only ledger (**K3**)"), reinforced by Brief 18 **K14** ("One ledger … No sidecar"), which consumes the index and forbids `client/memories/CaptureIndex.h`. Code: `CaptureController::wireProduction` builds one `FileCaptureIndex` and hands it out (`client/capture/CaptureController.cpp:275–276`); the composition root points Memories at that same instance (`app/SessionAttach.cpp:73–75`: `cap->ensureProduction(); g_memories->setIndex(cap->index())`); the consume ABI is `listVisible` / `listTrash` / `setCaption` / `confirmTrash` / `restore` / `purgeExpired` / `ingestRemote` / `canPromote` (`client/capture/CaptureIndex.h:103–124`).
2. **Host memories list channel: descriptor on the one `AssetChannel`. Confirmed, brief + code.** Brief 18 **K6** (no `MemoriesChannel` class; a descriptor registered in a file under `host/`) and **K7** (GET only; no new verbs). Code: `app/SessionAttach.cpp:78` fetches `session->channel(kMemoriesDescriptor)` and pipes `AssetChannelSignals::changed` into the ViewModel; `tp_forbid_network` guards the core libraries (`kit/CMakeLists.txt:31,40,53,66`).
3. **`backup_targets` / `published_media` — what the schema says they are for.** `backup_targets` is T3, owner-only, one row per scope, provider `google_drive`, `token_ref` never the token, and "A scope with no row is reported as unbacked, never defaulted" (`docs/access-control-contract.md:340`). `published_media` is T1, "the published surface of the media plane"; approval writes the copy there; `memories` stays T4 (line 329). Both landed in migration `020` (lines 361–363; also `docs/design-brief-26-server-prod-readiness.md:68`).
4. **Google Drive — decided, yes; implemented in the client, no; Memories capture does not depend on it.** Product-spec §14.6: "Google Drive is the standard destination (Kelby, 2026-08-15)" (`docs/product-spec.md:1340`), and the Drive/Photos split: "Google Drive and Google Photos are two different products" (`:1345–1350`) — the camera roll is Google **Photos**; the backup destination is Google **Drive**. App-spec §3.5 repeats the decision and names the UI (`docs/app-spec.md:653–659`). Kelby's shortfall ruling stands: "If they don't have room on Google Drive, then they just have to rely on their phone" (`docs/product-spec.md:1452`). **Implemented in the client today: no.** TDD-01's gap register records "The exporter that reads it is unbuilt" (`docs/tdd-01-architecture.md:643` — gap C27, closed half 1.11; Brief 15's rev table carries no such sentence — attribution corrected in this amendment). Confirmed independently: no OAuth / Google Drive / `google_drive` code exists under `client/`. **Memories capture/browse on 0.6.11 does not depend on Drive:** every take is `backup = "local_only"` (Brief 15 **K13**; the schema section: "This brief writes `local_only` only"), the ledger is a local JSON file (Brief 15 **K3**), and radio-off is the happy path (Brief 15 **K2**). `CaptureIndex` never calls PocketBase, and the optional memories list channel is GET-only ingest into existing local rows (Brief 18 **K7**, **K22**).
5. **OneDrive / `E:\OneDrive` — machine inventory, not a product destination. Quoted separation.** `docs/HANDOFF.md:277–278`: "`E:\OneDrive` is machine inventory only; backup destinations are Google Drive (product-spec §14.6)." Product-spec §14.6: "The personal OneDrive at `E:\OneDrive` ... is **superseded on 2026-08-15**" (`docs/product-spec.md:1362–1364`). The only other HANDOFF mention of `E:\OneDrive` is **B-3** (line 140): W1 measured grouping thresholds on 413 photographs "off Kelby's own camera roll" there — a measurement source, not a backup target. **No live doc proposes OneDrive as the product destination.**

### 1.5 Storage spine

One sentence per hop, each with its status: **CaptureIndex (device) → Memories UI** — decided and built (Brief 15 seam lock; Brief 18 **K14**; `app/SessionAttach.cpp:73–75`). **Optional host memories descriptor** — decided, GET-only, present in the tree (`app/SessionAttach.cpp:78`); ingest into existing local rows only (Brief 18 **K22**). **`backup_targets` / Google Drive** — destination decided 2026-08-15 (product-spec §14.6; app-spec §3.5), schema exists (migration `020`), **client implementation not started** (exporter unbuilt, TDD-01 C27), and **out of the 0.6.11 wiring gap** — nothing in that failure touches it. **`published_media` / promotion copy** — decided (T1 copy, access-control-contract §7.4), gated fail-closed on `ScreeningService::ready()`, and a named follow-on (TP-21 spec §9). **Full-resolution on device** — decided (product-spec §10.1: the app keeps its own full-resolution copy; offline + print). **What this spine did not yet pin** (Kelby Gaps 1–2, §13–§14): calendar→day→event→memories browse; default server payload = metadata + thumbs only; scrapbook opt-in for full-res upload.

### 1.6 Already in the tree for Gaps 1–2 (measure, do not invent)

| Fact | Evidence | Status |
|---|---|---|
| Capture rows already carry `dayDate` / `dayId` / **`occasionId`** | `client/capture/CaptureIndex.h` `CaptureRecord` fields | Schema slot exists; browse UI and attach UX not specified until §13 |
| Imported / app takes may join a day and an event by time | product-spec §10.1 item 4: "An approved item joins a trip day. It also joins an event within that day when its time fits one. The app never guesses an event it cannot place." | Product law exists; Memories browse path not built as calendar→day→event |
| Full-res on device for print + offline | product-spec §10.1: "The app keeps its own full-resolution copy of every picked photo" (album DPI + §13.1 offline) | Decided; Gap 2 does not weaken this |
| Phone edit of occasions is out of Brief 11 | Brief 11 K1 read-only channel; K17 "later brief" never numbered; Project store `calendar-add-share.md` | Gap 1 is **browse + attach to existing occasions**, not a new calendar editor |
| Host `memories` / sync shape | T4 author-only; GET-only descriptor; `backup = local_only` on Brief 15 takes | Gap 2 names the default sync payload (meta+thumbs) without inventing a second ledger |

---

## 2. Problem / why now (the 0.6.11 measured gap)

Kelby on phone build 0.6.11, his words:

1. "Two rows that say nearly the same thing: filter chips All / Photo / Video / Voice AND an action row Photo / Video / Voice — confusing duplication."
2. "Tapping any of them does nothing — he cannot take a picture / video / voice from inside the app."
3. Empty state still "Nothing captured." Captures must use the device camera, land in `CaptureIndex`, and show as thumbnails in Memories.

The cleared TP-21 spec contracts the six flows but never names this device gap — it was written before the 0.6.9–0.6.11 builds shipped the Memories surface Kelby is holding. This wave rewrites the contract for that gap so an implement slice can ship without re-deriving. Why now: the sailing is **2026-09-26** (`HANDOFF.md:303`), and "media never captured is gone" (Brief 15 overview) — every session Kelby cannot capture from inside the app is media that does not exist.

### 2.1 Diagnosis — root-cause classes, not patches

The 0.6.11 UI Kelby tapped is not in any ref reachable from this sandbox (§1.1), but every seam it could have wired to is in this tree. Measured:

**UX defect (duplicate labels).** The in-tree screen has neither row — `client/qml/MemoriesScreen.qml` (153 lines) paints only an empty line (`memoriesEmpty`, lines 20–30, bound to `Memories.emptyLine`), an enroll link, a trash label, and a text list with no thumbnails. So the dual rows were added by the 0.6.9+ GitHub work outside this mirror. What is **measured** here: the ViewModel's kind strings are bare words — `MemoriesViewModel::photoLabel()` / `videoLabel()` / `voiceLabel()` return plain `"Photo"` / `"Video"` / `"Voice"` (`client/memories/MemoriesViewModel.cpp:297–310`) — and no filter row or take row exists in any local ref of `MemoriesScreen.qml`. The **working hypothesis** for the duplication Kelby measured is that the 0.6.9+ rows drew their labels from these same strings, so a filter chip and a take action rendered as identical words with nothing but position to tell them apart. Whether the GitHub-side work reused these exact strings is **not measurable from this sandbox** — it is the most plausible mechanism, nothing more, and the §11 re-measure of #90–#94 settles it before implement. The contract below does not depend on which answer is true: §7's hard rule (no label string shared between the two rows, test-enforced) both fixes the reuse case and forbids the divergence case from regressing. A filter answers "what is shown"; a capture verb answers "what to do". Same word, two questions — that is the duplication Kelby measured, and it is why he tapped filters expecting a camera.

**Wiring defect (no camera UI / no index write).** Why a take tap can no-op on device, by seam:

- **The capture overlay is launch-arg-only.** `frame.captureOpen` is bound once, `frame.initialPage === "capture"` (`app/qml/AppFrame.qml:32`), and every other write in the file sets it `false` (lines 50, 65, 130, 284, 314, 372). No in-app path opens `CaptureScreen`. A take tap that routed to the overlay from inside Memories had nothing to route to.
- **The viewfinder hides behind higher overlays.** `CameraView` loads on `active: Capture.cameraOpen` at **z: 2** (`app/qml/AppFrame.qml:156–161`) — above the pages (z 0) but **under** the onboarding overlay (z: 10, lines 163–168) and the update dialog (z: 20, lines 170–175). On a phone mid-onboarding or mid-update, a camera that opened paints behind the cover and reads as "nothing happened".
- **Permission refusal is toast-only.** `CaptureSession::openCamera` refuses while recording/saving, then requires `m_media->permitted(MediaKind::Photo)`; on refusal it sets state `denied` and a toast `"Need the camera"` and never opens (`client/capture/CaptureSession.cpp:588–602`). `QtMediaSource::permitted` returns whether a camera/audio device exists (`client/capture/QtMediaSource.cpp:409–425`) — **no OS permission prompt is ever raised from this path.** The `PermissionController` Brief 15 planned to adopt from the Health Tracker (Brief 15, "What TripPlanner takes from the Health Tracker" table) never landed: no `PermissionController` exists under `client/`. On a device where Android has not yet granted CAMERA/RECORD_AUDIO, the first tap answers with a 1.5-second toast (`features/today/qml/CaptureBar.qml:123–127`) and nothing else — indistinguishable from a dead button.
- **The list does not repaint after a take.** Memories refreshes on tab activation only (`app/qml/AppFrame.qml:219–220`). Closing the camera or the capture overlay runs no `Memories.refresh()`, so a take that did land still does not appear until the traveler leaves the tab and returns.
- **Filters mistaken for capture.** With no take row, the only Photo/Video/Voice tappable things on 0.6.11 were the filter chips; tapping them filtered an empty list, which looks exactly like nothing happening.

Root-cause classes, named: (a) **one-write-path law vs entry placement** — Brief 18 **K20** kept capture off Memories and the tree implemented that literally (no entry at all), while Kelby's ask is an entry that opens the one host; (b) **capability check without consent flow** — `permitted()` probes but never requests; (c) **z-order layering** — the viewfinder can open and still not be visible; (d) **stale list** — refresh is keyed to navigation, not to writes.

---

## 3. Non-goals

- **No second `CaptureIndex`.** One store, Brief 15 seam lock / **K33**, Brief 18 **K14**. No `client/memories/CaptureIndex.h`, no sidecar, no second ledger file.
- **No Network on Client.** No new channel class, no new transport verbs; the memories list stays a descriptor on the one `AssetChannel` (Brief 18 **K6/K7**; `tp_forbid_network`). No Drive/OAuth code anywhere in this gap-fix.
- **No implement in this job.** This document is the contract; §11 is plans only.
- **No albums / print book / share links / retrospective** (product-spec §10.8–§10.10 — Albums; Sharing and output; Resurfacing and retrospective; Brief 18 **K1**).
- **No Drive backup implementation.** The destination was decided 2026-08-15 (product-spec §14.6), the schema exists (`backup_targets`, migration `020`), and the exporter is unbuilt elsewhere (TDD-01 C27, `docs/tdd-01-architecture.md:643`). The 0.6.11 failure is a local-capture failure; §1.4 item 4 shows capture/browse does not depend on Drive. This gap-fix must not re-open storage policy that product-spec already settled.
- **No second capture stack.** The entry lives on Memories; the host stays Brief 15's `CameraView` / `CaptureScreen` and the `Capture` singleton (Brief 15 **K4/K16/K17**, Brief 18 **K20**).
- **No screening change.** Brief 19's gate, verdicts, and gallery are untouched (§8).
- **No photo playback / video player on Memories.** Poster + `duration_ms` remain the paint path (Brief 18 **K17**). ~~Narrowed by the 2026-06-27 memories-ux wave.~~ **2026-06-27 wave amendment:** playback of the selected memory (video plays; voice plays its stored transcript) is now in scope — see the amendment table at the top of this document. No embedded player UI beyond playing the selected memory; poster + `duration_ms` remain the thumbnail paint path (Brief 18 **K17**).
- **No phone calendar editor in this wave.** Gap 1 browses and attaches to **existing** trip occasions / days (Brief 11 K1 stands). Adding/sharing personal calendar events remains the unnamed later brief (`docs` inventory: Project store `calendar-add-share.md`).
- **No silent full-res upload.** Gap 2 forbids defaulting the server (or Drive) to full-resolution binaries; scrapbook / album export is opt-in (§14).

---

## 4. Done-when checklist (testable)

Each item is verifiable from the tree, a test, or a build — not from intent.

- [ ] Memories shows **one** capture entry with three distinct verbs — take picture / take video / talk — visually distinct from the filter chips (no shared label strings between the two rows; the take verbs do not reuse `photoLabel`/`videoLabel`/`voiceLabel`).
- [ ] Tapping take picture opens the **one** Brief 15 camera surface (`Capture.cameraOpen` → the `CameraView` loader, `app/qml/AppFrame.qml:156–161`) over the Memories tab; back returns to Memories.
- [ ] Tapping talk starts the voice take (`Capture.startVoice`, hold-to-talk per Brief 15 **K18**); take video reaches the shutter in video mode (`Capture.mode = "video"` then shutter).
- [ ] On a device where CAMERA / RECORD_AUDIO is not yet granted, the first take tap raises the **OS permission prompt** (not a toast-only refusal); after grant the same tap completes; after a hard refusal the app states the named refusal and the take does not silently vanish.
- [ ] The viewfinder is never obscured: when `Capture.cameraOpen` is true the camera surface sits above page content, onboarding, and the update dialog (z-order measured, `app/qml/AppFrame.qml:156–175`).
- [ ] A completed take lands in the one `CaptureIndex` (existing `FileCaptureIndex` path, `client/capture/CaptureController.cpp:275–276`) with stamp fields per Brief 15 **K7/K8/K22**.
- [ ] After the take closes, Memories shows the take — a **thumbnail** row for photo (and video poster), grouped under its `day_date` — without requiring the traveler to switch tabs (refresh wired to the take-close path, not only to tab activation at `app/qml/AppFrame.qml:219–220`).
- [ ] Tapping a thumbnail opens the existing detail sheet (`MemoryDetail`, `app/qml/AppFrame.qml:349–351`); open/share/caption/trash behavior unchanged from Brief 18.
- [ ] Filters keep working and stay bounded (day headers, kind, person, trash, review state — TP-21 spec §5.5); no source badge/filter (Brief 18 **K28**).
- [ ] Share stays fail-closed: `ScreeningService::ready()` is the only author of `shareDayEnabled`; not-ready still reads `"Screening is not ready."` (Brief 19 **K4**).
- [ ] Word budget holds: `client/tools/word_budget_check.py` passes with the new verbs bound on the ViewModel, not as QML literals (§9).
- [ ] `tst_shell.qml` / `tst_memories_view_model.cpp` / capture tests cover the new entry: entry visibility gating on `Platform.hasCamera` (`client/platform/PlatformCapabilities.h:33`), permission-prompt path, take→thumbnail round trip.
- [ ] **Gap 1:** Traveler can walk **calendar (or trip day list) → day → event/activity → memories for that event**; empty event states are honest (no invented thumbnails).
- [ ] **Gap 1:** A take started from an event context writes `CaptureRecord.occasionId` (and day fields) on the one `CaptureIndex`; Memories filtered to that event shows the take.
- [ ] **Gap 1:** A take with no placeable event stays day-scoped (`occasionId` empty) and waits for explicit attach — never invents an occasion (product-spec §10.1 item 4).
- [ ] **Gap 2:** Device always holds the full-resolution file for app captures and approved imports (product-spec §10.1).
- [ ] **Gap 2:** Default sync / host payload for memories is **metadata + thumbnail (and video poster) only** — not the full binary — unless the traveler opts into scrapbook/full-res upload.
- [ ] **Gap 2:** Scrapbook / album / print path that needs full-res is **opt-in per item or per day**, fail-closed, and never an ambient background upload.
- [ ] **Gap 2:** Privacy: full-res never leaves the device by default; screening labels still never sync (Brief 18 **K5** / Brief 19 **K10**).

---

## 5. Touch points (existing types only)

| Area | Existing type / file (measured) | Role in this gap-fix |
|---|---|---|
| Capture entry | `client/qml/MemoriesScreen.qml` | Gains the one take row (three verbs). No capture logic in QML — taps call the `Capture` singleton only. |
| Labels | `client/memories/MemoriesViewModel.h:105–108` (+ `.cpp` `photoLabel`/`videoLabel`/`voiceLabel`) | Take verbs get their own ViewModel strings; the filter chips keep the existing kind labels. One string, one row — never shared. |
| Camera surface | `client/qml/capture/CameraView.qml` (z: 2 loader, `app/qml/AppFrame.qml:156–161`) | The one viewfinder. Fix = z-order + entry reach, not a new surface. |
| Capture overlay | `client/qml/CaptureScreen.qml` (`app/qml/AppFrame.qml:250–254`, component :369–374) | Reachable in-app after this fix (not launch-arg-only). Still the recent-takes list + Import. |
| Capture singleton | `client/capture/CaptureController.h` (`QML_SINGLETON Capture`, :20–21; `openCamera/closeCamera/takePhoto/startVideo/stopVideo/startVoice/stopVoice/lockVoice` :62–73) | Single write entry (Brief 15 **K16**). |
| Session / permissions | `client/capture/CaptureSession.cpp:588–602` (`openCamera`), `:478–494` (`startVoice`), `client/capture/QtMediaSource.cpp:409–425` (`permitted`) | Gains a request-consent step before the refusal toast; refusal stays a named state (`denied`), never silent. |
| Device capability | `client/platform/PlatformCapabilities.h:33` (`Platform.hasCamera`), used at `features/today/qml/TodayScreen.qml:37` | Gates the take row's camera verbs on Memories, same predicate as Today. |
| Disk ledger | `client/capture/CaptureIndex.h:103–124` (consume ABI) + `FileCaptureIndex` (`CaptureController.cpp:275–276`) | Unchanged. Takes append; Memories reads. |
| Memories consume | `client/memories/MemoriesViewModel.h:151` (`setIndex`), `:212` (`Q_INVOKABLE refresh()`), `client/memories/MemoriesViewModel.cpp:262–265` (`emptyLine` = `"Nothing captured."`) | Unchanged ABI. Refresh gains a take-close trigger; thumbnails come from existing `poster`/`fileUrl` derivation (`posterUrlOf`/`fileUrlOf`, `.h:280–281`). |
| Shell | `app/qml/AppFrame.qml` (memories page :343–360 with `MemoryDetail`/`PersonSearch`/`ReviewTray`; refresh :219–220; share routing :427–432) | Wires take-close → `Memories.refresh()`; camera overlay z-order; capture-open routing for the Memories entry. |
| Screening gate | `client/screening/ScreeningService.h`; `MemoriesViewModel::shareDayEnabled` (`MemoriesViewModel.h:131,200`) | Untouched. `ready()` stays the only author. |
| Word budget | `client/tools/word_budget_check.py` (`CHROME_BUDGET = 24`) | New verbs are binds, not literals; see §9. |
| Today entry (unchanged) | `features/today/qml/CaptureBar.qml:100` (`Capture.openCamera()`), `features/today/qml/TodayScreen.qml:37` (`Loader active: Platform.hasCamera`) | Keeps working as-is; proof the `Capture` wiring works in-tree. |

---

## 6. User flows: take → stamp → list → open → filter → share

Memories reaches **one** Brief 15 host. There is no second capture stack (Brief 18 **K20**, kept; §1.2-bis settles the entry question).

**6.1 Take (from Memories).** Memories shows one capture entry with three verbs: **Take picture**, **Take video**, **Talk**. Take picture → `Capture.openCamera()` — the `CameraView` viewfinder opens over the tab; tap the shutter. Take video → the same viewfinder with `Capture.mode = "video"`; shutter starts/stops the clip (Brief 15 **K5** settings untouched). Talk → `Capture.startVoice()` hold-to-talk, lock-slide keeps the take (Brief 15 **K18/K19**). If CAMERA/RECORD_AUDIO is not granted, the **OS prompt** runs first; a denied grant leaves a stated refusal (state `denied` + the existing wording), never a silent no-op. From Today, `CaptureBar` keeps its existing two-control shape — the Memories entry does not replace it, it is the second way in to the same host.

**2026-06-27 wave amendment to 6.1 (supersedes the hold-to-talk sentence above on the Memories take row).** Take picture **forces** photo. Take video **forces** video; a long press does **not** start video. **Talk** becomes **Stop** with a visible timer and stops when the traveler leaves or the app closes; wrap the three take buttons so Talk stays on screen, each at least as tall as now. Recording is visible, including remaining time. Last-shot thumbnail opens that picture. Flip is drawing only — never Rear / Front. Camera exit stays **Close**, photo exit stays **Back**. A refused camera or mic stays on the library. See the amendment table at the top.

**6.2 Stamp (unchanged contract).** Every write goes through `CaptureSession` → `commitTake` → the one `CaptureIndex`: `ship_at = utc_now + shipOffsetMin` (Brief 15 **K22**), offset read order locked (**K9**), `day_date`/`day_id` from the visible `DayIdentityRow`, one `DeviceClock` observation in `clocks[]` (**K7**), `coords` only when fresh and permitted (**K23**), `scope_kind = "personal"` (**K6**), `backup = "local_only"` (**K13**). This wave changes none of it; it only makes the host reachable from Memories.

**6.3 List (thumbnails).** After the take's overlay closes, the shell triggers `Memories.refresh()` (today that runs only on tab activation, `app/qml/AppFrame.qml:219–220` — the fix keys it to the take-close path too). Rows paint from the existing roles: photo binds its `fileUrl`, video its `posterUrl` (`MemoriesViewModel.h:280–281`), grouped under `day_date` headers, newest first — the existing grouping/sort, now with image cells instead of text-only rows (Brief 18 **K17** paint path; no Qt Multimedia is added). The empty line stays `"Nothing captured."` (`MemoriesViewModel.cpp:24–27,262–265`) and now actually clears after a take.

**6.4 Open.** Tap a thumbnail → `MemoryDetail` (already mounted on the memories page, `app/qml/AppFrame.qml:349–351`), unchanged: caption via `setSelectedCaption` → `setCaption` (max 500), confirm-trash/restore, poster + `durationLine` for video/voice, `file://` sources only (Brief 18 **K24**). **2026-06-27 wave amendment to 6.4:** the open picture is **full screen**, with when, where, and the label sitting on it; catch every tap and do not dismiss on a tap; keep the neighbor on screen through a swipe; play the selected video and the selected voice's stored transcript from the detail; **next and previous are binds**, not new literals; Where with no place name says the place is unknown, not coordinates. See the amendment table at the top.

**6.5 Filter.** The filter chips stay: All / Photo / Video / Voice (plus the day headers, person search, trash — TP-21 spec §5.5). They filter the list; they never take. Visually distinct from the take row (§7). No source filter, no badge (Brief 18 **K28**).

**6.6 Share.** Unchanged and fail-closed: `Share this day with the trip` on a day header → `shareDay(dayDate)` (`MemoriesViewModel.h:241`) refuses unless `ScreeningService::ready()`; the shell opens the gallery (`onShareDayRequested` → `openScreening`, `app/qml/AppFrame.qml:427–432` → :61–67); Proposed / Held back; default-deny; promotion copy is the named follow-on (TP-21 spec §9).

---

## 7. Explicit UX — one capture entry, distinct verbs, distinct filters

- **One entry, one row, three verbs.** `Take picture` / `Take video` / `Talk` — three words, each an action, each ≤ 2 words, each bound from `MemoriesViewModel` (new strings; not the kind labels). The row sits with the list, before it, and is the only place on the tab that starts a capture.
- **Filters remain a separate row with visibly different shape.** Filter chips are selection state (All / Photo / Video / Voice); take verbs are actions. Different affordance (chips vs buttons), different position, and — the hard rule — **no label string shared between the two rows.** If a chip and a verb must ever look similar, that is a defect this checklist's first item fails.
- **Entry visibility.** Camera/video verbs gate on `Platform.hasCamera` (`client/platform/PlatformCapabilities.h:33`) exactly as Today's capture bar does (`features/today/qml/TodayScreen.qml:37`). Talk stays available (mic differs from camera; the permission flow in §6.1 covers refusal). Windows shows the same list; takes arrive there via Today/capture overlay and import, per Brief 18 **K20**'s Windows note.
- **The verb's promise is kept.** A tap that promises a camera must show a camera or say plainly why not (permission prompt → refusal sentence). A toast-only 1.5 s flash with no visible change is the 0.6.11 failure and is rejected here.
- **Empty state stays honest.** "Nothing captured." remains the zero-rows sentence (Brief 18 **K10**); it clears the moment a take lands and repaints without a tab switch.

---

## 8. Access / screening fail-closed (unchanged law)

1. **`ScreeningService::ready()` is the only author of `shareDayEnabled`.** The composition-root installer (`setProductionScreening`, `MemoriesViewModel.h:256`, wired in `app/main.cpp:216`) is not a second opinion (Brief 19 **K4**; TP-21 spec §6 rule 2). The 0.6.11 gap-fix touches none of this.
2. **Default-deny everywhere.** Takes stay `scope_kind = "personal"` (Brief 15 **K6**); Memories never writes trip/couple scope and never POST-creates (Brief 18 **K3**); promotion remains a gated copy into `published_media` (T1) — the follow-on, not this wave.
3. **Screening never runs on the capture path** (Brief 19 **K11**). The new entry adds zero classifier calls; `unscreened` never means clean (Brief 15 **K10**).
4. **No new network surface.** The memories list channel stays GET-only ingest (`app/SessionAttach.cpp:78`; Brief 18 **K6/K7/K22**); `tp_forbid_network` keeps holding (`kit/CMakeLists.txt:31,40,53,66`).
5. **Labels never sync.** Screening verdicts and `screened`/`screen_state` drop on ingest (Brief 18 **K5**; Brief 19 **K10**).
6. **One store, one id.** One `CaptureIndex` (§1.4 item 1); one `device_local_id` from `IPlatformServices` (Brief 15 **K21**).

---

## 9. Word-budget / chrome notes

- `CHROME_BUDGET = 24` in `client/tools/word_budget_check.py` (line 25, measured); the script counts QML literals + nav + `stubLine`, and `BIND_RE` is `Today|LeaveBy|Ports|Pack|Memories|Screening|Chrome` (line 13). Every new word is a **bind** on `MemoriesViewModel`, never a QML literal.
- New chrome: three take verbs, e.g. `Take picture` (2), `Take video` (2), `Talk` (1) — 5 words. Titles ≤ 3, buttons ≤ 2 holds. The existing budget already carries `Nothing captured.` (2), `Trash`, `Keep`, `Confirm`, `Restore`, `Note`, `Photo`/`Video`/`Voice`/`Note`, `Screening is not ready.` (4), and the tray strings (Brief 18 **K10**; TP-21 spec §7).
- The filter chips keep the existing kind-label binds; the take verbs get new strings so the two rows cannot render identical words (§7).
- Thumbnails, badges, and `+N` chips are CONTENT, not chrome (Brief 18 **K29**). No percentage ever reaches the screen.
- Do not raise `CHROME_BUDGET` unless a literal is unavoidable; if one is, the PR that adds it says why in its report.

---

## 10. Risks and open Kelby decisions

| Risk | Severity | Control | Open to Kelby? |
|---|---|---|---|
| The implement slice re-measures PRs #90–#94 and finds the 0.6.9+ take row already half-built elsewhere | Medium | §1.1/§1.3 record what is measurable here; the slice reconciles against GitHub before writing code and absorbs, not forks. The §2.1 shared-string mechanism is the working hypothesis this re-measure confirms or replaces | No — measure first |
| Permission prompt refactor touches capture timing | High | Only adds a consent step before the existing refusal; refusal state and wording unchanged; tests pin `denied` path | No |
| Camera overlay z-order change regresses onboarding/update covers | Medium | Order is explicit in the checklist (§4 item 5); `app/tests/qml/tst_shell.qml` already drives overlay states | No |
| Thumbnail cells break the word budget or the list perf | Low | Binds not literals (§9); `Image` on `file://` only (Brief 18 **K24**); no decode work — posters already exist (Brief 15 **K8**) | No |
| Share gate accidentally loosened while touching Memories | High | §8 law; `ready()` single-author test untouched | No — locked |
| Duplicate labels reintroduced by a later skin/plate pass | Medium | §4 item 1 checklist + a test asserting take-verb strings ≠ filter strings | No |
| Storage policy re-opened by implementers "fixing" backup | Medium | §3 non-goal; product-spec §14.6 stands; exporter is separate unbuilt work (TDD-01 C27) | No — settled 2026-08-15 |
| Gap 1 invents a phone calendar editor | High | §3 / §13 non-goal; Brief 11 K1; attach only to existing occasions | No — locked |
| Gap 2 silently uploads full-res to server/Drive | Highest | §14 default = meta+thumbs; scrapbook opt-in; product-spec §10.7 permanence | No — locked by this amend |
| Event attach guesses wrong occasion | High | product-spec §10.1: never guess; empty `occasionId` + traveler choose | No — locked |

**Open Kelby decisions — only where policy is truly open:**

1. **Verb naming.** `Take picture` / `Take video` / `Talk` is this spec's proposal; the words are chrome and his to rename. The contract is three distinct verbs that are not the filter labels — the strings themselves are open.
2. **Entry shape on Windows.** This spec routes Windows Memories through the same entry, which per Brief 18 **K20** lists without hosting capture. If Kelby wants the take row phone-only (`Theme.phoneChrome`), that is one line either way — his call, not a derivation.
3. **Gap 1 navigation chrome.** Whether the path starts from a calendar surface, Today diary headers, or Memories day headers is a shell placement call — the contract is the **day → event → memories** drill and the `occasionId` attach, not which tab owns the calendar chrome.
4. **Gap 2 scrapbook grain.** Opt-in per item vs per day vs per share audience — product-spec §10.7 already says approval is per item per audience; scrapbook full-res should follow that grain unless Kelby picks coarser.

Everything storage-destination-related is **not** open: Drive destination (2026-08-15), OneDrive demotion (2026-08-15), local-only default takes, one index, GET-only channel, **full-res stays on device by default** (§14) — all decided with citations.

---

## 11. Suggested later PR breakdown (plans only — closes the 0.6.11 gap first)

Ordered so the device gap closes before anything decorative. Each row is plans only; no code in this job. Re-measure PRs #90–#94 from a GitHub-reachable sandbox before PR 1, and absorb what already landed rather than forking it; that re-measure also settles §2.1's shared-label hypothesis.

| PR | Focus | Closes |
|---|---|---|
| 1 | **Permission consent on the capture path.** Before `CaptureSession::openCamera`/`startVoice` answer `permitted() == false` with the refusal toast, raise the OS permission request (the Brief 15 `PermissionController` plan item, never landed). `denied` state and wording stay; tests pin prompt-then-grant and prompt-then-refuse. | Failure 2's deepest half — taps stop being toast-only. |
| 2 | **Camera visibility.** Re-order the `CameraView` loader against onboarding/update (`app/qml/AppFrame.qml:156–175`) and give `CaptureScreen` an in-app open path so the overlay is no longer launch-arg-only. `tst_shell.qml` cases for each overlay stack. | The "camera opened but nothing showed" class. |
| 3 | **One take row on Memories.** Three distinct verbs bound on `MemoriesViewModel` (§7), gated on `Platform.hasCamera`, calling the `Capture` singleton only; filter chips untouched and label-sharing forbidden by test. | Failure 1 (dual rows) and the Memories-side half of failure 2. |
| 4 | **Take → thumbnail round trip.** Take-close triggers `Memories.refresh()`; photo/poster cells in the list from existing `fileUrl`/`posterUrl` derivation; empty line clears on first take. ViewModel/QML tests pin refresh-after-take and thumbnail roles. | Failure 3 (empty state stuck) and the index-write half of failure 2. |
| 5 | **Detail + filter polish on the new cells.** Thumbnail → `MemoryDetail` open, kind filters over image rows, trash/restores visually consistent; share gate untouched and re-pinned. | The browse half of Kelby's ask, Brief 18 flows intact. |
| 6 | **Device pass (K-8 hardware).** On the physical `arm64-v8a` phone: grant/deny flows, z-order over onboarding + update dialog, take→thumbnail without tab switch, word-budget gate. This is the proof Kelby's 0.6.11 repro is closed — the same build path he measured. | The measured gap, verified on the device it was measured on. |
| 7 | **Gap 1 — event browse + attach.** Day → event → memories list filtered by `occasionId`; take-from-event stamps `occasionId`; unplaceable takes stay day-only; honest empties. Plans only until Kelby greenlights implement. | Calendar/activity browse contract (§13). |
| 8 | **Gap 2 — meta+thumbs sync + scrapbook opt-in.** Device full-res unchanged; default host/sync payload metadata + thumbnail/poster; scrapbook/full-res upload opt-in and fail-closed; privacy assertions in tests. | Resolution/privacy contract (§14). |

PRs 1–2 are the wiring defects; PR 3 is the UX defect; PR 4 makes the promise visible. Share work stays behind the Brief 19 gate throughout; the promotion copy remains the TP-21 §9 follow-on. **PRs 7–8 do not start until 1–6 close the device gap Kelby measured on 0.6.11**, unless he reorders.

---

## 12. Coverage of the wave's must-cover items

1. **Inventory + storage spine with citations; evidence-based Drive/backup claim** — §1 (§1.4 item 4 for Drive, exporter quote now cited to TDD-01 `:643`, gap C27); Gaps 1–2 inventory stubs in §1.6.
2. **0.6.11 dual-row + no-op + empty-state failures named as the problem** — §2, his words, with root-cause classes §2.1 (shared-label mechanism held as working hypothesis pending the §11 re-measure).
3. **One capture entry pinned into Brief 15 Capture; filters not mistaken for capture** — §6.1, §7; the conflict with Brief 18 **K20** quoted and settled in §1.2-bis (Kelby's later dated ask routes to the one host; no second stack).
4. **CaptureIndex → Memories thumbnails after take** — §6.3; checklist §4 item 7.
5. **No implement in this job** — §3; §11 is plans only.
6. **Review r1 amendments applied, all re-measured** — exporter citation (`docs/tdd-01-architecture.md:643`); §2.1 inference labeled; §1.1 version-lineage reword (no local ref ≥ 0.6.7; 0.6.6 the last string) + branch tip `bb404a47`; §3 repointed to product-spec §10.8–§10.10; §1.4 item 1 attribution split (K33 one-index lock vs K3 ledger path/no-sidecar + Brief 18 K14).
7. **Review r2 amendment applied, re-measured 2026-09-23** — zero Majors in r2; the single open Minor fixed: §1.1 git-state block re-pinned (tips `ea360cf4` on both `master` and `tp-2-emergency-sheet`, 0.6.12 lineage with 0.6.6 on the five other branches, 17-file dirty tree), the `bb404a47` "docs-only" label corrected to code-carrying, §1.3 row #91 repointed. The operative conclusion re-verified: no take/filter rows in `MemoriesScreen.qml` in any local ref; no OAuth/`google_drive`/`PermissionController` under `client/`. The amendment moves no contract text.
8. **Gaps 1–2 (Kelby 2026-09-23)** — §13 event/activity browse + attach; §14 full-res on device / meta+thumbs server default / scrapbook opt-in / privacy.

---

## 13. Gap 1 — Event / activity browse (calendar → day → event → memories)

### 13.1 Problem

Memories today (and the 0.6.11 gap-fix above) is a **flat day-grouped list** of personal captures. Kelby's product ask is a drill: **see the trip calendar / days → open a day → open an event or activity → see the memories for that event** — and capture **into** that event when taking from that context. Without this, takes land on a day but the diary and Memories stay disconnected.

### 13.2 What is already decided (do not re-derive)

- product-spec §10.1: approved items join a **day**; they join an **event within that day when time fits**; the app **never guesses** an event it cannot place; unplaced items wait for the traveler to choose.
- `CaptureRecord` already has `dayDate`, `dayId`, and **`occasionId`** (`client/capture/CaptureIndex.h`) — the attach field exists on the ledger.
- Brief 11: occasions channel is **read-only** on the phone (K1); phone edit is a later unnamed brief (K17). Gap 1 does **not** ship a calendar editor (see Project store `calendar-add-share.md`).

### 13.3 Contract

1. **Browse path.** A traveler reaches memories for one activity by: trip day list or calendar chrome → **day** → **event/activity row** (existing occasion list for that day) → **memories set** filtered to rows whose `occasionId` matches (plus an explicit "this day, unassigned" bucket for empty `occasionId`).
2. **Data model.** One ledger (`CaptureIndex`). No second index. Attach = write / clear `occasionId` (and keep `dayDate`/`dayId` coherent with the occasion's day). Host `occasions` rows stay T1 trip data; personal media stays T4 / personal scope (Brief 15 **K6**).
3. **Capture attach.** Take picture / video / talk started **from an event context** stamps that `occasionId` at commit (same Brief 15 stamp path otherwise). Take from the flat Memories entry or Today without an event context leaves `occasionId` empty and day-stamps as today.
4. **Explicit attach / move.** Traveler can assign or reassign an existing take to an occasion on that day (or clear it). Never invent an occasion id.
5. **Empties (honest).** Day with no events: say so. Event with no memories: one empty line (same honesty as Brief 18 **K10** / `"Nothing captured."` grain — no invented thumbnails). Unassigned bucket empty: quiet, not a fake event.
6. **Filters.** Kind / person / trash filters still apply **inside** the event (or day) scope; they do not replace the drill.

### 13.4 Non-goals for Gap 1

- Creating, editing, or sharing calendar events from the phone (unnamed later brief).
- Merging personal calendars across travelers.
- A second Memories store keyed by occasion.

### 13.5 Done-when (Gap 1)

Listed in §4. Implement is a later PR (§11 row 7), after the 0.6.11 wiring PRs unless Kelby reorders.

---

## 14. Gap 2 — Full-res on device; server meta+thumbs by default; scrapbook opt-in; privacy

### 14.1 Problem

Full-resolution files are required on device (print + offline — product-spec §10.1). If the default sync path also ships full binaries to the house server (or Drive), the traveler loses control of where originals live, burns quota, and raises the cost of every "permanent if shared" mistake (product-spec §10.7). Kelby's ask: **device holds full-res; server holds metadata and thumbnails by default; uploading full-res for scrapbook/album is opt-in.**

### 14.2 What is already decided (do not weaken)

- **Full-res on device** for app shots and approved imports (product-spec §10.1 — album DPI + offline journal). Gap 2 does not replace local files with remote URLs.
- **Drive is the offsite backup destination** when connected (product-spec §14.6); exporter still unbuilt (TDD-01 C27). Gap 2 is about the **default memories/sync payload shape**, not reopening Drive vs Photos.
- Brief 15 takes write `backup = "local_only"` today (**K13**). Gap 2 must not silently flip that to full-res cloud without opt-in.
- Screening labels never sync (Brief 18 **K5**, Brief 19 **K10**).

### 14.3 Contract

1. **Device.** Every kept take/import keeps its full-resolution bytes on the device ledger path (Brief 15 **K3** root). Detail / scrapbook / print read local full-res when present.
2. **Default server / sync payload.** When memories rows leave the device (GET twin ingest the other way, future push, or house index), the default published representation is:
   - identity + stamp fields (id, kind, day, occasion, ship/wall times, caption, durations, hashes as needed for dedupe);
   - a **thumbnail** (photo) or **poster** (video) suitable for list/gallery paint;
   - **not** the full-resolution binary.
3. **Scrapbook / album / print opt-in.** Uploading or exporting full-res is a deliberate traveler action (per item or per day — §10 open decision 4). Empty default = no full-res off device. Opt-in can feed `published_media` / album build / Drive backup **after** share screening where share applies (Brief 19 gate unchanged).
4. **Privacy.**
   - Full-res does not leave the device unless opted in.
   - Share into a trip scope still fails closed on `ScreeningService::ready()` and per-item approval (product-spec §10.7; Brief 19 **K4**).
   - Meta+thumbs on the server are still personal-scope data under access-control rules — thumbs are not a license to widen audience.
   - No ambient library upload; no Google Photos mirror as backup (product-spec Drive ≠ Photos).
5. **Windows / multi-device.** A second device may receive meta+thumbs via the memories descriptor; full-res follows scrapbook/backup opt-in or local recapture/import — never "the phone had it so the PC silently got the original."

### 14.4 Non-goals for Gap 2

- Building the Drive exporter (still TDD-01 C27 / separate ops).
- Changing Brief 19 screening categories or bulk override (locked).
- Replacing CaptureIndex with a server-authoritative media store.

### 14.5 Done-when (Gap 2)

Listed in §4. Implement is a later PR (§11 row 8), after the device gap unless Kelby reorders.

---

## 15. Amendment record — Gaps 1–2 (2026-09-23)

| Gap | Added | Cites |
|---|---|---|
| 1 Event/activity browse | §1.6, §13, §4 checklist, §10 risks, §11 PR 7 | product-spec §10.1; `CaptureIndex.h` `occasionId`; Brief 11 K1/K17; `calendar-add-share.md` |
| 2 Full-res / meta+thumbs / scrapbook / privacy | §1.5–§1.6, §14, §4 checklist, §10 risks, §11 PR 8 | product-spec §10.1, §10.7, §14.6; Brief 15 K3/K13; Brief 18 K5; Brief 19 K10; TDD-01 C27 |

Spec only. No implement on this amend.
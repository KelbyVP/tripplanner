# TripPlanner — Handoff

**For:** the next assistant taking over this project
**From:** Grok session of 2026-08-12
**Status:** Briefs **01–05 shipped in code and on production `:8091`**. **Brief 07 packing is in-tree** (migration 009, `packing_lib.js`, climate twin, Escape fixture plans). Ops deploy of 009 + packing seed to `:8091` is deferred. **Brief 08 artwork is in-tree** (migration 010, prompt lib, style pack, client `heroSource` + Halifax stand-in). ComfyUI live render is deferred; Halifax is a stand-in, not a live render. **Brief 06** visual core is dirty in this workspace. Next remaining: **Brief 06b** sync, production packing seed, live ComfyUI.
**Owner:** Kelby (`kelbyvp@gmail.com`)

This document is self-contained. You do not need the previous conversation.

---

## 1. What this is

A Windows and Android app for planning, living, and remembering a trip. Cruises first, on a
data model that extends to road trips.

It is a personal project for Kelby, his wife Jill, and two friends they sail with (Clint and
Dawnell). It may be shared with other friends later.

**Read the full specification first:** `D:\projects\tripplanner\docs\product-spec.md`.
That is the master and it is authoritative. A shareable copy with the private module
removed sits at `docs\product-spec-shared.html`.

---

## 2. The deadline drives everything

**Norwegian Escape, 2026-09-26 to 2026-10-12. Reservation 65851725.**
16 nights, one way, **New York → Barcelona**. Kelby and Jill sail it.

Ports: New York → Halifax → Sydney NS → *Atlantic crossing* → Ponta Delgada (Azores) →
Madeira → Gibraltar → Motril → Melilla → Ibiza → Palma de Mallorca → Barcelona.

**Features earn their place by whether they help on this sailing.** The ship does not move
for a slipped build.

This trip is also the fixture set, because it stresses nearly everything at once:

- Four currencies: USD, CAD, EUR, GBP.
- About six hours of eastbound clock advance, occurring mostly at sea with no cell service.
- Consecutive mid-Atlantic sea days with no connectivity.
- Three entry regimes: Canada, Schengen, Gibraltar.
- Roughly 10 °C to 27 °C across one suitcase.
- One way, so the flight home leaves from a different country than embarkation.

**Build order before departure:** entry and document prompts → cash planner → trip/day/
occasion model → packing recommender → offline pre-download → port plans.

**Must work at sea:** voice journal capture, photo capture with device-clock records,
return-to-ship alerts.

**Capture beats polish.** Ship rough capture before departure. Raw data with correct
timestamps can be processed later; data never captured is gone.

---

## 3. Infrastructure (verified, not assumed)

| Host | Role | Specification |
|---|---|---|
| **SERVER-2019** | Backend, media, sync, enrichment | Windows 11 Pro, i7-8700K, 16 GB RAM, Quadro P2000 5 GB, 78 TB pool, ~25 TB free |
| **dad2023** | Kelby's workstation, GPU worker | RTX 4070 12 GB, 128 GB RAM |

- Both on one Tailscale tailnet. SERVER-2019 is at `server-2019.tail5a971b.ts.net`.
- SERVER-2019 already runs PocketBase for Kelby's other app (KVP Health Tracker) and
  already publishes to the internet over HTTPS. Reuse that pattern.
- SSH access to SERVER-2019 is configured from dad2023 as alias `server2019`.
- **The P2000 cannot run image generation.** Pascal, 5 GB, no tensor cores. Verified
  2026-08-11. All generative work goes to dad2023's RTX 4070 as a queued batch job.
- Kelby's **personal** OneDrive is `E:\OneDrive` (`kelbyvp@outlook.com`), ~1.3 TB free.
  Not his work OneDrive. **It is no longer a backup destination.** Kelby superseded it on
  2026-08-15: every scope backs up to a Google Drive account, Kelby's own included. See
  `docs/product-spec.md` §14.6. The path is recorded here as machine inventory only.

**Stack decision:** Qt / QML / C++ to Windows and Android, PocketBase backend, SQLite on device.
This mirrors the KVP Health Tracker already running on the same server, so the toolchain is
installed and proven. **Windows and Android, from one codebase. No iOS.**

---

## 4. Settled decisions — do not relitigate

These were each decided deliberately. Reopen one only with a new argument.

| Decision | Rationale |
|---|---|
| Windows and Android from one codebase. No iOS. | Kelby's call. He decided Android only at the start, reversed it on 2026-08-12, and confirmed the reversal on 2026-08-15. Section 10's Windows installer follows from this. `docs/app-spec.md:25-30` carries the reversal. |
| Qt/QML/C++ with PocketBase | Reuses a working toolchain |
| Generation on dad2023, not the server | The server's GPU cannot do it |
| Text-only API key for fallback; **no image API** | Images are cheap but pointless — try-on finishes at home on the 4070 |
| Offline-first as architecture, not a feature | Cannot be retrofitted |
| Backup destination is per scope, and every destination is a Google Drive account | Each user names their own. Kelby's ruling of 2026-08-15 made Google Drive the standard destination and superseded the personal OneDrive, including for Kelby's own pooled Scope A. One destination type gives one mechanism, one credential shape, and one code path. `docs/product-spec.md` §14.6. |
| Two media source classes. The app always keeps its own full-resolution copy; it never points at Google | Kelby's ruling, 2026-08-15. A photo taken in the app never enters the camera roll, so the server copy is the only copy. A photo from the phone's camera imports selectively, at full resolution: the Blurb 10 by 8 album needs ~3000 px on the long edge for 300 DPI, and a picked item's Google URL expires in 60 minutes. `source_class` is a field on the media row, never a branch. About 900 MB per traveler, 3.6 GB for four. `docs/product-spec.md` §10.1 and §14.6; `docs/tdd-01-architecture.md` §6.8.10. |
| Person search, enrolled once and matched per scope | A traveler enrolls a person once, globally. The face signature lives on the `users` row. Matches stay inside one scope, per invariant I6. Runtime is ONNX Runtime with the YuNet detector and the SFace recognizer, so Windows and Android share one embedding space. `docs/product-spec.md` §10.8 and `docs/design-brief-15-capture.md`. |
| One `media-capture` library covers photo, voice, and video | A medium is a row in a media-kind table, never a class and never a library. A `voice-capture` library was considered and rejected. Transcription ships for this trip and lives in a separate `speech` library, which reverses design brief 15 K11. `docs/tdd-01-architecture.md` §5.5 and §6. |
| The trip model covers any trip kind | Cruise is not special. A new kind is a pack row, never a branch in a hook. `docs/tdd-01-architecture.md` §12 decision D14, Phase G. |
| The plan is measured in waves, cycles, and owner decisions | Dependency waves, verification cycles, and the decisions Kelby must make. **Never person-days.** Agents execute every step, so a person-day measures nothing. `docs/tdd-01-architecture.md` §12 decision D24. |
| Backup encryption optional, off by default | Own data to own cloud; encryption mainly adds a losable key |
| Conflicts go to the humans who caused them | See §5 |
| Media sharing is default-deny | See §5 |
| Cabin data derived from deck plans, not crowdsourced | See §5 |

---

## 5. Corrections already made — do not repeat these mistakes

This is the most valuable section. Each of these was a wrong first answer that got fixed.

1. **Scope is not the same as trip.** Two couples on one trip need overlapping private
   scopes. Scope is a first-class entity with its own membership list. Every row carries a
   `scope_id`. A trip has many scopes.

2. **Scope filtering must be server-side.** A client-side visibility flag leaks through an
   API response, a sync payload, a backup export, or a screenshot. This is the single
   highest-risk implementation detail in the project. Every PocketBase collection needs an
   explicit API rule, plus a test suite asserting each traveler sees exactly their own
   scopes and nothing else.

3. **Packing comes before outfits.** An early draft generated outfits from an
   already-packed suitcase. Wrong order. The hard problem is deciding what to pack, given
   the itinerary, weather, occasions, and dress codes. Outfits follow.

4. **A day holds several occasions, not one.** Excursion, lunch ashore, dinner, show — each
   with its own dress code, weather exposure, and activity level, so each gets its own
   outfit. `Occasion` is a first-class entity.

5. **Do not use last-write-wins for conflicts.** Silently discarding a traveler's input is
   the worst outcome in a group app. Preserve every version, notify only the contributors,
   show versions side by side, attach a discussion thread to the conflict, and mark the
   field contested everywhere until resolved.

6. **Do not crowdsource cabin quality.** With a handful of users it produces nothing.
   Derive it structurally: parse the deck plan once per ship, build a spatial model of what
   sits above, below, and beside each cabin, and apply rules. Complete, current, and needs
   no user volume.

7. **"Cameras do not change time zone" is false.** Phones update automatically from network
   or location. The real problem is worse and needs a per-device, per-segment
   `DeviceClock` record:
   - EXIF `DateTimeOriginal` carries no time zone; `OffsetTimeOriginal` is not always written.
   - At sea a phone holds its last zone across days, then jumps when it finds a carrier.
   - Dedicated cameras hold a manually set clock forever.
   - The ship's clock may match no port.
   - Solve the offset from GPS-anchored photos, detect jumps, propagate within a segment,
     and normalize everything to ship time.

8. **Media sharing must be default-deny, not opt-out.** Every photo lands in the
   photographer's personal scope. Nothing pools automatically. The cost of one mistake is
   permanent.

9. **Sensitive-photo screening runs on the phone, not on a server and not in the cloud.**
   Small bundled classifiers (nudity, document, screenshot, quality) run in milliseconds
   offline. A hosted vision service would refuse this content anyway, and sending an
   intimate photo to a vendor to ask whether it is intimate is the wrong trade. Screen for
   documents too — passports and boarding passes are the highest-value catch.

10. **A consumer subscription is not an API.** Kelby holds Gemini, Grok, and Claude
    subscriptions. None grants his app programmatic access. A pay-per-token key is a
    separate account. The same trap is already recorded in his health tracker notes.

11. **The generation server needs a real GPU.** Do not assume a file server can do image
    work because it has lots of storage.

---

## 6. Architecture summary

### Scopes

```
Trip: Escape, Sept 2026
 ├─ Scope A  "Trip"            all four travelers    itinerary, group budget
 ├─ Scope B  "Kelby & Jill"    two                   private modules, wardrobe
 ├─ Scope C  "Clint & Dawnell" two                   theirs
 ├─ Scope D  "Kelby"           one                   documents, medication
 └─ Scope E  "Jill"            one                   personal
```

A user's view is the union of the scopes they belong to. Nothing else is fetched and
nothing else exists in their local database.

### Core entities

`User, Scope, Traveler, Trip, Segment, Day, Place, Occasion, Activity, Item, Outfit,
PackingPlan, Artwork, Expense, CashPlan, Document, MedPlan, Task, Memory, Album,
Conflict, DeviceClock, Fact`

Full field lists are in the specification, section 3.

### Modules

Trip timeline and prompts · Budget · Ports and movement · Wardrobe and packing · Health and
medication · Enrichment pipeline · Journal and memories · Flight sandbox · Group
coordination.

---

## 7. The private module

Scope B runs a `private` module that Scope A, C, D, and E do not know exists. Its
specification is section 7.7 of the master document. Ask Kelby before working on it; it is
deliberately absent from the shareable spec.

What you need to know to build correctly:

- It is an attribute pack plus quota set loaded into the generic attribute quota engine
  (section 7.6). The engine itself is generic and ships everywhere.
- Rules are authored by Kelby only and are not editable by Jill. Both can read them.
- Its data must never enter a shared scope, an album, an export, a share link, or a
  backup destination belonging to anyone else.
- Its try-on images run only on dad2023, never a hosted service.

---

## 8. Open questions

1. Which API vendor for the text fallback, and what monthly spend cap.
2. The one-way flight home from Barcelona. Outside the app, but the largest open cost on
   the reference trip, and it rises weekly.
3. ~~Backup destinations for Jill, Clint, and Dawnell.~~ **Answered 2026-08-15.** Each
   traveler connects their own Google Drive account. The app offers the connection at first
   run, straight after the invite redeems, and Settings carries the same offer later. A
   traveler who declines gets no offsite copy and the app says so plainly. See
   `docs/product-spec.md` §14.6 and `docs/app-spec.md` §3.5.
4. Generation worker scheduling — continuous, or drain the queue when dad2023 is awake.
5. Account provisioning for travelers who are not on the tailnet. **The design is settled;
   the ops work is not.** An owner mints an invite on the server and the new device redeems
   it once. The invite never expires, per Kelby's ruling of 2026-08-15. Off-tailnet reach
   uses the public HTTPS front of §14.2, which is the pattern the Health Tracker already
   runs. What remains is standing that front up for this app. See `docs/app-spec.md` §3.5.
6. Passport validity and EU entry checks for the September sailing. EES has been fully
   operational since April 2026; ETIAS timing sits near this trip's dates and should be
   verified close to departure rather than assumed.

---

## 9. How Kelby works — read this before your first reply

- **Write in Simplified Technical English.** Short sentences, active voice, one instruction
  per sentence, no synonyms for variety, no filler. Never use "honestly", "frankly", "to be
  honest", or similar credibility-signalling. Drop "Great question", "just", "actually",
  "basically".
- **Do not ask him to do things you can do yourself.** He is the user, not your agent. He
  will correct you sharply for this. If you can look something up, run a command, read his
  email, or query a server, do it. He has already told me off once for asking him to fetch
  data I could fetch.
- **Do not guess at problems.** Reproduce, instrument, and find the cause.
- **No band-aids.** Fix root causes. Do not flag a problem in scope and move on — either
  fix it or say why it is out of scope.
- **Verify with evidence,** not by eyeballing. Exit codes, parsed output, measurements.
- **He decides.** Raise a concern once, in a sentence or two. If he reaffirms, build what
  he asked for and move on. Do not repeat the concern.
- **Clean up after yourself.** No stray scripts, logs, or temp files left in the workspace.
- He runs Windows 11 with PowerShell. Full paths, always.

---

## 10. Suggested first task

**Next product slices:** **Brief 06** A01 visual core in `client\` (fixture-only). Look-lock: `client\docs\look-lock\`. Design: `docs\design-brief-06-ui-appearance.md`. Build: `docs\build-brief-06-ui-appearance.md`. **Brief 06b** = registration / store / sync / Windows installer.

**Brief 07 packing and Brief 08 artwork (in-tree, ops deferred):** migrations 009/010, hooks, twins, and isolation seed are in the repo. Production seed of packing plans and live ComfyUI render stay deferred. Design + build briefs: `docs\design-brief-07-packing-recommender.md`, `docs\build-brief-07-packing-recommender.md`, `docs\design-brief-08-artwork.md`, `docs\build-brief-08-artwork.md`.

**Brief 05 ops (done 2026-08-12 on SERVER-2019):** migration 008 applied (`occasions.label`,
`activities.name`); hooks reloaded (outfits out of `PARENT_OF`); `ops-brief05-timeline.ps1`
printed `OPS_BRIEF05_OK` — Escape **17** days, **75** occasion upserts (scope A list **78**),
Health Tracker `:8090` still healthy. Cash: `cash_order` still Scope B; push tokens still
Kelby-only and **disabled**. Ops: `Z:\Dad\Coding\TripPlanner\tools\ops-brief05-timeline.ps1`.

Brief 04 cash ops: `D:\projects\tripplanner\tools\ops-brief04-cash.ps1`  
Brief 05 timeline ops: `D:\projects\tripplanner\tools\ops-brief05-timeline.ps1`

**Brief 03 ops (done 2026-08-12 on SERVER-2019):** migrations 005–006 applied; entry hooks
deployed; Escape seed upserted entry tasks (no false US eTA); `push_tokens` are Kelby-only
and currently **disabled** (no live FCM probe until Kelby enables a token). Cron still emits
entry for all trip-scope members; seed allowlist is Kelby+Jill only. Ops script:
`Z:\Dad\Coding\TripPlanner\tools\ops-brief03-closeout.ps1` (and
`D:\projects\tripplanner\tools\ops-brief03-closeout.ps1` in repo).


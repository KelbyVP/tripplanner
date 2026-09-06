# Design: Brief 17 — Pack tab (fixture item 13)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 17 — phone pack list |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Locked. **Built, on origin, 2026-09-02** (`6dac79b`). **K9 superseded 2026-09-04 by defect D-1** - check-off writes `packing_plans.item_states` through the offline queue, not `items.state`; see the K9 note below. `PackViewModel` lives in `client/`, no Feature folder. Waves 3–4 done; `ITripRepository` is on master (this brief is its first write consumer). |
| **Depends on** | Brief 07 packing engine and `packing_plans` in tree. Brief 06 fixture client. Brief 06b / 09 transport. Brief 10 day identity for live `trip` id (the descriptor accepts an explicit setter until 10 lands). **TDD 01 Phase 3 step 3.1** for `ITripRepository`; this brief is its **first consumer**. **Step 3.2** for the asynchronous transport. |
| **Immediate use** | Replace the Pack stub. Show the recommended list. Check items off. |
| **Generation host** | None. The client does not run `packing_lib.js`. Ops seed stays Brief 07. |
| **Numbering** | This brief is **17**. Cross-brief references use the full form, for example **Brief 07 K10** or **Brief 06b K7**. |

This document locks the phone pack list. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K26** below are **Brief 17** decisions. Rev 3 keys last-good by `TP_PACKING_EMAIL`.

**Where this brief and Brief 06 or Brief 07 disagree, this brief wins for the Pack tab only.** One supersession is explicit:

- **Brief 06 K12** stub copy `"Packing list arrives in Brief 07."` is stale. Brief 07 is in tree. This brief deletes that line.

---

## Overview

The Pack tab is a stub. `D:\projects\tripplanner\app\qml\Destinations.qml` paints `"Packing list arrives in Brief 07."` Server Brief 07 already shipped `packing_plans` (T1), `packing_lib.js`, the climate twin, and Escape seed tools. Production seed on `:8091` is still deferred. The phone has no channel and no screen.

Packing is useful about two weeks before 2026-09-26. App-spec **A07** names packing and outfits. This brief is the **phone pack list** only. Outfits, try-on, and the private module stay later.

### This brief is the first consumer of `ITripRepository`

Say it plainly: **`PackViewModel` depends on `ITripRepository`, and the packing descriptor is one
implementation behind it.** TDD 01 Phase 3 step 3.1 names this brief as that interface's first
consumer, and the reason is a cost argument rather than a taste argument.

Without the interface, this brief adds a third hand-written channel class and a hand-rolled write
queue with retry classes. Both are deleted later: the class by Phase 3 step 3.3, the queue by
Phase 3 step 3.6. That is throwaway work, and it is throwaway work on the critical path to the
sailing.

With the interface, the same effort lands the seam the whole client needs. **This is the cheapest
correction the brief review found.** Nothing else in this document changes because of it: the
screen, the check-off, the honest-empty behaviour, and the five PRs all stay as written. Only the
type the ViewModel holds changes.

The phone reads `packing_plans` only when the packing identity is a wardrobe-scope member (Escape Scope B for Kelby and Jill). It reuses the Brief 06b **transport**, not the artwork-client login. Check-off writes `items.state` (`owned` ↔ `packed`). That field already exists in `D:\projects\tripplanner\host\pb_migrations\002_collections.js`. The client does not invent item names or reason strings. If the server has no visible plan, the screen is honest and empty. `artwork-client@tripplanner.local` stays on trip Scope A and never lists or PATCHes Scope B wardrobe.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Pack tab | `D:\projects\tripplanner\app\qml\Destinations.qml:9–10`. `id: "pack"`, `page: "stub"`, `stubLine: "Packing list arrives in Brief 07."` `AppFrame.qml:67–75` loads `StubScreen`. |
| Server engine | `D:\projects\tripplanner\host\pb_hooks\packing_lib.js`, `packing_stages.js`, `packing_helpers.js`. `recommendPacking` emits `lines[]`, `leave_out[]`, `gaps[]`, each with `reason`. |
| Schema | `D:\projects\tripplanner\host\pb_migrations\009_packing_plans.js`. T1. Grain `(trip, scope, traveler)`. Fields: `status`, `user_edited`, versions, `prefs`, `lines`, `leave_out`, `gaps`, `stats`, `notes`. **No packed flag on a line.** |
| Item state | `D:\projects\tripplanner\host\pb_migrations\002_collections.js:218–221`. `state` ∈ `owned \| to_buy \| packed \| worn`. Brief 07 overview names later `packed` → `worn`. This brief owns `owned` ↔ `packed`. |
| Access | `D:\projects\tripplanner\docs\access-control-contract.md` §5 Wardrobe. `packing_plans` T1, Escape Scope B, not in `PARENT_OF`. Isolation tests 24–26 in `D:\projects\tripplanner\host\tests\access\isolation.test.js`. Clint cannot list or `getOne` a B plan. Kelby lists both travelers. |
| Merge | **Brief 07 K10.** Any edit of the plan body sets `user_edited=true` and freezes the plan. Check-off must not do that. |
| Production seed | `D:\projects\tripplanner\host\tools\seed-escape-packing.mjs` and `ops-brief07-packing.ps1` exist. Deploy to `:8091` is deferred (`D:\projects\tripplanner\docs\HANDOFF.md`, `README.md`). Fixture `reference-trip.js` plants two Scope B plans with **empty `lines`**. |
| Item library | `ITEM_DEFS` in `D:\projects\tripplanner\host\tests\fixtures\reference-trip-data.js` (~28 Kelby, ~28 Jill including 10 underwear each). Names are seed data, not agent copy. Items have **no file field**. |
| Client network | Allowed only under `D:\projects\tripplanner\host\` and `tst_artwork_channel`. `ArtworkTransport` is GET + POST only (`ArtworkTransport.h:20–22`). `ArtworkSession` is a **child of Today** (`TodayViewModel.cpp:150–153`). `createAttachesIdleChannelWhenEnvUnset` finds it with `findChild` (`tst_today_view_model.cpp:1087–1104`). |
| Artwork-client | `D:\projects\tripplanner\host\tools\seed-artwork-client.mjs` adds `artwork-client@tripplanner.local` to **trip.scope only**. Escape trip scope is **A** (`reference-trip.js:73–90`). Scope B holds `wardrobe` (`reference-trip.js:98–104`). |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py`. `BIND_RE` is `text:\s*(Today\|LeaveBy)\.` (line 73). `CHROME_BUDGET` is **23** (literal + nav + stub). App-spec §8.5 packing at rest is **~14** ViewModel chrome words. |
| Order | TDD §8. Needs trip id from Brief 10. Shared lock: reuse transport. No store. Last-good never blanks a painted line. |

### Why the engine cannot live on the phone

`packing_lib.js` needs occasions, climate, and the item library. Brief 07 kept the engine on the server (overview; **K21** plans stay Scope B). The durable row is the plan. The phone is a reader and a checklist. It does not recompute.

### Pain this brief closes

1. **Stale stub.** Brief 07 is server-done. The tab still says the list will arrive later.
2. **No read path.** The phone cannot see Scope B `packing_plans`.
3. **No check-off.** `items.state` already has `packed`. Nothing writes it from the UI.
4. **Fake-list risk.** A fixture packing list would invent product data. **Brief 06 K12** forbids that.

### What this is not

App-spec §8.5 full vision (photo grid, bag bar, laundry toggle, lock-and-regenerate) is later. §8.6 outfits and try-on are later. §8.7 private module is later. This brief does not seed production `:8091`.

---

## Goals and non-goals

### Goals

1. **A thin packing-plan channel** on the existing `ArtworkTransport`.
2. **A Pack screen** that lists include lines for the selected traveler.
3. **Check-off** through the smallest write the schema already supports.
4. **Last-good** plan JSON on disk. Offline does not blank a list the user already saw.
5. **Honest empty** when the server has no plan and there is no last-good for this trip.
6. **Why-coverage, enforced on the server.** Every include, leave-out, and gap has a non-empty engine `reason`, and `validatePlanDraft` refuses a plan without one (**K14**). The `?` shows that string. The client does not write a new sentence.
7. **T1 isolation.** The client must not leak a Scope B plan to a Scope A audience, and must not `getOne` an id it did not list.
8. **Gate coverage.** Every seam has expected, edge, and error cases. Client gate stays separate. Server floors stay 99% line / 95% branch; this brief changes one pure server function, `validatePlanDraft`.
9. **No blocking call and no silent refusal.** The screen paints last-good on the frame of the tap. A refused write says so.

### Non-goals

- Outfit assignment UI, try-on, dad2023 garment jobs.
- Private neckline module.
- On-device `recommendPacking`.
- Production seed of Escape plans on `:8091`.
- Photo grid. Items have no file field.
- Bag volume bar, airline weight, laundry toggle, lock-and-regenerate.
- New `packing_plans` columns.
- A second Network stack. Network in QML. WebSockets.
- Device registration, SQLite store, full sync, Windows installer.
- Agents authoring item names or reason strings.
- Push text that names a garment.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Reuse `ArtworkTransport` / `QNetworkArtworkTransport` / `ArtworkSession`. Packing is a descriptor, not a third channel class.** Do not write a `PackingChannel` class. Register a `packing_plans` descriptor on the one `AssetChannel` of TDD 01 §6.4, in a file under `D:\projects\tripplanner\host\`. `PackViewModel` never holds that type; it holds `ITripRepository` (see the overview). **Every call on that transport is asynchronous:** it returns at once and delivers by signal (TDD 01 Phase 3 step 3.2). Nothing on the Pack screen waits on a reply. See "First paint never waits" below. No second Network stack. QML has no Network. | TDD 01 §4 invariant I3 binds the client: a new client subject type is a descriptor, never a new class. TDD 01 §5 records the same copy defect three times on the server, and TDD 01 Phase 3 step 3.3 merges `ArtworkChannel` and `CaptionChannel` into `AssetChannel`. A third hand-written class would be merged out by that step. Tracker shared lock. **Brief 06b K7** and **Brief 09 K16**. |
| **K2** | **No store, no installer, no device registration, no full sync.** Last-good is one JSON file under app data. | Same cut as **Brief 06b K1**. |
| **K3** | **Keep the existing `ArtworkSession` child of `TodayViewModel`.** Attach is **both directions and idempotent.** `TodayViewModel::create` attaches if Pack already exists. `PackViewModel::create` attaches to Today's session child when Today exists. Production order is Today then Pack (`AppFrame.qml:64–68`). No process singleton. `findChild<ArtworkSession *>()` stays (`tst_today_view_model.cpp:1092`). | A `qApp` singleton breaks `createAttachesIdleChannelWhenEnvUnset`. Attach only from Today::create misses the live tab order: Pack is created on first visit. |
| **K4** | **Packing login is not the artwork editor.** Shared `TP_URL`. Packing uses `TP_PACKING_EMAIL` / `TP_PACKING_PASSWORD` only. Never default to `artwork-client@tripplanner.local`. Never copy `TP_ARTWORK_EMAIL`. Same `QNetworkArtworkTransport`, **separate bearer**. Empty packing email or password → idle. | Artwork-client is Scope A only (`seed-artwork-client.mjs`). Adding that user to B would leak couple wardrobe to every device that holds `TP_ARTWORK_PASSWORD`. **Do not put artwork-client on B.** |
| **K5** | **List `packing_plans` with filter `trip = "{id}"` only**, and only after **K25** eligibility. Do not send a scope id. Never `getOne` an id that was not in the last list. Never hardcode Scope A or Scope B. Isolation tests use the **packing** identity, not artwork-client. | Isolation tests 24–26 auth as Clint. The live channel must not pretend artwork-client is Clint. T1 still hides B from Clint. |
| **K6** | **Trip id is an explicit setter `setTripId`.** Brief 10 supplies the live id. Empty trip id → idle. The channel does not parse `escape_day6.json`. | Tracker: Brief 17 needs trip id from 10. |
| **K7** | **Show `status` in `{draft, active, packed}`.** Skip `archived`. Prefer `active`, then `packed`, then `draft` when two rows share a traveler. | Archived is history, not the suitcase. |
| **K8** | **Traveler switch is couple T1, not a leak.** Kelby may see Jill's plan on Scope B (**Brief 07 K3**). Default: plan whose `traveler.user` equals the **packing** auth user id. Else first plan by `traveler` id. Label is `users.display_name` via `expand=traveler.user`. Empty expand → numeric index. **Do not hardcode `Kelby` or `Jill`.** | Agents do not author names. |
| **K9** | **SUPERSEDED 2026-09-04 by D-1 — see the K9 note below.** Check-off *was* `PATCH items.state`. `owned` → `packed` on check. `packed` → `owned` on uncheck. `worn` stays checked and is not writable here. Never write `to_buy`. **Never `PATCH packing_plans`.** Never set `user_edited`. | Schema already has `state`. Brief 07 overview names later `packed` → `worn`. **Brief 07 K10** would freeze the plan if we wrote the JSON body. **Brief 07 K21** keeps wardrobe on B. |
| **K10** | **Add `ArtworkTransport::patch`.** Fake and `QNetworkArtworkTransport` implement it. Artwork and caption channels do not call it. PATCH sets `Content-Type: application/json` like POST. | PocketBase updates are PATCH. |
| **K11** | **Last-good is keyed by `TP_PACKING_EMAIL` (known before auth) and trip.** File: `{AppData}/packing/last-good-{sanitizedEmail}.json`. Sanitize: trim, lower-case, replace every character that is not `[a-z0-9]` with `_`. Paint only when the file email matches the current packing email **and** `tripId` matches. Empty email or `artwork-client@tripplanner.local` → idle, **do not open** any last-good file. Mid-Atlantic restart: auth POST status 0 still opens that email's file and paints the list. Eligible 200 `[]` clears **that email's** file only. | Auth user id is missing when the first POST is status 0. Email is already on the channel. A trip-only file would leak Scope B to another identity. |
| **K12** | **Honest empty chrome is locked:** `No plan on the server.` (5 words) when zero rows. `No items in this plan.` (5 words) when a row exists with empty `lines` and empty `gaps`. Do not keep the Brief 07 stub. | Production seed is deferred. |
| **K13** | **The client does not generate packing copy.** Display stored `name` / `reason`. Split a reason at 12 words for the popover lead. Remainder is "the numbers". Item names, include/leave reasons, and standing `gap.reason` are **content**, not chrome. | `app-spec.md` §5.1. Engine Stage I (`packing_stages.js:203–219`). |
| **K14** | **Why-coverage is a server invariant, enforced on the server.** A non-empty `reason` on every include line, leave-out, and gap is a property of the plan the engine writes. **Assert it in `validatePlanDraft` at `D:\projects\tripplanner\host\pb_hooks\packing_validate.js:29-49`**, beside the `covers_occasion_ids` check that already lives there. A plan with an empty `reason` is invalid at the source, and the server refuses it. The client keeps one job: if a stored `reason` is empty anyway, hide `?` and paint nothing. The client never invents a sentence, and a client test is not the gate. | `app-spec.md` §5.1 rule 6. A client test guards one reader. The invariant belongs to the row, and other readers follow: the brochure, a later share book, and the ops seed. `validatePlanDraft` already walks `lines` and already collects an error list, so the assertion is four lines beside an identical one. TDD 01 §4 invariant I4 puts business rules in pure functions; `packing_validate.js` is exactly that file. |
| **K15** | **QML computes nothing.** `PackViewModel` is `QML_NAMED_ELEMENT(Pack)` + `QML_SINGLETON` with `create()`, no default ctor (Today pattern). `PackScreen.qml` binds. Windows hover (`app-spec.md` §5.1 rule 5) is **out of v1**. | **Brief 06 K7.** |
| **K16** | **Photo grid, bag bar, laundry, lock, outfits, try-on, private module are out.** Phone v1 is a checklist. | Items have no file. HANDOFF #3. |
| **K17** | **Leave is a count at rest.** Tap expands leave-out rows. Gaps are standing **content** rows. `tst_pack_chrome` measures ≤14 chrome words on a **zero-gap** plan. `CHROME_BUDGET` stays **23**. | App-spec §8.5 vs Python chrome budget are different meters. |
| **K18** | **`pendingPatches` is an interim mechanism with a named replacement.** Pending check-offs live in last-good `pendingPatches`. Optimistic UI. Revert one row on 404 or 0, **and surface a message on 401 / 403** (**K25**). Retry `5xx` from `pendingPatches` on the next refresh. **TDD 01 Phase 3 step 3.6 replaces this queue with `SyncEngine`.** Keep it small and keep it dumb: one item id, one target state, one retry class. Do not add ordering, batching, backoff curves, or a second collection. A test asserts the file holds only `{itemId, state}` pairs. When step 3.6 lands, the queue is deleted, not extended. | A write queue with retry classes is a sync engine for one collection. TDD 01 Phase 3 names that duplication and step 3.6 supplies the real one, built against the Phase 1 timestamps. 401 is the same class as 403 for the revert, but a silent revert reads as a broken checkbox: TDD 01 §5 requires a 403 to surface a visible message. 5xx is transient. |
| **K19** | **GET items only for `item_id`s on the visible plan's `lines`.** Do not list the wardrobe. | Smallest read. T1 still applies. |
| **K20** | **Test first.** Fake HTTP for channel logic. Loopback `QTcpServer` for PATCH. No CTest opens `:8091`. | **Brief 06b K11**. |
| **K21** | **WebSockets stay forbidden.** Unlock stays `Qt6::Network` only. | **Brief 06b K20**. |
| **K22** | **Notification text stays generic.** | Existing product law. |
| **K23** | **No new migration and no new hook.** `items` is not in `AFTER_WRITE` (`catalog.js:61–69`). | Smallest write. |
| **K24** | **`--page pack` opens the Pack screen** after PR 5. Look-lock Programme skin. `AppFrame.qml:12–13` already selects the tab when `page === "pack"`. | Same look-lock rule as Today. |
| **K25** | **Two different gates, and neither one is a security claim.** (1) **Read gate:** the descriptor stays idle unless the packing user is a wardrobe-scope **member**. Deny `artwork-client@tripplanner.local` before any packing collection call. Then `GET /scopes/records`. Eligible to read if any **membership** has `wardrobe` in `enabled_modules`. Else idle: no `packing_plans` GET, no items GET/PATCH. Clint (Scope C wardrobe) may list and receive `[]` - honest empty, not a B leak. (2) **Write gate:** the checkbox is interactive only when the packing user is a wardrobe-scope **editor**. Template T1's `updateRule` is `AUTH && scope.editors.id ?= @request.auth.id` at `D:\projects\tripplanner\host\pb_hooks\collection_rules.js:16-22`. **Membership is not enough to write.** A member who is not an editor sees the checklist read-only, and the row paints a locked check rather than a tappable one. (3) **A client permission check is a user-interface affordance and never a security claim.** The server decides. Every 403 surfaces a visible message (**K18**) and never reverts in silence. | The old wording gated the checklist on membership and then wrote through an editor-only rule. A wardrobe member who is not an editor passed the gate, saw the checklist, tapped, and got 403; `pendingPatches` then reverted the row with no message. The traveler sees a checkbox that will not stay checked. The reference fixture hides this, because members and editors are the same people on Scope B (`D:\projects\tripplanner\host\tests\fixtures\reference-trip.js:98-104`). TDD 01 §5 records the defect and the rule. |
| **K26** | **`word_budget_check.py` `BIND_RE` becomes `text:\s*(Today\|LeaveBy\|Pack)\.`** CHROME: `emptyLine`, `takeLabel`, `leaveLabel`, `gapBanner`, `travelerLabel`, `fixtureBanner`, `writeMessage`. CONTENT: `whyLead`, `whyRest`. `CHROME_BUDGET` stays 23 after stub removal. `writeMessage` is empty at rest, so it does not move the `tst_pack_chrome` count of **K17**. | Line 73 today does not see `Pack.*`. Names without a regex change are not scanned. A bind the gate cannot see is a bind nobody measures. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph phone [Qt client]
    Dest[Destinations.qml pack tab]
    QML[PackScreen.qml]
    VM[PackViewModel]
    Sess[ArtworkSession child of Today]
    Ch[PackingChannel]
    Cache[app data packing/last-good-email.json]
  end

  subgraph server [SERVER-2019 :8091]
    Plans[packing_plans T1 Scope B]
    Items[items T1 Scope B]
    Hook[assertPackingPlanRefsExist]
  end

  subgraph ops [dad2023 — not this brief]
    Seed[seed-escape-packing.mjs]
    Lib[packing_lib.js]
  end

  Dest --> QML
  QML -->|binds Pack.*| VM
  VM --> Ch
  Sess --> Ch
  Ch -->|GET filter trip=| Plans
  Ch -->|GET ids on lines| Items
  Ch -->|PATCH state only| Items
  Hook --> Plans
  Ch --> Cache
  Cache --> VM
  Seed -.->|deferred| Plans
  Lib -.-> Seed
```

QML talks to no host. The worker and the engine do not run for a check-off.

### Sequence — read then check

```mermaid
sequenceDiagram
  participant Pack as PackViewModel
  participant Ch as PackingChannel
  participant T as ArtworkTransport
  participant PB as PocketBase
  participant Disk as last-good-email.json

  Pack->>Ch: setTripId(id)
  Pack->>Ch: ensurePack()
  alt TP_URL empty or trip empty or packing email empty
    Ch-->>Pack: idle, no disk
  else packing email is artwork-client
    Ch-->>Pack: idle, no disk, zero packing collection calls
  else has packing email
    Ch->>Disk: load last-good-{sanitizedEmail}.json if trip matches
    Ch->>T: POST /users/auth-with-password (packing identity)
    alt auth status 0
      Ch-->>Pack: offline, last-good if present
    else online
      Ch->>T: GET /scopes/records
      alt no wardrobe membership
        Ch-->>Pack: idle, drop painted last-good
      else eligible to read
        Note over Ch: editors membership sets canEditChecklist (K25)
        Ch->>T: GET /packing_plans/records?filter=trip=
        T->>PB: T1 list
        PB-->>T: member-visible rows only
        Ch->>T: GET /items/records?filter=id=...
        Ch->>Disk: write last-good for this email
        Ch-->>Pack: plans + itemStates
      end
    end
  end
  Pack->>Ch: setPacked(itemId, true)
  Ch->>Disk: pendingPatches + optimistic packed
  Ch->>T: PATCH /items/records/{id} {state: packed}
  alt 200
    Ch->>Disk: drop that pending
  else 401 / 403
    Ch->>Disk: revert that item
    Ch-->>Pack: writeRefused; paint writeMessage
  else 404 / 0
    Ch->>Disk: revert that item
  else 5xx
    Ch->>Disk: keep pending, retry on next ensurePack
  end
```

### First paint never waits

The sequence above runs four calls in a row: auth, `GET /scopes/records`,
`GET /packing_plans/records`, and `GET /items/records`. On the blocking transport that ships
today, each one spins a nested `QEventLoop` at
`D:\projects\tripplanner\host\QNetworkArtworkTransport.cpp:42-44` with a 5000 ms
timeout. Four in a row is **up to 20 seconds of frozen interface**, and the trigger is the tap
that opens the tab.

This screen is used mid-Atlantic. A dead radio is the normal case there, not the exception, and
a dead radio is exactly the case that hits every timeout. A 20-second freeze on the packing
screen is the worst place in the application for one.

Three rules close it:

1. **The transport is asynchronous.** Every call returns at once and delivers by signal. TDD 01
   Phase 3 step 3.2 deletes the nested `QEventLoop`. Nothing on this path ever blocks.
2. **Paint last-good first, then refresh.** `PackViewModel` reads the repository's current state
   and paints it on the frame of the tap. Only then does it ask for a refresh. The four calls run
   in the background and repaint through a signal when they land.
3. **`packState` never gates the first paint.** `checking` paints the same rows `ready` paints.
   An empty screen is shown only when the repository has nothing, never because a request is in
   flight.

TDD 01 §4 invariant I2 states it in one line: the local state answers, and the interface never
waits on a network. app-spec §5.2 forbids a blocking spinner.

Tests: a fake that never replies must still paint last-good, and `ensurePack` must return before
any reply arrives.

### What a visible plan is

A visible plan is a `packing_plans` row that T1 already allows the **packing** identity to list, whose `trip` equals `setTripId`, and whose `status` is not `archived`.

| Server result | Screen |
|---|---|
| `TP_URL` empty, `trip` empty, or `TP_PACKING_EMAIL` empty | `idle`. `plans()` empty. **Do not read last-good.** |
| Packing email is `artwork-client@tripplanner.local` | `idle`. Zero packing collection calls. **Do not read last-good.** |
| Auth user has no `wardrobe` scope membership | `idle`. No `packing_plans` GET. **Do not read last-good.** |
| Wardrobe **member** who is not a wardrobe **editor** | Read-only checklist. `canEdit` false. Every check locked (**K25**). |
| Status 0 / timeout (including process restart) | `offline`. Open **this email's** last-good if trip matches. Paint it. |
| 401 / 403 on list | `failed`. Keep **this email's** last-good. |
| 404 collection (009 not on `:8091`) | Honest empty. Clear **this email's** file for this trip. |
| Eligible 200, `items: []` | Honest empty. `No plan on the server.` Clear **this email's** file. Clint on Escape: T1 hides B. |
| 200, row with `lines: []` and `gaps: []` | `No items in this plan.` (fixture isolation shape) |
| 200, rows with lines | Checklist. Replace **this email's** last-good. |

Clint against Scope B data: T1 returns `[]`. That is honest empty, not a leak. Artwork-client never reaches that list.

### Line model (read-only from the engine)

Stored include line (`packing_stages.js:113–121` after Stage I):

```js
{
  item_id: "...",
  name: "Navy blazer",          // seed / library name — not agent copy
  category: "jacket",
  decision: "include",
  reason: "Navy blazer — formality 3 for 8 occasions (...).",
  covers_occasion_ids: ["..."],
  roles: ["evening_anchor", "formality_anchor"]
}
```

Leave-out: `{ item_id, name, reason }`.  
Gap: `{ id, kind, formality, suggested_category, reason, closes_occasion_ids }`.

The ViewModel maps one include line to one row:

| Role | Source |
|---|---|
| `itemId` | `line.item_id` |
| `name` | `line.name` |
| `packed` | `items.state` in `{packed, worn}` |
| `worn` | `items.state === "worn"` (check locked) |
| `coverCount` | `covers_occasion_ids.length` |
| `reason` | `line.reason` |
| `whyLead` | first 12 words of `reason` |
| `whyRest` | remainder |

Sort include rows by `category` asc, then `name` asc, then `item_id` asc (same tie-break family as the engine).

### Check-off write (smallest write)

PocketBase:

```
PATCH /api/collections/items/records/{item_id}
Authorization: Bearer {token}
{ "state": "packed" }   // or "owned"
```

Rules:

1. Body is only `state`. Do not send `attributes`, `name`, or `scope`.
2. Allowed transitions in this brief: `owned → packed`, `packed → owned`.
3. `worn` is display-only. A tap on a worn row is a no-op.
4. `to_buy` is not a candidate (**Brief 07 A6**). A tap is a no-op.
5. Missing `item_id` (gap with no item): no PATCH.
6. The channel never PATCHes `/api/collections/packing_plans/records/*`.
7. The channel never writes `user_edited`.
8. **The check is interactive only when `canEditChecklist()` is true** (**K25**). A member who is not a wardrobe editor sees a locked check. No tap, no PATCH, no optimistic state.
9. **A 403 or a 401 is visible.** The row reverts **and** `writeMessage` paints `The server refused that.` (4 words). A silent revert is forbidden. `writeMessage` is empty at rest, so it does not enter the at-rest chrome count of **K17**.

`canEditChecklist()` is an affordance, not a guarantee. The server is the authority. Rule 9 exists
because rule 8 can be wrong: the scope may change between the scopes GET and the tap, and the
client must then say so rather than swallow the refusal.

**Why not a `packed` flag on `lines[]`:** that PATCH rewrites the plan JSON. **Brief 07 K10** would then require `user_edited=true` and freeze regenerates. Check-off is progress against the plan, not an edit of the recommendation.

**Multi-trip note:** `items.state` is multi-trip-hostile. Escape is the only live trip. A later brief that adds a second trip must move check-off off `items.state`. Do not solve that here.

**K9 note, 2026-09-04 (defect D-1).** That later brief arrived as TDD 01 Phase 1: migration
`020_phase1_schema.js` step 1.20 **deletes `items.state`** and moves per-trip state to
`packing_plans.item_states`, at the `(trip, traveler)` grain the plan already has. So the day `020`
reaches `:8091`, every K9 PATCH 400s and every row paints unpacked. K9 now reads:

- **The state is a field of the plan.** `packing_plans.item_states` is a map of item id to state,
  read off the row `plansUrl` already fetched. There is no `items` GET and no `items` PATCH; both
  existed only to reach the deleted column.
- **The write goes on the shared offline queue**, not out of the channel. `DayTripRepository::setPacked`
  builds one `FieldWrite` on `packing_plans` / the plan id / `item_states`, carrying the whole new
  map, the value it was changed FROM, and the `rev` it was read against, and hands it to
  `client/sync/WriteQueue`.
- **K9's own rules are unchanged and still live in the descriptor**: `owned` <-> `packed`, `worn`
  and `to_buy` not writable here, an item the plan does not include refused, a no-op refused.
- **"Never `PATCH packing_plans`" is honoured, and more strictly than before.** Nothing PATCHes
  anything: `packing_plans.item_states` reaches the server as a merged field write through
  section 6.9, which is what stops a whole-object write freezing the plan (Brief 07 K10).
- **A build with no queue paints Pack read-only** rather than accepting a tap that reaches nothing.
  That is Brief 10 K3's answer one screen over.
- **The tap reaches the server as of 2026-09-05 (I-2).** `ArtworkSession` builds the store, the
  queue and `host/SyncPushChannel`, which POSTs the waiting envelopes to `/api/tp/sync/push` under
  the packing identity's own token (K4) and applies the answer. It flushes on the tap and on every
  pack refresh, which is the one moment this screen learns it has a server again, so a tap made
  mid-Atlantic goes out when Pack is next opened. A settled write re-lists the plan: the row the
  tap was decided against holds the value that was replaced and a rev the server has bumped, so
  painting it would un-tick the box and the next tap would carry a base nobody holds.

### Transport change

```cpp
// D:\projects\tripplanner\host\ArtworkTransport.h
class ArtworkTransport
{
public:
    virtual ~ArtworkTransport();
    virtual ArtworkReply get(const QUrl &url, const QString &bearer) = 0;
    virtual ArtworkReply post(const QUrl &url, const QString &bearer,
                              const QByteArray &json) = 0;
    virtual ArtworkReply patch(const QUrl &url, const QString &bearer,
                               const QByteArray &json) = 0;
};
```

`QNetworkArtworkTransport::exchange` grows a verb enum (`Get`, `Post`, `Patch`). Patch uses `QNetworkAccessManager::sendCustomRequest(req, "PATCH", json)` and sets `Content-Type: application/json` the same way POST does (`QNetworkArtworkTransport.cpp:35–37`). Timeout and bearer stay the same.

`FakeArtworkTransport` records `method == "PATCH"` like POST.

Artwork and caption tests keep passing: they never call `patch`. Fake must still implement the new pure virtual.

### The packing descriptor and the repository seam

Two things sit here, and they must not be confused.

**The seam the ViewModel sees** is `ITripRepository` (TDD 01 Phase 3 step 3.1). `PackViewModel`
includes that header and no other data header. Every method answers from local state or returns
at once.

```cpp
// PackViewModel depends on this and on nothing else.
class ITripRepository : public QObject {
    Q_OBJECT
public:
    virtual QJsonArray plans() const = 0;        // last-good or live; answers at once
    virtual QJsonObject itemStates() const = 0;  // item_id -> state
    virtual QString packState() const = 0;       // idle|checking|ready|offline|failed|empty
    virtual QString lastError() const = 0;
    virtual QString selectedTravelerId() const = 0;
    virtual bool canEditChecklist() const = 0;   // K25 write gate: editor, not member
    virtual void setTripId(const QString &tripId) = 0;
    virtual void setSelectedTravelerId(const QString &travelerId) = 0;
    virtual void refresh() = 0;                  // returns at once; delivers by signal
    virtual void setPacked(const QString &itemId, bool packed) = 0;  // optimistic, then signal
signals:
    void plansChanged();
    void packStateChanged();
    void writeRefused(const QString &itemId, int status);  // K18 visible message
};
```

**The implementation behind it** is a `packing_plans` descriptor on the one `AssetChannel`
(**K1**), in a file under `D:\projects\tripplanner\host\`. The descriptor names the
collections, the eligibility gates of **K25**, the last-good file, the item filter, and the
`pendingPatches` queue of **K18**. It is data, not a class hierarchy.

The call surface below is the shape that descriptor drives. It is one instance of `AssetChannel`,
not a type of its own, and `PackViewModel` never names it.

```cpp
// the surface, read through ITripRepository
class PackingChannel
{
public:
    explicit PackingChannel(ArtworkTransport &transport);
    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setCacheRoot(const QString &path);
    void setTripId(const QString &tripId);
    void setSelectedTravelerId(const QString &travelerId);
    void ensurePack();
    // PR 3 adds:
    bool setPacked(const QString &itemId, bool packed);

    QString packState() const;      // idle|checking|ready|offline|failed|empty
    QString lastError() const;
    QJsonArray plans() const;       // last-good or live
    QJsonObject itemStates() const; // item_id -> state
    QString selectedTravelerId() const;
    QString token() const;          // packing bearer, not the artwork token
};
```

List URL (no scope in the filter):

```
GET {base}/api/collections/packing_plans/records
  ?filter=trip="{tripId}"
  &expand=traveler.user
  &perPage=50
```

Item URL, after the plan is chosen:

```
GET {base}/api/collections/items/records
  ?filter=(id="{a}"||id="{b}"||...)
  &perPage=200
```

Quote values with the same `quoteFilter` helper as `CaptionChannel.cpp:21–27`. Cap the id list at the include lines of **one** traveler plan (≈30). Do not fetch the partner's items until that traveler is selected.

There is no worker, so there is no poll timer. `ensurePack` runs when the Pack screen becomes visible, when `setTripId` changes, and when the traveler switch changes. It returns at once; it never blocks the screen that triggered it (see "First paint never waits"). Do not add `setPollIntervalMs` or `tick`.

### Last-good file

`{QStandardPaths::AppDataLocation}/packing/last-good-{sanitizedEmail}.json`

`sanitizedEmail` comes from `TP_PACKING_EMAIL` **before auth**: trim, lower-case, replace every character that is not `[a-z0-9]` with `_`. Example: `kelby@example.com` → `kelby_example_com`. Empty email or `artwork-client@tripplanner.local` → no file path, no disk I/O.

```json
{
  "packingEmail": "kelby@example.com",
  "tripId": "xxxxxxxxxxxxxxxx",
  "selectedTravelerId": "yyyyyyyyyyyyyyyy",
  "plans": [ { "...packing_plans row plus expand..." } ],
  "itemStates": { "itemid1": "packed", "itemid2": "owned" },
  "pendingPatches": [ { "itemId": "itemid1", "state": "packed" } ]
}
```

Load only when file `packingEmail` equals the current packing email (case-insensitive) and `tripId` matches. A mismatch is a miss. Do not fall back to another file.

`ArtworkSession::configureFromEnvironment` sets packing cache root next to artwork and captions. It copies `TP_PACKING_EMAIL` / `TP_PACKING_PASSWORD` onto `PackingChannel` only. If that email is empty or equals `artwork-client@tripplanner.local`, it leaves packing credentials empty (idle). It does not copy `TP_ARTWORK_EMAIL` onto packing. Idle does not open any `last-good-*.json`.

On process restart at sea: same `TP_PACKING_EMAIL`, auth POST status 0 → open that email's file and paint the list. Do not wait for a user id.

### PackViewModel (QML singleton `Pack`)

Path: `D:\projects\tripplanner\client\PackViewModel.h`  
No Qt Network. No `QWidget`. Same layer as `TodayViewModel`.

```cpp
class PackViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Pack)
    QML_SINGLETON
public:
    static PackViewModel *create(QQmlEngine *, QJSEngine *);
    static PackViewModel *instanceIfCreated();
    void setTripRepository(ITripRepository *repo); // non-owning, idempotent
    // ...
};
```

`create()` returns one static singleton. It does **not** construct an `ArtworkSession`. If `TodayViewModel::instanceIfCreated()` has an `ArtworkSession` child, `create()` takes that session's `ITripRepository` now. Tests inject a fake repository; they never need a live transport.

`PackViewModel.h` includes the interface header only. A grep test fails a concrete channel type, a `QNetwork` header, or a `PackingChannel` mention in that file.

| Property | Kind | At rest? |
|---|---|---|
| `emptyLine` | `QString` | yes, when empty |
| `takeLabel` | `QString` | yes, `"Take"` + count via two binds or one composed string pinned in chrome test |
| `leaveLabel` | `QString` | yes, `"Leave"` + count |
| `leaveOpen` | `bool` | no (user tap) |
| `gapCount` | `int` | yes |
| `gapBanner` | `QString` | yes, `"{n} gaps"` / `"{n} gap"` when `n>0` |
| `travelerLabel` | `QString` | yes, `display_name` or empty |
| `hasOtherTraveler` | `bool` | yes |
| `packState` | `QString` | no (not painted as a sentence; optional glyph later) |
| `canEdit` | `bool` | no. Mirrors `ITripRepository::canEditChecklist()` (**K25**). False locks every check |
| `writeMessage` | `QString` | no. Empty at rest. `The server refused that.` on 401 / 403 (**K18**, check-off rule 9) |
| `lines` | `QAbstractItemModel *` | content |
| `leaveOut` | `QAbstractItemModel *` | content, hidden until `leaveOpen` |
| `gaps` | `QAbstractItemModel *` | standing content |
| `whyLead` / `whyRest` | `QString` | popover, not at rest |
| `fixtureBanner` | `QString` | same fixture banner as Today, for look-lock honesty |

Python `CHROME_BUDGET` (23) counts QML literals + nav + stubs. It does not count ViewModel chrome. `tst_pack_chrome.cpp` counts Pack ViewModel chrome on a zero-gap plan and pins **≤14** (app-spec §8.5). `gap.reason` is a model role (content). `gapBanner` is chrome (`2 gaps`).

Locked chrome literals (ViewModel constants, not QML strings):

- `Take`
- `Leave`
- `gap` / `gaps`
- `No plan on the server.`
- `No items in this plan.`
- `The server refused that.` (`writeMessage`, empty at rest)
- `show the numbers` (popover only)

Item names and reasons are content, not chrome.

### Pack screen

New `D:\projects\tripplanner\client\qml\PackScreen.qml`.

`Destinations.qml` after PR 5:

```qml
{ id: "pack", label: "Pack", stubLine: "", page: "pack" }
```

`AppFrame.qml` Loader: `page === "pack"` → `PackScreen`, `page === "today"` → Today, else stub.

Row layout (compact phone):

```
 [✓]  Navy blazer              8   ?
```

- Leading check is a bind to `packed`. Worn uses the same check, disabled. **`Pack.canEdit` false disables every check on the screen** (**K25**). A read-only checklist is honest; a check that will not stay checked is not.
- `Pack.writeMessage` paints under the list when it is non-empty. It clears on the next successful PATCH.
- Name is `line.name`, max 3 words on the tile (`app-spec.md` §8.5). Engine names in `ITEM_DEFS` already meet that (e.g. `Navy blazer`, `Underwear 01`). If a name has more than 3 words, elide. Do not rewrite it.
- Trailing number is `coverCount`. It replaces the cover sentence.
- `?` is `Skin.ink` at 40% opacity, 24 dp. Not an alert color.
- Tap on the row or `?` opens the why popover. Next tap closes it. Windows hover tooltip (`app-spec.md` §5.1 rule 5) is out of v1.

Leave block: one line `Leave 6`. Expanded list uses the same row chrome without a check.

Gaps: one standing row per gap. Text is `gap.reason` (engine). `?` still present if you want the rest after 12 words.

No garment photograph. No grey placeholder plate required for a checklist row (this is not a content card in the §2.8 sense). Do not invent a silhouette.

### Session attach (both directions, no process singleton)

Both factories keep a static pointer, cleared in the destructor. Attach is idempotent (same channel → no-op).

**Today::create** (unchanged session child):

```cpp
auto *session = new ArtworkSession(viewModel);
session->configureFromEnvironment();
viewModel->setArtworkChannel(session->channel());
viewModel->setCaptionChannel(session->captionChannel());
if (auto *pack = PackViewModel::instanceIfCreated())
    pack->setTripRepository(session->tripRepository());
```

**Pack::create** (live tab order — Today already exists):

```cpp
if (auto *today = TodayViewModel::instanceIfCreated()) {
    if (auto *session = today->findChild<ArtworkSession *>())
        pack->setTripRepository(session->tripRepository());
}
```

`AppFrame.qml:64–68` loads Pack on first visit. Today is tab 0, so Today::create has already run. Pack::create must attach or the screen stays idle for the process.

`--page pack` may construct Pack first. AppFrame holds one Today bind (`Today.fixtureBanner.length >= 0` or equivalent) so Today::create runs in the same load and Today::create attaches Pack.

`delete today` still destroys the session. `createAttachesIdleChannelWhenEnvUnset` still finds that child. Do not add `ArtworkSession::instance()`. Do not parent the session to `qApp`.

### Production seed

Out of this brief. The screen must be correct when `:8091` has no `packing_plans` collection or only empty fixture rows. Ops remains `D:\projects\tripplanner\host\tools\ops-brief07-packing.ps1`.

---

## API / Interface Changes

### Client C++

| File | Change |
|---|---|
| `D:\projects\tripplanner\host\ArtworkTransport.h` | Add `patch` |
| `D:\projects\tripplanner\host\QNetworkArtworkTransport.cpp` | Implement PATCH |
| `D:\projects\tripplanner\host/tests/fake/FakeArtworkTransport.h` | Record PATCH |
| `ITripRepository` header (TDD 01 Phase 3 step 3.1) | New interface. The only data seam `PackViewModel` sees |
| `D:\projects\tripplanner\host\` packing descriptor | New **descriptor**, not a class (**K1**) |
| `D:\projects\tripplanner\host\ArtworkSession.h` / `.cpp` | Expose `tripRepository()` on the same transport. Configure `TP_PACKING_*`. No singleton. |
| `D:\projects\tripplanner\features\today\TodayViewModel.cpp` | Static `instanceIfCreated`. Hand Pack the repository if it exists. Keep `new ArtworkSession(viewModel)`. |
| `D:\projects\tripplanner\client\PackViewModel.h` / `.cpp` | New QML singleton `Pack` |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Add sources + `PackScreen.qml` |

### QML

| File | Change |
|---|---|
| `D:\projects\tripplanner\app\qml\Destinations.qml` | `page: "pack"`, `stubLine: ""` |
| `D:\projects\tripplanner\app\qml\AppFrame.qml` | Load `PackScreen` |
| `D:\projects\tripplanner\client\qml\PackScreen.qml` | New |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | `BIND_RE` adds `Pack`. CHROME / CONTENT names per **K26**. `CHROME_BUDGET` stays 23. |

### Server

One pure-function change. No migration. No new hook. No pack twin change.

| File | Change |
|---|---|
| `D:\projects\tripplanner\host\pb_hooks\packing_validate.js:29-49` | `validatePlanDraft` gains the why-coverage assertion (**K14**): every include line, every `leave_out` entry, and every `gap` carries a non-empty `reason`. It pushes one error per offender, beside the existing `covers_occasion_ids` error. |
| `D:\projects\tripplanner\host\tests\packing\validate.test.js` | **The file already exists.** Add cases, written first: empty `reason` on an include line, on a leave-out, and on a gap; whitespace-only `reason`; a valid plan stays valid. |

No `verify.ps1` include-list edit. `host/pb_hooks/packing_validate.js` is already measured
(generated include list). `host/tests/packing/validate.test.js` is already in the explicit
`$testFiles` list. Server floors stay 99% line and 95% branch. Collection count is
unchanged.

### Env

Shared: `TP_URL`.  
Artwork / captions (unchanged): `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD`.  
Packing (new): `TP_PACKING_EMAIL`, `TP_PACKING_PASSWORD`. No default email. Artwork-client is a hard deny.  
A later Brief 10 member token may call `PackingChannel::setToken` and skip password auth. Not required to merge this brief.

---

## Data Model Changes

None.

Read-only use of:

- `packing_plans.lines` / `leave_out` / `gaps` / `status` / `traveler` / `trip`
- `items.state`
- `users.display_name` via expand

Write:

- `items.state` only, two values, T1 **packing** editor (Kelby or Jill on B). Artwork-client never writes.

---

## Alternatives considered

### A1. Fixture packing list in `escape_day6.json`

| | |
|---|---|
| **Claim** | Look-lock works with no server. |
| **Cost** | Agents would type item names. **Brief 06 K12** no-fake. Production seed is the real list. |
| **Verdict** | **Reject (K12).** Honest empty is the miss path. |

### A2. `packed` bool on `packing_plans.lines`

| | |
|---|---|
| **Claim** | Check-off stays on the plan row. One GET. |
| **Cost** | Rewrites plan JSON. **Brief 07 K10** sets `user_edited` and freezes the engine. Merge would need a new carve-out. |
| **Verdict** | **Reject (K9).** |

### A3. New `packing_checks` collection

| | |
|---|---|
| **Claim** | Multi-trip clean. |
| **Cost** | Migration, rules, isolation tests, collection count. Escape is one trip. |
| **Verdict** | **Reject for v1 (K23).** Revisit when a second trip exists. |

### A4. On-device `recommendPacking`

| | |
|---|---|
| **Claim** | Works with no seed. |
| **Cost** | Needs occasions, climate, full library. Brief 07 keeps the engine on the server. Agents still must not invent names. |
| **Verdict** | **Reject.** |

### A5. Second `QNetworkAccessManager` outside `artwork/`

| | |
|---|---|
| **Claim** | Packing is not art. |
| **Cost** | `verify-ui.ps1` fails `QNetwork` outside `host/`. Two logins. |
| **Verdict** | **Reject (K1).** |

### A6. Put `artwork-client` on Scope B

| | |
|---|---|
| **Claim** | One login for postcards and packing. |
| **Cost** | Every device with `TP_ARTWORK_PASSWORD` lists couple wardrobe. Brief 07 **K3**. |
| **Verdict** | **Reject (K4, K25).** |

### A7. Photo grid now

| | |
|---|---|
| **Claim** | Matches app-spec §8.5. |
| **Cost** | `items` has no file. Placeholders would be fake product images. |
| **Verdict** | **Defer (K16).** Checklist first. |

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| Scope B wardrobe list leaks to Clint | **High** | **K5.** Trip filter only. T1 list. Never `getOne`. Script Clint packing identity: 200 `[]`, zero item GET/PATCH. |
| Artwork-client lists or PATCHes Scope B | **High** | **K4 / K25.** Deny that email. Do not add the user to B. Tests: zero `packing_plans` / `items` calls. |
| Every device with `TP_ARTWORK_PASSWORD` reads wardrobe | **High** | Packing uses `TP_PACKING_*`. Clint's build must not carry Kelby/Jill packing env (ops). T1 still binds the server. |
| Client sends `scope = Scope A` | **High** | **K5.** No scope in the query. |
| Check-off writes `user_edited` | Medium | **K9.** PATCH `items` only. Test asserts no `packing_plans` PATCH. |
| A member who is not an editor taps and the row reverts with no message | Medium | **K25** write gate on editors, plus the visible refusal of **K18**. Not a data leak; a broken control that reads as one. |
| Item names in push | Medium | **K22.** |
| Neckline data in last-good | **High** if present | **Brief 07 K23.** Channel does not read `attribute_packs`. |
| Token on disk | Medium | In-memory only. Last-good is plan JSON, per packing user. |
| Idle or Clint paints Kelby's last-good | **High** | **K11.** Per-email file. Empty email and artwork-client do not read disk. Mismatched email is a miss. |
| Optimistic check-off of another traveler's item | Medium | `setPacked` only accepts an `item_id` on the selected plan's include lines. |

Threat model in one line: a **wardrobe-scope member** may read visible traveler plans, a **wardrobe-scope editor** may toggle `items.state` on include lines, artwork-client and Scope A-only users stay idle, and Clint does not see B rows.

The client gates are affordances. The server is the authority on both halves: T1 `listRule` is
members, and T1 `updateRule` is editors (`D:\projects\tripplanner\host\pb_hooks\collection_rules.js:16-22`).
A client check that disagrees with the server is a user-interface defect, never a hole.

---

## Observability

| Signal | Where |
|---|---|
| Channel state | `Pack.packState`, `PackingChannel::lastError` |
| Isolation | Existing server tests 24–26. New client tests with empty / 403 scripts |
| Why-coverage | `tst_pack_view_model.cpp` fails on empty `reason` |
| Word budget | `word_budget_check.py` + `tst_pack_chrome.cpp` |
| No-network | `verify-ui.ps1` unchanged allow list (`host/` + `tst_artwork_channel`) |
| Last-good | One file per sanitized packing email. One trip, two plans, ~30 lines. A few tens of KB |

Latency target: list + item GET < 2 s on tailnet. PATCH < 1 s. Offline path is disk only.

Do not log item names at `info`. Log trip id, traveler id, HTTP status, and patch count.

---

## Rollout plan

1. Land PRs 1–5. Each leaves `verify-ui.ps1` green. Server `verify.ps1` stays green with no collection-count change.
2. Empty URL keeps look-lock on honest empty. No feature flag in QML.
3. When Brief 10 supplies `trip` id, `PackViewModel` calls `setTripId`.
4. When Kelby runs `ops-brief07-packing.ps1` on `:8091`, the next `ensurePack` fills the list.
5. No FCM change.

### Rollback

- Client: revert `Destinations.qml` to the stub, or keep `PackScreen` on empty. Last-good delete is enough to blank the list.
- Transport `patch`: keep the method; unused is harmless.
- Server: revert the why-coverage assertion in `validatePlanDraft` (**K14**). No migration, no rule, no collection. A revert is one function body and its cases.
- Bad check-off: PATCH `state` back to `owned`.

---

## Test plan by seam

Every new C++ test joins `D:\projects\tripplanner\client\tests\CMakeLists.txt`. No live `:8091`.

### Seam 1 — transport PATCH (`tst_artwork_channel.cpp` loopback + Fake)

| Case | Kind | Expect |
|---|---|---|
| PATCH 200 JSON with Content-Type | expected | Body parsed. Header is JSON |
| PATCH 401 / 403 / 404 | error | Status recorded. No throw |
| PATCH 500 | error | Status 500. No throw |
| No listener | error | Status 0 |
| GET/POST tests unchanged | expected | Artwork + caption still green |

### Seam 2 — list and isolation (`tst_packing_channel.cpp`)

| Case | Kind | Expect |
|---|---|---|
| Kelby packing creds + wardrobe scope + two B plans | expected | Both rows. Query has no `scope` |
| Empty `TP_PACKING_EMAIL` | expected | `idle`. Zero packing HTTP |
| Email `artwork-client@tripplanner.local` | expected | `idle`. Auth optional. **Zero** `/packing_plans/` or `/items/` calls |
| `TP_ARTWORK_*` set, packing env empty | expected | Artwork still works. Pack idle |
| Scopes without `wardrobe` | expected | After scopes GET, idle. No packing_plans GET |
| Wardrobe **member** who is not an **editor** | expected | Plans list and paint. `canEditChecklist()` is **false**. Zero item PATCH |
| Wardrobe **editor** | expected | `canEditChecklist()` is **true**. Check-off allowed |
| Fake that never replies | boundary | `ensurePack` returns before any reply. Last-good stays painted. No nested event loop |
| Eligible 200 empty items | expected | `empty`. Cache cleared for that trip |
| Empty URL or empty trip | expected | `idle`. Zero HTTP |
| Status 0 | error | `offline`. Last-good kept |
| 403 list | error | `failed`. Last-good kept. No `getOne` |
| 404 collection | error | `empty` |
| Clint packing identity, T1 empty list | expected | Honest empty. No item GET. No `getOne` |
| `getOne` never called | boundary | Scan `FakeArtworkTransport::calls()` |
| `archived` only | edge | Treated as empty |
| Expand missing | edge | Label empty. Plans still show |

### Seam 3 — last-good (`tst_packing_channel.cpp`)

| Case | Kind | Expect |
|---|---|---|
| Same email, 200 then offline (same process) | expected | That email's rows stay |
| Same email, 200 empty after a cache hit | expected | Empty. That email's file cleared for the trip |
| Other trip id, same email | edge | Do not show the old trip's lines |
| Last-good from email A, then artwork-client | expected | Idle. `plans()` empty. File not read. No B lines |
| Last-good from email A, then email B | expected | No A lines. B has no file yet |
| Empty packing email with email A file on disk | expected | Idle. File not read |
| **Restart:** prior 200 for email A, new channel, auth status 0, same email | expected | A's lines paint from last-good. No user id required |
| Restart, auth status 0, artwork-client or empty email | expected | Idle. A's file unread |
| Corrupt JSON | error | Empty. No crash |

### Seam 4 — check-off (`tst_packing_channel.cpp`)

| Case | Kind | Expect |
|---|---|---|
| `owned` → PATCH `packed` | expected | 200. State map updates |
| `packed` → PATCH `owned` | expected | Uncheck |
| `worn` tap | edge | No HTTP |
| `to_buy` tap | edge | No HTTP |
| Item not on selected lines | error | No HTTP |
| 401 / 403 PATCH | error | Revert optimistic state **and** emit `writeRefused`. `writeMessage` is `The server refused that.` |
| 404 / 0 PATCH | error | Revert optimistic state. No message |
| `canEditChecklist()` false, then `setPacked` | error | No PATCH. No optimistic state. No pending row |
| Successful PATCH after a refusal | expected | `writeMessage` empty again |
| 500 PATCH | error | Keep `pendingPatches`. Retry on next `ensurePack` |
| Offline PATCH | edge | `pendingPatches` stored. Flushed on next `ensurePack` |
| Artwork-client `setPacked` | error | No PATCH |
| No `packing_plans` PATCH in `calls()` | boundary | Fail if present |
| Body is only `state` | expected | Parse recorded JSON |

### Seam 5 — ViewModel (`tst_pack_view_model.cpp`)

| Case | Kind | Expect |
|---|---|---|
| Include lines bind name, count, packed | expected | |
| Empty reason | error | `?` hidden. The client paints nothing and invents nothing. The gate lives on the server (**K14**) |
| `canEdit` false | expected | Every check disabled. QML tap is a no-op |
| `writeMessage` at rest | expected | Empty. Not counted by `tst_pack_chrome` |
| `PackViewModel.h` grep | boundary | No `QNetwork`, no `PackingChannel`, no `AssetChannel`. Only `ITripRepository` |
| Fake repository that never replies | boundary | First paint is last-good, on the same call |
| Reason 20 words | expected | `whyLead` 12 words. `whyRest` the rest |
| Leave collapsed | expected | `leaveOpen false`. Count visible |
| Two gaps | expected | Two standing rows. Banner `2 gaps` |
| Traveler switch | expected | Other plan's lines. No name literals in QML |

### Seam 6 — chrome and QML (`tst_pack_chrome.cpp`, `word_budget_check.py`)

| Case | Kind | Expect |
|---|---|---|
| Zero-gap plan at rest | expected | `tst_pack_chrome` ≤ 14 chrome words. Names and `gap.reason` excluded |
| `text: Pack.emptyLine` | expected | `BIND_RE` matches. Unknown `Pack.foo` fails the Python gate |
| Stub line gone | expected | Pack `stubLine` empty. `CHROME_BUDGET` still **23** |
| Standing gaps | expected | `gap.reason` is CONTENT. Does not move the 23 budget |
| QML has no `http://` / `:8091` | expected | `verify-ui.ps1` |

### Seam 0 — server why-coverage (`host/tests/packing/validate.test.js`, existing file)

Written first. `validatePlanDraft` is pure, so these cases need no server.

| Case | Kind | Expect |
|---|---|---|
| Valid plan, every `reason` non-empty | expected | `ok: true`, `errors: []` |
| Include line with `reason: ""` | error | `ok: false`, one error naming the line |
| Include line with a whitespace-only `reason` | error | `ok: false`. Trim before the test |
| `leave_out` entry with an empty `reason` | error | `ok: false` |
| `gap` with an empty `reason` | error | `ok: false` |
| Two offenders | edge | Two errors, one per offender |
| `throwIfInvalid` with an empty `reason` | error | Throws, message names the line |
| Excluded line with an empty `reason` | edge | Skipped, same as the `covers_occasion_ids` check |
| Empty `lines` | edge | `ok: true`. No line, no claim |

### Seam 7 — session attach (`tst_today_view_model.cpp`)

| Case | Kind | Expect |
|---|---|---|
| `createAttachesIdleChannelWhenEnvUnset` | expected | `findChild<ArtworkSession *>()` still works. `delete today` destroys it |
| Today still configures artwork + caption | expected | Existing tests green |
| **Today-then-Pack** (live order) | expected | `Pack::create` after `Today::create`. Shared transport. Pack is not idle for lack of attach |
| Pack-then-Today | expected | `Today::create` attaches the existing Pack. Same transport |
| Second attach of the same channel | expected | No-op |
| `configureFromEnvironment` twice with URL unset | expected | Packing stays idle. No leftover artwork token on packing |

---

## Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

No change. `host/tests/packing/validate.test.js` is already in the explicit `$testFiles` list
and `host/pb_hooks/packing_validate.js` is already measured (generated include list).
**K14** adds cases to that file, not a new file. Collection count unchanged. No migration.

### `D:\projects\tripplanner\tools\verify-ui.ps1`

1. Keep the live no-network greps. `PackingChannel` sits under `src\artwork\`. `PackViewModel.cpp` must not match `QNetwork`.
2. Allow `PackScreen.qml` in the QML module (CMake `QML_FILES`).
3. Change `BIND_RE` to `(Today|LeaveBy|Pack)`. Add the **K26** CHROME and CONTENT names. Keep `CHROME_BUDGET` 23.
4. Add `tst_packing_channel` / `tst_pack_view_model` / `tst_pack_chrome` to the test CMake list.
5. Loopback PATCH can live in existing `tst_artwork_channel` (already allowed `Qt6::Network`).
6. Env loader test: `TP_PACKING_*` empty → pack idle even when `TP_ARTWORK_*` is set. Artwork-client email on packing → idle.

---

## Open questions

Document defaults. Kelby may overrule.

| # | Question | Default |
|---|---|---|
| **Q1** | Run production packing seed in this brief? | **No.** Honest empty until Brief 07 ops. |
| **Q2** | Photo grid in v1? | **No (K16).** |
| **Q3** | Queue check-off while offline? | **Yes (K18).** `pendingPatches` in last-good. |
| **Q4** | Default traveler? | Packing auth user match, else first id (**K8**). |
| **Q5** | Generic `send(verb)` instead of `patch()`? | **No.** Add `patch` only (**K10**). |
| **Q6** | Put artwork-client on Scope B? | **No.** Locked. |

No question blocks PR 1.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| `:8091` has no 009 / no seed | **High** for usefulness, **Low** for honesty | **K12.** Screen is done when empty is honest. Seed is ops. |
| Brief 10 trip id late | Medium | **K6.** Channel is testable with a setter. Pack stays empty until set. |
| `user_edited` freeze by mistake | **High** | **K9.** Test forbids `packing_plans` PATCH. |
| Isolation bug via `getOne` | **High** | **K5.** Call scan. |
| A wardrobe member who is not an editor taps and the row silently reverts | **High** | **K25** editor write gate plus a visible refusal. Seam 2 and Seam 4 pin both. The reference fixture hides the case, so the tests script an editors list that excludes one member. |
| Up to 20 seconds of frozen interface on a dead radio mid-Atlantic | **High** | **K1** asynchronous transport. "First paint never waits." A fake that never replies must still paint last-good. |
| `pendingPatches` grows into a second sync engine | **High** | **K18.** Interim, replaced by TDD 01 Phase 3 step 3.6. A test pins the file shape to `{itemId, state}` pairs. |
| A third hand-written channel class beside `ArtworkChannel` | **High** | **K1** descriptor. TDD 01 §4 I3. Phase 3 step 3.3 would merge it out again. |
| A server invariant guarded only by a client test | Medium | **K14.** The assertion lives in `validatePlanDraft`. Seam 0. |
| Process singleton breaks `findChild` | **High** | **K3.** Session stays a Today child. |
| Word budget after stub removal + new literals | Medium | **K26** regex + names. `CHROME_BUDGET` 23. Pin `tst_pack_chrome` ≤14. |
| Artwork-client used for packing | **High** | **K4 / K25.** Deny list + env split. |
| Engine reason > 12 words | Low | Split, do not rewrite (**K13**). |
| `items.state` vs a second future trip | Medium | Named in K9. Out of scope. |
| Artwork editor is not a traveler | Closed | That identity is idle (**K25**). |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

### PR 1 — Transport PATCH

- **Title:** Add PATCH to ArtworkTransport
- **Files:** `D:\projects\tripplanner\host\ArtworkTransport.h`; `D:\projects\tripplanner\host\QNetworkArtworkTransport.h`; `D:\projects\tripplanner\host\QNetworkArtworkTransport.cpp`; `D:\projects\tripplanner\host/tests/fake/FakeArtworkTransport.h`; `D:\projects\tripplanner\host/tests/tst_artwork_channel.cpp`
- **Depends on:** none
- **Changes:** New `patch` virtual. Fake records it. Loopback PATCH 200 / 401 / 403 / 500 / 0. PATCH sends `Content-Type: application/json`. Artwork GET/POST cases stay green. No packing types. No QML.

### PR 2 — packing descriptor, read and last-good

- **Title:** Add the packing descriptor, its list, and the last-good cache
- **Depends also on:** **TDD 01 Phase 3 step 3.2** for the asynchronous transport, and **step 3.3** for `AssetChannel`. If PR 2 must land first, it still ships a descriptor and asynchronous calls; it does not ship a third channel class.
- **Files:** the packing descriptor under `D:\projects\tripplanner\host\`; the `ITripRepository` header; `D:\projects\tripplanner\host\ArtworkSession.h`; `D:\projects\tripplanner\host\ArtworkSession.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.cpp`; `D:\projects\tripplanner\client\tests\tst_packing_channel.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`
- **Depends on:** PR 1 (links). Does not need PATCH behavior.
- **Changes:** `PackingChannel` on the existing Today-owned session. `configureFromEnvironment` reads `TP_PACKING_*`. **K25** eligibility. `setTripId`, `ensurePack`, last-good **per sanitized `TP_PACKING_EMAIL`** (Seam 3, including restart + status 0). Isolation cases including artwork-client idle (no last-good read). Both-direction attach lands with the ViewModel factories in PR 4; this PR tests the channel cache only. Header has **no** `setPacked`. No QML. No item PATCH.

### PR 3 — Check-off write

- **Title:** Check off packing lines via items.state
- **Files:** `D:\projects\tripplanner\host\PackingChannel.h`; `D:\projects\tripplanner\host\PackingChannel.cpp`; `D:\projects\tripplanner\client\tests\tst_packing_channel.cpp`
- **Depends on:** PR 2
- **Changes:** Declare and implement `setPacked` (not in the PR 2 header). Seam 4. Optimistic + `pendingPatches`. 401/403/404/0 revert. 5xx retry. Worn / to_buy / foreign id / artwork-client are no-ops. Assert zero `packing_plans` PATCH.

### PR 4 — PackViewModel and why-coverage

- **Title:** Add PackViewModel on ITripRepository, and enforce why-coverage on the server
- **Files:** `D:\projects\tripplanner\client\PackViewModel.h`; `D:\projects\tripplanner\client\PackViewModel.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.h`; `D:\projects\tripplanner\features\today\TodayViewModel.cpp`; `D:\projects\tripplanner\client\tests\tst_pack_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_pack_chrome.cpp`; `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp`; `D:\projects\tripplanner\client\tools\word_budget_check.py`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\host\pb_hooks\packing_validate.js`; `D:\projects\tripplanner\host\tests\packing\validate.test.js` (existing file, new cases)
- **Depends on:** PR 2 (reads). PR 3 for `setPacked` bind. **TDD 01 Phase 3 step 3.1** for `ITripRepository`.
- **Changes:** `QML_NAMED_ELEMENT(Pack)` + `QML_SINGLETON` + `create()` / `instanceIfCreated()`. `setTripRepository` is the only data seam; `PackViewModel.h` names no channel type. **K3** both-direction hand-off. Seam 7 Today-then-Pack. Models for lines / leave / gaps. 12-word split. `canEdit` and `writeMessage` (**K25**, **K18**). **K26** `BIND_RE` + CHROME/CONTENT names. `CHROME_BUDGET` 23. `tst_pack_chrome` ≤14 on a zero-gap plan. `gap.reason` is content. **Server half (Seam 0):** `validatePlanDraft` rejects an empty `reason`; tests written first; the file joins the `verify.ps1` list. Both gates green. No `PackScreen.qml` yet. `PackViewModel.cpp` has no `QNetwork`. No Windows hover.

### PR 5 — Pack screen and Destinations

- **Title:** Replace the Pack stub with PackScreen
- **Files:** `D:\projects\tripplanner\client\qml\PackScreen.qml`; `D:\projects\tripplanner\app\qml\Destinations.qml`; `D:\projects\tripplanner\app\qml\AppFrame.qml`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tools\word_budget_check.py`
- **Depends on:** PR 4. Live trip id from Brief 10 when that setter is wired; until then `--page pack` shows last-good or honest empty.
- **Changes:** Bind-only QML. Clear stubLine. Nav label `Pack` stays. No Network in QML. Look-lock `--page pack`.

PRs 1–4 do not need Brief 10. PR 5 is usable without it (empty / last-good). Wiring `setTripId` from Brief 10 is a one-call follow in the Brief 10 or Brief 17 last commit. It is not a sixth PR if Brief 10 already exposes the id; if not, Brief 10 adds the call.

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-07-packing-recommender.md` | Engine, K3/K10/K18/K21, plan JSON |
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Transport, env, last-good spirit |
| `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` | Header shape, CaptionChannel reuse |
| `D:\projects\tripplanner\docs\access-control-contract.md` | `packing_plans` T1 |
| `D:\projects\tripplanner\docs\app-spec.md` §5.1, §8.5, A07 | Why, word budget, phone checklist |
| `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 | Wave order; trip id from Brief 10; shared locks |
| `D:\projects\tripplanner\host\pb_hooks\packing_lib.js` | Pure engine |
| `D:\projects\tripplanner\host\pb_hooks\packing_stages.js` | Line + reason shape |
| `D:\projects\tripplanner\host\pb_migrations\009_packing_plans.js` | Schema |
| `D:\projects\tripplanner\host\pb_migrations\002_collections.js` | `items.state` |
| `D:\projects\tripplanner\app\qml\Destinations.qml` | Stale stub |
| `D:\projects\tripplanner\host\ArtworkTransport.h` | GET/POST to extend |
| `D:\projects\tripplanner\host\CaptionChannel.h` | Channel shape to copy |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | Chrome allow list |
| `D:\projects\tripplanner\host\tests\access\isolation.test.js` | Tests 24–26 |
| `D:\projects\tripplanner\host\tools\seed-escape-packing.mjs` | Ops seed, not this brief |
| `D:\projects\tripplanner\host\tools\seed-artwork-client.mjs` | Artwork-client is trip Scope A only |

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-14 | Initial draft. Thin PackingChannel. Check-off via `items.state`. Honest empty. Why-coverage on engine reasons. Five independently mergeable PRs. |
| 1 | 2026-08-14 | Review. Packing identity is `TP_PACKING_*`, not artwork-client (**K4**, **K25**). Session stays a Today child (**K3**). `BIND_RE` adds Pack; `CHROME_BUDGET` 23; `gap.reason` is content (**K26**). PATCH Content-Type; 401 revert; 5xx retry. Cite Brief 07 overview / K10 / K21. Drop poll. `setPacked` in PR 3. QML singleton macros locked. Hover out of v1. |
| 2 | 2026-08-14 | Attach both ways: Today::create if Pack exists; Pack::create to Today's session. Seam 7 Today-then-Pack. Last-good file is `last-good-{packingUserId}.json`. Idle does not read last-good. Never paint another user's Scope B plan. |
| 3 | 2026-08-14 | Last-good keyed by sanitized `TP_PACKING_EMAIL` (known before auth). Restart + auth status 0 still paints that email's file. Empty email and artwork-client stay idle and do not open disk. |
| 4 | 2026-08-14 | Architecture pass against TDD 01. This brief is the **first consumer of `ITripRepository`** (Phase 3 step 3.1): `PackViewModel` holds the interface, and the packing descriptor is one implementation behind it. That is the cheapest correction the brief review found. **K1**: no `PackingChannel` class; packing is a descriptor on the one `AssetChannel` (invariant I3), and every call is asynchronous (step 3.2). New section "First paint never waits" prices the old blocking path at up to 20 seconds. **K25**: the write gate is **editors**, not members, because T1's `updateRule` is `scope.editors.id ?= @request.auth.id` (`collection_rules.js:16-22`); a client permission check is an affordance and never a security claim; a 403 paints `The server refused that.` **K18**: `pendingPatches` is interim and Phase 3 step 3.6 replaces it. **K14**: why-coverage moves server-side into `validatePlanDraft` (`packing_validate.js:29-49`), with Seam 0 written first. |

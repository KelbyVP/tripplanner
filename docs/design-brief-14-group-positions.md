# Design: Brief 14 — Group Positions (Leave-by YOUR GROUP)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 14 — group positions on Leave-by |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Built on `brief-14/group-positions` (`d010b01`, `888ac98`, `5acf426`). Production has migration `016` and an empty `checkins` collection. Not merged to `master`. |
| **Depends on** | Briefs 01–05, 06, 06b, 07–09 in tree. **Brief 13** Leave-by page and slack ladder (design in the same pass). Brief 10 snapshot ids if present; otherwise the live `days` list. Does not depend on Briefs 15–18. **TDD 01 Phase 1 step 1.2** is a hard dependency of PR 1; see the dependency note below. **TDD 01 Phase 3 steps 3.1 to 3.3** own the client seam this brief consumes. |
| **Immediate use** | The Leave-by card titled `YOUR GROUP`. Fixture fields `groupTitle` and `groupRows[].dot` / `groupRows[].line`. |
| **Generation host** | None. Agents do not author group lines. There is no writer and no image job. |
| **Numbering** | This brief is **14**. Cross-brief references use the full form, for example **Brief 06b K1** or **Brief 09 K20**. |

This document locks Leave-by group rows once they stop being two fixture lines. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K26** below are **Brief 14** decisions.

---

## Overview

Leave-by paints a `YOUR GROUP` card from two fixture rows in `D:\projects\tripplanner\client\fixtures\escape_day6.json`: `Kelby · near you` (`dot: ok`) and `Clint & Dawnell · 25 min out` (`dot: warn`). `LeaveByViewModel::refreshGroupRows()` at `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp:75` copies those rows and derives `behind` from `dot == warn|alert`. There is no live location, no check-in, and no server collection for party state.

This brief replaces that fake list with an honest v1: **opt-in check-in plus a copy of the tap-time slack number**. It does not stream GPS. It does not compute walk time (Brief 13 owns that). It does not invent people who have not shared, and it does not register devices. `TodayViewModel::create` still owns the one `ArtworkSession`. Leave-by attaches that session in both create orders. `GroupChannel` stays idle unless that session user has a `travelers` row and is not `artwork-client@tripplanner.local`. Fixture people paint only when `TP_URL` is empty. Listed-unknown and idle service user paint **zero** rows, so first paint never flashes `Kelby · near you`.

### Hard dependency: PocketBase `created` on `checkins`

**PR 1 cannot work until TDD 01 Phase 1 step 1.2 lands.** `define()` adds no `created` and no
`updated` autodate field today. Only `artworks` carries them, and an admin edit put them there.
TDD 01 gap C3 records this.

Four decisions in this brief read `created`:

- **K5** dates a row by PocketBase `created`.
- **K6** picks the latest row per `created_by` by `created`.
- **K12** measures staleness at 45 minutes and drops at 4 hours.
- The index `idx_checkins_trip_created` and the list `sort=-created` both name the column.

Without the autodate field every one of those reads an empty value. The card would then paint
every historical tap at once. PR 1 lands after step 1.2, and a Seam 1 case asserts that a fresh
`checkins` row carries a non-empty `created`.

**Migration number.** TDD 01 §8 gives migration 012 to the autodate fields of step 1.2. This
brief renumbers its own migration to the next free number after that one. The file below is
written as `012_checkins.js`; read it as the renumbered file.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Fixture | `D:\projects\tripplanner\client\fixtures\escape_day6.json:107–117`. Halifax only. `groupTitle: "YOUR GROUP"`. Two rows, names typed by the fixture author. No `trip` / `day` / `scope` ids. |
| ViewModel | `LeaveByViewModel::refreshGroupRows()`. `behind = (dot == "warn" \|\| dot == "alert")`. Dot colour is `Skin.warn` or `Skin.navy`. No live source. |
| QML | `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml:169–216`. Always paints the card. Title plus `Repeater` on `LeaveBy.groupRows`. QML computes nothing. |
| Tests | `D:\projects\tripplanner\client\tests\tst_leave_by_view_model.cpp` pins two rows, `behind`, and empty-without-fixture. `tst_hero_chrome.cpp:61–76` pins Leave-by chrome at **64** words and already counts `groupTitle`. Row `line` is not chrome. |
| Slack ladder | Brief 13. `LeaveByViewModel::borderState()` today: `>= 30` ok, `0..29` warn, `< 0` alert (`LeaveByViewModel.cpp:217–225`). Group `dot` must reuse that ladder. This brief does not change the thresholds. |
| Clock / walk | Brief 13. `leaveBy`, `travelMeta`, `slackMinutes`, `journeyProgress`. Do not redesign. |
| Day lookup already in tree | `ArtworkChannel::ensurePostcard()` lists `days` by `country` + `port_name` (`D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp:279–308`). `CaptionChannel` lists `days` by `date ~ yyyy-MM-dd` (`D:\projects\tripplanner\client\src\artwork\CaptionChannel.cpp:237–264`). Both copy `id` and `scope`. Days carry `trip` (`D:\projects\tripplanner\pb\pb_migrations\002_collections.js:66–67`). |
| `devices` | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:16–26`. T4. Fields: `user`, `label`, `platform`. Owner sees own devices only (`docs\access-control-contract.md:154`). No registration flow. App-spec §3.5 (passwordless join codes) is leftover A01 and is out of Briefs 10–18 (TDD standing client rule until Phase 3 step 3.6). |
| Channel | `ArtworkTransport` GET/POST only (`D:\projects\tripplanner\client\src\artwork\ArtworkTransport.h`). `ArtworkSession::configureFromEnvironment()` at `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp:30–54` uses one `TP_ARTWORK_EMAIL`. Empty email becomes `artwork-client@tripplanner.local`. `CaptionChannel` sits beside `ArtworkChannel`. No second Network stack. |
| Identity | Four seed users (`kelby`, `jill`, `clint`, `dawnell`) in `D:\projects\tripplanner\tests\fixtures\reference-trip.js`. `users.display_name` and `visible_peers` from `D:\projects\tripplanner\pb\pb_migrations\001_access_spine.js`. Service user `artwork-client@tripplanner.local` is a Scope A **member and editor** (`D:\projects\tripplanner\tools\seed-artwork-client.mjs`). T2 `listRule` is membership (`D:\projects\tripplanner\pb\pb_hooks\collection_rules.js:23–28`), so that user can list every Scope A check-in. |
| AFTER_WRITE | `denorm.pb.js:63` calls `runAfterWriteChecks(e.app, name, e.record)`. PocketBase drops unknown fields. `scope_lib.requestBody` (`D:\projects\tripplanner\pb\pb_hooks\scope_lib.js:70–77`) is the only place that sees a smuggled `coords` key. |
| Scopes | Spec §2.1: Scope A trip (all four), B Kelby & Jill, C Clint & Dawnell, D Kelby, E Jill. Clint never reads Scope B. |

### What the product asked for

`docs\product-spec.md` §6.4: group-aware leave-by; the group view shows who is furthest out. Escalation “well past” alerts the party **with the user’s position**. §12: live party view on a port day.

`docs\app-spec.md` §6.2: “The group strip at the foot shows each party member’s slack, sorted with the least first.”

The fixture line `25 min out` matches the Brief 13 warn band (`slack < 30`), not a GPS distance. The strip is a **slack list**, not a map of people.

### Pain this brief closes

1. The card names real people from a JSON file. That is fake live state.
2. Agents must not type those lines.
3. Coordinates on the server are a leak surface. Spec §10.7 / HANDOFF §5.8 default-deny is the media law; this brief does not redefine it for slack.
4. `devices` is T4. Other travelers cannot read a device row. GPS-on-`devices` cannot be the share surface.

### What this is not

Brief 13: leave-by clock, walk math, slack ladder, `hasLeaveBy`, the Start-back control if that brief adds one. Brief 06b / 09: artwork and caption channels. App-spec §3.5: device join codes. A06: full offline routing and live maps. Push text that names a person or a place.

---

## Goals and non-goals

### Goals

1. **An honest group card.** Every painted row is a last-good check-in from a traveler in the visible trip scope, or the fixture miss path before a traveler list has succeeded.
2. **Opt-in share.** No row until the traveler taps. The tap is consent to the chosen scope. That is not T4 default-deny.
3. **Slack, not coordinates.** A check-in may copy `LeaveByViewModel::slackMinutes()` at tap time. It must not store lat/lon.
4. **Hide-empty.** After a **traveler** list that yields zero live rows, the card is gone. Never resurrect fixture people. First paint: listed unknown or idle service user → zero rows. Fixture people only when `TP_URL` is empty.
5. **Reuse the 06b transport.** GET + POST only. No Network in QML. No second `QNetworkAccessManager`.
6. **One session, traveler actor.** The process has one `ArtworkSession`. `GroupChannel` stays idle unless that user has a `travelers` row and is not the artwork-client service user.
7. **No device registration.** Prove group works without `devices` rows.
8. **Last-good cache of raw check-ins.** Offline Leave-by still shows the last successful traveler list. A failed poll does not blank the card. The cache never stores fixture `line` values.
9. **Gate coverage.** Every seam: expected, edge, error. Server 99% line / 95% branch. Client gate separate.

### Non-goals

- Live GPS, walk-time-to-pier from another phone, or offline routing.
- A change to the leave-by clock, subtraction sheet, or slack thresholds.
- Full A01 registration, join codes, key store, or a `devices` write path.
- A second env identity (`TP_GROUP_EMAIL`) or a second login in one process.
- `ArtworkSession::instance()` / a process singleton. That would break `today->findChild<ArtworkSession *>()` in `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp:1092`.
- A SQLite store, general sync, or Windows installer.
- Couple-collapse that reads Scope C from a Scope A member (Kelby cannot list Scope C).
- Push bodies that contain a name, a slack number, or a position. Notices stay generic.
- Agent-authored `groupRows[].line` in the fixture (leave the existing Halifax stand-in; do not write new ones).
- PATCH or DELETE on `ArtworkTransport`.
- A map pin per traveler.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **v1 is opt-in check-in + tap-time slack. Not live GPS.** Options (a) and (c) lose. Option (d) auto-publish loses. | App-spec §6.2 is a slack strip. Spec §6.4 offline GPS is **your** leave-by (Brief 13), not a share of coordinates. Cellular data abroad is the normal miss. Coordinates are more sensitive than a slack number. |
| **K2** | **New collection `checkins`, template T2.** Contract §10 answers: (1) trip Scope A in v1 UI; couple scope is legal later, not painted; (2) any member creates; (3) author-only edit; (4) the tap is consent to that scope — after POST every member may list the row **and its history**; T4 is rejected because peers cannot read it and the strip would vanish; this is **not** T4 default-deny and this brief does not redefine that term; (5) no reference-data route. Not a field on `devices`. Not T1 (any editor could forge Jill). | T2 is the share surface. `created_by` is server-set (`contract` §6.3). `stopped` hides the card only. History stays listable. No DELETE (transport has none). |
| **K3** | **`checkins` is not in `PARENT_OF`. The check splits in two by hook family.** Client supplies `scope`. The **security half** requires `scope.trip` equal to `checkins.trip`, optional `day.trip` equal to `checkins.trip`, a `travelers` row with `user = created_by` whose `user` is a **member of `checkins.scope`**, and `users.email` of `created_by` **not** equal to `artwork-client@tripplanner.local` (`DEFAULT_ARTWORK_EMAIL` in `D:\projects\tripplanner\tools\seed-artwork-client-lib.mjs`). That half runs on the **model-level** hooks of TDD 01 Phase 1 step 1.1, so `app.save()` cannot skip it. The **request half** rejects a body key `lat`, `lon`, or `coords`. That half stays on a request hook, because `requestBody(e)` does not exist on a model hook. See the hook split below. | Same non-parent path as outfits / artworks / captions. A service user who first creates a `travelers` row for itself still 400s. Pin that case. TDD 01 §5 I1 shows that `app.save()` skips every `*Request` hook, so a membership gate on a request hook is not enforcement. TDD 01 §6.1 keeps a body validator on a request hook, because the body is not visible to a model hook. |
| **K4** | **Do not write `devices` and do not build A01 registration.** Group uses the existing `ArtworkSession` user. | `devices` is T4 — peers cannot read it. Join codes are leftover A01. |
| **K5** | **No coordinates column and no `ship_time`.** Schema has `status`, optional `slack_minutes`, `trip`, optional `day`. No `lat`, `lon`, `coords`, `line`, `name`, or `ship_time`. Age uses PocketBase `created`. **That field is a hard dependency on TDD 01 Phase 1 step 1.2**; see the dependency note above. Do not add a hand-written `created_at` column instead. | A column that does not exist cannot leak. Brief 13 owns the painted clock. One timestamp source for all 33 collections is what step 1.2 delivers, and sync needs it too (TDD 01 gap C3). |
| **K6** | **Append-only POST.** Each tap inserts a row. Latest `created` per `created_by` wins. Status `stopped` omits that traveler from the card. History remains listable. No PATCH. No DELETE. | `ArtworkTransport` is GET/POST (`ArtworkTransport.h:20–22`). Do not grow the 06b seam. Retract is card-hide, not erase. |
| **K7** | **`status` enum:** `still_out`, `heading_back`, `at_pier`, `stopped`. | Four verbs. Not a free string. Not agent copy. |
| **K8** | **`slack_minutes` is a copy of Brief 13’s number at tap time.** This brief does not recompute walk. Missing slack is legal. `still_out` without a number paints `still out` / `ok`. | Walk math stays in Brief 13. Publishing “what my phone showed” is honest even while Brief 13 slack is still fixture-backed. |
| **K9** | **`dot` on the client reuses `ladderOf(int)`** — the free function in `client/src/leaveby/LeaveByEngine.h`, beside the `kCalmFromMin` constant it reads — on the stored `slack_minutes`. Brief 13 PR 3 deleted the two hand-copied threshold blocks this row used to cite in `LeaveByViewModel`; `borderState()` now routes through `ladderOf` like everything else, and a structural test fails on a threshold literal reappearing in the painter. Call `ladderOf` directly and do not go through a ViewModel. `heading_back`, `at_pier`, and `still_out` with missing slack paint `ok`. `stopped` is omitted. Stale (see **K12**) paints `warn`. | One ladder. QML still derives nothing. `behind` stays `dot == warn\|\|alert`. |
| **K10** | **Live list is one row per `created_by`.** No couple collapse. | Kelby cannot read Scope C. Fixture couple line stays miss-path only. |
| **K11** | **Paint order** (never mix live and fixture): (1) `!hasLeaveBy` → zero rows; (2) `TP_URL` empty (no traveler identity will attach this process) → fixture `groupRows`; (3) `listed` unknown → **zero rows**; (4) actor idle (service user) → **zero rows**; (5) `listed: true` → compose raw `items` (empty → zero). A traveler GET 200 writes `listed: true` even when `items` is `[]`. **Do not cite Brief 09 K26.** Do not say “load cache before first `refreshGroupRows`” — `create()` + `setFixture` paints first (`LeaveByViewModel.cpp:56–58`, `notifyAll` at 96–100). Auth is later. First paint on a `TP_URL` process is empty, not `Kelby · near you`. | Fixture people only on look-lock without `TP_URL`. A traveler phone never flashes them. |
| **K12** | **A row older than 45 minutes is stale.** Line uses the stale template. After 4 hours, or when `day` is set and is not the visible day, omit the row. Age is `now` minus `created`, so this decision also depends on TDD 01 Phase 1 step 1.2. A row with an empty `created` is **omitted**, never painted as fresh. | Port slack in the fixture is tens of minutes. 45 / 240 are defaults; **Q2**. An unknown age must fail closed (TDD 01 §4 I5). |
| **K13** | **Self paints as `You`, never `Kelby · near you`.** Phrase `near you` is banned in v1 templates. | `near you` is a proximity claim. v1 has no GPS. The fixture phrase is miss-path only. |
| **K14** | **Line templates are C++ constants.** The only substitutions are `display_name` (or `You`) and integers. Agents do not author lines. | TDD 01 §8 + this brief's PR Plan. Unit tests pin every template. |
| **K15** | **Group is a descriptor, not a new class.** Do not write a `GroupChannel` class. Register a `checkins` **descriptor** on the one `AssetChannel` of TDD 01 §6.4. The descriptor names the collection, the day axis, the actor gate (**K16**), the identifier resolution (**K25**), the cache document (**K23**), and the pending POST. The descriptor file lives under `D:\projects\tripplanner\client\src\artwork\` and rides the one `ArtworkSession`, the same `TP_URL` / email / password, and the same transport. That transport is **asynchronous**: a call returns at once and delivers by signal (TDD 01 Phase 3 step 3.2). `LeaveByViewModel` reads the asset repository seam, never a concrete channel. **Idle when `TP_URL` is empty, or the session user is not a group actor (**K16**).** | TDD 01 §4 invariant I3 binds the client: a new client subject type is a descriptor, never a new class. TDD 01 §5 records the same copy defect three times on the server. Phase 3 step 3.3 merges `ArtworkChannel` and `CaptionChannel` into `AssetChannel`, so a fourth hand-written class would be merged out again by that step. Reuse transport. `verify-ui.ps1` already allows Network in that directory. No second stack. No `TP_GROUP_EMAIL`. |
| **K16** | **One process, one session, not a process singleton.** `artwork-client@tripplanner.local` cannot be the group actor. After auth, `GroupChannel` is a group actor only if `users.email` is not that service address **and** `GET /api/collections/travelers/records?filter=user="{id}"&perPage=1` returns a row. Otherwise idle: no `days` GET, no `checkins` GET or POST, `listed` stays unset, cache is not written. Idle service user paints **zero** rows (**K11**), not fixture people. | `ArtworkSession.cpp:30–54` has one email. Empty email becomes the service user. That user is a Scope A member. Idle prevents a 200 list. Wiring is **K26**. |
| **K17** | **Share actions are new Leave-by slots, not a hijack of Brief 13 Start-back.** Four CONSTANT labels, painted when `hasLeaveBy`. Group card visible when `hasGroup`. Exact strings and word counts in **K22**. | Brief 13 owns Start-back if it adds one. Halifax `leaveBy` is `3:05`, so look-lock paints the four labels at rest. |
| **K18** | **Sort live rows by `slack_minutes` ascending** (least slack first). Missing slack sorts after numbered rows, then by `display_name`. Self is not pinned to the top. | App-spec §6.2. |
| **K19** | **Sea day / `!hasLeaveBy`:** do not paint the card and do not offer share. Channel may still cache. | Group is a port-day strip. |
| **K20** | **Notification text stays generic.** A check-in never enters a push title or body. | Same law as **Brief 09 K20**. TDD 01 §8. |
| **K21** | **Test first.** Every new behavior starts as a failing test. Isolation assertion 1 must include `checkins`. | `D:\projects\tripplanner\CLAUDE.md`. Contract §9. |
| **K22** | **`groupTitle` stays CHROME.** Live `line` values are content. Pin templates at ≤ 6 words. Four share binds, frozen: `headingBackLabel` = `Heading back` (2); `atPierLabel` = `At the pier` (3); `stillOutLabel` = `Still out` (2); `stopSharingLabel` = `Stop sharing` (2). Add those four names to `word_budget_check.py` `CHROME`. Raise the `tst_hero_chrome.cpp` Leave-by pin by **+9** over whatever it measures at the time, in the same PR that paints them; it is a measured number, not a fixed one. (It was 64 when this brief was written, 54 after Brief 13 PR 3's engine, 60 after Brief 13 PR 6, and **61** after Brief 13 PR 7a's alarm state — `tst_hero_chrome.cpp:137` — which is why the absolute that stood here was already wrong.) The `QVERIFY2(leaveByWords < 64, ...)` guard beside it is Brief 13 C12b's monotone-decrease rule and moves only if Brief 14 raises the count above where Brief 13 found it — which these four labels do (61 + 9 = 70 against today's measurement, and the sum moves with it), so that PR raises the guard's ceiling to its own measured number and says so. `model.line` stays out of chrome. | Halifax `hasLeaveBy` is true, so the four labels are at-rest chrome (+9). |
| **K23** | **Cache file is only** `AppData/group/<userId>.json` **=** `{ "listed": bool, "items": [ raw check-in objects ] }`. Raw keys: `id`, `created`, `created_by`, `status`, `slack_minutes`, `trip`, `day`, `scope`, and PocketBase `expand`. Never write `dot`, `line`, or fixture `groupRows`. Load after auth, then call `refreshGroupRows` again. First paint may already have been empty (**K11**). `listed: true` + `items: []` after that refresh is zero rows and must not keep fixture lines. Switching account uses a different file. | Last-good must not paint `Kelby · near you`. |
| **K24** | **v2 GPS, if ever, publishes slack (or a coarse band), not coordinates, and still does not loosen `devices` T4.** A future coords field would need its own T4-plus-promotion design. | Named so a later brief cannot “just add lat/lon” to `checkins`. |
| **K25** | **Resolve `day` / `trip` / `scope` before any `checkins` call. A refusal is visible, never silent.** Prefer Brief 10 snapshot ids when `dayId`, `tripId`, and `scopeId` are all non-empty on the visible day. Otherwise list `days` the same way `CaptionChannel` already does: `GET /api/collections/days/records?filter=date ~ "{yyyy-MM-dd}"&perPage=1` (`CaptionChannel.cpp:237–264`). Copy `id` → day, `trip` → trip, `scope` → scope (Scope A). Visible date is `FixtureTrip::data().date` (same source `TodayViewModel` passes to `CaptionChannel::setVisibleDate`). If the list is empty or `trip` / `scope` is missing: idle POST and GET, **and set `shareRefusalLine`**. `shareStatus` also sets that line when the actor gate of **K16** fails, when the status is unknown, or when the channel is absent. A tap must never do nothing without a reason on screen. See the refusal-line table below. | The fixture has no PocketBase ids. Artwork’s country+port_name key is stop-scoped (two Halifax days share it). Group is day-scoped, so reuse the caption date filter, not the artwork filter. A silent no-op reads as a broken button. TDD 01 §4 I5 requires a loud failure, and TDD 01 §5 requires a refusal to surface a visible message. |
| **K26** | **`TodayViewModel::create` still owns `ArtworkSession`.** `D:\projects\tripplanner\client\src\TodayViewModel.cpp:148–155` keeps `new ArtworkSession(viewModel)` so `today->findChild<ArtworkSession *>()` stays valid. Do **not** add `ArtworkSession::instance()`. `LeaveByViewModel::create` calls `attachSession` if Today already exists. `TodayViewModel::create` also attaches `GroupChannel` if Leave-by already exists. Both directions. Leave-by must not `new ArtworkSession`. QML-singleton create() stores a process pointer to each ViewModel only (null on destroy). Tests that construct `LeaveByViewModel(nullptr)` do not register. Seam tests: Today-then-LeaveBy and LeaveBy-then-Today share the same `groupChannel()` pointer. **Built by Brief 13 PR 4 for the trip repository**: `LeaveByViewModel::setCreateAttach` (the `attachSession` named here) plus the `ArtworkSession::attachTo(LeaveByViewModel *)` overload already hand Leave-by the one `ITripRepository *` in both orders, so `groupChannel` rides a seam that exists rather than adding a second one. | Reviewer asked for a session singleton. That breaks `tst_today_view_model.cpp:1092`. Cross-attach keeps one session without moving ownership. |

### Naming note

Sections below still write `GroupChannel`. Read every one of them as **the `checkins`
descriptor and the `AssetChannel` instance that runs it** (**K15**). The build brief transcribes
a descriptor and its tests. It does not transcribe a class. Where a section shows a method on
`GroupChannel`, that method is a descriptor field or a call on `AssetChannel`.

### Refusal lines (**K25**)

`shareRefusalLine` is a ViewModel string. It is empty at rest, so it does not enter the at-rest
chrome count of **K22** and the Leave-by pin stays **73**. QML binds it under the four share
labels and hides the row when the string is empty.

| Cause | `shareRefusalLine` | Words |
|---|---|---|
| `TP_URL` empty, or no channel attached | `Sharing is off here.` | 4 |
| Session user is not a traveler (**K16**) | `This login cannot share.` | 4 |
| Day, trip, or scope did not resolve (**K25**) | `No day to share yet.` | 5 |
| Radio down, tap queued as pending | `Queued until you reconnect.` | 4 |
| Server refused the create (400 / 403) | `The server refused that.` | 4 |

Rules: one line at a time, newest cause wins. A successful POST clears it. An unknown status
string clears nothing and paints the first row of the table. Every line is a C++ constant, so
agents author none of them (**K14**).

---

## Options weighed

The assignment required (a), (b), (c), and (d). This section is the record. **K1** is the lock.

### (a) Live device positions + walk-time-to-pier

```mermaid
sequenceDiagram
  participant PhoneA as Kelby phone
  participant GPS as On-device GPS
  participant Walk as Brief 13 walk math
  participant PB as PocketBase checkins/devices
  participant PhoneB as Clint phone
  PhoneA->>GPS: fix
  PhoneA->>Walk: travel_time_back
  PhoneA->>PB: POST coords + slack
  PhoneB->>PB: GET peers
  PhoneB->>PhoneB: paint "Kelby · 12 min out"
```

| | |
|---|---|
| **Fits product §6.4 / §12** | Closest to the long-term party view. |
| **Needs** | Location permission, offline routing (not built), Brief 13 walk math on **every** phone, a share surface peers can read, continuous or frequent upload, a device or user identity. |
| **Leaks coordinates** | A fix on the server is a permanent leak surface (backup, API, debug log). |
| **Fails `devices` T4** | Peers cannot read `devices`. Share would need a second collection anyway — which is (b) plus GPS. |
| **Fails Brief 13 split** | Walk-time-to-pier is Brief 13. Recomputing it here from Clint’s fix is a second engine. |
| **Fails offline group** | Your own leave-by works radio-off. Seeing Clint never does. |
| **Verdict** | Later, and even then publish slack not coords (**K24**). Not v1. |

### (b) Manual check-in / “I’m heading back” — **chosen**

| | |
|---|---|
| **Honest** | The row exists because a person tapped. |
| **Works with bad radio** | Last-good cache of raw rows. A tap queues as a pending POST (same spirit as `ArtworkChannel::persistPending`). |
| **Scope-safe** | T2 on Scope A. Clint sees Kelby’s check-in. Clint never sees Scope B. |
| **No A01** | One session is enough (**K16**). |
| **No walk math** | Copies Brief 13 slack if present (**K8**). |
| **Miss vs product map** | No live “who is where”. The strip still answers “who is furthest out” when people tap. |

### (c) Hide the group block until devices exist

| | |
|---|---|
| **Honest** | Empty is true today: there is no registration and no share. |
| **Fails the sailing** | `devices` rows will not appear in Briefs 10–18. The card would stay hidden for Escape. |
| **Still needed as empty-state** | After a traveler empty list, hide (**K11**). That is the miss, not the product. |
| **Verdict** | Empty-state only. Not the design. |

### (d) Other options that lost

| Option | Why not |
|---|---|
| Auto-publish slack whenever Leave-by is open | Silent location-adjacent share. No consent tap. |
| Couple-only share (Scope B/C) as the only v1 | Kelby would not see Clint. T2 on couple scopes remains legal for a later UI; v1 UI posts Scope A only. |
| Hide forever / delete the card | Spec §6.4 group-aware is a real requirement. |
| Put state on `devices` and loosen T4 | Contract is authority. T4 on `devices` stays. |
| Second `TP_GROUP_EMAIL` in one process | Orchestrator lock: one session. Idle when the one user is not a traveler. |
| `ArtworkSession` process singleton | Breaks `today->findChild<ArtworkSession *>()` (`tst_today_view_model.cpp:1092`). Cross-attach (**K26**) instead. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph phone [Qt client]
    QML[LeaveByScreen.qml]
    VM[LeaveByViewModel]
    Compose[GroupLine compose]
    Cache["AppData/group/userId.json"]
    Ch[GroupChannel]
    Sess[ArtworkSession]
    T[ArtworkTransport]
    QML -->|shareStatus / hasGroup / groupRows| VM
    VM --> Compose
    VM --> Ch
    Ch --> Cache
    Sess --> Ch
    Sess --> T
  end

  subgraph server [SERVER-2019 :8091]
    Ck[checkins T2]
    Days[days]
    Tr[travelers]
    Sc[scopes]
    Us[users]
    Denorm[denorm.pb.js]
    Lib[checkin_lib / after_write_lib]
    Ck --> Denorm
    Denorm --> Lib
    Lib --> Tr
    Lib --> Us
    Ck --> Sc
    Days --> Ch
  end

  T -->|GET days then GET/POST checkins| Ck
```

QML does not import Network. `LeaveByViewModel` does not include Qt Network headers. Only `GroupChannel` / `QNetworkArtworkTransport` talk HTTP. There is **no** `checkin.pb.js`. `denorm.pb.js` already runs `AFTER_WRITE` for every scoped collection.

### Actor gate, then day ids, then checkins

```mermaid
flowchart TD
  A[ensureGroup] --> B{TP_URL empty?}
  B -->|yes| Z[idle: listed unset]
  B -->|no| C[auth as ArtworkSession user]
  C --> D{email is artwork-client?}
  D -->|yes| Z
  D -->|no| E["GET travelers?filter=user=id"]
  E --> F{row exists?}
  F -->|no| Z
  F -->|yes| G{Brief 10 day+trip+scope all set?}
  G -->|yes| I[copy snapshot ids]
  G -->|no| H["GET days?filter=date ~ yyyy-MM-dd"]
  H --> J{day with trip and scope?}
  J -->|no| K[idle POST/GET; listed unset]
  J -->|yes| I
  I --> L["GET checkins?filter=trip=... perPage=200"]
  L --> M[write listed + raw items]
```

### Sequence — tap then poll

```mermaid
sequenceDiagram
  participant QML as LeaveByScreen
  participant VM as LeaveByViewModel
  participant Ch as GroupChannel
  participant T as ArtworkTransport
  participant PB as PocketBase
  QML->>VM: shareStatus("heading_back")
  VM->>VM: read slackMinutes
  VM->>Ch: postCheckin(status, slackMinutes)
  Note over Ch: uses day/trip/scope already resolved
  alt not a group actor or ids missing
    Ch->>Ch: no-op
  else offline
    Ch->>Ch: persistPending
    Ch->>VM: last-good unchanged
  else online
    T->>PB: POST checkins
    PB->>PB: created_by server-set; assertCheckinRefs on record + request body
    T->>PB: GET checkins?expand=created_by
    PB-->>Ch: rows in caller's scopes
    Ch->>Ch: latest per created_by; drop stopped / 4h
    Ch->>Ch: write listed + raw items
    Ch->>VM: live rows
    VM->>VM: GroupLine compose; sort; refreshGroupRows
  end
```

`postCheckin` takes only `status` and optional `slackMinutes`. Overload: `postCheckin(status)` omits the slack key; `postCheckin(status, slackMinutes)` sends the number. `trip`, `day`, and `scope` are already on the channel from **K25**.

### Last-good / hide-empty

`LeaveByViewModel` refreshes on `setFixture` and skin change (`LeaveByViewModel.cpp:56–58`, `notifyAll` at 96–100). Auth and cache load run later. Do not require cache before first paint.

```mermaid
flowchart TD
  A[refreshGroupRows] --> B{hasLeaveBy?}
  B -->|no| Z[zero rows; hasGroup false]
  B -->|yes| C{TP_URL empty?}
  C -->|yes| G[fixture groupRows]
  C -->|no| D{listed true?}
  D -->|yes| E[compose GroupLine from raw items]
  E --> F{any rows after filter?}
  F -->|yes| P[paint composed rows]
  F -->|no| Z
  D -->|no| Z
```

`listed` unknown and idle service user both take the `listed` false branch → **zero rows**, not fixture. After auth loads `{listed:true,items:[]}`, a later `refreshGroupRows` stays at zero and must not restore fixture lines.

Cache document, only this shape:

```json
{
  "listed": true,
  "items": [
    {
      "id": "recid",
      "created": "2026-09-28 14:10:00.000Z",
      "created_by": "userid",
      "status": "heading_back",
      "slack_minutes": 25,
      "trip": "tripid",
      "day": "dayid",
      "scope": "scopeid",
      "expand": { "created_by": { "display_name": "Jill" } }
    }
  ]
}
```

Rules:

- Write this file only after a **group-actor** GET `checkins` returns 200.
- `items` is the raw `items` array from that response (or the latest-per-author subset — still raw records, never composed `line`).
- `listed: true` with `items: []` is required on an empty 200.
- Never copy fixture `groupRows` into `items`.
- A GET as artwork-client is not done (**K16**). With `TP_URL` set, first paint is already empty (**K11**), so idle cannot flash fixture people.
- Restart on a traveler phone: first paint empty (`TP_URL` set, `listed` unknown); after auth, load file; `listed: true` + `[]` stays empty. Seam 4 pins fixture lines do not return.
- Look-lock **without** `TP_URL` (no packing/group user will attach): fixture people. `tst_hero_chrome.cpp` stays in that env so `groupTitle` still counts.

### Status → line → dot

Templates live in `D:\projects\tripplanner\client\src\GroupLine.h` (new). No Network. Pure functions, unit-tested.

| Condition | `line` | `dot` |
|---|---|---|
| `created_by` is self | `You · {label}` | from slack / status |
| other | `{display_name} · {label}` | from slack / status |
| `heading_back` | `heading back` | `ok` if slack missing, else ladder |
| `at_pier` | `at the pier` | `ok` if slack missing, else ladder |
| `still_out` and slack `>= 0` | `{n} min slack` | Brief 13 ladder |
| `still_out` and slack `< 0` | `behind` | `alert` |
| `still_out` and slack missing | `still out` | `ok` |
| stale (`age` in `(45 min, 4 h]`) | `last seen {n} min ago` | `warn` |
| `stopped`, age `> 4 h`, wrong day, unknown user, empty `display_name` | omit | — |

Banned stems (compose returns omit / test fail): `near you`, `min out`, a raw email, a user id, the words `lat` / `lon` / `GPS`.

`display_name` is taken from `expand.created_by.display_name` if the viewer may view that user (`visible_peers`). If expand is missing, omit the row — do not paint an id.

### Identity: one session, why a device row is not required

Leave-by group needs three facts:

1. Who tapped (`created_by` from the **one** auth token).
2. Whether the viewer may see that row (T2 + Scope A membership).
3. What name to paint (`users.display_name` via `visible_peers`).

`devices` adds a fourth fact (which handset) that peers **must not** see (T4). Registration (app-spec §3.5) adds join codes, a key pair, and a device token. None of those facts change the strip.

`ArtworkSession` has one email. Empty `TP_ARTWORK_EMAIL` becomes `artwork-client@tripplanner.local`. That user is a Scope A member. **K16** idles `GroupChannel` for that user. **K11** paints zero group rows, not fixture people. Artwork and caption channels keep working. Escape phones set the same env to the traveler.

**Who owns the session (**K26**).** `TodayViewModel::create` (`TodayViewModel.cpp:148–155`) still does `new ArtworkSession(viewModel)` so `findChild<ArtworkSession *>()` stays the test seam. Process-static pointers (null on destroy) let the two QML `create()` functions find each other:

```
TodayViewModel::create:
  session = new ArtworkSession(viewModel)   // unchanged
  configureFromEnvironment()
  setArtworkChannel / setCaptionChannel
  setFixture
  if (qmlLeaveBy) qmlLeaveBy->attachSession(session)

LeaveByViewModel::create:
  setFixture
  if (qmlToday) {
    session = qmlToday->findChild<ArtworkSession *>()
    if (session) attachSession(session)
  }
```

`LeaveByViewModel::attachSession(ArtworkSession *)` is the named setter: `setGroupChannel(session->groupChannel())`, `setVisibleDate(FixtureTrip::data().date)`, `ensureGroup()`, `refreshGroupRows()`. Leave-by never constructs a session. Tests that call `LeaveByViewModel(nullptr)` do not set `qmlLeaveBy`.

### Pending POST (offline tap)

Mirror `ArtworkChannel::persistPending` / `retryPending`. File: `AppData/group/<userId>.pending.json`. One pending create at a time; a newer tap replaces it. `retryPending` runs on `ensureGroup` and on each `tick` only when the session is a group actor and ids are resolved. A 400 from `assertCheckinRefs` drops the pending and sets `lastError`. A transport-down leaves it queued. Tests: three taps offline → one POST when the radio returns. Service user tap → no pending file.

### Polling

While Leave-by is the visible page, `TP_URL` is non-empty, **and** the session is a group actor: `tick` every **15 s** (`pollIntervalMs`, default 15000). Timeout 30 s per GET. Artwork/caption stay at 5 s. Idle when `TP_URL` is empty, `!hasLeaveBy`, or **K16** fails.

---

## API / interface changes

### `ArtworkTransport` — no change

GET and POST only.

Day list (**K25**), same path as `CaptionChannel.cpp:237–264`:

```
GET {TP_URL}/api/collections/days/records?filter=date ~ "{yyyy-MM-dd}"&perPage=1
Authorization: Bearer {token}
```

Traveler probe (**K16**):

```
GET {TP_URL}/api/collections/travelers/records?filter=user="{userId}"&perPage=1
```

Check-in list (`perPage=200` so one author’s taps cannot hide the others):

```
GET {TP_URL}/api/collections/checkins/records?perPage=200&sort=-created&expand=created_by&filter=trip="{tripId}"
```

Create:

```
POST {TP_URL}/api/collections/checkins/records
{ "scope": "...", "trip": "...", "day": "...", "status": "heading_back", "slack_minutes": 25 }
```

Omit `slack_minutes` when the ViewModel has no number. Do not send `created_by`. Do not send `line`. Do not send coordinates. Do not send `ship_time`.

Auth is the existing users password login `POST /api/collections/users/auth-with-password` already used by `ArtworkChannel`. No new route. No second email.

### The `checkins` descriptor (**K15**)

No new class. The descriptor is data on the one `AssetChannel`:

```cpp
// D:\projects\tripplanner\client\src\artwork\CheckinDescriptor.cpp
const AssetDescriptor kCheckins = {
    /* collection   */ "checkins",
    /* subjectAxis  */ "day",             // day-keyed, not stop-keyed
    /* actorGate    */ &groupActorAllowed, // K16: traveler, not artwork-client
    /* resolveIds   */ &resolveDayTripScope, // K25
    /* cacheFile    */ "group/<userId>.json", // K23
    /* listQuery    */ "perPage=200&sort=-created&expand=created_by&filter=trip=\"{trip}\"",
    /* createBody   */ &checkinCreateBody,  // status plus optional slack_minutes
    /* pendingFile  */ "group/<userId>.pending.json",
    /* pollMs       */ 15000,
};
```

The call surface below is the shape the ViewModel uses through the asset repository seam. It is
one instance of `AssetChannel`, not a type of its own. Every call is asynchronous and delivers
by signal (TDD 01 Phase 3 step 3.2).

```cpp
// the surface, read through IAssetRepository
class GroupChannel {
public:
    explicit GroupChannel(ArtworkTransport &transport);
    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setCacheRoot(const QString &path);
    void setVisibleDate(const QDate &date);          // fixture date / Brief 10 date
    void setSnapshotIds(const QString &dayId,
                        const QString &tripId,
                        const QString &scopeId);     // Brief 10; ignore unless all three non-empty

    void ensureGroup();
    void postCheckin(const QString &status);
    void postCheckin(const QString &status, int slackMinutes);
    void retryPending();
    void tick();

    bool actorAllowed() const;     // traveler and not artwork-client
    bool listSucceeded() const;    // cache.listed == true
    QVector<GroupCheckin> liveRows() const;
    QString lastError() const;
    QString token() const;
};
```

`ArtworkSession::configureFromEnvironment()` constructs `GroupChannel` on the same transport and env. New accessor `ArtworkSession::groupChannel()`. `LeaveByViewModel::attachSession` (**K26**) is the only production caller of `setGroupChannel`. It passes `FixtureTrip::data().date` into `setVisibleDate` the same way `TodayViewModel.cpp:297` sets the caption date. If Brief 10 later fills snapshot ids, it also calls `setSnapshotIds`.

Do not default Group login to the service user. The session email is whatever `ArtworkSession` already uses. `GroupChannel` decides idle. Do not add `ArtworkSession::instance()`.

### `LeaveByViewModel`

| Member | Change |
|---|---|
| `refreshGroupRows()` | Apply **K11** + `GroupLine` + **K18**. |
| `hasGroup()` | New. `true` iff composed rows > 0. |
| `shareStatus(QString)` | `Q_INVOKABLE`. Posts, queues, or refuses. It never returns silently: a refusal sets `shareRefusalLine` (**K25**). |
| `shareRefusalLine()` | New. Empty at rest. One C++ constant from the refusal-line table. Not at-rest chrome, so the pin stays 73. |
| `headingBackLabel()` | CONSTANT `Heading back` |
| `atPierLabel()` | CONSTANT `At the pier` |
| `stillOutLabel()` | CONSTANT `Still out` |
| `stopSharingLabel()` | CONSTANT `Stop sharing` |
| `groupTitle()` | `"YOUR GROUP"` when `hasGroup`, else empty. |
| `attachSession(ArtworkSession *)` | Production setter (**K26**). Wires `groupChannel`, visible date, `ensureGroup`, then `refreshGroupRows`. |
| `setGroupChannel(GroupChannel *)` | Test seam. Null = no channel. With `TP_URL` empty, fixture miss path (today’s tests stay green). |

QML: `visible: LeaveBy.hasGroup` on the card. Share row: `visible: LeaveBy.hasLeaveBy`. Four binds in `word_budget_check.py` `CHROME`. Chrome pin 64 → 73 in the same PR.

Do not add Network includes to the ViewModel.

---

## Data model changes

### Migration `D:\projects\tripplanner\pb\pb_migrations\012_checkins.js`

`define(app, users, scopes, "checkins", "T2", [...], { indexes: [...] })`.

| Field | Type | Required | Notes |
|---|---|---|---|
| `scope` | relation `scopes` | yes | From `define()`. Trip Scope A in v1 UI. |
| `created_by` | relation `users` | yes | Server-set. Immutable. |
| `trip` | relation `trips` | yes | Must equal `scope.trip`. |
| `day` | relation `days` | no | When set, `day.trip` must equal `trip`. |
| `status` | select | yes | `still_out`, `heading_back`, `at_pier`, `stopped`. |
| `slack_minutes` | number | no | Integer copy. May be negative. |

Indexes (non-unique):

```sql
CREATE INDEX idx_checkins_trip_created ON checkins (trip, created)
CREATE INDEX idx_checkins_author_created ON checkins (created_by, created)
```

No unique index. Append-only. No `ship_time`.

Not in `PARENT_OF`. `AFTER_WRITE.checkins = "assertCheckinRefs"`.

### Hook — no `checkin.pb.js`, and two halves by hook family

`denorm.pb.js` already runs `AFTER_WRITE` for every scoped collection. A second register invites a second writer.

The check splits in two, because the two halves need different hook families (**K3**).

**Half A - security. Model-level hook.**

Membership and identity are access control. TDD 01 §5 I1 shows that `app.save()` inside the
JSVM skips every `*Request` hook, so a membership gate on a request hook is not enforcement. The
seed scripts and any future engine write through `app.save()`. Half A therefore registers on the
model-level hooks that TDD 01 Phase 1 step 1.1 introduces. A write cannot skip it.

Half A fails closed (400) when:

- `trip` missing or unknown.
- `scope.trip` missing or not equal to `trip`.
- `day` set and (`day` unknown or `day.trip` ≠ `trip`).
- `created_by` email equals `artwork-client@tripplanner.local` (compare to `DEFAULT_ARTWORK_EMAIL`; a unit test pins the two strings).
- no `travelers` row with `user = created_by`.
- that `user` is not a member of `checkins.scope`.
- `status` empty or not in the enum.

**Half B - client-supplied field. Request hook.**

`requestBody(e)` does not exist on a model hook, so a body validator has no legal home there.
TDD 01 §6.1 keeps exactly this job on a request hook: reject a client-supplied field with a
clear error. Half B fails closed (400) when **`requestBody` (not `e.record`)** has an
own-property `lat`, `lon`, or `coords`. PocketBase drops unknown fields before they reach the
record (`denorm.pb.js:63`). A null body (no request) skips this key check.

Half B is a guard, not a gate. It cannot be the only defence, because a body key can only reach
the server through a request. **K5** is the real defence: the column does not exist.

**Where the code sits, and why the library holds no query.**

`checkin_lib.js` is named as a library, so it must not read the database. TDD 01 §5 I4 records
three libraries that already broke this rule and calls it out as a defect. The queries move to
the wired half.

| File | Contents |
|---|---|
| `pb/pb_hooks/checkin_lib.js` | **Pure.** `decideCheckinRefs(facts)` takes an already-loaded fact object and returns `{ok, error}`. `decideCheckinBody(body)` returns the same shape for the `lat` / `lon` / `coords` keys. No `app`, no `findRecordById`, no `findRecordsByFilter`. Unit-tested with plain objects and no server. |
| the wired half | Loads `trips`, `scopes`, `days`, `travelers`, and `users` rows, builds the fact object, then calls `decideCheckinRefs`. This is the only place a query runs. |

The fact object carries exactly what the decision needs: `tripId`, `scopeTripId`, `dayTripId`,
`createdByEmail`, `travelerExists`, `scopeMemberIds`, `createdById`, and `status`. A missing
lookup is `null`, never a swallowed error. A failed lookup throws; it never returns an empty
array. TDD 01 gap C4 records the `loadLiveRows` fail-open path as the pattern to avoid.

Registration:

- Re-export `decideCheckinRefs` from `D:\projects\tripplanner\pb\pb_hooks\after_write_lib.js` (same pattern as `assertCaptionSubjectScope`).
- Wrapper + `AFTER_WRITE_IMPL.assertCheckinRefs` in `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js`. The wrapper loads and calls; it does not decide.
- `catalog.js` `AFTER_WRITE.checkins = "assertCheckinRefs"`.
- `denorm.pb.js` create (and update) path becomes `lib.runAfterWriteChecks(e.app, name, e.record, lib.requestBody(e))`. Existing checks ignore the fourth argument.
- Half B rides that fourth argument. It stays on the request hook after Phase 1 moves Half A.

Scope immutability and `created_by` overwrite stay in the existing denorm / scope hooks. Superuser is break-glass for seed, not a second access model. Superuser still cannot change `scope` after create.

Service-user creates a `travelers` row for itself, then POSTs `checkins` → still 400 (email gate). Pin it.

### Contract

Add to `D:\projects\tripplanner\docs\access-control-contract.md` §5 Machinery, after `captions`:

| Collection | Template | Notes |
|---|---|---|
| `checkins` | T2 | Brief 14. Opt-in party slack/status. Not in `PARENT_OF`. No coordinates. Author is a traveler and not the artwork-client service user. Members of the row’s scope may list, including history. `stopped` hides the card; it does not erase. |

Isolation suite: assertion 1 generated over live collections will pick this up. Add explicit cases:

- Clint lists Scope A checkins and sees Kelby’s row; 404 on a Scope B check-in id.
- Jill cannot update Kelby’s row (T2).
- artwork-client create → 400 (email + traveler).
- artwork-client creates a traveler for itself, then create check-in → still 400.
- POST body includes `coords` → 400; schema still has no such field.
- Outsider create on Scope A → 403.
- Scope change on update → 400.

### Seed

No fixture check-ins in the reference trip. Empty is correct. Do not seed fake “Kelby near you” rows.

---

## Alternatives considered

### 1. Live GPS on `devices` (option a, variant)

Keep `devices` T4 and add `lat`/`lon`/`fixed_at`. Each phone updates its own row. A new T1 `positions` copy publishes a snapshot.

**Trade-off:** Matches spec prose. Requires location permission, a write loop, a promotion path (T4 cannot be read by peers), Brief 13 routing, and some device identity. High leak surface. Out of this pass’s “no A01 / no second engine” locks.

**Rejected for v1.** Named as v2 constraint in **K24**.

### 2. Hide until `devices` exist (option c)

No schema. `hasGroup` false until a later registration brief.

**Trade-off:** Zero privacy risk. Zero value on Escape. The collection `devices` already exists and will stay empty.

**Rejected as the product path.** Kept as the empty state.

### 3. PATCH the latest row per user

One live row per `(trip, created_by)`. Unique index. Update via PATCH.

**Trade-off:** Smaller table. Needs `ArtworkTransport::patch`. Loses history.

**Rejected.** Append-only fits the existing GET/POST seam (**K6**).

### 4. Couple-collapse using Scope C membership

Paint `Clint & Dawnell` when both have rows.

**Trade-off:** Matches the fixture. Requires the viewer to know Scope C’s member list. Kelby is not a member; listRule hides the scope.

**Rejected for v1 (**K10**).** One row per author.

### 5. Store the painted `line` on the row

Server writes `"Kelby · heading back"`.

**Trade-off:** Client becomes a pass-through. Agents or a hook would author copy. Self/other (`You` vs name) cannot be correct for every viewer. Banned.

### 6. Second `TP_GROUP_EMAIL`

A look-lock box could keep artwork-client for images and a traveler for group.

**Trade-off:** Two logins in one process. Orchestrator lock: one session. Idle group when that session is not a traveler.

**Rejected.**

### 7. `ArtworkSession` process singleton

Same shape as `FixtureTrip::instance()`. Both ViewModels would call it.

**Trade-off:** Simple wiring. Breaks `TodayViewModel *today = TodayViewModel::create(...); today->findChild<ArtworkSession *>()` (`D:\projects\tripplanner\client\tests\tst_today_view_model.cpp:1092`), which requires the session to be a **child** of Today.

**Rejected.** **K26** cross-attach keeps that parent pointer.

---

## Security and privacy considerations

Contract §10 Q4 default-deny means T4 plus a promotion path. Media uses that. A check-in after a tap is **T2 consent to the chosen scope**, not T4. History is listable. Coordinates would need T4-plus-promotion (**K24**) and are not in this schema.

| Threat | Severity | Mitigation |
|---|---|---|
| Clint reads Kelby & Jill private Scope B state | **High** | v1 UI posts Scope A only. A Scope B row is still T2 and invisible to Clint. Isolation assertion 1. |
| artwork-client lists Scope A check-ins and hides fixture people | **High** | **K16** idle. No GET `checkins`. `listed` unset. |
| artwork-client forges a traveler then a check-in | **High** | **K3** email gate plus traveler-in-scope. Test both. |
| Client sends `created_by=jill` | Medium | Hook overwrites `created_by`. Existing denorm. |
| Coordinates smuggled in JSON | **High** | No field. Hook reads **`requestBody`**, not `e.record`. Client compose bans those stems. |
| Last-good cache paints fixture lines | **High** | **K11** first paint empty when `TP_URL` set. **K23** raw items only. Seam 4: cache after first fixture-capable paint still ends at zero. |
| Last-good cache on a shared Windows look-lock user | Medium | Path includes user id. Service user never writes the file. |
| Push names “Clint is behind” | Medium | **K20**. Generic notice only. This brief adds no FCM. |
| Backup / export of `:8091` | Medium | T2 in Scope A — all four members may already see them. No coords to export. History of `stopped` authors remains. |
| Stale “at the pier” after the traveler went back ashore | Medium | **K12** 45 min stale / 4 h drop. |
| Screenshot of Leave-by | Low (accepted) | Same as any painted slack. No map pin. |
| Superuser as a second access model | Medium | Break-glass seed only. Scope immutable. |

Threat model in one line: a traveler who taps publishes a verb and an optional slack number to members of the chosen scope; the artwork-client service user cannot act; nobody may publish as someone else; the server never holds a fix; last-good never invents fixture people.

Media default-deny is unchanged. `memories.coords` stays on T4 memories and is not this pipeline.

---

## Observability

| Signal | Where |
|---|---|
| Create / list status codes | `GroupChannel::lastError`. No full bodies at info. |
| Actor idle | `actorAllowed() == false`. No `checkins` calls in Fake transport traces. |
| Pending queue depth | 0 or 1 per user file. Test-pinned. |
| Hook reject | PocketBase 400; `assertCheckinRefs` names the check (`trip`, `traveler`, `email`, `coords`, `status`). |
| Isolation | `tools\verify.ps1` collection rule audit + isolation tests. New collection must not have open rules. |
| Client | `tst_group_channel.cpp` with `FakeArtworkTransport`. `QNetworkArtworkTransport` already constructed by `tst_artwork_channel` (do not drop that). |
| Coverage | Add check-in tests to the explicit `$testFiles` list. Coverage includes are generated from the tree. Client line floor unchanged. |

Latency target: one GET < 500 ms on tailnet; paint from cache < 16 ms. Storage: tens of small JSON rows. Negligible against artwork files.

Do not log `slack_minutes` next to a display name at info on SERVER-2019. Log check-in id, status, trip id, result.

---

## Rollout plan

### Stage 1 — server collection (PR 1)

Migration 012, catalog `AFTER_WRITE`, `checkin_lib.js`, `runAfterWriteChecks` body argument, isolation. Collection count +1. No client change. No `checkin.pb.js`. Gate green. Production `:8091` deploy is a later ops step.

### Stage 2 — compose, hide-empty, share chrome (PR 2)

Client-only. `GroupLine`, `hasGroup`, `refreshGroupRows` order **K11**. Four CONSTANT labels. QML hides the card when `!hasGroup`. Chrome pin 64 → 73. Look-lock still shows the two fixture rows because no traveler list has succeeded. `shareStatus` is a no-op without a channel.

### Stage 3 — channel (PR 3)

`GroupChannel`, **K26** cross-attach, day list, actor gate, pending POST, live replace. `verify-ui.ps1` allows `tst_group_channel.cpp`. `TP_URL` empty keeps fixture people. `TP_URL` set as service user paints an empty card. Traveler + empty 200 stays empty.

### Stage 4 — Escape trial

On each traveler phone, set `TP_ARTWORK_EMAIL` / password to **that traveler** (one session, Today-owned). Open Leave-by on a port-day fixture. Tap `Heading back`. Confirm the other phone paints `You` / `{name}` and not the fixture couple line. Airplane mode: last-good raw items remain. Stop sharing: card hides when you are the only row. Look-lock **without** `TP_URL` still shows `Kelby · near you`. Look-lock **with** `TP_URL` as artwork-client shows an empty group card.

### Rollback

- Client: leave `TP_URL` empty to restore fixture look-lock. Delete `AppData/group/` to drop a traveler `listed: true` cache. Service-user + `TP_URL` paints empty, not fixture.
- Server: down-migration deletes `checkins` only if Kelby orders a schema rollback.
- No QML feature flag. `hasGroup`, actor gate, and `TP_URL` **are** the flag.

No staged percentage rollout. Four users.

---

## Test plan by seam

Every new server test file is added to the explicit list in `D:\projects\tripplanner\tools\verify.ps1`. Client tests register in `D:\projects\tripplanner\client\tests\CMakeLists.txt`.

### Seam 1 — schema and rules (`tests/checkin/catalog.test.js`, isolation)

| Case | Kind | Expect |
|---|---|---|
| `define()` T2 rules match `RULES.T2` | expected | list/view members; create members; update/delete author |
| `PARENT_OF.checkins` absent | expected | pin |
| `AFTER_WRITE.checkins === assertCheckinRefs` | expected | pin |
| A fresh `checkins` row carries a non-empty `created` | expected | pin; fails before Phase 1 step 1.2 |
| `checkin_lib.js` source has no `findRecord` and no `app.` call | expected | pure-library pin |
| `AFTER_WRITE_IMPL` has `assertCheckinRefs` | expected | pin |
| No `checkin.pb.js` in `pb/pb_hooks` | expected | pin |
| No `lat`/`lon`/`coords`/`line`/`ship_time` field | expected | schema dump |
| Clint unfiltered list | expected | Scope A rows only |
| Clint GET Scope B check-in id | error | 404 |
| Jill PATCH Kelby row | error | 403/400 |
| Outsider POST Scope A | error | 403 |
| artwork-client POST | error | 400 email |
| artwork-client creates traveler, then POST check-in | error | 400 email |
| Update `scope` | error | 400 immutable |
| Client-supplied `created_by` | expected | overwritten |

### Seam 2 — `assertCheckinRefs` (`tests/checkin/lib.test.js`, hook integration)

| Case | Kind | Expect |
|---|---|---|
| Scope A + trip Escape + Kelby traveler + `heading_back` | expected | ok |
| `scope.trip` ≠ `trip` | error | 400 |
| `day` from another trip | error | 400 |
| Missing status | error | 400 |
| Status `walking` | error | 400 |
| POST JSON includes `coords` (request body) | error | 400 |
| Same POST; record dump has no `coords` field | expected | schema still clean |
| Superuser scope change | error | 400 |
| `DEFAULT_ARTWORK_EMAIL` equals hook banned email | expected | pin |

### Seam 3 — `GroupLine` (`client/tests/tst_group_line.cpp`)

| Case | Kind | Expect |
|---|---|---|
| Self + `heading_back` | expected | `You · heading back`, not behind |
| Jill + slack 25 | expected | `Jill · 25 min slack`, `warn`, behind |
| Slack 80 | expected | `ok`, not behind |
| Slack -1 | expected | `behind`, `alert` |
| `still_out` + missing slack | expected | `You · still out` / `{name} · still out`, `ok` |
| Stale 50 min | expected | `last seen 50 min ago`, `warn` |
| Age 5 h | expected | omit |
| `stopped` | expected | omit |
| Empty name | error | omit |
| `near you` cannot be produced | expected | no template contains it |
| Each template word count ≤ 6 | expected | pin |

### Seam 4 — ViewModel refresh (`tst_leave_by_view_model.cpp` additions)

| Case | Kind | Expect |
|---|---|---|
| No channel, `TP_URL` empty, fixture present | expected | two fixture rows (today) |
| No channel, `TP_URL` set | expected | 0 rows (identity may attach) |
| Channel attached, `listed` unknown | expected | 0 rows, not fixture |
| Channel idle service user | expected | 0 rows, not fixture |
| Channel `listed: true` + two raw items | expected | composed live, **not** `Kelby · near you` |
| Channel `listed: true` + `items: []` | expected | 0 rows, `hasGroup` false, title empty |
| First paint fixture-capable (`TP_URL` empty), then attach traveler cache `{listed:true,items:[]}` | expected | ends at 0 rows; fixture lines do not stay |
| Cache file contains a `line` key | error | compose ignores `line`; only raw fields |
| Channel failed after `listed: true` | expected | cache, not fixture |
| `!hasLeaveBy` | expected | 0 rows even if cache has items |
| Sort slack 10 then 40 | expected | 10 first |
| `shareStatus("nope")` | error | no POST; `shareRefusalLine` non-empty |
| `shareStatus` with `TP_URL` empty | error | no POST; line is `Sharing is off here.` |
| `shareStatus` as the service user | error | no POST; line is `This login cannot share.` |
| `shareStatus` with ids unresolved (**K25**) | error | no POST; line is `No day to share yet.` |
| Successful POST after a refusal | expected | `shareRefusalLine` empty again |
| Each refusal line word count 4, 4, 5, 4, 4 | expected | pin; not counted in the 73 |
| Four labels word counts 2+3+2+2 | expected | chrome pin 73 (`TP_URL` empty) |
| Today::create then LeaveBy::create | expected | same `groupChannel()` pointer; Today `findChild<ArtworkSession *>` still works |
| LeaveBy::create then Today::create | expected | same `groupChannel()` pointer; Leave-by did not `new ArtworkSession` |

### Seam 5 — `GroupChannel` (`client/tests/tst_group_channel.cpp`)

Fake transport only. No `:8091`.

| Case | Kind | Expect |
|---|---|---|
| Traveler auth → GET `days` by `date ~` → copy id/trip/scope → GET `checkins` | expected | Fake records the `days` GET |
| `days` items empty | edge | no `checkins` GET/POST; `listed` unset |
| Brief 10 snapshot all three set | expected | no `days` GET |
| GET 200 two authors | expected | latest each; older dropped |
| GET 200 same author twice | expected | one row, newest `created` |
| 40 rows from one author plus one from Jill, `perPage=200` | expected | both authors present |
| POST then GET | expected | one create, cache `listed: true` |
| Three offline taps | edge | one POST on retry, last status |
| GET 0 items as traveler | expected | `listed: true`, `liveRows` empty, fixture hidden |
| Transport down after a good list | error | previous cache remains |
| Expand missing `display_name` | edge | that author omitted |
| `TP_URL` empty | expected | no GET/POST |
| Email `artwork-client@tripplanner.local` | expected | no `days` GET, no `checkins` GET/POST, `listed` unset; ViewModel paints 0 rows |
| Traveler probe empty | expected | same idle as service user; 0 rows |
| Service-user POST | error | no cache write |
| Bound port ≠ 8091 | expected | this file must not mention `:8091` |

### Seam 6 — QML / word budget / verify-ui

- `LeaveBy.hasGroup`, `LeaveBy.headingBackLabel`, `LeaveBy.atPierLabel`, `LeaveBy.stillOutLabel`, `LeaveBy.stopSharingLabel` in `CHROME`.
- `model.line` stays out of chrome count.
- `tst_hero_chrome.cpp` Leave-by total **73**.
- `verify-ui.ps1` still fails Network outside `client/src/artwork/` and still fails a literal `:8091`.
- `tst_day_pager.qml` / Leave-by look-lock: card height 0 when `!hasGroup` (sea day already `!hasLeaveBy`).

---

## Open questions

| # | Question | Default in this draft | Needs Kelby if |
|---|---|---|---|
| **Q1** | Offer a couple-scope share (Jill only) in v1 UI, or Scope A only? | Scope A only. Schema already allows another `scope`. | You want a second button on the sailing. |
| **Q2** | Stale at 45 min and drop at 4 h? | Yes (**K12**). | You want tighter (all-aboard window) or looser (lunch ashore). |
| **Q3** | Include self as `You` in the list? | Yes (**K13**). | You want others-only. |
| **Q4** | Should Brief 13’s Start-back also POST `heading_back`? | No (**K17**). Separate control. | You want one thumb target. |
| **Q5** | Traveler env on each phone vs a later login screen? | Same `TP_ARTWORK_EMAIL`, traveler value on the ship; service user + `TP_URL` paints an empty group card; `TP_URL` empty keeps fixture look-lock. | You want a typed login before Escape. Still not A01 join codes. Still one session. |
| **Q6** | Seed any demo check-ins on `:8091`? | No. Empty is honest. | You want a look-lock against live rows without four phones. |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first. PR 2 does not need PR 1. PR 3 needs both.

### PR 1 — `checkins` collection and hook

- **Title:** Add T2 checkins for opt-in leave-by group state
- **Files:** `D:\projects\tripplanner\pb\pb_migrations\012_checkins.js`; `D:\projects\tripplanner\pb\pb_hooks\catalog.js`; `D:\projects\tripplanner\pb\pb_hooks\checkin_lib.js`; `D:\projects\tripplanner\pb\pb_hooks\after_write_lib.js`; `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js`; `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js`; `D:\projects\tripplanner\docs\access-control-contract.md`; `D:\projects\tripplanner\tests\checkin\catalog.test.js`; `D:\projects\tripplanner\tests\checkin\lib.test.js`; `D:\projects\tripplanner\tests\checkin\integration_hooks.test.js`; `D:\projects\tripplanner\tests\access\isolation.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** **TDD 01 Phase 1 step 1.2** for `created`, and **step 1.1** for the model-level hooks Half A registers on. Brief 13 not required. Nothing else.
- **Changes:** T2 `define()`. Indexes on `(trip, created)` and `(created_by, created)`, both of which need step 1.2. Half A on the model hooks; Half B on the request hook. `checkin_lib.js` is pure `decideCheckinRefs` / `decideCheckinBody` with no query. The wired half loads the rows. `AFTER_WRITE` `assertCheckinRefs` in `AFTER_WRITE_IMPL`. **No `checkin.pb.js`.** `runAfterWriteChecks` receives `requestBody(e)`. A Seam 1 case asserts a fresh row carries a non-empty `created`. A Seam 2 case writes a check-in through `app.save()` and asserts Half A still rejects a non-traveler. Isolation: Scope B row invisible to Clint; service email banned even after a self-made traveler; body `coords` → 400; `created_by` overwritten. Add check-in tests to `$testFiles`. Coverage includes are generated from the tree. Collection count +1. No client files.

### PR 2 — Compose, hide-empty, share chrome

- **Title:** Compose leave-by group rows and hide an empty card
- **Files:** `D:\projects\tripplanner\client\src\GroupLine.h`; `D:\projects\tripplanner\client\src\GroupLine.cpp`; `D:\projects\tripplanner\client\src\LeaveByViewModel.h`; `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp`; `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml`; `D:\projects\tripplanner\client\tools\word_budget_check.py`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_group_line.cpp`; `D:\projects\tripplanner\client\tests\tst_leave_by_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_hero_chrome.cpp`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`
- **Depends on:** none. Does not need PR 1. Does not need a live Brief 13 channel — only the existing slack ladder.
- **Changes:** `GroupLine` templates including `still_out` + missing slack. `hasGroup`. `groupTitle` empty when no rows. Four CONSTANT labels (**K22**). QML `visible: LeaveBy.hasGroup` and four share binds. Chrome pin **64 → 73** with `TP_URL` empty. `shareStatus` no-op without a channel. **K11** without a channel: `TP_URL` empty → fixture rows; `TP_URL` set → zero rows. No Network. No `:8091`.

### PR 3 — the `checkins` descriptor on the shared transport

- **Title:** Bind leave-by group rows through the shared asset channel
- **Depends also on:** **TDD 01 Phase 3 steps 3.1 to 3.3**. Step 3.2 makes the transport asynchronous. Step 3.3 lands `AssetChannel`. This PR registers a descriptor on it. If PR 3 must land first, it still ships a descriptor and an asynchronous call; it does not ship a fourth channel class.
- **Files:** `D:\projects\tripplanner\client\src\artwork\CheckinDescriptor.cpp`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.h`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.h`; `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp`; `D:\projects\tripplanner\client\src\LeaveByViewModel.h`; `D:\projects\tripplanner\client\tests\tst_group_channel.cpp`; `D:\projects\tripplanner\client\tests\tst_leave_by_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`; `D:\projects\tripplanner\client\tools\verify-ui.ps1`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`
- **Depends on:** PR 1 (collection to POST). PR 2 (compose / hide-empty). Reuses `ArtworkTransport` / `QNetworkArtworkTransport` / `ArtworkSession` env. No new `find_package` Network. No `patch` method. No `TP_GROUP_EMAIL`.
- **Changes:** Actor gate (**K16**). **K26** cross-attach in both `create()` orders. Day list same as `CaptionChannel` (**K25**), or Brief 10 snapshot ids. `perPage=200`. Append POST. Pending file. Cache JSON **K23**. Fake tests: `days` GET; service-user GET does not set `listed`; POST as artwork-client is not sent; traveler empty 200 stays empty; Today-then-LeaveBy and LeaveBy-then-Today share one `groupChannel()`; `today->findChild<ArtworkSession *>()` still works. Idle when `TP_URL` empty. No `ArtworkSession::instance()`.

No content-only PR. There is no generated copy and no bundle to export.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Look-lock `TP_URL` + artwork-client hides fixture people | **High** | **K16** idle. Seam 5 pin. |
| Service user creates a traveler and checks in | **High** | Email gate. Seam 1 pin. |
| Brief 13 slack still fixture-backed, so published slack is a frozen 80 | Low | Honest: it is what the phone showed. |
| Fixture couple line and live per-user lines look different in look-lock vs ship | Low | Expected. Do not “fix” by inventing a couple. |
| Append-only growth | Low | Four users, one sailing. No janitor in v1. |
| 15 s poll on a metered foreign SIM | Medium | Only while Leave-by is visible and actor is allowed. |
| Someone adds `coords` in a later PR “for the map” | **High** | **K5**, **K24**, body reject, schema test. Treat that as a new brief. |
| PR 1 lands before `created` exists, so every tap paints as fresh | **High** | Hard dependency on TDD 01 Phase 1 step 1.2. Seam 1 asserts a non-empty `created`. **K12** omits a row with an empty `created`. |
| A membership gate on a request hook lets `app.save()` past it | **High** | **K3** Half A on model-level hooks (TDD 01 Phase 1 step 1.1). Seam 2 writes through `app.save()` and asserts the reject. |
| A fourth hand-written channel class beside `ArtworkChannel` | **High** | **K15** descriptor. TDD 01 §4 I3. Phase 3 step 3.3 would merge it out again. |
| A tap does nothing and the traveler retries into the sea | Medium | **K25** refusal line. Seam 4 pins one line per cause. |

---

## References

- `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp` — `refreshGroupRows`, slack ladder
- `D:\projects\tripplanner\client\src\LeaveByViewModel.h` — `groupTitle`, `groupRows`, `GroupRowModel`
- `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml` — YOUR GROUP card
- `D:\projects\tripplanner\client\fixtures\escape_day6.json` — fixture rows
- `D:\projects\tripplanner\docs\access-control-contract.md` — T2/T4, `devices`, isolation, feature intake §10
- `D:\projects\tripplanner\docs\product-spec.md` — §2 scopes, §6.4 leave-by, §12 group, §10.7 default-deny
- `D:\projects\tripplanner\docs\app-spec.md` — §6.2 group strip, §3.5 device registration (out of scope)
- `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — `devices` T4; `days.trip`
- `D:\projects\tripplanner\pb\pb_hooks\collection_rules.js` — `RULES.T2`
- `D:\projects\tripplanner\pb\pb_hooks\catalog.js` — `PARENT_OF` / `AFTER_WRITE`
- `D:\projects\tripplanner\pb\pb_hooks\denorm.pb.js` — AFTER_WRITE on `e.record`
- `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js` — `requestBody`, `AFTER_WRITE_IMPL`
- `D:\projects\tripplanner\client\src\artwork\ArtworkTransport.h` — GET/POST seam
- `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp` — one env, one session
- `D:\projects\tripplanner\client\src\artwork\CaptionChannel.cpp` — day list by date
- `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp` — day list by country + port_name
- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` — smallest editor login spirit
- `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 — Brief 13 → 14; shared lock: reuse transport, no store
- `D:\projects\tripplanner\tools\seed-artwork-client-lib.mjs` — `DEFAULT_ARTWORK_EMAIL`

---

## Revision Summary

Rev 1, 2026-08-14, review pass.

- **K25** names the id path: Brief 10 snapshot when all three ids exist; else `CaptionChannel` `days` list by date. Copy `id` / `trip` / `scope`. Idle POST/GET when missing.
- **K16** is one process, one session. Group idles unless the session user has a `travelers` row and is not `artwork-client@tripplanner.local`. No `TP_GROUP_EMAIL`.
- **K11** / **K23** specify cache JSON `{listed, items}` of raw check-ins only. Do not cite Brief 09 K26.
- Hook reads `requestBody` for `lat`/`lon`/`coords`. `runAfterWriteChecks` takes the body. No `checkin.pb.js`.
- **K3** email gate survives a self-made traveler. **K2** answers contract §10; tap is consent, not T4. **K5** drops unused `ship_time`. **K8** / table add `still_out` + missing slack. List `perPage=200`. **K22** freezes four labels and raises chrome 64 → 73. Sequence matches `postCheckin(status, slackMinutes)`.

Rev 2, 2026-08-14, second review pass.

- **K26**: `TodayViewModel::create` still owns `ArtworkSession` (`TodayViewModel.cpp:148–155`). No `ArtworkSession::instance()`. `LeaveByViewModel::attachSession` if Today exists; Today `create` attaches if Leave-by exists. Seam tests both orders. `findChild<ArtworkSession *>` stays valid.
- **K11**: listed unknown → empty; idle service user → empty; fixture people only when `TP_URL` empty. Drop “load cache before first refresh.” Seam 4: traveler cache after first paint still ends at zero rows.

Rev 3, 2026-08-14, architecture pass against TDD 01.

- PocketBase `created` is a **hard dependency** on TDD 01 Phase 1 step 1.2. **K5**, **K6**, **K12**, both indexes, and `sort=-created` all read it. The migration renumbers, because step 1.2 keeps 012.
- **K15**: no `GroupChannel` class. Group is a `checkins` descriptor on the one `AssetChannel` (TDD 01 §4 I3, §6.4). The transport is asynchronous. `LeaveByViewModel` reads the asset repository seam.
- **K3**: the check splits by hook family. Membership and email move to model-level hooks (Phase 1 step 1.1), because `app.save()` skips request hooks. The `lat` / `lon` / `coords` body reject stays on a request hook, because a model hook cannot see the body.
- `checkin_lib.js` becomes pure. `decideCheckinRefs` takes loaded facts. Every query moves to the wired half.
- **K25**: a refusal is visible. `shareRefusalLine` gives one C++ constant per cause. It is empty at rest, so the Leave-by chrome pin stays 73.

---

*End of Design Brief 14.*

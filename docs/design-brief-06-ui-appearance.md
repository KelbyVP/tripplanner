# Design: Brief 06 — A01 Visual Core (Frame, Skins, Today + Leave-by)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 06 — **A01 visual core** (look-and-feel lock) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design Writer (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-12 |
| **Status** | Draft — Kelby locks applied 2026-08-12 |
| **Depends on** | Briefs 01–05 **shipped** on production `:8091` (access, reminders, entry, cash, timeline). Gate green: migrations 8/8, collections 30/30. |
| **App-spec map** | **A01 visual core** only — frame, navigation chrome, design system, five skins, scope chip, **Today + Leave-by** painted for look lock |
| **Companion** | **Brief 06b** = remainder of app-spec §15 **A01** (device registration, store, sync, offline strip live behavior, Windows installer) |
| **Next product** | **Brief 07** = packing recommender (confirmed) |
| **Reference trip** | Norwegian Escape, 2026-09-26 → 2026-10-12, reservation `65851725` |
| **Authority** | `D:\projects\tripplanner\docs\app-spec.md` (client); product-spec for behavior locks deferred to later client briefs |

This document locks what Brief 06 **builds**: a runnable Qt/QML shell that is the **A01 visual core** — persistent frame, skin engine, scope chip chrome, and **two** screens (Today + Leave-by) painted from an in-process **design fixture** so Kelby can lock look and feel. It is detailed enough that `D:\projects\tripplanner\docs\build-brief-06-ui-appearance.md` can be written largely by transcription.

**Key Decision numbering:** All **K1–K20** in this document are **Brief 06** decisions. Cross-brief refs always use the full form (e.g. **Brief 05 K22**). Build brief must keep that prefix.

**A01 visual core (v1, locked 2026-08-12):** no PocketBase client, no device registration against `:8091`, no sync queue, no FCM, no real leave-by engine, no offline map tiles, no Windows installer. Screens read an in-process **design fixture** framed as chrome/layout paint — **not** pretend sync. Server Briefs 01–05 stay untouched. Full product sync client is **Brief 06b**, not 06.

---

## Overview

Server slices 01–05 delivered scopes, reminders, entry, cash, and the Escape timeline graph. **There is no client tree yet** under `D:\projects\tripplanner\` (only `docs\`, `pb\`, `tests\`, `tools\`, `data\`).

Kelby locks (2026-08-12, authoritative):

1. **Brief 06 = A01 visual core first** — frame, skins, scope chip, Today + Leave-by.
2. **Brief 06b** — device registration, store, sync, Windows installer (rest of app-spec §15 A01).
3. **Packing = Brief 07** (confirmed).
4. From app-spec (relayed): start at A01 — frame, skin engine, scope chip matter first; skins retrofitted later = repaint every screen.
5. **§12 reality check:** map screens to collections; mark which have live server on `:8091`. **A screen with no server does not ship a fake — it ships disabled with the brief that will fill it.**
6. Appearance / look-and-feel lock; couple of screens; **no full product sync client in 06.**

`app-spec.md` §15 lists **A01** as frame + navigation + design system + **all five skins** + scope chip + device registration + store + sync + Windows installer. This brief **brings the skin engine and frame forward** as the visual core, and **cuts** registration, store, sync, and installer to **Brief 06b** (resolved; was Q1).

**Default stance (locked):** ship a minimal Qt/QML app that shows **Today** and **Leave-by** under the persistent frame, with a working skin switcher across all five skins, design-fixture Escape day content, word-budget and contrast gates for those surfaces, and screenshot capture for Kelby’s review. **No network.** Other nav destinations are **disabled chrome** with a one-line pointer to the brief that fills them — never invented product data.

### Brief map (06 vs 06b vs 07)

| Slice | Owns | Does not own |
|---|---|---|
| **Brief 06** (this) | Frame, five-destination nav chrome, design tokens, **five skins**, scope chip + sync/offline chip as **chrome**, Today + Leave-by **design-fixture paint**, contrast + word-budget gates, look-lock screenshots | Network, store, sync, registration, installer, packing, live engines |
| **Brief 06b** | Device registration (§3.5), SQLite store, PocketBase sync + offline strip **behavior**, Windows unsigned-installer / SmartScreen story | Replacing the skin/frame work of 06; packing |
| **Brief 07** | Packing recommender | A01 remainder |

---

## Background & Motivation

### Current state

| Piece | State |
|---|---|
| Server | Briefs 01–05 on `:8091`; Escape 17 days + ~75 occasions Scope A |
| Client code | **None** in repo |
| Spec | `docs\app-spec.md` (2026-08-12) — navigation, skins, screens, word budget, A01–A09, **§12 screen-to-collection map** |
| Visual direction | Brochure look in `docs\brochure` — deep navy / cream / gold |
| HANDOFF next slice | **Brief 06** A01 visual core; **06b** A01 remainder; **07** packing — aligned with this brief |
| Stack lock | Android **and** Windows, one Qt/QML codebase (`app-spec.md` §0.1). Not Flutter. |

### §12 screen-to-collection reality (normative for this brief)

From `app-spec.md` §12 (and §0.2): live on `:8091` today for scopes, trips, days, occasions, activities, tasks, documents, entry, cash, expenses. **Rule (locked):** *A screen with no server behind it does not ship a fake. It ships as a disabled entry with one line naming the brief that will fill it.*

| Surface | §12 server state | Brief 06 ship shape |
|---|---|---|
| **Today** (occasions rail, day chrome) | **Live** — `trips`, `days`, `occasions`, `activities` (Brief 05) | **Design fixture paint** for look lock. May mirror Escape Day 6 / wireframe shape. **Must not** call `:8091`. **Must not** claim sync or “live from server.” Label fixture in code/comments and in any demo note. Optional later: read-only from a **local export file** checked into client fixtures — still not network. |
| **Leave-by** | **Not built** — `segments`, `places`, offline tiles, routing | **Design fixture numerals** (14:35, slack, subtraction) OK for look lock — **label as fixture**. Map pane = **placeholder** (gray grid). No GPS, tiles, routing, or leave-by engine. Live Leave-by product surface = app-spec **A06** (after 06b store exists). |
| **Scope chip** | **Live** — `scopes`, membership (Brief 01) | **Chrome only** from fixture (label + accent). No real scope writes. Live scope behavior rides store/sync in **06b** / later screens. |
| **Sync / offline chip** | Sync not built in client | Fixture Offline chrome (`off · 3`); tap → fixed §5.2 popover copy. **No queue.** Live strip = **06b**. |
| **Inbox / notifications bell** | Tasks/notices **Live**; push tokens disabled | Bell glyph + fixture unread count as chrome. No inbox screen. Inbox destination = **A02**. |
| **Plan** (nav) | Timeline/day detail data partly live (trips/days/occasions); Plan UI not shipped | **Disabled** nav entry + one line → **A03** fills it. **No fake timeline.** |
| **Prepare** (nav) | Inbox/docs/entry **Live**; packing **not built** | **Disabled** nav entry + one line → **A02** (inbox/docs/entry); packing called out as **Brief 07 / A07**. **No fake prepare hub.** |
| **Money** (nav) | Cash/expenses **Live** (Brief 04) | **Disabled** nav entry + one line → **A04**. **No fake budget/cash.** |
| **Memories** (nav) | Capture/albums **not built** | **Disabled** nav entry + one line → **A09+**. **No fake memories.** |
| Capture pair on Today | **Not built** | Visible **non-functional chrome** (disabled / “later”); hidden on Windows wide layout. |

**Cody must not invent a half-sync** “to show real occasions.” Brief 06 owns paint; Brief 06b owns talking to `:8091`.

### Why these two screens

| Screen | Spec | Why it unlocks look-and-feel |
|---|---|---|
| **Today** (`app-spec.md` §6.1) | Programme surface; hero photo; leave-by panel; occasion rail; med/capture chips; **skin control** lives here | Owns primary chrome + answer-first home + ornament (serif, gold rules). Proves Programme / Deck / Plain density. |
| **Leave-by** (`app-spec.md` §6.2) | Bridge surface; giant leave-by time; slack arc; offline map pane; subtraction behind `?` | Stresses Port / Night ashore / Bridge paint. Critical “sun at arm’s length” case that justified skins. Numerals over prose. |

**Not chosen for this slice:** Day detail (§7.2) — content-dense and packing-adjacent, but same Paper/Programme family as Today; less skin-contrast signal. Inbox / Cash / Packing — depend on product chrome already locked, and §12 forbids faking them. Capture controls may appear as **static chrome** on Today; live recording is out of scope.

### Pain points Brief 06 must close

1. **No visual artifact** Kelby can hold up and say “yes, that look.”
2. **Skin system not exercised** — Programme vs Port vs Deck is the design bet; it must be switchable before more screens pile on.
3. **Word budget and three-layer answer pattern** need a concrete QML string set to measure.
4. **Client path conventions** (where QML lives) need a first commit shape so later A0x briefs do not invent a second tree.
5. **§12 honesty** — disabled destinations name their filling brief; fixtures never masquerade as sync.

---

## Goals & Non-Goals

### Goals

1. **Runnable Qt/QML shell** on at least one desktop target (Windows on dad2023) that opens to Today.
2. **Persistent frame** — top bar (trip/day, scope chip, sync/offline chip, inbox bell), optional status strip, five-destination navigation (Compact bottom bar; Expanded left rail stub OK).
3. **Design token system** from `app-spec.md` §2.1–2.7, including all five skins: Programme, Port, Deck, Night ashore, Plain.
4. **Skin control on Today** — named swatches; instant apply; device-local preference (QSettings / equivalent); no sync.
5. **Today screen** painted from **design fixture**: Escape Day 6 / Ponta Delgada shape per §6.1 wireframe (hero, leave-by panel, occasion rail, chips). Capture pair as **non-functional chrome** (disabled or no-op) unless Kelby asks otherwise. Fixture framed as look-lock paint, not live server.
6. **Leave-by screen** painted from **design fixture**: Bridge layout per §6.2; subtraction behind `?`; map pane as gray-grid **placeholder** (no tile pack); warn/alert border states via fixture clock offset control for demos. Numerals labeled fixture in source.
7. **Navigation honesty (§12)** — Today ↔ Leave-by (from Today leave-by panel tap). Plan / Prepare / Money / Memories visible but **disabled**, each with **one line naming the brief that fills it** (A03 / A02+Brief 07 / A04 / A09+). Not empty “later” hubs. Not fake product data.
8. **Design fixture only** — hard-coded / JSON under client resources mirroring Escape Day 6 + sample leave-by arithmetic. **No PocketBase client. No HTTP to `:8091`.**
9. **Gates for this slice:** contrast token check (all five skins); word-budget parse on the two screens (≤40 app words at rest); screenshot set for Kelby review (default + 200% text scale per skin where practical).
10. **Document path map** so Brief 06b / 07 / A0x can add screens and sync without relocating theme code.

### Non-Goals (out of Brief 06 — many are Brief 06b)

**Brief 06b (do not start here):**

- Device registration, join codes, QR / six-word flow (`app-spec.md` §3.5)
- SQLite store, sync queue, conflict UI live behavior, offline strip **behavior** beyond fixture chrome
- Windows unsigned-installer packaging / SmartScreen download page (`app-spec.md` §3.5)

**Later / other briefs:**

- FCM / push tokens / notification chrome beyond a static bell glyph
- Live leave-by engine, GPS, offline map tiles, routing (**A06**)
- Capture (voice/photo/video) implementation; DeviceClock (**A05**)
- Day detail, timeline, inbox, documents, entry, cash, packing, memories, share flow, private module
- Android APK store release; Play signing
- Automatic skin proposals from light/time/place sensors (manual switcher only in Brief 06)
- Server migrations, hooks, `verify.ps1` PocketBase gate changes
- Packing recommender (**Brief 07** / app-spec **A07**)
- Bare `windeployqt` demo packaging — Ask Kelby only if needed for a look-lock share; not part of 06b installer story unless he says so

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Brief 06 = A01 visual core, appearance-only.** Design fixture data. No network calls to `:8091` or anywhere. | Kelby lock 2026-08-12. Server already green; do not couple visual brainstorming to sync. |
| **K2** | **Two screens only: Today (§6.1) + Leave-by (§6.2).** Shared frame + theme/skins required. | Chrome + Bridge contrast unlock look-and-feel faster than two Programme screens. |
| **K3** | **All five skins ship in the theme engine** even though only two screens exist. | `app-spec.md` §15 A01 / §2.7: skins retrofitted later = repaint tax. Contrast gate needs the full set. |
| **K4** | **Surfaces follow app-spec:** Today = Programme (leave-by **panel** may be Bridge inside the scroll); Leave-by screen = Bridge end-to-end. Skin paints both; layout unchanged across skins. | §2.2, §2.7 — skin changes paint/knobs only. |
| **K5** | **New client root:** `D:\projects\tripplanner\client\` (Qt/QML/C++). QML screens under `client/qml/screens/`; tokens under `client/qml/theme/`; components under `client/qml/components/`; minimal C++ under `client/src/`. | No client tree exists. One place for A01+. **Ask Kelby (Q2)** if a different root name is preferred. |
| **K6** | **Stack remains Qt/QML/C++ for Android + Windows.** Not Flutter/Dart. CMake or qmake — prefer **CMake** if both work on dad2023; Ask Kelby (Q3) if an existing Qt kit path is mandatory. | `app-spec.md` §0.1; HANDOFF settled decisions. |
| **K7** | **View / ViewModel / Domain layering from day one, but Domain engines are stubs.** TodayViewModel / LeaveByViewModel expose fixture properties; no PocketBase types in QML. | `app-spec.md` §13. Prevents “just bind the network in QML” debt. Store/Sync arrive in **06b**. |
| **K8** | **Fixture = Escape Day 6 (Ponta Delgada) shape** with four occasion cards matching §6.1 wireframe times/names; leave-by **14:35**, slack **2h 41m**, all-aboard **17:00**, distance **1.4 km**. Times are **design fixtures**, not live Brief 05 seed truth and not a sync claim. | Wireframe in app-spec is the visual brief; exact seed labels may differ — UI may use wireframe copy for this slice. |
| **K9** | **Word budget enforced for the two screens** per §2.8: ≤40 app words visible at rest; titles ≤3 words; buttons ≤2. Why-text only in popovers. Hero: one per screen max. | Kelby design lock; gate parses QML string set + capture. |
| **K10** | **Scope chip renders** with Scope A default accent `#1F5C8B`, label from fixture (e.g. “Trip”). Accent bar demo: at least one private-looking row/chip on Today if present in wireframe; otherwise chip + confirmation line in a stub picker is enough. **No real scope writes.** | §4.3 — most important control; must look right in every skin. |
| **K11** | **Sync/offline chip** shows fixture Offline state (`off · 3`) as chrome; tap opens fixed popover copy from §5.2. No queue. Live behavior = **06b**. | Proves quiet chrome; 1 word at rest. |
| **K12** | **Nav destinations + §12 no-fake rule:** five labels Today / Plan / Prepare / Money / Memories. Only Today active; Leave-by is a **stack push** from Today (not a sixth tab). Plan/Prepare/Money/Memories = **disabled chrome** + **one line naming the brief that fills them** (A03 / A02 & Brief 07 / A04 / A09+). Never fake product lists. Never an empty hub that looks like a working destination with invented content. | §4.1 + §12 Kelby lock 2026-08-12. |
| **K13** | **Serif recommendation:** Source Serif 4 for Programme/Deck headings; Port/Night ashore/Plain may suppress serif per §2.3 / §2.7. Bundle OFL fonts under `client/assets/fonts/`. | Spec recommended face; split allowed. |
| **K14** | **Automatic skin proposals deferred.** Manual swatches + (Windows) Ctrl+T cycle only. | Sensors/place logic is later A01/A06 territory; not needed to lock look. |
| **K15** | **Leave-by map = gray grid placeholder.** No tile download, no routing SDK. Numerals from fixture OK; label as fixture. | §12 Leave-by not built; appearance only; offline-map brief later (**A06**). |
| **K16** | **Capture pair on Today = visible chrome, non-functional** (disabled or toast “later”). Windows: hide capture pair per §6.1. | Avoids media-permission rabbit hole during look lock. |
| **K17** | **Server `verify.ps1` gate unchanged.** Add a **client** verify path (e.g. `client/tools/verify-ui.ps1` or CTest) for contrast + word-count + smoke launch — do not break PocketBase PASS line. | Fail-closed server gate stays sacred (HANDOFF). |
| **K18** | **Numbering locked:** this slice is **Brief 06** (A01 visual core). Packing recommender is **Brief 07**. HANDOFF already reflects this. | Kelby confirm 2026-08-12 (was Q6). |
| **K19** | **A01 split locked:** Brief **06** = visual core (this document). Brief **06b** = device registration + store + sync + Windows installer (rest of §15 A01). | Kelby confirm 2026-08-12 (was Q1). Do not silently absorb 06b work into 06. |
| **K20** | **Today/Leave-by data policy:** design-fixture (or optional local export file) for look lock only. Document in README/fixture header: “design fixture — not sync.” Prefer fixture over half-wired HTTP. **Calling the network is a Brief 06 defect.** | §12 Today is live on server, Leave-by is not — neither fact authorizes a Brief 06 PocketBase client. |

---

## Proposed Design

### High-level architecture

```mermaid
flowchart TB
  subgraph ui [QML View]
    Frame[AppFrame.qml]
    Today[TodayScreen.qml]
    Leave[LeaveByScreen.qml]
    Theme[Theme + SkinTokens]
  end

  subgraph vm [C++ ViewModels - no Qt UI types in logic]
    TVM[TodayViewModel]
    LVM[LeaveByViewModel]
    SkinCtrl[SkinController]
  end

  subgraph data [Design fixture - no network]
    Fix[escape_day6.json / in-code fixture]
  end

  Frame --> Today
  Frame --> Leave
  Today --> Theme
  Leave --> Theme
  Today --> TVM
  Leave --> LVM
  Frame --> SkinCtrl
  TVM --> Fix
  LVM --> Fix
```

### Persistent frame (all screens)

From `app-spec.md` §4.2:

```
┌─────────────────────────────────────────┐
│ Escape · Day 6          [Trip]   🔔 3   │  top bar
├─────────────────────────────────────────┤
│                                         │
│              screen content             │
│                                         │
├─────────────────────────────────────────┤
│  (status strip only when not synced)    │  optional
├─────────────────────────────────────────┤
│ Today  Plan  Prepare  Money  Memories   │  nav
└─────────────────────────────────────────┘
```

- One trip in fixture → trip label is **plain text**, not a button (§4.2 Kelby lock).
- Scope chip right; inbox bell with unread count (fixture `3`).
- Offline chip at trailing end of top bar per §5.2 (not a sentence strip at rest).
- Disabled destinations: keep the five labels; disabled entries show **one short line** naming the filling brief (word-budget: treat as Micro / not a paragraph). Example copy shape: `Plan · A03` / `Prepare · A02` / `Money · A04` / `Memories · A09` — exact strings may tighten to ≤6 words per §5.5 empty-state spirit.

### Today (§6.1) — locked layout

**Surface:** Programme (skin may repaint). Leave-by summary is a **Bridge panel** inside the scroll.

**Data:** design fixture (K8, K20). Not sync.

Content blocks (top → bottom):

1. Hero 3:2 — stock port plate or bundled placeholder image; overlay title **PONTA DELGADA**, Day 6, weather glyph.
2. Skin swatches control near day heading (§2.7 / §6.4).
3. Leave-by panel: **LEAVE BY 14:35** + slack bar **2h 41m** — tap → push Leave-by screen.
4. Horizontal occasion rail (fixture four cards): times/names per wireframe (09:30 Sete Cidades, 13:00 Lunch, 19:30 Dinner, 21:30 Show) — image plate + outfit glyph; tap may no-op or open a one-line stub sheet (Ask Kelby Q4).
5. Med chip + due count; capture pair (non-functional on phone layout; hidden on wide).

**Words at rest:** target ~20 app words (§6.1). Gate ≤40.

### Leave-by (§6.2) — locked layout

**Surface:** Bridge end-to-end.

**Data:** design fixture numerals; map is placeholder (K15, K20). Engine/GPS/tiles = not this brief.

1. Title **LEAVE BY** (≤3 words) + time **14:35** largest, position fixed.
2. `?` → subtraction popover (all aboard / tender / queue / walk / buffer / leave by) — arithmetic column, not prose.
3. Slack arc **2h 41m**.
4. Map pane gray grid + “you → pier” schematic + **1.4 km**.
5. Foot: all-aboard chip, walk ETA; primary **Start back** (no-op or stub); secondary `?`.
6. Demo control (debug/settings only): jump slack under 30m → `warn/500` border; past leave-by → `alert/500` + primary label **Take a taxi**.

**Ship time** labeled; device local in Micro at foot.

### Skins (token knobs)

| Skin | Ground | Text | Accent / notes |
|---|---|---|---|
| **Programme** *(default)* | `paper/50` `#FAF6EE` | `ink/900` | Gold rules; serif titles; full ornament |
| **Port** | `#FFFFFF` | `#000000` | No ornament; body 18 dp / weight 500; targets 56 dp; blue/red status |
| **Deck** | `navy/900` | `cream/50` | Gold accent; full ornament on dark |
| **Night ashore** | `#05070B` | `#C9BFAE` | Warm red accent; no white/blue; leave-by + capture stay active |
| **Plain** | `#FFFFFF` | `#000000` | One weight; no color-carried meaning |

Skin may change: colors, type size/weight steps, target min, ornament on/off.  
Skin may **never** change: layout of either screen (§2.7).

Contrast gate: 4.5:1 body, 3:1 large/meaningful borders — **per skin**, build-time check. Gold text on paper forbidden (§2.1).

### Word budget (build check)

| Element | Ceiling |
|---|---|
| Screen title | 3 words |
| Card heading | 4 words |
| Answer | number + unit |
| Button | 2 words |
| Chip | 2 words |
| App copy at rest / screen | **40 words** |

Why copy: `?` popover, one sentence ≤12 words (§5.1). Not standing on screen (except the three safety exceptions — none required on these two fixtures).

### Navigation & breakpoints

| Width | Behavior in Brief 06 |
|---|---|
| Compact `<600` | Bottom nav; Today full bleed; Leave-by full screen push |
| Medium / Expanded | Left nav rail; Today content; Leave-by can be stack or detail pane — **prefer stack** to avoid inventing a third layout before look lock (Ask Kelby Q5) |

### Client path map (proposed)

```
D:\projects\tripplanner\client\
  CMakeLists.txt
  qml\
    main.qml
    AppFrame.qml
    screens\
      TodayScreen.qml
      LeaveByScreen.qml
    components\
      ScopeChip.qml
      SyncChip.qml
      SkinSwatchRow.qml
      OccasionCard.qml
      WhyPopover.qml
      SlackBar.qml
      SlackArc.qml
      DisabledDestination.qml
    theme\
      Theme.qml
      SkinCatalogue.qml
      tokens\  (or JS/JSON token tables)
  src\
    main.cpp
    SkinController.h/.cpp
    TodayViewModel.h/.cpp
    LeaveByViewModel.h/.cpp
    fixture\FixtureTrip.h/.cpp
  assets\
    fonts\
    images\placeholders\
  tools\
    verify-ui.ps1
    wordcount_qml.py   (or equivalent)
    contrast_check.py
  fixtures\
    escape_day6.json   # header comment: design fixture — not sync
```

Exact filenames may adjust; **ownership rule:** theme tokens not duplicated inside screen files. **06b** will add `store/` + `sync/` beside `fixture/` without moving theme.

---

## API / Interface Changes

**None on PocketBase.** No new collections. No hook changes. No migration.

Client-internal interfaces (illustrative):

| Symbol | Role |
|---|---|
| `SkinController.currentSkin` | Enum/id; persists device-local |
| `SkinController.cycle()` | Windows Ctrl+T |
| `TodayViewModel` | heroTitle, dayIndex, leaveByHhmm, slackMinutes, occasions[], medDueCount, unreadCount, syncState |
| `LeaveByViewModel` | leaveBy, allAboard, slackMinutes, distanceKm, subtractionRows[], alertLevel |
| `FixtureTrip` | Loads `escape_day6.json` (design fixture) |

---

## Data Model Changes

**Server: none.**

**Client fixture fields (minimum):**

```
trip.label, day.index, day.portName, day.weatherC
occasions[]: start, label, weatherOrDressGlyph, imageKey
leaveBy: leaveBy, allAboard, tenderMin, queueMin, walkMin, bufferMin, slackMin, distanceKm
chrome: writeScopeLabel, writeScopeAccent, unreadCount, syncState, queuedCount
```

Do not invent production schema fields. Do not claim fixture equals Brief 05 seed labels. Do not present fixture as a synced store snapshot.

**Note:** `app-spec.md` §12 still names packing as “Brief 06, not built” in the collection table — that line is **stale** relative to Kelby’s 2026-08-12 lock (**packing = Brief 07**). This design brief and HANDOFF win for numbering; update app-spec §12 packing row when Kelby asks for a spec edit (not required to build 06).

---

## Alternatives Considered

| Alternative | Verdict |
|---|---|
| Today + Day detail | Rejected for slice-1 — weaker skin/surface contrast; Day detail is A03 |
| Today + Port plan | Port plan needs candidate photo set; heavier than leave-by Bridge proof |
| Full A01 in one brief (sync, registration, installer) | Rejected — split locked: visual core = **06**, remainder = **06b** |
| Flutter client | Rejected — settled Qt/QML (`app-spec` §0.1, HANDOFF) |
| Wire into live `:8091` for “real” occasions | Rejected for Brief 06 — couples UI brainstorm to auth/sync; invents half-sync; fixture faster and honest |
| Fake Plan/Prepare/Money/Memories content | Rejected — §12 no-fake rule |
| Single skin Programme only | Rejected — skins are the design bet |

---

## Security & Privacy Considerations

- **No credentials** in client fixture. No superuser secrets. No push tokens.
- Scope chip is **cosmetic** in this slice — do not teach a pattern where QML filters privacy; when sync arrives in **06b**, server remains authority (HANDOFF correction #2).
- Private module: **out of scope**; no lock-glyph demo required unless a fixture row is added — do not invent private content.
- Screenshot set for Kelby may include Escape port names — fine for personal project; do not publish screenshots with other travelers’ PII (none in fixture).

Server hazards (party filters, stamp gates, FCM/PII, pack twin sync, migration down) are **irrelevant** to this appearance slice — do not touch those code paths.

---

## Observability

- Log skin changes (id + timestamp) to console / simple file for demo debugging.
- First-frame timestamp log for Today (aspirational toward ≤2.0 s offline target) — soft metric in Brief 06, not a ship blocker if desktop cold start varies.
- Word-count and contrast scripts print PASS/FAIL lines suitable for `verify-ui.ps1`.
- Assert (smoke): no HTTP client initialized / airplane mode still paints Today.

---

## Rollout Plan

1. Land client skeleton + theme + Today (Programme) from design fixture.
2. Add remaining skins + swatch control; capture screenshot matrix.
3. Add Leave-by Bridge screen + warn/alert demo states; disabled nav pointers.
4. Kelby visual review — **look lock gate** before more screens.
5. **Brief 06b** (separate work order) adds registration / store / sync / installer.
6. No production server deploy. No FCM. No Play upload.

---

## Test Plan

### Theme / tokens

| Case | Expect |
|---|---|
| Each skin token set contrast | Body ≥4.5:1; large/border ≥3:1 |
| Gold text on paper | Absent (Programme) |
| Port ornament | Off |
| Night ashore | No pure white fill for large areas; leave-by controls still visible |
| Skin switch | Instant; no restart; layout geometry unchanged (same anchors) |

### Word budget / copy

| Case | Expect |
|---|---|
| Today app strings at rest | ≤40 words |
| Leave-by app strings at rest | ≤40 words |
| Screen titles | ≤3 words |
| Why popover | ≤12 words; not visible at rest |
| Sync chip at rest | Glyph + number only |
| Disabled nav copy | One short line; not a fake list |

### Smoke UI

| Case | Expect |
|---|---|
| Launch | Opens Today with design-fixture Day 6 |
| Tap leave-by panel | Opens Leave-by |
| Back | Returns Today |
| Ctrl+T (Windows) | Cycles five skins |
| Plan/Prepare/Money/Memories | Disabled; show brief pointer; do not navigate to fake screens |
| Capture pair | No media permission prompt on launch |
| Airplane / no network | App runs (never called network) |
| Fixture labeling | Fixture JSON / loader comments state design fixture, not sync |

### Explicit non-tests

- PocketBase isolation / migrations
- Real leave-by arithmetic vs GPS
- FCM
- Device registration / sync (**06b**)
- Android sun-glare field test (manual Kelby later)

---

## Open Questions

| # | Status | Notes |
|---|---|---|
| **Q1** Brief 06 narrowed A01 visual core vs **06b** for registration/store/sync/installer | **Resolved 2026-08-12** | K19 — 06 = visual core; 06b = A01 remainder |
| **Q2** Confirm client root `client\` | **Ask Kelby** | No existing tree; default `client\` |
| **Q3** Qt version / kit on dad2023 (e.g. 6.5+); CMake vs qmake | **Ask Kelby** | Do not invent kit path |
| **Q4** Occasion card tap: no-op vs stub sheet | **Ask Kelby** | Default = no-op for look lock |
| **Q5** Expanded layout: Leave-by as stack vs detail pane | **Ask Kelby** | Default = stack |
| **Q6** Packing renumber to Brief 07 | **Resolved 2026-08-12** | K18 — packing = Brief 07 |
| **Q7** Include Day detail as a **third** brainstorm screen? | **Ask Kelby** | Default = no; two screens locked |
| **Q8** Bundled hero image source (brochure asset vs simple plate) | **Ask Kelby** | Placeholder OK |
| **Q9** Disabled-nav microcopy exact strings (e.g. `Plan · A03`) | **Ask Kelby** | Default = brief id pointer, ≤6 words; not a paragraph |

No open question blocks drafting or executing the build brief with the defaults above. Q1 and Q6 no longer block.

---

## PR Plan

Ordered. Each PR leaves **server** `tools\verify.ps1` green (untouched logic). Client verify runs separately.

### PR1 — Client skeleton + theme tokens + Programme Today chrome

| | |
|---|---|
| **Title** | Add Qt client shell, design tokens, and Today design-fixture screen |
| **Files** | `client/**` skeleton, `TodayScreen.qml`, `AppFrame.qml`, theme tokens, fixture JSON (labeled), fonts, `client/tools/verify-ui.ps1` (smoke + wordcount stub), disabled-nav stub |
| **Depends on** | None |
| **Description** | App launches to Today / Programme with frame + design-fixture Day 6. No Leave-by yet. No network. Plan/Prepare/Money/Memories disabled with brief pointers. |

### PR2 — Five skins + swatch control + contrast gate

| | |
|---|---|
| **Title** | Implement five skins and Today skin swatches |
| **Files** | `SkinCatalogue`, `SkinController`, `SkinSwatchRow`, contrast check script, screenshot helper notes |
| **Depends on** | PR1 |
| **Description** | Programme / Port / Deck / Night ashore / Plain. Ctrl+T on Windows. Contrast PASS for all five. |

### PR3 — Leave-by Bridge screen + demo alert states

| | |
|---|---|
| **Title** | Add Leave-by screen with design-fixture countdown chrome |
| **Files** | `LeaveByScreen.qml`, `LeaveByViewModel`, Why subtraction popover, gray-grid map pane |
| **Depends on** | PR1–PR2 |
| **Description** | Navigation from Today panel; warn/alert border demo; word budget gate on Leave-by; map remains placeholder. |

### PR4 — Screenshot matrix + docs / HANDOFF note

| | |
|---|---|
| **Title** | Capture skin×screen matrix; document look-lock handoff |
| **Files** | `docs/` screenshot index or `client/docs/look-lock/`, HANDOFF pointer if needed, README client pointer stating fixture ≠ sync |
| **Depends on** | PR3 |
| **Description** | Artifacts for Kelby review. Next slices already named: **06b** (A01 remainder), **07** (packing). |

**Merge order:** PR1 → PR2 → PR3 → PR4.

---

## References

| Doc / path | Why |
|---|---|
| `D:\projects\tripplanner\docs\app-spec.md` §0.2, §2, §3, §4, §5.1–5.2, §5.5, §6.1–6.2, §6.4, **§12**, §13–16 | Authoritative client UI; §12 no-fake rule |
| `D:\projects\tripplanner\docs\product-spec.md` §6.4 | Leave-by behavior (engine later / A06) |
| `D:\projects\tripplanner\docs\HANDOFF.md` | Settled stack; Brief 06 / 06b / 07 numbering |
| `D:\projects\tripplanner\docs\access-control-contract.md` | Not implemented here; do not invent client-side filtering |
| `D:\projects\tripplanner\docs\brochure\` | Visual direction reference |
| `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` | Prior brief structure / Escape calendar context |
| `D:\projects\tripplanner\docs\build-brief-05-trip-day-occasion.md` | Work-order voice |

---

## Appendix A — Why not Day detail in Brief 06

Day detail (§7.2) is the Occasion model made visible and feeds packing. It is the right **third** screen after look lock, under app-spec **A03**. Including it now adds list/sheet density without proving Port/Bridge. Default excluded (Q7).

---

## Appendix B — Conflicts register

| Conflict | Resolution in this brief |
|---|---|
| HANDOFF “Brief 06 = packing” vs Kelby “UI appearance first” | **Resolved** — UI = Brief 06; packing = **Brief 07** (K18) |
| app-spec A01 full stack vs appearance-only | **Resolved** — visual core = **06**; registration/store/sync/installer = **06b** (K19) |
| app-spec §12 “no fake” vs fixture UI on Today (live collections exist) | Fixture is **explicit design paint for look lock**, not a shipped claim of sync; **no network** in 06 (K20). Disabled destinations for unbuilt **or unscoped** modules remain honest with brief pointers (K12). |
| app-spec §12 packing row still says “Brief 06” | Stale vs Kelby lock; **Brief 07** wins until app-spec edited |
| Brief 05 K22 “Qt UI out of scope” | Still true for Brief 05; Brief 06 **opens** Qt |

---

## Revision Summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-12 | Initial draft — Today + Leave-by appearance slice; Brief 06 numbering |
| 1 | 2026-08-12 | Kelby locks: retitle **A01 visual core**; map **06 vs 06b**; packing **07**; §12 no-fake + fixture policy (K12/K18–K20); resolve Q1/Q6 |

---

*End of Design Brief 06.*

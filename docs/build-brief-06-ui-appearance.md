# Build Brief 06 — A01 Visual Core (Frame, Skins, Today + Leave-by)

**For:** the assistant writing the code (Cody)  
**Status:** ready to build after design approval  
**Owner:** Kelby (`kelbyvp@gmail.com`)  
**Written:** 2026-08-12  
**Depends on:** Briefs 01–05 complete on production `:8091` (server gate green). **No server work in this slice.**  
**Design:** `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` (authoritative for locked decisions **Brief 06 K1–K20**)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins**.

**Key Decision numbering:** Every **K*** below is a **Brief 06** decision. Cross-brief refs
always use the full form, e.g. **Brief 05 K22 (Qt out of scope then)** vs **Brief 06 K2
(Today + Leave-by)**. Do not renumber.

**A01 visual core (locked 2026-08-12):** no PocketBase client, no auth, no sync, no FCM, no
real maps. **Design fixture** only — framed as look-lock paint, not pretend sync. Server
`D:\projects\tripplanner\tools\verify.ps1` must stay green and **unchanged in behavior**.

**Slice map:**

| Slice | You build here? |
|---|---|
| **Brief 06** — frame, skins, scope chip chrome, Today + Leave-by design fixture | **Yes** |
| **Brief 06b** — device registration, store, sync, Windows installer | **No** — out of scope |
| **Brief 07** — packing recommender | **No** — out of scope |

---

## 1. What you are building

A **Qt/QML/C++** desktop-runnable shell that is TripPlanner’s **A01 visual core** so Kelby
can lock look and feel:

```
AppFrame (top bar · scope chip · sync chip · nav)
  ├─ TodayScreen     Programme surface + Bridge leave-by panel + skin swatches
  └─ LeaveByScreen   Bridge surface (push from Today panel)
Theme engine         five skins: Programme, Port, Deck, Night ashore, Plain
Design fixture       Escape Day 6 / leave-by 14:35 — no network, not sync
Disabled nav         Plan / Prepare / Money / Memories → brief pointers (§12)
```

**Not a product sync client.** Not packing. Not full app-spec A01 — registration, store,
sync, and Windows installer are **Brief 06b** (see §8).

**Specification:** `D:\projects\tripplanner\docs\app-spec.md` §2, §4, §5.1–5.2, §5.5,
§6.1–6.2, §6.4, **§12**, §13–16.  
**Design detail:** `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` — K1–K20,
§12 table, layouts, PR stack, gates.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

Server Briefs 01–05 shipped access, reminders, entry, cash, and the Escape timeline graph.
There is **no client tree** in the repo yet. Kelby’s locks for this conversation
(2026-08-12):

1. Brief 06 = **A01 visual core first** — frame, skins, scope chip, Today + Leave-by.  
2. Brief 06b = rest of A01 (registration, store, sync, Windows installer).  
3. Packing = **Brief 07**.  
4. §12: a screen with no server does not ship a fake — disabled + brief that fills it.  
5. Appearance only; couple of screens; **no network in 06.**

`app-spec.md` §15 A01 puts frame + **all five skins** first because skins retrofitted later
mean repainting every screen. This brief is that visual core, narrowed to **Today + Leave-by**
so Programme vs Port/Bridge contrast is visible immediately.

This slice must ship:

1. Runnable client under `D:\projects\tripplanner\client\`.  
2. Persistent frame + five-destination nav chrome (only Today active; others **disabled with brief pointers**).  
3. Theme tokens + **five skins** + Today swatch control (+ Ctrl+T on Windows).  
4. Today **design-fixture** screen per §6.1.  
5. Leave-by **design-fixture** screen per §6.2 (gray-grid map placeholder; numerals labeled fixture).  
6. Contrast + word-budget checks for those surfaces.  
7. Screenshot path for Kelby’s look-lock review.  
8. Zero HTTP / PocketBase usage (airplane-mode proof).

---

## 3. State as of this brief — verified 2026-08-12

| Item | State |
|---|---|
| Gate (server) | `PASS migrations 8/8 collections 30/30 ruled assertions 145/145` (HANDOFF) |
| PocketBase production | SERVER-2019 `:8091` — **do not call it from this slice** |
| §12 Today / occasions | **Live** on server (Brief 05) — still **fixture-only in the client** for 06 |
| §12 Leave-by | **Not built** on server — fixture numerals + placeholder map only |
| Client directory | **Missing** — you create `D:\projects\tripplanner\client\` |
| Stack | Qt/QML/C++ Android + Windows (`app-spec.md` §0.1). **Not Flutter** |
| Design | `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` |
| Brochure reference | `D:\projects\tripplanner\docs\brochure\` |
| HANDOFF numbering | Brief 06 visual core / 06b A01 remainder / 07 packing — already aligned |
| Superuser / FCM / ops scripts | Irrelevant here — leave alone |

If Qt kit path on dad2023 is unclear, **Ask Kelby (design Q3)** once — do not guess a version
and do not install silently into system paths without noting it in the PR.

---

## 4. Locked product rules (do not “improve”)

1. **No network.** No PocketBase SDK usage. No HTTP to `:8091`. Design fixture only (K1, K20).  
2. **Screens:** **Today** + **Leave-by** only as real destinations (K2).  
3. **All five skins** in the theme engine (K3). Layout identical across skins (K4).  
4. **Client root** `D:\projects\tripplanner\client\` unless Kelby answers Q2 with another name (K5).  
5. **Qt/QML/C++** — View QML, ViewModels C++ without Qt UI types in logic (K6–K7).  
6. **Fixture shape** matches app-spec §6.1–6.2 wireframes (leave-by **14:35**, slack **2h 41m**, Day 6 Ponta Delgada) and is labeled **design fixture — not sync** (K8, K20).  
7. **Word budget:** ≤40 app words at rest per screen; titles ≤3; buttons ≤2; why behind `?` (K9).  
8. **Scope chip + offline chip** are chrome with fixture values — not real privacy or sync (K10–K11).  
9. **Five nav labels**; Leave-by is a **stack push**, not a sixth tab (K12).  
10. **§12 no-fake:** Plan → **A03**; Prepare → **A02** (packing note **Brief 07 / A07**); Money → **A04**; Memories → **A09+**. Disabled + one line each. No invented lists (K12).  
11. **Source Serif 4** (or Ask Kelby) for Programme/Deck headings; Port/Plain/Night may drop serif (K13).  
12. **No automatic skin proposals** — manual + Ctrl+T only (K14).  
13. **Map = gray grid** — no tile pack (K15).  
14. **Capture pair non-functional**; hidden on wide/Windows layout (K16).  
15. **Do not modify** server migrations, hooks, or `tools\verify.ps1` ArgumentList behavior (K17).  
16. **Do not start Brief 06b** (registration / store / sync / installer) or **Brief 07** packing (K18, K19).  
17. **Do not half-wire sync** “because Today’s collections are live on §12.” Live server ≠ authorized client network in 06 (K20).

---

## 5. The model (short)

```
SkinCatalogue → tokens (colors, type steps, target min, ornament)
SkinController → device-local current skin
FixtureTrip → TodayViewModel / LeaveByViewModel   # design fixture, not Store
AppFrame → hosts nav + chrome; stacks Today / LeaveBy; disabled destinations
```

### §12 application (must follow)

| Surface | Ship in 06 as |
|---|---|
| Today | Design-fixture paint (look lock). Comment/header: not sync. |
| Leave-by | Fixture numerals + placeholder map. Not engine. Live Leave-by = **A06** later. |
| Plan / Prepare / Money / Memories | Disabled chrome + brief pointer. No fake content. |
| Scope / sync chips | Cosmetic fixture chrome. Live behavior = **06b**. |

### Today blocks (must match design)

1. Hero 3:2 + port title overlay  
2. Skin swatch row  
3. Leave-by Bridge panel (tap → Leave-by)  
4. Horizontal occasion rail (four fixture cards)  
5. Med chip; capture chrome (no-op)

### Leave-by blocks (must match design)

1. LEAVE BY + large time (fixed position)  
2. `?` subtraction popover (column of figures)  
3. Slack arc  
4. Gray-grid map pane + distance  
5. Primary/secondary actions (stub); warn/alert demo via debug control

### Skin table (normative — copy from app-spec §2.7)

| Skin | Ground | Text | Ornament |
|---|---|---|---|
| Programme (default) | `#FAF6EE` | ink | Full |
| Port | `#FFFFFF` | `#000000` | None; larger/heavier body; 56 dp targets |
| Deck | `navy/900` | `cream/50` | Full on dark |
| Night ashore | `#05070B` | `#C9BFAE` | None; no white/blue wash |
| Plain | `#FFFFFF` | `#000000` | None; one weight |

---

## 6. The work (PR stack)

Ordered for **code**. Each PR leaves server `D:\projects\tripplanner\tools\verify.ps1` green.
Run client `D:\projects\tripplanner\client\tools\verify-ui.ps1` for UI checks once it exists.

### Step 1 — Skeleton + Programme Today (PR1)

| | |
|---|---|
| **Title** | Add Qt client shell, design tokens, and Today design-fixture screen |
| **Files** | `D:\projects\tripplanner\client\CMakeLists.txt` (or project file)  
| | `D:\projects\tripplanner\client\src\main.cpp`  
| | `D:\projects\tripplanner\client\qml\main.qml`  
| | `D:\projects\tripplanner\client\qml\AppFrame.qml`  
| | `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml`  
| | `D:\projects\tripplanner\client\qml\theme\Theme.qml` (+ token tables)  
| | `D:\projects\tripplanner\client\qml\components\` (ScopeChip, SyncChip, OccasionCard, SlackBar, DisabledDestination, …)  
| | `D:\projects\tripplanner\client\src\TodayViewModel.*`  
| | `D:\projects\tripplanner\client\src\fixture\*`  
| | `D:\projects\tripplanner\client\fixtures\escape_day6.json` (header: design fixture — not sync)  
| | `D:\projects\tripplanner\client\assets\...`  
| | `D:\projects\tripplanner\client\tools\verify-ui.ps1` (create smoke) |
| **Depends on** | None |
| **Server migrations** | Unchanged (**8/8**) |

Launch shows Today / Programme with frame + design fixture. No Leave-by yet. No network
libraries required.

**Minimum checks:** app starts; trip label plain text (single trip); offline chip glyph+number;
nav shows five labels; Plan/Prepare/Money/Memories are **disabled with brief pointers** and do
not open fake product screens; fixture file comments say not sync.

### Step 2 — Five skins + contrast (PR2)

| | |
|---|---|
| **Title** | Implement five skins and Today skin swatches |
| **Files** | SkinCatalogue / SkinController / SkinSwatchRow; persist device-local; contrast script; Ctrl+T shortcut |
| **Depends on** | PR1 |

All five skins switch instantly. Layout geometry unchanged. Contrast gate PASS. Port raises
body size/weight and target min per spec.

### Step 3 — Leave-by (PR3)

| | |
|---|---|
| **Title** | Add Leave-by screen with design-fixture countdown chrome |
| **Files** | `LeaveByScreen.qml`, `LeaveByViewModel.*`, WhyPopover subtraction, gray-grid map, warn/alert demo hook |
| **Depends on** | PR1–PR2 |

Today leave-by panel navigates here. Word-budget gate includes Leave-by. Map never requests
network tiles. Numerals remain fixture-labeled.

### Step 4 — Look-lock artifacts + docs touch (PR4)

| | |
|---|---|
| **Title** | Capture skin×screen matrix; point HANDOFF / README at look-lock |
| **Files** | Screenshot index under `client/docs/look-lock/` (or `docs/look-lock/`); client README stating fixture ≠ sync and next slices **06b** / **07** — HANDOFF already names them; only edit HANDOFF if a pointer is missing |
| **Depends on** | PR3 |

#### Ops checklist — appearance slice (no SERVER-2019 deploy)

1. Build and run client on dad2023 Windows.  
2. Walk five skins on Today and Leave-by.  
3. Confirm server `:8091` and Health Tracker `:8090` untouched.  
4. Confirm airplane / no-network run still paints Today.  
5. Run `client\tools\verify-ui.ps1` → PASS.  
6. Run server `tools\verify.ps1` → still PASS.  
7. Deliver screenshot matrix to Kelby for look lock.  
8. Do **not** enable FCM, registration, store, or sync.  
9. Do **not** commit secrets, `pb_data`, or absolute machine-only kit paths without documenting them.

---

## 7. Definition of done

**Done means:**

- `D:\projects\tripplanner\client\` builds and launches on dad2023 Windows  
- Today paints **design-fixture** Escape Day 6 per §6.1 blocks  
- Leave-by paints **design-fixture** Bridge layout per §6.2 blocks (placeholder map)  
- All five skins switch from Today swatches; Ctrl+T cycles on Windows  
- Contrast check PASS for all five skins  
- Word-budget check PASS for Today and Leave-by (≤40 app words at rest)  
- Plan / Prepare / Money / Memories disabled with brief pointers; **no fake product data**  
- No network calls on launch or navigation (offline run / no client HTTP deps)  
- Capture pair does not prompt for mic/camera on launch  
- Server `verify.ps1` still PASS with migrations **8/8**, collections **30/30**  
- Screenshot matrix available for Kelby look-lock review  
- Fixture artifacts explicitly labeled design fixture / not sync  
- No paid APIs; no scrapers; no temp cruft left in repo  
- **06b** items (registration, store, sync, installer) and **07** packing **not** started  

**Edge / required tests:** design Test Plan — do not skip contrast, word budget,
skin-layout-stability, or disabled-nav honesty.

---

## 8. Not in this slice

**Brief 06b (explicitly deferred — do not implement):**

- PocketBase auth, join codes, device registration  
- SQLite store, sync queue, conflict resolution UI, live offline-strip behavior  
- Windows SmartScreen installer story / unsigned installer packaging  

**Other out-of-scope:**

- FCM / push  
- Live leave-by engine, GPS, offline map tiles, routing (**A06**)  
- Voice / photo / video capture implementation (**A05**)  
- Day detail, timeline list, inbox, documents, entry, cash, packing, memories, share  
- Private module UI  
- Android Play release  
- Automatic skin proposals (light/time/place)  
- Server migrations, hooks, seed scripts, ops-brief0N scripts  
- Packing recommender (**Brief 07** / **A07**)  
- Half-sync “read-only PocketBase” shortcuts  

Bare local `windeployqt` for a look-lock zip is **Ask Kelby** only — not 06b’s installer story.

---

## 9. Ask Kelby before you

- Change client root away from `client\` after work starts  
- Add a third screen (e.g. Day detail) before look lock  
- Wire the UI to live `:8091` “to save fixture work” or “because §12 says Today is live”  
- Spend money on fonts, map SDKs, or UI kits  
- Replace Qt with Flutter or another stack  
- Start **06b** (registration / store / sync / installer) inside this brief  
- Start packing (**Brief 07**)  
- Touch the private module  
- Expose or call production push tokens  

Defaults for open design questions: occasion card tap = **no-op** (Q4); Leave-by =
**stack push** on all widths (Q5); disabled-nav microcopy = brief id pointer ≤6 words (Q9).

**Resolved — do not re-ask:** Q1 (06 vs 06b split), Q6 (packing = Brief 07).

---

## 10. Working alongside others

1. Run `git status` and `D:\projects\tripplanner\tools\verify.ps1`. Do not build client work
   on a red server gate — fix server red first or stop.  
2. Prefer PR order: skeleton+Today → skins → Leave-by → screenshots/docs.  
3. Commit in small, described steps. Full paths in notes.  
4. Keep server and client verify commands separate; do not fold UI checks into the
   PocketBase PASS line.  
5. Leave both gates green when you stop.

The gate is the contract between whoever is working. Leave it green.

---

## 11. Quick path map

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` | Locked design Brief 06 K1–K20 |
| `D:\projects\tripplanner\docs\build-brief-06-ui-appearance.md` | This work order |
| `D:\projects\tripplanner\docs\app-spec.md` | Client IA, skins, Today, Leave-by, **§12**, word budget |
| `D:\projects\tripplanner\docs\product-spec.md` §6.4 | Leave-by product behavior (engine later / A06) |
| `D:\projects\tripplanner\docs\HANDOFF.md` | Stack locks; 06 / 06b / 07 numbering |
| `D:\projects\tripplanner\docs\brochure\` | Visual direction |
| `D:\projects\tripplanner\client\` | **New** Qt/QML tree (you create) |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Client smoke / contrast / word budget |
| `D:\projects\tripplanner\tools\verify.ps1` | Server gate — do not break |
| `Z:\Dad\Coding\TripPlanner\pb\` | Production PB — **do not touch for this slice** |

---

## 12. Contract for later client briefs (do not implement here)

After look lock:

- **Brief 06b** may assume theme tokens + five skins + AppFrame exist, and will add
  registration, SQLite store, PocketBase sync, and Windows installer without relocating
  theme code. ViewModels gain a Store feed; they still do not call the network from QML.  
- **Brief 07** (packing) hangs off Brief 05’s occasion graph — data is already on `:8091`
  when sync is wired.  
- Day detail (**A03**) and other A0x screens follow the “one QML file per screen” pattern
  proved by Today / Leave-by.  
- §12 no-fake rule remains: enable a destination only when its brief fills it; do not ship
  invented content for missing servers.

---

*End of Build Brief 06.*

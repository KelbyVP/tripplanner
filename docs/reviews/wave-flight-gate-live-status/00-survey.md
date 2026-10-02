# Survey — wave-flight-gate-live-status

This survey covers adding departure-gate display and live flight status (delays, cancels, gate changes, time shifts) to the Today travel cards, the flight enter/share sheet, and share text. It is being written now: the wave brief and the existing reservation surfaces are being read, the current data model (`data_json`) is being inspected for where gate and status fields would live, and candidate live data sources usable from the phone/host are being compared. The verdict will either recommend writing `01-spec.md` next or name the blockers.

## 0. Wave brief status

`docs/reviews/wave-flight-gate-live-status/00-wave-brief.md` **does not exist on disk** (the directory held only this survey when the read was attempted). The wave goal used here is the one stated in the job prompt: (1) show the departure gate for each flight at the airport; (2) show live flight status / plan changes (delays, cancels, gate changes, time shifts) on the Today travel cards, the flight enter/share sheet, and share text. If a brief lands later, diff it against this survey before the spec.

## 1. What already exists (confirms the Cody scan)

**No gate or live-status field exists anywhere in the reservation surfaces.** An independent scan of `host/TravelItemViewModel.cpp`, `host/TravelItemStore.cpp`, `features/today/qml/TravelItemCard.qml`, `app/qml/components/TravelItemSection.qml`, and `client/qml/travel/TravelItemSheet.qml` for `gate|delay|cancel|live|terminal` returns only false positives (a "Cancel" button label, delegate matches). Confirmed:

- **`data_json` schema today** (`host/TravelItemViewModel.cpp:432-443`): flight items store `airline`, `flightNumber`, `departureAirport/Time`, `arrivalAirport/Time`, `confirmation`, `seat`, `notes`, and a `legs[]` array where each leg carries `legIndex, airline, flightNumber, departureAirport/City/Time, arrivalAirport/City/Time, seat` — no `gate`, no `status`, no estimated/actual times. Hotel items store `hotelName, address, confirmation, roomType, notes` (`:507-513`).
- **Wire schema** (`host/pb_migrations/023_trip_items.js:62-72`): `trip_items` is codified as `trip_id, item_type, date, endDate, traveler_id, author_id, title, details (max 2000), data_json (text, no max)`. `data_json` is an opaque free-text field — gate/status can be added **without any migration**.
- **Persistence + sync** (`host/TravelItemStore.cpp`): local JSON file (`travel_items.json` via `AppDataLocation`) + remote PocketBase `https://pb.rock-my-retirement.com/api/collections/trip_items/records` (overridable `TP_TRAVEL_SYNC_URL`), last-write-wins merge on `updated` (`:347`). Pull happens **once**, in the constructor (`:96-101`); every `saveItem` pushes. `Travel.refresh()` (`TravelItemViewModel.cpp:644-650`) re-pulls on demand but no QML caller invokes it.
- **Existing network doors from the client (all C++, QML network is blocked by `BlockedQmlNetwork`):** (a) the trip_items sync above; (b) `lookupFlight` (`TravelItemViewModel.cpp:266-350`) posts to an OpenAI-compatible LLM door — env `TP_FLEET_DOOR_URL`, default `http://spark-c076.local:8000/v1/chat/completions` — and falls back to a synthetic schedule (`doFallbackLookup`, `:203-264`) which fabricates SNA→JFK legs.
- **Surfaces:** `AppFrame.qml:318` hosts `TravelItemSection.qml` (Mine/All filter, +Flight/+Hotel, card Repeater); `TravelItemCard.qml` renders traveler/type chips, `title`, `details`, the `FlightRouteMap` cartoon for `legs`, `notes`, share/edit/clone buttons; `shareText` flight branch is `TravelItemViewModel.cpp:564-581`, hotel branch `:582-595`.
- **Related wave state:** wave-flight-enter-share has `01-spec.md` + `02-spec-review-r1.md` (8 major findings) but **no implementation has landed** — the code still matches the pre-spec tree (shareText ignores `legs`; `cloneForTraveler` is reachable only via the edit-sheet clone flow).

## 2. Candidate live data sources

Five shapes were considered; all are compared against two hard constraints: the app is Qt/QML on **Windows and Android** (QML network blocked, C++ `QNetworkAccessManager` is the proven door), and the app is offline-first for a sailing where the phone is frequently without usable internet.

| Option | What it gives | Gate data | Cost / auth | Verdict |
|---|---|---|---|---|
| **A. Aviationstack, direct from phone** | REST live schedule endpoint; status (`scheduled/delayed/cancelled/landed`), delay minutes, estimated/actual times, departure gate, terminal | Yes (departure gate in live responses) | Free tier **100 req/month** — too small; paid from ~$50/mo. API key embedded on each device | Simplest code path, but the key ships to 4 phones and each traveler polling separately multiplies quota burn |
| **B. FlightAware AeroAPI, direct from phone** | Best-in-class: gate, delay, cancellation, per-leg, historical | Yes | Per-query credits (~$0.01–0.05), account approval required | Most reliable data, real cost per refresh; same key-on-device problem as A |
| **C. Server-side proxy on the existing PocketBase host, provider behind it** | A new `pb_hooks` route (PocketBase JSVM `$http.send` does outbound HTTPS) fetches provider status for `trip_items` rows whose `date` is today/±1, caches it, and the phone reads it from the same host it already syncs `trip_items` from | Whatever the chosen provider gives | One key, **server-side only**; one fetch shared by all four travelers' devices | Recommended. Matches the existing sync host (`pb.rock-my-retirement.com`), keeps the key off devices, and makes the refresh cadence a server concern |
| **D. Extend the Fleet AI LLM door** (`spark-c076.local:8000`) | `lookupFlight` already returns JSON from this door; a "current status" prompt is trivial to add | Only what the model claims | Free (LAN) | **Rejected as the source of truth.** An LLM cannot know today's gate/delay; hallucinated status displayed as live is worse than no status. Reachability is also LAN/Tailscale-bound while `pb.rock-my-retirement.com` is public. The prompt's "do not change Spark models" fence is respected by not touching the door at all |
| **E. OpenSky Network** | ADS-B positions, free | **No gate, no airline status** | Free | Rejected — does not answer the goal |

**Recommendation: Option C, with Aviationstack as the initial provider.** Risks, named so the spec can decide around them:

1. **Provider accuracy on the Barcelona end** — Aviationstack's gate coverage is strong for US carriers/airports and weaker for some EU carriers. The wave must define the UI for "status known, gate unknown" (gate row omitted, not blank).
2. **Quota/cost is Kelby's decision** — the trip has ~8–12 legs total, but only the flights dated today (±1) ever need polling; at a 10–15 min cadence a travel day costs a few hundred provider calls shared across the whole party. Free tier (100/mo) does not cover one travel day; the paid tier is the realistic floor. **This is the one decision the survey cannot make** (which provider, whose account, whose card).
3. **PocketBase JSVM outbound fetch** (`$http.send`) must be verified against production 0.39.5 before the spec freezes the design — if it is unusable, Option A with a proxy *fallback* becomes the fallback plan, not a redesign.
4. **Provider outage ≠ data loss** — the phone must always render last-known status from `data_json` (section 3), so a dead provider degrades to stale-with-timestamp, never to a blank card.

## 3. Where gate + status live, refresh cadence, offline

**Shape inside `data_json` (per flight item, no migration needed):**

```
data.live = {
  fetchedAt: "2026-09-25T14:02:11Z",
  source: "aviationstack",
  status: "delayed",              // scheduled | delayed | cancelled | landed | unknown
  delayMinutes: 35,
  legs: [ { legIndex: 1, gate: "B4", terminal: "C", scheduledDep: "...", estimatedDep: "...", status: "delayed" } ]
}
```

- Top-level `data.live` holds the item-level verdict; per-leg entries hold gate/terminal/estimated times so multi-leg itineraries answer "which gate at which airport" per segment. Unknown/absent fields are simply absent — the UI omits the row (no "Gate: —" placeholders).
- `mapFromTravelItem` (`TravelItemViewModel.cpp:32-84`) exposes it as one `live` QVariantMap key; QML reads `itemData.live.gate`-style paths. Old items without `live` render exactly as today (backward/forward compatible with items synced from production `trip_items` whose rows predate the field — `data_json` is free text with no `max` in `023_trip_items.js:71`).
- `TravelItemStore` needs **no schema change**: `dataJson` is an opaque string both locally and on the wire, and the LWW merge on `updated` already handles a device receiving fresher `live` blocks. One decision for the spec: status refreshes should NOT bump `updated` in a way that clobbers human edits from another device — the proxy should write status server-side (or via one designated writer) rather than having every phone PATCH the shared row.

**Refresh cadence:**
- Server (Option C): a pb_hooks route (or `pb_cron`) that only considers items whose `date` is today/±1, at ~10–15 min while any such item exists, writing the result into the row's `data_json` (or a parallel `flight_status` cache row keyed by airline+flight+date). Cache-first: identical airline+flight+date for all four travelers means one provider fetch serves the whole party.
- Client: piggyback on the existing pull — `Travel.refresh()` exists (`TravelItemViewModel.cpp:644-650`) but no QML calls it; the Today screen should invoke it on appear and expose a manual "Refresh status" affordance on flight cards. **No background polling on Android** (battery + no network at sea); explicit refresh + refresh-on-foreground is the right default.
- `details` (the human-readable string) stays the static scheduled itinerary; live status rides only in `data.live` so static and live never fight over one string.

**Offline:** `data.live` persists in `travel_items.json` locally and syncs through `trip_items` like every other field, so the last-known status/gate is on the device before the phone loses connectivity (pre-cruise sync covers it). Renders stale with `fetchedAt` shown ("Gate B4 · 2 h ago"); a failed refresh keeps last-good — the same fail-honest shape as Brief 10/11 last-good caches.

## 4. Surfaces to touch vs leave alone

**Touch:**
- `host/TravelItemViewModel.cpp/.h` — expose `live` in `mapFromTravelItem`; add a `refreshFlightStatus`/pull hook; **flight branch of `shareText`** (`:564-581`) gains a status line ("Status: Delayed 35 min · Gate B4") only when `data.live` exists; share text for items without live data stays byte-identical.
- `features/today/qml/TravelItemCard.qml` — one status row (chip or text line) under `details`, plus optional "Refresh status" affordance; gate shown on the leg row / route area.
- `client/qml/travel/TravelItemSheet.qml` — **flight branch only**: after `lookupFlight` fills fields, show a fetched-status line in the enter/share sheet. Hotel fields (`:500-536`) are out of bounds.
- `app/qml/components/TravelItemSection.qml` — only if wiring the refresh affordance needs a pass-through.
- Server (Option C): new `pb_hooks` route + cache, with tests in `host/tests/` per the gate's explicit test list.

**Leave alone (hard boundaries):**
- **Hotel:** `saveHotel`, the hotel branch of `shareText` (`:582-595`), hotel sheet fields, hotel cards — hotel wave owns them and wave-flight-enter-share's spec already locks "hotel output byte-identical" as its own regression guard.
- **wave-flight-enter-share scope:** do not implement its D2 (multi-leg shareText) / D3 (N-traveler chooser) here, and do not restructure `shareText` into its "format seam" — this wave only appends an optional live-status line to the existing flight format. Sequencing risk below.
- **Spark / Fleet AI door:** no changes to `spark-c076.local:8000`, its models, or `TP_FLEET_DOOR_URL` behavior; `lookupFlight` stays a schedule lookup. `doFallbackLookup`'s synthetic SNA→JFK fabrication must never feed the live-status path.
- **Sync protocol:** `pushRemote`/`deleteRemote`/`refreshRemote` stay as-is; no new client→server write path for status.
- `FlightRouteMap.qml` — visual only, no data role.
- Access rules: `trip_items` is T5 in-tree (`023_trip_items.js`); do not loosen rules to serve status — the status data rides the same collection and the 023-apply/auth window is Brief 26's, not this wave's.

## 5. Verdict

**Recommend writing `01-spec.md` next.** No structural blocker exists: `data_json` is free text (no migration), the client already has C++ network precedent, the offline story is just "last-good in `data_json`", and the surfaces are small and precisely located. The spec must carry four open decisions, three of which are Kelby's:

1. **Provider + budget (Kelby decides):** which live-data provider and whose API key. Survey default is Option C (server-side proxy on the PocketBase host) with Aviationstack as the initial provider; the spec should be written so the provider is a swappable seam, not a hard-coded assumption.
2. **`$http.send` verification:** confirm PocketBase 0.39.5 JSVM outbound HTTPS works on the production host before the spec freezes Option C; if it fails, fall back to direct-from-phone (Option A) with the key trade-off stated.
3. **Sequencing vs wave-flight-enter-share:** both waves edit `TravelItemViewModel.cpp` and the flight branch of `shareText`. Enter-share is spec'd and reviewed (R1 has 8 majors) but unimplemented. Either land enter-share first (so this wave appends to its final share format), or commit this wave to a pure append that survives the seam extraction — pick one in the spec.
4. **Status write authority:** who writes `data.live` (server cron vs. one client on refresh) so live-status writes cannot clobber concurrent human edits to the same `trip_items` row under the LWW `updated` merge.

The missing `00-wave-brief.md` is noted in section 0 but does not block: the prompt states the goal and the surfaces it names all exist in the tree.

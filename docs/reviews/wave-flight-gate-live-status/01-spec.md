# Spec: wave-flight-gate-live-status

## Problem

Travelers using TripPlanner's Today travel cards currently see only the static flight details they entered at booking time: flight number and scheduled times. They have no in-app visibility into the departure gate or into real-world plan changes — delays, cancellations, gate changes, or time shifts — and any such changes only surface when they manually check the airline or an airport display. This spec covers surfacing the departure gate and live flight status on Today travel cards, the flight enter/share flow, and derived share text, so the app reflects what is actually happening with the flight rather than what was planned when it was entered.

Note on the wave brief: `00-wave-brief.md` does not exist on disk (survey §0 records this). The operative goal is the one stated in the job prompt, and every surface it names exists in the tree; this spec follows the prompt and the survey's verified findings.

## Non-goals

- **Do not amend wave-flight-enter-share.** Its spec (`docs/reviews/wave-flight-enter-share/01-spec.md`) and R1 review exist but nothing of it has landed. This wave does not implement its D2 multi-leg shareText restructure, D3 traveler chooser, or its format-seam extraction; the only change to `shareText` here is an appended optional live-status line (below). Conversely, this wave's append must survive enter-share's future seam extraction.
- **No hotel.** `saveHotel`, the hotel branch of `shareText` (`host/TravelItemViewModel.cpp:582-595`), hotel sheet fields (`client/qml/travel/TravelItemSheet.qml:502-536`), and hotel cards stay byte-identical.
- **No Spark/Fleet AI model changes.** `lookupFlight` (`host/TravelItemViewModel.cpp:266-350`) and `TP_FLEET_DOOR_URL` behavior are untouched; the LLM door is rejected as a live-status source (an LLM cannot know today's gate — hallucinated "live" data is worse than none). `doFallbackLookup`'s synthetic SNA→JFK legs (`:203-264`) must never feed the live-status path.
- **No new client→server write path for status.** The phone never PATCHes status into `trip_items`; the server is the sole status writer.
- **No access-rule changes.** `trip_items` stays T5 (`host/pb_migrations/023_trip_items.js`); no rules are loosened to serve status.
- **No device background polling or push notifications.** No arrival-gate display (goal is the departure gate). No historical flight tracking.

## Design decisions

### D1. Data source — server-side proxy on the existing PocketBase host, provider behind it (survey Option C)

A new pb_hooks file fetches live status from a commercial provider (Aviationstack as the initial provider), and the phone reads the result from the same host it already syncs `trip_items` from. One API key, server-side only; one fetch serves all four travelers' devices since they share the same airline+flight+date.

- **New hook:** `host/pb_hooks/flight_status.pb.js` (+ `flight_status_lib.js` for the provider adapter and merge logic), following the tree's existing precedents: `routerAdd` (as in `host/pb_hooks/routes.pb.js:17-33`) and `cronAdd` (as in `host/pb_hooks/reminders.pb.js:14`).
- **Cron:** ~every 10–15 min, selects `trip_items` rows with `item_type = "flight"` whose `date` is today ±1, dedupes to distinct `airline + flightNumber + date` keys, fetches the provider once per key, and merges the result into the row's `data_json` as `data.live` (only when the fetched data differs from what is already stored — no-op writes are skipped).
- **Manual refresh door:** `GET /api/tp/flight-status?trip_id=...` returns the cached status for the trip's flights; a forced variant re-fetches from the provider before returning, so the phone's manual "Refresh status" affordance is one request + the existing items pull.
- **Provider is a swappable seam:** the adapter lives in `flight_status_lib.js` behind a single `fetchStatus(airline, flightNumber, date)` function; the provider name and key come from server env (`TP_FLIGHT_STATUS_PROVIDER`, `TP_FLIGHT_STATUS_API_KEY`), never from the client.
- **Open decision (Kelby): provider + budget.** The trip has ~8–12 legs, but only flights dated today ±1 are polled; at 10–15 min cadence a travel day costs a few hundred provider calls shared by the whole party. Aviationstack's free tier (100 req/month) does not cover one travel day; the paid tier (~$50/mo) is the realistic floor. The spec proceeds with Aviationstack as default and the seam makes switching cheap, but the account/key/cost is Kelby's call before implementation.
- **Pre-implementation spike: `$http.send` verification.** No pb_hooks file in the tree uses `$http.send` today, and the survey requires verifying outbound HTTPS on production PocketBase 0.39.5 before this design freezes. If the JSVM fetch is unusable, the fallback is direct-from-phone (provider called via `QNetworkAccessManager`, survey Option A) with the stated cost of the key shipping to each device — a named fallback, not a redesign.
- **Rejected:** extending the Fleet AI LLM door (see non-goals) and OpenSky (no gate/status data).

### D2. Storage — `data.live` block inside `trip_items.data_json` (no migration)

`data_json` is an opaque free-text field on the wire and in `host/pb_migrations/023_trip_items.js:71` (text, no max), so adding a block needs **no schema migration** and old rows/items without it render exactly as today.

```
data.live = {
  fetchedAt: "2026-09-25T14:02:11Z",   // ISO UTC, when the server fetched
  source: "aviationstack",
  status: "delayed",                   // scheduled | delayed | cancelled | landed | unknown
  delayMinutes: 35,                    // absent when unknown
  legs: [ { legIndex: 1, gate: "B4", terminal: "C",
            estimatedDep: "2026-09-25T14:35:00Z", status: "delayed" } ]
}
```

- Top level holds the item-level verdict; per-leg entries carry gate/terminal/estimated times so multi-leg itineraries answer "which gate at which airport" per segment. Unknown fields are **absent, not null** — the UI omits the row (no "Gate: —" placeholders).
- `mapFromTravelItem` (`host/TravelItemViewModel.cpp:32-84`) exposes the block as one `live` QVariantMap key; QML reads `itemData.live.…`. Old items without `live` are unchanged, and rows synced from production predate the field harmlessly.
- `details` (the human-readable static itinerary string) is never rewritten with live data; static and live live in separate fields so they cannot fight.
- **Write authority:** the server hook is the *designated single writer* of `data.live` — it does read-modify-write of only the `data_json.live` subtree, skips no-op writes, and only touches rows dated today ±1. This keeps status off the phone PATCH path and out of the LWW race between travelers' human edits. Residual risk is stated in Risks.
- `TravelItemStore` needs **no schema change**: `data_json` is an opaque string both locally (`travel_items.json`, `host/TravelItemStore.cpp:117`) and on the wire, and the LWW merge on `updated` (`:347`) carries fresher `live` blocks to every device like any other field.

### D3. Refresh and offline

- **Server cadence (primary):** the D1 cron keeps `data.live` fresh server-side for today ±1 flights.
- **Client pull:** `Travel.refresh()` (`host/TravelItemViewModel.cpp:644-650`) exists but **no QML caller invokes it** (verified). The Today screen wires it: `TravelItemSection.qml` calls `Travel.refresh()` on appear, so cards pick up server-written `live` blocks on the existing pull path. No new pull protocol; `pushRemote`/`deleteRemote`/`refreshRemote` stay as-is.
- **Manual affordance:** flight cards get a small "Refresh status" affordance that calls the `GET /api/tp/flight-status` forced variant, then re-pulls items. No Android background polling (battery + no usable network at sea); refresh-on-appear + explicit refresh is the default.
- **Offline / fail-honest:** `data.live` persists inside `travel_items.json` locally and syncs through `trip_items` like every other field, so last-known status/gate is on the device before connectivity is lost (pre-cruise sync covers it). Stale renders show age from `fetchedAt` ("Gate B4 · 2 h ago"); a failed refresh keeps last-good and never blanks the card. A provider outage degrades to stale-with-timestamp, never to an empty card.

### D4. UI placement

- **`features/today/qml/TravelItemCard.qml`** — one live-status row between the details text (`:127-135`) and `FlightRouteMap` (`:138-144`): a status chip (delayed = warn tone, cancelled = alert tone, scheduled/landed = neutral, using existing Skin tokens) plus gate text per leg ("Gate B4 · Terminal C", "Est 14:35"). Rendered only when `itemData.live` exists; without it the card is byte-for-byte today's card. The "Refresh status" affordance sits in this row. `FlightRouteMap.qml` itself is untouched (visual only, no data role).
- **`client/qml/travel/TravelItemSheet.qml`** — flight branch only: after `lookupFlight` completes (the `flightLookupCompleted` handler around `:311`), a single informational status line is shown when status for that airline+flight+date is already known (from the item being edited). No new inputs, no hotel changes.
- **Share text** — the flight branch of `shareText` (`host/TravelItemViewModel.cpp:564-581`) gains one appended line when `data.live` exists, e.g. `Status: Delayed 35 min · Gate B4` (per-leg for multi-leg). **Items without `live` produce byte-identical output to today.** This is a pure append; it does not adopt wave-flight-enter-share's format seam (non-goal) and is written so that seam extraction later can absorb the line trivially.

## Done-when

- A flight item dated today with a provider-known status shows, on its Today travel card, the status chip, delay/cancel/time-shift information, and the departure gate/terminal per leg — all sourced from `data.live`.
- Cards and share text for items without `data.live` are **byte-identical** to today's output (verified by test).
- The share text for a flight with `data.live` ends with the status/gate line; the hotel branch output is byte-identical (verified by test).
- TravelItemSheet's flight branch shows a known-status line after lookup; the hotel branch is untouched.
- The server hook fetches only today ±1 flight rows, dedupes to distinct airline+flight+date keys, skips no-op writes, and writes only the `data_json.live` subtree; no phone ever writes status.
- A phone offline (or with a dead provider) renders last-known status with a `fetchedAt` age, and a failed refresh never blanks or degrades existing content.
- `lookupFlight`, `doFallbackLookup`, `TP_FLEET_DOOR_URL`, hotel surfaces, `FlightRouteMap.qml`, and the sync protocol files are unchanged (`git diff` proves it).
- `$http.send` spike result recorded; either Option C stands or the Option A fallback is named in the implementation notes before code lands.
- Provider account/key decision recorded (Kelby) before the hook is deployed with a real key.

## Touch points

**Client / host C++ + QML**
- `host/TravelItemViewModel.cpp` / `.h` — `mapFromTravelItem` (`:32-84`) exposes `live` as a QVariantMap; new `Q_INVOKABLE void refreshFlightStatuses()` that POST/GETs the forced status route then calls the store's `refreshRemote()`; flight branch of `shareText` (`:564-581`) appends the optional status line.
- `features/today/qml/TravelItemCard.qml` — live-status row + per-leg gate text + "Refresh status" affordance (D4), between `:127-135` and `:138-144`.
- `app/qml/components/TravelItemSection.qml` — `Travel.refresh()` on appear and pass-through for the refresh affordance; hosted from `app/qml/AppFrame.qml:318` (no change expected there).
- `client/qml/travel/TravelItemSheet.qml` — flight branch only: informational status line after `lookupFlight` (~`:311`).

**Server (new files)**
- `host/pb_hooks/flight_status.pb.js` — `cronAdd` poller (today ±1 rows, dedupe, no-op skip) + `routerAdd("GET", "/api/tp/flight-status", ...)` read/forced-refresh door; writes only `data_json.live`.
- `host/pb_hooks/flight_status_lib.js` — provider adapter seam (`fetchStatus(airline, flightNumber, date)`), Aviationstack first; env `TP_FLIGHT_STATUS_PROVIDER` / `TP_FLIGHT_STATUS_API_KEY`.

**Untouched (fences)**
- `host/TravelItemStore.cpp` (schema/protocol unchanged; `data_json` stays opaque), `host/pb_migrations/` (no migration needed), `features/today/qml/FlightRouteMap.qml`, all hotel surfaces, `lookupFlight`/`doFallbackLookup` and anything Spark-side, access rules (`023_trip_items.js`), wave-flight-enter-share scope.

## Risks

1. **`$http.send` unverified on production PocketBase 0.39.5.** No tree precedent exists (no pb_hooks file uses it today). Mitigation: pre-implementation spike; if unusable, the named fallback is direct-from-phone fetch (survey Option A) with the key-on-device trade-off stated — a fallback, not a redesign.
2. **Provider gate coverage on the EU end.** Aviationstack gate data is strong for US carriers/airports, weaker for some EU carriers (the Barcelona departure is in scope). Mitigation: "status known, gate unknown" is a first-class UI state — the gate row is omitted, never a blank placeholder.
3. **Quota/cost burn.** Aviationstack's free tier (100 req/month) cannot cover one travel day at a 10–15 min cadence. Mitigation: today ±1 row scope, distinct-key dedupe (one fetch serves all four travelers), no-op write skip, cadence as a server constant. Paid tier (~$50/mo) is the assumed floor; the provider/account/cost decision is Kelby's (open decision below).
4. **LWW clobber of human edits by server status writes.** The hook's write bumps `updated`, so a human edit pushed in the same instant could lose. Mitigations: single designated writer, write-only-on-change, today ±1 scope, read-modify-write confined to the `data_json.live` subtree. Residual risk is a clobbered last human edit within a sub-second window a few times per travel day — accepted for a four-traveler personal deployment; recoverable by re-entering the edit.
5. **Sequencing collision with wave-flight-enter-share.** Both waves edit `host/TravelItemViewModel.cpp` and the flight branch of `shareText`. Decision: this wave is a **pure append** to the existing format; enter-share's future seam extraction absorbs the appended line. Merge order either way is a one-line reconciliation, not a rework.
6. **Offline at sea.** No device polling by design (refresh-on-appear + manual refresh + last-good in `data_json`). Worst case is a stale chip with a visible age; the card never blanks.
7. **`data_json` growth.** `data.live` is well under 1 KB per item against a no-max text field, and `details` (max 2000) is never rewritten. Recorded as a non-issue.

## Test plan

**C++ (`host/tests/`)**
- Extend `host/tests/tst_travel_item_store.cpp`: a `data_json` carrying a `live` block round-trips local persist → wire → pull unchanged; LWW merge keeps the fresher `live` block; items without `live` behave exactly as today.
- `shareText` regression cases (new or extended store/VM test): flight item without `data.live` → output byte-identical to the current format; flight item with `data.live` → existing lines unchanged plus the appended status/gate line; hotel item with a `live` block present (adversarial) → hotel branch output still byte-identical and ignores `live`.

**Server hook (JS, following the tree's hook-test placement, e.g. `host/tests/routes/` + `host/tests/schema/` patterns)**
- Cron selection: only `item_type = "flight"` rows dated today ±1 are fetched; distinct airline+flight+date dedupe; rows outside the window untouched.
- Merge: write touches only `data_json.live` (title/details/seat/notes/confirmation preserved byte-for-byte); no-op fetch results produce no write and no `updated` bump; provider outage produces no write.
- Route: read path returns cached status; forced path re-fetches; malformed/unknown keys error honestly.

**QML (`features/today/tests/qml/`, matching existing `tst_*.qml` patterns)**
- `TravelItemCard` with `live`: chip + gate text render; with no `live`: tree-diff-level identical rendering; gate-unknown renders status without a gate row.
- `TravelItemSheet` flight branch: status line appears only when known; hotel branch unchanged.

**Manual verification (Windows + Android)**
- Card shows gate/status for a today flight after pull; "Refresh status" updates it; airplane-mode relaunch shows last-good with age; share text paste shows the status line; an item with no live data shares exactly today's text.

## Open decisions (carried from survey §5; three are Kelby's)

1. **Provider + budget (Kelby):** Aviationstack on the paid tier is the default; the adapter seam makes switching cheap. Needed before the hook deploys with a real key.
2. **`$http.send` spike (pre-implementation):** verify outbound HTTPS from the PocketBase 0.39.5 JSVM on the production host; on failure, Option A direct-from-phone becomes the implementation, not a redesign.
3. **Sequencing (spec's call, made):** this wave appends only; enter-share's seam extraction absorbs the line later. No dependency in either direction.
4. **Status write authority (spec's call, made):** the server hook is the sole writer of `data.live`, via no-op-skipped read-modify-write of today ±1 rows; phones never write status.

# TripPlanner — Product Specification

**Working name:** TripPlanner (final name open)
**Author:** Kelby
**Revised:** 2026-08-20 (live-tree refresh; settled rulings through 2026-08-15 stand)
**Status:** Master product document. Code is in tree. Wave plan: `tdd-01-architecture.md` §8.
**Primary cruise line:** Norwegian Cruise Line (NCL). Others follow.

---

## 1. Vision

TripPlanner is one app for planning, living, and remembering a trip. One data model covers
every kind of trip: a cruise, a flight-and-hotel trip, a road trip, and a rail trip. The kind
is data, not code. Section 3.1 holds the rule.

Four principles drive every design decision:

1. **Offline first.** Ship internet is slow, costly, and often absent. The app must do its
   whole job with no network. It syncs when a network returns.
2. **The app absorbs the research.** The user never reads a forum thread or a deck plan PDF.
   The app ingests that information and presents it as a plain answer at the decision point.
3. **The app prompts, early.** It does not wait for the user to ask. It raises each need
   with enough lead time to fix the problem, not merely to notice it.
4. **Each trip teaches the next one.** The app records what the user packed, wore, spent,
   and enjoyed. The next trip's plan starts from that record.

---

## 2. Scopes and access model

### 2.1 A scope is not a trip

Kelby and Jill sail with Clint and Dawnell. All four share one trip. Kelby and Jill have
private modules the other couple must never see. Clint and Dawnell may have their own.

Therefore **scope is a first-class entity, independent of trip**. A trip carries several
overlapping scopes at once.

```
Trip: Caribbean, March 2027
 ├─ Scope A  "Trip"           members: Kelby, Jill, Clint, Dawnell   (itinerary, group budget)
 ├─ Scope B  "Kelby & Jill"   members: Kelby, Jill                   (private modules, wardrobe)
 ├─ Scope C  "Clint & Dawnell" members: Clint, Dawnell               (their own)
 ├─ Scope D  "Kelby"          members: Kelby                         (personal: documents, meds)
 └─ Scope E  "Jill"           members: Jill                          (personal)
```

### 2.2 Rules

- Every row of every table carries a `scope_id`. There is no unscoped data.
- A scope has an explicit member list. Membership is per user, not per trip.
- A module is enabled per scope, not per trip. Scope B runs modules that Scope C does not
  know exist.
- A user's view of a trip is the union of the scopes they belong to. Nothing else is
  fetched, and nothing else exists in their local database.

### 2.3 Enforcement

Every query runs through a scoped view keyed on the requesting user's scope membership. The
server never returns a row from a scope the requester does not belong to. A client-side
filter is not acceptable: it leaks through an API response, a sync payload, a backup
export, or a screenshot.

Local databases sync only the scopes that device's user belongs to. Clint's phone never
holds Kelby's private rows, encrypted or otherwise.

### 2.4 Roles within a scope

| Role | Capability |
|---|---|
| `owner` | Creates the scope, adds and removes members, enables modules, invites a person into the scope (see 2.5) |
| `editor` | Reads and edits scope data |
| `contributor` | Adds data, edits only their own |
| `viewer` | Reads only |

Role is per scope. Kelby is `owner` of Scope B and `editor` in Scope A.

### 2.5 How a person joins

Kelby ruled the earlier join-code design out on 2026-08-15. It was too complicated. A person
now joins through an invite. An owner mints the invite, and the join takes one screen.

**The owner mints the invite.** One route does the whole job, in order:

1. The server creates the user.
2. The server creates that user's home scope.
3. The server adds the membership rows for every scope the invite names.
4. The server mints a four-word code.

The route rejects the whole call unless the caller owns every scope the call names. It grants
nothing in part.

**The person redeems it.** The person installs the app, types the username and the code once,
and the device is registered. There is no second step.

**A second device works the same way.** The person mints a code from the first device, or the
owner mints one for them. Both paths run the same route.

**A user may invite another user.** The invite may name only scopes the first user owns.
Ownership is the one permission the route checks.

**The code proves the device. It grants no scope by itself.** Scope membership is granted at
mint, the ordinary way, through the membership rows of section 2.2. A redeemed invite
therefore never changes membership, and a leaked code cannot widen anybody's view.

**The invite text states the grant in plain words.** For example: "This code sets up Dawnell.
Dawnell will see: Trip 2026. Nothing else." Granting the wrong scope is a permanent accident,
because a person cannot unsee a private row. The wording earns its place for that reason.

**The code format:** four words from the EFF short list, single use, and no expiry. The
single-use rule stops a spent code from registering a second device by mistake. An expiry
would only stop a person who finds an old code, and that person is an attacker, so design
principle D11 puts the threat outside the design line.

---

## 3. Core data model

```
User          id, name, auth, devices[]
Scope         id, trip_id, label, member_ids[], enabled_modules[]
Traveler      id, user_id, scope_id, sizes, preferences, dietary needs, loyalty
Trip          id, kind → trip_kinds pack row, start, end
Segment       id, trip_id, kind (sail | flight | drive | stay), start, end, operator,
              vehicle_name, clock_offset
Day           id, trip_id, date, kind → day_kinds pack row, segment_time, local_time
Place         id, name, country, coords, type → place_kinds pack row
Occasion      id, day_id, kind (excursion | dinner | show | pool | transit), start, end,
              dress_code, exposure (indoor | outdoor), activity_level
Activity      id, occasion_id, place_id, cost, booking_ref, cash_required, status
Item          id, traveler_id, category, attributes{}, photos[], state
Outfit        id, occasion_id, traveler_id, item_ids[], score
Expense       id, trip_id, scope_id, day_id, amount, currency, payer, split_rule
CashPlan      id, trip_id, country, amount, denominations, reasons[]
Document      id, scope_id, kind, file, expires_on, remediation_days,
              watch_rule (notice offsets, e.g. [365, 180] days before expiry;
              shipped, migration 003; see §4.3 and §17.2)
MedPlan       id, traveler_id, drug, form, schedule, storage, docs[], customs_flags[]
Task          id, scope_id, title, due_rule, lead_days, status, module
Memory        id, scope_id, day_id, kind, media, coords, captured_at, device_id, segment_time
Album         id, scope_id, audience_label, chapters[], excluded_media[]
Conflict      id, entity_ref, field, versions[], participants[], thread[], resolution
DeviceClock   id, device_id, segment_id, detected_offset, confidence
Fact          id, subject_ref, key, value, source_id, observed_on, confidence
```

**Occasion** is the key addition. A day holds several occasions. Each one gets its own
outfit, its own weather exposure, and its own dress code.

### 3.1 Trip kinds are data

A cruise is one kind of trip. A flight-and-hotel trip, a road trip, and a rail trip are
others. The model therefore holds no closed list of kinds. Three curated packs carry the
vocabulary, and a pack row is data the app ships, not a code path.

| Pack | A row carries |
|---|---|
| `trip_kinds` | The display label for one kind of trip. |
| `day_kinds` | The display label plus three flags: `is_moving`, `has_departure_deadline`, `spends_local_cash`. |
| `place_kinds` | The display label for one kind of place. |

The three flags on a `day_kinds` row drive the behavior. A day whose kind sets
`has_departure_deadline` runs the countdown of section 6.4. A day whose kind sets
`spends_local_cash` enters the cash plan of section 6.3. A day whose kind sets `is_moving`
gets travel-time treatment rather than a place plan. No feature tests the name of a kind.

**Corollary to invariant I3** (`docs/tdd-01-architecture.md` §4): a new trip kind is a pack
row, never a new branch. The same holds for a new day kind and a new place kind. A change
that adds an `if` on a kind name breaks the invariant.

**`segment_time` is the local clock of the conveyance you ride.** On a ship it is ship time.
On a plane it is the airline's clock for that flight. On a train it is the operator's clock.
`Segment.clock_offset` records that clock against UTC. `Segment.vehicle_name` names the
ship, the flight, or the car, so the vehicle belongs to the segment and not to the trip.

**The Norwegian Escape sailing is one instance of the cruise kind.** The generality above
does not move the target. That sailing stays the build target and the fixture set, and
section 9.7 states why. The packs hold the other kinds beside it, and every feature reads
the flags rather than the cruise.

---

## 4. Trip timeline and proactive prompts

### 4.1 Lead time, not deadlines

A deadline reminder is useless if the user cannot act in time. Every task therefore carries
a **remediation duration**: how long the fix takes in the worst case.

```
fire_date = deadline − remediation_days − buffer_days
```

A passport renewal can take many weeks, and longer in peak season. The app raises the
passport check the moment a trip is created, and again on a schedule until the user
confirms it. It never raises it for the first time thirty days out.

### 4.2 Rule set

| Prompt | Remediation reason |
|---|---|
| Passport validity, six months past return | Renewal takes weeks to months |
| Passport for each traveler, including children | Child passports have shorter validity |
| Visa or travel authorization per country | Processing time varies by country |
| Vaccination requirements | Some schedules need multiple doses |
| Prescription supply and documentation | Refill limits and doctor's letters take time |
| Travel insurance | Pre-existing-condition waivers expire early |
| Final payment | Fixed date, no remediation |
| Fare-drop check | Only actionable before final payment |
| Specialty dining reservations open | Popular slots go fast |
| Shore excursions open | Popular tours sell out |
| Online check-in and boarding slot | Earlier check-in gets earlier boarding |
| Dietary notice to the line | Needs advance notice |
| Loyalty number on booking | Points do not backfill easily |
| Cash order from the bank | Foreign currency is ordered, not stocked |
| Card travel notice | Prevents a freeze abroad |
| Parking or transport to port | Books out at peak |

### 4.3 Standing document watches — no trip required

Section 4.1 and 4.2 describe prompts a trip triggers. A passport expires whether or not a
trip exists, and the traveler who books nothing this year is exactly the traveler who
discovers the problem too late.

**The app therefore watches document expiry continuously, with no trip in the system.**

| Document | First notice | Second notice |
|---|---|---|
| Passport | 12 months before expiry | 6 months before expiry |

Both notices fire from `Document.expires_on` alone.

**Why these two dates.** Many countries require six months of validity beyond the date of
entry, so a passport is effectively unusable for months before it expires. The six-month
notice is the last comfortable moment to act. The twelve-month notice exists because renewal
in peak season can take a long time, and because a traveler who plans a trip nine months out
should already hold a valid document when they start planning.

**Behavior.**

- The notice is per traveler and per document, not per trip.
- The notice repeats on a schedule until the user confirms a renewal or records a new
  expiry date.
- Recording a renewal replaces the document's `expires_on` and re-arms both watches against
  the new date.
- If a trip exists, the trip-triggered passport prompt in §4.2 and the standing watch
  collapse into one task. The user never sees the same concern twice.
- The watch runs on a personal scope by default, because a passport belongs to one person.

**Generalize, do not special-case the passport.** The same mechanism serves any document
with an expiry: driver licence, global entry, visa, travel insurance, vaccination
certificate. `Document.watch_rule` holds the notice offsets, so a new document type is
data, not code.

**Shipped on the server.** Migration `003_reminders.js` adds `watch_rule` on `documents`.
The daily `reminder-eval-daily` cron evaluates standing watches with no trip and no open
app. Remaining: the client registers no device token (§17.2).

**Architectural consequence — this is the part that matters.** Until now every prompt hung
off a trip. A standing watch does not. Two things follow:

1. The task engine must run against travelers and documents with no trip in scope. It cannot
   be built as a trip subsystem.
2. A notice must reach the user when the app is not open and no trip is active. That means a
   scheduled server-side evaluation and a push notification, not an in-app check on trip
   open.

Neither is hard, but both are cheap now and expensive to retrofit. See §17.2.

### 4.4 Prompt behavior

- Prompts repeat until the user confirms or dismisses with a reason.
- A confirmation is recorded with a date. "Passport checked on 2026-09-02, expires
  2031-04-11." The app never asks again unless the expiry falls inside the window.
- Prompts are per traveler, not per trip. Dawnell's passport is her own task.
- Prompts escalate in tone as the remediation window closes.

---

## 5. Budget

Unchanged from Draft 1 in structure. Category planning, break-even calculators for the
drink package, Wi-Fi, and specialty dining, live spend tracking, onboard credit tracking,
and what-if modelling.

**NCL specifics to encode:** the Free at Sea promotion structure, the daily service charge,
the beverage package price threshold above which the guest pays the difference, and
specialty dining package rules. See section 8.6.

---

## 6. Ports, days, and movement

### 6.1 Time ashore

For each stop the app computes **effective time ashore**, not the published call time. The
formula holds for any conveyance, so the terms name the general case.

```
effective = (departure_deadline − arrival)
          − transfer_out − transfer_back
          − boarding_queue
          − terminal_to_town_transit ×2
          − safety_buffer
```

The 2026 trip is the worked example. On a ship, `departure_deadline` is the all-aboard time,
`transfer_out` and `transfer_back` are the tender legs, `boarding_queue` is the gangway
queue, and `terminal_to_town_transit` is the pier-to-town leg. A tender port with a long
queue can turn a nine-hour call into five usable hours. The app states that number plainly
before the user plans anything.

The same terms carry a layover, a rail stop, and a hotel checkout day. Only the values
change.

### 6.2 Things to see and do

Given the effective time ashore, the interests on file, and the weather, the app proposes
what to do. It ranks each candidate on:

- **Time fit.** Does it fit inside the effective window with the return buffer intact?
- **Interest match.** Scored against the travelers' recorded preferences.
- **Effort.** Walking distance, terrain, and heat, matched to the party's mobility.
- **Cost**, against the remaining port-day budget.
- **Weather fit.** A cave is a good rainy-day answer. A beach is not.
- **Group fit.** Four travelers with different interests. The app flags where the party
  should split and where it should stay together.
- **Independence.** Operator-arranged, independent, or self-guided. Each carries a different
  price and a different risk of a missed departure.

Output is a short list with a plain reason for each, not a directory. "Three hours ashore
after tendering. Enough for the old town and lunch. Not enough for the volcano tour."

### 6.3 Cash planning per country

The app tells the user how much hard currency to carry into each country, and why.

It walks the planned occasions and collects each cash need:

- Taxis and local transit, where card acceptance is unreliable.
- Independent tour operators who take cash only.
- Market stalls and small vendors.
- Tips, at the local norm and in the expected currency.
- Beach chairs, lockers, entry fees, and restrooms.
- A contingency reserve for a missed connection.

It then answers per country:

| Question | Example output |
|---|---|
| Which currency? | Euro. USD accepted at tourist sites, at a poor rate. |
| How much cash? | 180 EUR for two people across two port days. |
| What denominations? | Small notes. Vendors rarely break a 50. |
| Where to get it? | Order from your bank before departure. Port ATMs charge a fee. |
| Card or cash? | Restaurants take cards. Taxis and stalls do not. |
| Tipping? | Rounded up, in cash, in euro. |

The plan updates when the user changes an excursion. It also reconciles afterwards: the app
records what the user actually spent in cash and improves the next estimate.

### 6.4 Return-to-transport alerts

**The single most important live feature.** No departure waits for a late traveler. The ship
sails, the gate closes, the train leaves, and the hotel charges another night.

The app runs a continuous countdown against every hard departure: all-aboard time, a flight
gate close, a train departure, or a hotel checkout.

It computes, from the user's current position:

```
leave_by = departure_time
         − travel_time_back (live, by the mode in use)
         − tender_queue (if tendered)
         − security or gangway time
         − personal buffer
         − contingency for the mode's failure rate
```

Notifications escalate:

| Trigger | Message |
|---|---|
| Two hours of slack left | "You have two hours before you must start back." |
| Thirty minutes to leave-by | "Start heading back in 30 minutes." |
| At leave-by | "Leave now for the ship." |
| Past leave-by | "You are behind schedule. Take a taxi." Shows the port agent number. |
| Well past | Alerts the rest of the party, with the user's position. |

Requirements:

- **Works with no network.** Offline maps, offline routing, and GPS. Cellular data abroad
  is unreliable and expensive. This feature cannot depend on it.
- **Runs on the active segment's clock,** always. The clock on the phone may be wrong. See
  section 10.2.
- **Mode-aware.** Walking, taxi, and tour bus have different return times and different
  failure rates.
- **Group-aware.** If the party splits, each member gets their own countdown, and the group
  view shows who is furthest out.
- **Applies to airports too.** Same engine, different departure: check-in close, security
  wait, and gate close, with the airport's historical queue times.

### 6.5 Cabin intelligence

See section 8.5 for the corrected data approach.

---

## 7. Wardrobe, packing, and outfits

### 7.1 Correction to Draft 1: packing comes first

Draft 1 generated outfits from an already-packed set. That is the wrong order. The hard
problem is deciding what to put in the suitcase.

The flow runs:

```
Itinerary + weather + occasions + dress codes
        ↓
   What to pack        ← the primary output
        ↓
   Outfits per occasion
        ↓
   What was actually worn  → feeds the next trip
```

### 7.2 The packing recommender

Input: the trip's occasion list, the forecast per day per place, the dress codes, the
activity levels, and the traveler's full item library at home.

The recommender selects a set that:

- Covers every occasion at the required formality.
- Covers the full temperature and precipitation range, with layers rather than bulk.
- Maximizes outfit combinations per item. It prefers a piece that works in four outfits
  over a piece that works in one.
- Anchors on a coherent color base so that most tops match most bottoms.
- Respects the bag's volume and the airline's weight limit.
- Accounts for laundry, if the user plans a laundry package.
- Includes the awkward specifics: one warm layer for an over-air-conditioned dining room, a
  rain shell, water shoes for a tender beach, and closed shoes for a hike.

Output: a packing list with a reason on each line. "Navy blazer — covers three dinners and
the dress-up night. Pairs with both pairs of trousers."

It also names what to leave out, and why. That is the part that saves the suitcase.

### 7.3 Gap detection and buying

If the library cannot cover the trip, the app says so before the trip, not during it. "You
have no outfit at the required formality for two of the four dress-up nights. One dark
jacket closes both gaps."

### 7.4 Outfits per occasion

A day holds several occasions and each gets its own outfit. An excursion outfit and a
dinner outfit on the same day are unrelated garments.

The day view shows the day's occasions in order, each with its outfit:

```
Tue 14 — Cozumel        Ship time 07:00–17:00
  09:00  Snorkel excursion   28 °C, sun, sea       → swim, rash guard, water shoes, hat
  13:00  Town and lunch      31 °C, humid          → linen shirt, shorts, sandals
  19:30  Dinner, Le Bistro   dress-up night        → navy blazer, dress shirt, dark trousers
  21:30  Show                indoor, cold          → add the light layer
```

The scoring inputs per occasion:

- Dress code and formality target.
- Temperature, humidity, precipitation, wind, and sun exposure.
- Activity level, and whether the clothes will get wet, salty, or dusty.
- Indoor cold. Ship dining rooms and theaters run cold regardless of the weather outside.
- Repetition cost against the last few days.
- Laundry state. A garment worn snorkeling is not available for tomorrow.

The user locks a piece and regenerates around it. The user rejects an outfit with a reason,
and the reason adjusts the weights for that traveler.

### 7.5 Visual try-on

Generative garment editing on the traveler's stored base photos. Generation runs as a
queued batch job on dad2023's RTX 4070, not on the server and not on the phone. Results
store on SERVER-2019 and cache to the device before departure, so they are available
offline at sea. See section 14.3.

Try-on is a pre-trip activity by nature. The user builds the wardrobe at home, weeks ahead.
Nothing here needs real time or a network at sea.

The likeness registry stands: the data model records per traveler whose likeness may be
generated and by whom. With four travelers on one trip, this is a functional requirement,
not a formality. Try-on images inherit their source photo's scope.

### 7.6 Attribute quota engine

A generic engine over any item or outfit attribute. The user sets a target distribution
across a trip. The app reports feasibility against the packed set, names the item that
closes a shortfall, and produces a night-by-night assignment.

Examples: 60% of evening outfits at formality 3 or above; at least two outfits per required
dress code; no more than three outfits from one color family.

### 7.7 Neckline plan (private module)

A `private` module. It runs only in Scope B — Kelby and Jill. It does not exist in Scope A,
C, D, or E. Clint and Dawnell's devices never sync it, and the shared album builder cannot
read it.

**Permissions.**

| Action | Kelby | Jill |
|---|---|---|
| Define the depth scale | Yes | No |
| Set target percentages | Yes | No |
| Set which occasions apply | Yes | No |
| View the scale and targets | Yes | Yes |
| Correct a tag on her own item | Yes | Yes |
| Plan outfits against the targets | Yes | Yes |

Elsewhere in the app both partners edit freely. This module is the only exception.

**Operation.** Jill sees the full scale and targets — she cannot plan against a target she
cannot read. The app tags each item at extraction; a tag is a measurement of a garment, not
a rule, so she corrects a wrong one. At packing time she sees whether her set meets the
targets and what to add. The app produces the assignment.

**Rules.** It plans; it does not score her or report deviations. Its data never enters an
album, an export, a share link, or the shareable spec. She can disable the module on her own
device, as with every module in the app.

### 7.8 Packing mechanics

- Prohibited items per line. NCL bans specific items; the app checks the list before packing.
- Carry-on split. Checked bags reach the cabin hours after boarding.
- Flight weight and size limits, from the flight legs.
- Photo inventory at pack time, re-run at disembarkation.

---

## 8. Health and medication

A distinct module. It runs in the traveler's personal scope, never the trip scope.

### 8.1 Supply

- Quantity for the trip length, plus a margin for delays. A missed port or a mechanical
  delay adds days.
- Refill timing against the departure date. Insurers limit early refills, so this needs
  lead time. It joins the section 4 prompt set.

### 8.2 Injections and devices

- **Refrigeration.** Cabin refrigerators are often cooling boxes, not true refrigerators,
  and may not hold a required temperature. The app raises this and names the options: a
  medical fridge request to the line in advance, or a validated cooling case.
- **Sharps.** Needles and auto-injectors need a doctor's letter and original labeled
  packaging for security screening and customs. The app generates the document checklist.
- **Sharps disposal.** The ship's medical center accepts sharps. The app records how to ask.
- **Carry-on rule.** Medication, needles, and cooling cases go in the carry-on, always.
  Checked bags get lost and get too hot or too cold.

### 8.3 Schedule across time zones

A cruise crosses time zones, sometimes repeatedly. A fixed-interval medication schedule
drifts against the ship's clock.

The app models the dosing schedule against the ship's time zone changes and shows the
adjusted times. For interval-critical drugs it flags the conflict rather than guessing.

**Boundary:** the app presents schedule arithmetic and the ship's clock changes. It does not
give medical advice. Every schedule change carries a plain instruction to confirm with the
prescriber, and the app supports exporting the plan to take to that appointment.

### 8.4 Customs and controls

Some countries restrict drugs that are routine elsewhere, including common stimulants,
strong painkillers, and some cold remedies. Penalties can be severe.

The app checks each drug on the traveler's list against each country on the itinerary and
flags anything that needs a permit, a declaration, or a prescription copy. This fires at
trip creation, because a permit takes time.

### 8.5 Onboard and ashore

- Ship medical center hours, and the cost model. It is not covered by most domestic health
  insurance.
- Evacuation cost, as the real argument for the right insurance.
- Seasickness plan matched to the itinerary's roughness.
- A one-page emergency card per traveler: conditions, drugs, allergies, blood type,
  emergency contacts. Available offline, and available to the party in Scope A if the
  traveler opts in.

---

## 9. The enrichment pipeline

### 9.1 Correction to Draft 1: crowdsourcing does not work here

Draft 1 proposed generating cabin data from the app's own users. With a handful of users,
that produces nothing. Drop it as a source for anything requiring volume.

### 9.2 Derive structurally instead

Most cabin intelligence does not need reviews at all. It is derivable from the deck plan.

Parse the deck plans once per ship. Build a spatial model: every cabin's position, and what
occupies the space directly above, below, and beside it. Then apply rules:

| Signal | Rule |
|---|---|
| Noise, above | A pool deck, buffet, gym, or crew area above means high noise risk |
| Noise, below | A theater, nightclub, or galley below means high evening noise |
| Noise, side | Adjacent to an elevator bank, a service door, or a laundry |
| Motion | Distance from the ship's center, fore and aft, and deck height |
| Obstruction | Lifeboat position against balcony position on the deck plan |
| Convenience | Walking distance to dining, the pool, and the theater |
| Connecting door | Marked on the plan |

This produces a defensible answer for every cabin on every ship, from one licensed or
parsed document per ship, with no user volume required. It is stronger than review
aggregation because it is complete and it is current with the plan.

**Cabin and deck geometry is enrichment for the cruise kind only.** It attaches to a trip
whose `trip_kinds` row is the cruise row. A road trip and a flight-and-hotel trip carry
their own enrichment, and neither one parses a deck plan. Each `trip_kinds` row names its
own enrichment sources, so the pipeline reads a table and never branches on a kind name.

Community reports then serve only to confirm or contradict, at low weight, on demand.

### 9.3 Source classes and cost

Prices below are magnitude bands, not quotes. Confirm each before committing.

| Need | Candidate source | Cost band |
|---|---|---|
| Weather forecast | Open-Meteo; national weather services | Free to low |
| Historical climate | Open-Meteo archive; NOAA | Free |
| Maps and offline tiles | OpenStreetMap; MapLibre; self-hosted tiles | Free, plus your server |
| Routing, offline | Self-hosted routing engine on OSM data | Free, plus your server |
| Geocoding | Self-hosted Nominatim; Photon | Free, plus your server |
| Points of interest | OpenStreetMap; Wikidata | Free |
| Destination guides | Wikivoyage (CC licensed, attribution required) | Free |
| Tides | National tide services | Free to low |
| Currency rates | Central bank feeds | Free |
| Flight schedules and status | Commercial flight APIs | Low to medium |
| Historical flight delay rates | Government aviation statistics | Free |
| Cruise itineraries and deck plans | Published line documents, parsed | Effort, not fee |
| Cabin reviews | Constrained. See 9.5 | — |
| Visa and entry rules | Government sources; commercial aggregators | Free to medium |
| Drug import rules | Government sources; embassy pages | Free, high effort |

**Recommendation on sequencing.** Everything in the "free" band covers the majority of the
app's needs, and much of it self-hosts on your server, which removes both the fee and the
network dependency. Start there. Add one paid flight data source when the flight sandbox
becomes real. Defer everything else.

### 9.4 Claim extraction and aggregation

Unstructured text becomes typed claims with a subject, key, value, source, observation
date, and confidence. Claims aggregate into facts. Confidence rises with agreement, falls
with age, and drops on conflict. Facts observed before a ship's last refit are down-weighted
or dropped.

### 9.5 Licensing

Official APIs, open data, and published line documents are the safe path. Community review
sites forbid bulk extraction in their terms. Do not build a dependency on scraping them. For
the residual gap, use an on-demand search-and-summarize call for a single subject at
question time.

### 9.6 Norwegian Cruise Line first

NCL is the first line encoded. The rule set to build, per line:

- **Dining model.** NCL uses freestyle dining rather than fixed seating. This changes the
  reservation strategy the app recommends.
- **Dress code.** NCL is relaxed for most nights and holds a dress-up night. The app needs
  the real per-venue rules, because they drive the packing recommender.
- **Promotion structure.** The Free at Sea bundle and which perks it includes.
- **Beverage package.** The per-drink price ceiling above which the guest pays the
  difference. This changes the break-even math.
- **Service charge.** Daily amount, per person, and whether it is prepaid.
- **Loyalty.** Latitudes tiers and the benefits per tier.
- **Prohibited items.** NCL's specific list.
- **Booking windows.** When dining and excursions open, by loyalty tier.
- **Fleet.** Ship names, classes, deck plans, and refit dates.

#### Ship priority — confirmed from the booking record

| Order | Ship | Why |
|---|---|---|
| 1 | **Norwegian Escape** | Booked. Sails **2026-09-26**, reservation 65851725. |
| 2 | **Norwegian Epic** | Sailed 2025-09-11 (res. 61688278). A second class to test against. |

Escape is Breakaway-Plus class. Epic is its own class. Two different deck plan layouts is
the right test for the parser — a parser tuned to one ship proves nothing.

---

## 9.7 The reference trip

This is not a Caribbean week. It is a **16-night one-way transatlantic crossing**, New York
to Barcelona, and it exercises nearly every hard case in this specification.

**Norwegian Escape, 2026-09-26 → 2026-10-12. Reservation 65851725.**

| Day | Port | Country | Currency | Notes |
|---|---|---|---|---|
| Embark | New York | USA | USD | |
| | Halifax | Canada | CAD | |
| | Sydney, Nova Scotia | Canada | CAD | |
| | *Atlantic crossing* | — | — | Several consecutive sea days |
| | Ponta Delgada, Azores | Portugal | EUR | **First Schengen entry** |
| | Madeira | Portugal | EUR | |
| | Gibraltar | UK territory | GBP / EUR | Not Schengen |
| | Motril | Spain | EUR | |
| | Melilla | Spain (North Africa) | EUR | |
| | Ibiza | Spain | EUR | |
| | Palma de Mallorca | Spain | EUR | |
| Disembark | Barcelona | Spain | EUR | |

#### Why this trip is the right thing to build against

1. **Four currencies.** USD, CAD, EUR, and GBP in Gibraltar. The cash planner of section 6.3
   is not a convenience on this itinerary; it is the difference between carrying the right
   money and not.
2. **Six hours of clock advance, eastbound, mostly at sea.** New York is UTC−4 in late
   September; Barcelona is UTC+2. The ship advances its clock repeatedly during the
   crossing, when no phone has cell service to correct itself. **This is the worst case for
   the `DeviceClock` problem in section 10.2**, and the reason that design has to be right
   rather than approximate.
3. **Long stretches with no connectivity.** Several consecutive sea days mid-Atlantic. The
   offline-first requirement stops being a principle and becomes the only thing that works.
4. **Three entry regimes.** Canada, Schengen, and Gibraltar, on one trip. Section 4's
   document prompts have real work to do.
5. **A genuine two-climate packing problem.** Nova Scotia in early October runs cool; the
   western Mediterranean in mid-October runs warm. Roughly 10 °C to 27 °C across one
   suitcase. This is exactly the case the packing recommender of section 7.2 exists for,
   and it cannot be solved by packing more.
6. **One-way.** The flight home departs Barcelona. Return legs score against disembarkation
   in a different country from embarkation, so the flight sandbox needs one-way logic, not
   a round-trip assumption.
7. **A 16-night cruise carries more dress-up nights** than a 7-night one, and more repeat
   pressure on a fixed wardrobe. The quota engine has something to solve.
8. **EU VAT applies to onboard purchases in EU waters,** which is why NCL sent the VAT
   notice on 2026-07-17. The budget module needs to model it.

#### Time-critical items for this sailing

The ship sails **2026-09-26**. These are live, not hypothetical:

- **Passport validity.** Schengen requires validity beyond the departure date from the
  area, and passports issued within the last ten years. Canada requires a valid passport.
  The remaining window is enough to renew, but not with much room. **Check first, before
  anything else in this project.**
- **EU Entry/Exit System.** The EES became fully operational in April 2026. Biometric
  registration happens at the first Schengen entry, which on this itinerary is Ponta
  Delgada. Travellers are routinely surprised by it.
- **ETIAS.** Scheduled to begin in the last quarter of 2026, with enforcement reported as
  not strict until spring 2027. This sailing enters Schengen in October 2026, so it sits
  exactly on that boundary. **Verify the current position before departure rather than
  relying on this note.**
- **The flight home from Barcelona.** One-way. Tracked outside this spec (§17.2).
- **Shore excursions and dining** for ten ports.

---

**Verification requirement.** These policies change. Every value is a `Fact` with a source
and an observation date, refreshed on a schedule, never a constant in code.

---

## 10. Journal and memories

### 10.1 Automatic filing

Photos file themselves by day and place. Timestamps plus the itinerary give the day.
Coordinates give the place. At sea, the ship's track by time gives the position.

**Two media sources, and the app treats them differently (Kelby, 2026-08-15).** Every photo in
a trip arrives by one of two routes.

1. **Taken in the app.** The traveler opens TripPlanner and shoots. That photo never enters the
   phone's camera roll, so Google never holds a copy. The app's copy is the only copy. It is
   not a duplicate of anything.
2. **Brought in from the phone's camera.** The traveler shot it in the ordinary camera app, so
   it already sits in Google Photos. The traveler **picks** which of those photos join the
   trip. The app never imports a whole camera roll, and it never imports in the background.

**The app keeps its own full-resolution copy of every picked photo.** It does not keep a link
back to Google. Three reasons settle this:

- **The album must print.** A full-page photo in the Blurb 10 by 8 album needs about 3000
  pixels on the long edge to reach 300 DPI. A 2048 pixel copy gives about 205 DPI and prints
  soft. Section 10.8 depends on the full file.
- **The journal must work with no network.** Section 13.1 makes offline the normal state. A
  photo the app can only fetch from Google is a photo the traveler cannot see at sea.
- **The app cannot fetch the original later.** A picked item's URL from the Google photo picker
  lives 60 minutes, and Google's documentation says not to store it. The app copies the file
  during the import or it loses the chance.

The trade is storage, and section 14.6 prices it: about 200 selected shots and about 20 minutes
of kept video per traveler, about 3.3 GB each, about 13 GB for four. `app-spec.md` §3.3 and
§6.3 give the client routes.

#### The app looks for new photos each time it opens (Kelby, 2026-08-15)

A traveler must not remember to import. Route 2 above waits on the traveler today, and a
traveler at sea forgets. So the app does the looking, and the traveler does the deciding.
The scan covers **photos and video** from the first version.

1. **The app examines the device library at every open.** It looks at what the library gained
   since the last scan. The scan never blocks the interface. The local store is the source of
   truth, so no screen waits on the library.
2. **The app shows what falls inside the trip.** An item whose capture time lands inside the
   trip dates is a candidate. The app groups near-identical shots and suggests one frame from
   each group. It never hides the other frames. The traveler opens the group and picks another
   frame, or keeps several.
3. **The traveler approves. Nothing imports without approval.** The app imports no item on its
   own, and it imports no item in the background. The traveler may approve one item, or a whole
   day at once.
4. **An approved item joins a trip day.** It also joins an event within that day when its time
   fits one. The app never guesses an event it cannot place. An item the app cannot place on a
   day waits for the traveler to choose the day. Section 10.2 gives the clock rules that resolve
   the time.
5. **An imported item is private to the traveler who imported it.** Section 10.7 carries the
   rule and the reason.

The mechanism lives in `docs/design-brief-15-capture.md`. `app-spec.md` §6.3 and §10.1 give the
screens, the permission story, and the Windows route.

### 10.2 The clock problem — corrected

Draft 1 said cameras do not change time zone. That is wrong for phones, which update
automatically from the network or from location. The real problem is more complex:

1. **EXIF carries no time zone.** `DateTimeOriginal` is local wall time. `OffsetTimeOriginal`
   exists in the newer standard but not every device writes it.
2. **At sea, phones stop updating.** With no cell service, a phone holds its last known zone
   across several sea days while the ship advances its clock, then jumps when it acquires a
   local carrier in port.
3. **Dedicated cameras hold a manually set clock** and never change it.
4. **The ship's clock may match no port.** Lines set it operationally.
5. **Four travelers means four devices disagreeing differently.**

**The design.** Do not assume one offset. Maintain a `DeviceClock` record per device per
segment.

- Read `OffsetTimeOriginal` where the device writes it. That resolves the photo outright.
- Otherwise, solve for the offset. Anchor on photos with GPS coordinates: the coordinates
  give the true place, the itinerary gives the true ship time at that place, and the
  difference from the EXIF timestamp is the device's offset for that segment.
- Detect jumps. A step change in the solved offset marks the moment the device re-acquired
  a network. Split the segment there.
- Propagate the solved offset to photos with no GPS fix, from the same device, in the same
  segment.
- **Normalize everything to segment time.** Segment time is the trip's canonical clock,
  because it is the clock the itinerary runs on and the clock the departure alarm runs on.
  On this sailing it is ship time. On a flight it is the airline's clock, and on a train it
  is the operator's clock. The model is consistent throughout: `DeviceClock` already keys
  per device per segment, `Segment.clock_offset` holds the conveyance offset, and
  `Day.segment_time` reads that clock. See section 3.1.
- Show a confidence flag where the offset is solved rather than read, and let the user
  correct a whole segment with one adjustment.

The payoff: four travelers' photos interleave correctly into one timeline. This is the
feature that makes a pooled album work at all.

### 10.3 Voice notes

Voice is the primary journal input. One button, works with the screen locked, no network,
one hand.

Context is stamped at capture, not at transcription: wall time, segment time, local time,
coordinates and fix accuracy, the resolved place name, the ship's position and heading at
sea, the day record, the occasion in progress, and the weather.

Audio transcribes on device where hardware allows, and otherwise when a network returns. The
app keeps the original audio. A transcript is a convenience; the recording is the memory.

### 10.4 The wardrobe link

The app matches clothing in photos against the item library and records what was actually
worn, per occasion. This feeds the next trip's packing recommender at no cost to the user.

### 10.5 The drafted entry

The app knows the day, port, weather, plan, spend, route, and photos. It drafts the entry;
the user edits it. An empty text box gets abandoned by day three. A draft gets edited.

### 10.6 Media purge

Storage is not the constraint — attention is. Thousands of photos make an album impossible
to build and a memory impossible to find.

**End-of-day pass.** A short review each evening, while the day is fresh:

- **Near-duplicate clusters.** Burst frames and repeated shots of the same subject. The app
  picks the sharpest, best-exposed, best-eyes-open frame and proposes discarding the rest.
- **Technical failures.** Out of focus, badly over- or under-exposed, severe motion blur.
- **Accidents.** Pocket shots, lens-covered frames, a photo of the ground.
- **Redundant video.** Long clips where nothing changes, and clips with unusable audio.

**End-of-trip pass.** A wider sweep across the whole trip, including cross-day duplicates —
the fourth photo of the same church from the same angle on a different day.

**Rules:**

1. **Recommend, never delete.** The app proposes; the user confirms. There is no automatic
   deletion, ever.
2. **Staged deletion.** Confirmed items go to a trash with a retention period, recoverable
   until it expires.
3. **Protect what is used.** A photo used as a hero image, placed in an album, or linked to
   a wardrobe item is never proposed for purge.
4. **One-tap manual purge.** A swipe in the day view, always available, independent of the
   recommender. In a scope with no offsite backup it carries the warning of rule 7.
5. **Purge is per scope.** A user purges their own media. It never removes another
   traveler's copy.
6. **Report the result.** "Reviewed 480 photos, proposed 210 for purge, kept 270. 1.9 GB
   recovered."
7. **Every purge path reads the backup state of the scope,** per section 14.6. A scope with
   no offsite backup holds two copies of its media, the device and SERVER-2019. A purge of
   an item that exists in those two places alone leaves one copy on SERVER-2019, and
   SERVER-2019 is the single point of failure the offsite copy exists to cover. The two
   paths answer that state differently:
   - **The recommender proposes nothing.** It withholds the item and states the reason in
     one line.
   - **The manual purge of rule 4 warns and then proceeds.** It states the same reason, in
     the same words, and it adds that deleting the device copy leaves one copy on
     SERVER-2019. It never blocks. The media belongs to that traveler, so the app informs
     rather than gates.

   One wording serves both paths, so a traveler meets one explanation and not two. Each line
   carries the remedy: connect a backup and get the space back.

### 10.7 Sensitive media and share consent

People take intimate photos on trips. Two couples travel together. Nothing may reach the
shared pool by default, and the app must actively help the user catch what should never
leave their own device.

#### Default deny

**Every photo lands in the photographer's personal scope. Nothing pools automatically.**
Promotion to a shared scope is an explicit act by the owner, per item. There is no setting
that shares by default, and there is no "share this day" that skips the review.

**An imported item obeys the same rule (Kelby, 2026-08-15).** An item the traveler approves in
the scan of section 10.1 lands in that traveler's own scope. It is private until the traveler
deliberately shares it. The reason is the reason for the whole section: a photo that reaches
four people cannot be unseen. A traveler may share a whole day at once, and that act still runs
the screen and the proposed-share gallery below. Speed changes the number of taps; it never
skips the review.

This replaces the Draft 2 model, which pooled by default with an opt-out. Opt-out is the
wrong shape for this. The cost of one mistake is permanent.

#### The proposed-share gallery

When the user promotes media, the app does not act on it. It builds a **proposed share
gallery** and sorts it into two groups first:

| Group | Meaning | Default |
|---|---|---|
| **Proposed** | Screened, nothing detected | Awaiting approval |
| **Held back** | The app recommends against sharing | Excluded, with a reason |

The user reviews both. Nothing moves until the user approves the proposed set. The user can
override a held-back item and share it anyway; the app states its reason and does not argue
twice.

#### What the screen looks for

Not only nudity. The costly mistakes are broader:

- Nudity and partial undress.
- Intimate context: bedroom, bathroom, changing.
- **Documents and credentials.** Passports, boarding passes, payment cards, driver's
  licenses, hotel keys, and screenshots of confirmations. People photograph their passport
  for safekeeping and then share the day it was taken. This may be the highest-value check
  in the whole feature.
- Medical: devices, injections, treatments, prescriptions.
- Screenshots generally, which are rarely intended for an album.
- Unflattering frames: eyes closed, mid-speech, mid-fall.
- Other people's children, where the party did not photograph them deliberately.

#### Where the screening runs

The user's concern is correct: a hosted vision service will refuse or flag exactly this
content, and sending an intimate photo to a vendor to ask whether it is intimate is the
wrong trade in the first place.

**The screen runs on the phone, and the photo never leaves it.**

| Tier | Where | What |
|---|---|---|
| 1 | On device, always | Small bundled classifiers: nudity, document, screenshot, quality |
| 2 | dad2023, opt-in | A larger open-weight vision model for nuanced cases |
| 3 | — | **Never.** No hosted service sees unscreened personal media. |

Tier 1 is the whole feature in practice. This does not need a general-purpose vision model.
Purpose-built image classifiers for nudity detection and document detection are small, run
in milliseconds on a phone, and ship inside the application package. They work offline,
which matters, because most of this screening happens at sea.

Tier 2 exists for the cases tier 1 flags as uncertain, and only when the owner opts in for
that item. It runs on hardware Kelby owns.

#### Rules

1. **Screening is advisory.** The app recommends; the owner decides. It never blocks a
   share the owner insists on, and never shares something the owner did not approve.
2. **Screening results stay local.** A "held back because nudity" label never syncs. The
   label is as sensitive as the photo.
3. **Screening runs before any sync,** not after. Media in a personal scope may sync to
   SERVER-2019 for backup, encrypted, but never into a shared scope without approval.
4. **Approval is per item, per audience.** Approving a photo for the group album does not
   approve it for the family album.
5. **Revocable.** Removing a photo from a shared scope removes it from every album and
   every share link built from it.
6. **A false negative is the failure that matters.** Tune the classifiers to over-flag.
   A wrongly held-back photo costs one tap. A wrongly shared one cannot be undone.

### 10.8 Albums — one per audience, not one per trip

Kelby and Jill's family is not Clint and Dawnell's family. One trip therefore produces
several albums.

An `Album` belongs to a scope and names its audience. Each is independently built, curated,
and shared.

```
Trip: Caribbean 2027
 ├─ Album "Kelby & Jill — family"      scope B   shared to their family
 ├─ Album "Clint & Dawnell — family"   scope C   shared to theirs
 └─ Album "The four of us"             scope A   shared to both
```

**Pooling is opt-in, per item, through section 10.7.** An album built in Scope B draws on
Scope B's own media plus whatever each traveler has explicitly approved into Scope A. It
cannot draw on Scope C's private media, and it cannot draw on anything a traveler has not
approved. An empty shared pool is the correct starting state.

**Build.** One chapter per day, hero photo opening each, the edited journal entry as the
text, photos deduplicated and ordered by time, voice notes playing in place, and the map
story front and back.

**Curation.** The app proposes a cut to a target length, chosen for sharpness, faces,
variety of place, and coverage of every day. The user accepts, adds, or removes. This is the
step that turns 3,000 photos into something family will finish.

**Person search.** A traveler asks for every photo and video that holds a named person. The
rules:

1. The app detects faces at idle and stores the result on the device. It never does this on
   the write path.
2. A traveler enrolls a person once, globally. Enrollment attaches a few photos to that
   person's user record and computes a face signature from those photos alone. The traveler
   never enrolls that person again.
3. The face signature is an attribute of the person, and it lives on the user record. Face
   matches are a derived artifact, and they stay inside one scope.
4. Invariant I6 holds by flow direction. The signature travels into a scope and carries
   nothing out. Nothing from any scope ever entered it. A person who holds the signature
   learns nothing about which photos exist in a scope they cannot open.
5. The global signature never refines itself from a scope's photos. A traveler's correction
   improves matching inside that scope only, through a local gallery there. A signature
   re-fitted on one scope's photos would carry that scope's faces onto a globally readable
   row.
6. A search reads one scope. Results never merge across scopes. The search screen carries a
   scope picker.

`docs/design-brief-15-capture.md` holds the mechanism.

**Exclusions.** Private-scope photos, try-on images, and wardrobe items are invisible to the
album builder. It queries a scoped view that cannot return them.

There is no face blurring and no automatic exclusion of people. Photos of people are the
point of a family album.

### 10.9 Sharing and output

| Form | Use |
|---|---|
| Web album | A link for family. Phone, tablet, and television. |
| Print book | Print-ready layout, day by day. |
| Video reel | Two to three minutes, with voice notes as narration. |
| Plain export | Files, folders, and a readable document. |

Each share link carries an expiry, a revoke control, and an optional passcode. A link
exposes only the album — never the plan, budget, or documents.

### 10.10 Resurfacing and retrospective

A year later: "One year ago today, you were in Santorini." One hero photo, one line of
journal.

The retrospective covers planned against actual spend, items packed and never worn,
excursions and operators with ratings, a cabin verdict, cash actually spent per country
against the plan, and notes to the next trip. It is the input to the next trip.

---

## 11. Flight sandbox

A what-if layer over the whole trip. Change one element; see the ripple through schedule,
budget, and risk.

Each flight option carries a **missed-ship risk score** from the connection count, the
arrival buffer against all-aboard, the route's historical delay rate, and the season. The
fly-in-a-day-early option sits beside every same-day option with its true cost: one hotel
night against the price of a missed cruise. Return flights score against disembarkation
time, not docking time.

The return-to-transport engine of section 6.4 covers the airport legs on the day.

---

## 12. Group coordination

- Multiple cabins, and who sleeps where.
- A shared budget in Scope A with per-expense split rules, settled at the end.
- Excursion voting, with the split-the-party suggestion of section 6.2.
- Meeting points and times, held offline. Phones do not work reliably onboard.
- Packing assignments across the party. Who brings the sunscreen.
- Live party view on a port day: who is where, and who is closest to their leave-by time.

---

## 13. Sync, conflicts, and offline

### 13.1 Offline first

- The local database is the source of truth. The interface never waits on a network.
- Sync is background reconciliation. Changes queue and replay.
- Pre-download at the dock: maps, routing graphs, deck plans, the daily program, currency
  rates, tickets, and every enrichment fact for the itinerary.
- Degraded mode is the normal mode. Design each screen for no network first.
- Generation never originates on the client. See section 14.3.

### 13.2 Conflict resolution — corrected

Draft 1 proposed last-write-wins. Reject that. Silently discarding a traveler's input is
the worst outcome in a group app.

When two or more users edit the same field offline and the edits disagree, the app creates a
`Conflict` record. It does not choose.

**Behavior:**

1. **Nothing is discarded.** Every version is preserved with its author and timestamp.
2. **Everyone who contributed is notified,** and only them. A conflict between Kelby and
   Clint does not bother Dawnell.
3. **The app shows the versions side by side,** with who entered what and when.
4. **A thread attaches to the conflict.** The participants discuss it in place, rather than
   in a separate chat where the decision gets lost.
5. **Any participant proposes a resolution.** It applies when the participants agree, or
   when the scope owner decides after a set period.
6. **The field is marked in conflict** everywhere it appears until resolution. No screen
   shows a contested value as settled fact.
7. **The resolution is recorded** with who decided and why.

**Money and bookings never auto-resolve.** They always go to the participants.

**Genuinely independent edits merge.** Two users adding different photos to the same day is
not a conflict. Two users setting a different dinner time is.

---

## 14. Infrastructure — resolved

### 14.1 The hardware that exists

| Host | Role | Specification |
|---|---|---|
| **SERVER-2019** | Backend, media, sync | Windows 11 Pro, i7-8700K (6c/12t), 16 GB RAM, **Quadro P2000 5 GB**, 78 TB pool with 25 TB free |
| **dad2023** | Workstation, generation worker | **RTX 4070 12 GB**, 128 GB RAM |

Both sit on the same Tailscale tailnet (`tail5a971b.ts.net`), owner `kelbyvp@`.

### 14.2 Remote access — already solved

Tailscale is the answer and it is already running. SERVER-2019 has MagicDNS at
`server-2019.tail5a971b.ts.net`, and an existing service publishes to the internet over
HTTPS at a public hostname. The same pattern serves this app: tailnet-bound service, public
HTTPS front for the phone when it is off the tailnet.

Ship and foreign-port access rides the ordinary internet path. When the network fails, the
app runs on its local cache, which is the design anyway.

### 14.3 Generative try-on cannot run on the server

**The Quadro P2000 is not viable for this workload.** It is a Pascal card with 5 GB of
VRAM and no tensor cores, and Pascal has no useful half-precision throughput. A model
capable of identity-preserving garment editing needs far more memory and much faster
matrix throughput. The card is fine for display and light transcode. It is the wrong tool
here.

**The RTX 4070 on dad2023 is the right machine.** Ada architecture, 12 GB of VRAM, tensor
cores, and 128 GB of system memory behind it. It runs current open-weight image models,
including quantized large editing models.

**This is not a compromise, because try-on is inherently a pre-trip activity.** The user
photographs garments at home, builds the library at home, and generates try-on images at
home, weeks before sailing. Nothing about it needs to happen at sea or in real time.

```
Phone (Android)  →  photograph garment
      ↓ sync
SERVER-2019      →  store item, queue a generation job
      ↓ pull
dad2023 (4070)   →  run the generation worker
      ↓ push
SERVER-2019      →  store the result
      ↓ pre-trip sync
Phone            →  cached locally, viewable offline at sea
```

The worker polls a job queue. When dad2023 is off, jobs wait. That is acceptable for a
batch that runs weeks ahead of a trip.

**Generation never originates on the client.** The client posts no generation request, for
try-on images, for day artwork, or for captions. It reads approved media for a key it
already holds, asynchronously, and it checks the sha256 before it shows the file. The server
owns the queue, the lease, and the provenance. The diagram above shows the rule: the phone
syncs the item, and the server queues the job. The reason is this document's own
offline-first rule in section 13.1. The interface never waits on a network, so no screen
waits for a generated image or a generated caption.

**Bonus:** private images never leave dad2023 except as finished results, and never touch a
vendor at all.

### 14.4 Stack

Reuse what already works. The existing health tracker on this same server is C++ with Qt
and QML, targets Android from one codebase, syncs to PocketBase on SERVER-2019 over
Tailscale, and ships through a release script. That toolchain is installed, proven, and
understood. TripPlanner adds a Windows target to the same codebase.

| Concern | Decision | Reason |
|---|---|---|
| Platform | **Windows and Android** | One codebase serves both. No iOS work. Kelby reversed the earlier Android-only decision on 2026-08-12 and confirmed the reversal on 2026-08-15. |
| Client | Qt / QML, C++ | Existing toolchain, existing Android build, and a Windows target from the same sources |
| Local store | SQLite on device | Offline is the core constraint |
| Backend | PocketBase on SERVER-2019 | Already installed, already reachable |
| Transport | Tailscale, plus public HTTPS front | Already running |
| Media | SERVER-2019 pool, per-trip device cache | 25 TB free. Retention is a non-issue. |
| Generation | Job queue, worker on dad2023 | Section 14.3 |
| Maps and routing | Self-hosted tiles and routing engine | Free, offline, no vendor |
| Image tagging | On-device segmentation | Privacy and offline |
| Transcription | On device, else deferred | Voice must work at sea |
| Enrichment | Pipeline on SERVER-2019, facts shipped to devices | The P2000 is fine for this |

**The per-trip device cache holds copies, never sole copies.** A cache trim may evict only
data that the server still holds. It never evicts a captured original that exists on the
device alone. No trim rule exists yet, and this constraint binds the first one written. A
trim without it would reopen the hazard that section 10.6 rule 7 closes: it would take the
device copy from an unbacked scope and leave one copy on SERVER-2019.

### 14.5 Compute fallback while travelling

dad2023 may be asleep or unreachable while the party is at sea. Some work cannot wait for
the trip to end.

**First, sort the work by whether it needs a fallback at all.**

| Workload | When it runs | Fallback needed? |
|---|---|---|
| Try-on generation | Pre-trip, at home | **No.** It is finished before departure. |
| Sensitive media screening | On trip, continuously | **No, and never.** On device only. See 10.7. |
| Voice transcription | On trip | No. On device, else deferred. |
| Photo clustering, purge candidates | On trip | No. On device. |
| Journal draft generation | On trip, nightly | Yes, useful. Not urgent. |
| Port questions, "what do we do with four hours here" | On trip, live | **Yes. This is the real case.** |
| Enrichment gap lookups | On trip | Yes |

Only the last three want a remote fallback, and none of them involve personal media. That
is the line: **anything touching photos, wardrobe, or medication stays on hardware Kelby
owns. Text and public-data questions may go out.**

**The ladder:**

```
1. dad2023, if awake        → preferred, free, private
2. SERVER-2019              → text-only work; the P2000 is irrelevant to this
3. A hosted model API       → text and public data only, never personal media
4. Cached answers           → the pre-downloaded fact store always works offline
```

Step 4 matters more than it looks. Most port questions are answerable from the enrichment
facts already pulled at the dock. Build that first and the fallback rarely fires.

#### The premise problem with the existing accounts

Kelby holds consumer subscriptions to Gemini, Grok, and Claude Max. **A consumer
subscription does not grant an application programmatic access.** These are seats for the
vendors' own apps and tools, not API quota an Android client can call.

This is the same trap already recorded in the health tracker's notes: a consumer Gemini
subscription grants no API quota there either.

To call a model from this app, Kelby needs a **pay-per-token API key**, which is a separate
account from any of the three subscriptions. The good news is that the fallback workload is
small and text-only — a few hundred questions across a trip — so the cost is negligible.
The subscriptions stay useful for Kelby's own use; they are simply not a backend.

**Decision (Kelby, 2026-08-11): provision one pay-per-token API key, text only. No image
API.**

#### Why no image API

Image generation is not expensive, but it is unnecessary here, which is a better reason to
skip it.

- Hosted image generation runs on the order of cents per image. A full wardrobe build for
  two travelers is a few hundred images, so a trip's generation would cost single-digit to
  low double-digit dollars. Cost is not the objection.
- **The objection is that it buys nothing.** Try-on is a pre-trip activity that finishes at
  home, where the RTX 4070 does the same work for the price of electricity.
- The private module cannot use a hosted image service at all, for the reasons in section
  7.5. Provisioning image credits would create a path that must never be taken.

**Text budget.** The fallback workload is a few hundred short questions across a trip. At
current per-token rates this is dollars per trip, not hundreds. Set a hard monthly spend
cap on the key regardless, so a bug cannot run up a bill.

### 14.6 Offsite backup — per scope, not per server

The storage pool survives a dead disk. It does not survive fire, theft, ransomware, or a
bad delete. SERVER-2019 will hold the only copy of several families' trip memories, so an
offsite copy is required before the first trip's photos land.

**Backup destination is a property of the scope, not of the server.** Each user names their
own destination for their own data. Nobody's private media lands in another person's cloud
account.

**Google Drive is the standard destination (Kelby, 2026-08-15).** Each traveler connects
their own Google account. Their backup lands in a dedicated folder in their own Drive. No
traveler's private media enters another person's account, which is rule 1 below and the
reason this design exists.

**Google Drive and Google Photos are two different products.** Android backs a phone's camera
roll up to Google **Photos**. A backup under this section goes to Google **Drive**. The two
products share one storage quota, but they hold separate libraries and they expose separate
APIs. Drive for desktop stopped pushing photos into Photos on 2026-08-10, so the two libraries
no longer mirror each other at all. This section names Drive, and that is correct. Section 10.1
covers the separate question of importing camera photos into the trip.

**The app offers the connection at first run.** The person redeems the invite code, and then
the app offers to connect their Google Drive. The offer is an offer. A person may decline,
and rule 3 governs what follows. The client flow is `app-spec.md` §3.5.

| Scope | Destination | Chosen by |
|---|---|---|
| Shared trip scope (Scope A) | Kelby's own Google Drive | Kelby, as trip owner |
| Couple scope (B, C, …) | That couple's own Google Drive | The scope owner |
| Personal scope (D, E, …) | That person's own Google Drive | That person |

**Kelby's destination moves to Google Drive too.** The personal OneDrive at `E:\OneDrive`
(`kelbyvp@outlook.com`) is **superseded on 2026-08-15**. One destination type gives one
mechanism, one credential shape, and one code path, rather than two.

**Rules:**

1. **Per-scope destination.** Each scope carries its own backup target and its own
   credentials. Clint's private media never enters Kelby's Google Drive.
2. **Encryption is an option, not a default.** A user backing up their own media to their
   own cloud account has already accepted that provider with the rest of their data, and
   client-side encryption adds a key the user can lose. So the app offers it per scope,
   off by default, and explains the trade in one line. Turning it on is worth it for a
   scope holding private-module or intimate media, where the content is more sensitive
   than an ordinary photo library. Where it is on, the key belongs to the scope owner and
   the app makes losing it a deliberate act, not an accident.
3. **A scope with no destination is not backed up,** and the app says so plainly rather
   than silently defaulting to the owner's account.
4. **Verify restores.** A backup nobody has restored is a hypothesis. Test one trip's
   restore before the next trip.
5. **Quota awareness.** Consumer cloud storage is far smaller than the 78 TB pool. The
   backup job reports projected size against the destination's free space, and the purge
   feature (section 10.6) runs before the backup, not after.

**Google Drive storage is a real constraint for an account on the free tier.** A free Google
account includes **5 GB**, shared across Gmail, Google Photos, and Drive. Google cut the free
tier from 15 GB to 5 GB in March 2026. An account with a verified phone number linked keeps the
old 15 GB. One trip's photos and video can exceed either number. The app reports the space a
backup needs against the space available, before the first backup runs. A traveler learns the
shortfall before the copy fails.

**Plan tiers, per traveler (2026-08-15).** Kelby holds a 5 TB Google plan. Confirmed. Jill is
believed to hold one too, but that is not yet confirmed. Clint and Dawnell each hold 400 GB.
Kelby confirmed this on 2026-08-15. Assume the 5 GB free tier only for a future traveler whose
plan is unknown. Nobody in this party is in that case.

**The size to plan against, photos and video together (revised 2026-08-15).** A traveler shoots
about 800 frames on this crossing and selects about 200 of them, per section 10.1. Those 200
full-resolution files run about **900 MB**. Video is the larger share. The app records 1080p at
60 frames per second by default, at about 16 Mbps, with a 3-minute cap per clip; `app-spec.md`
§6.3 and `docs/design-brief-15-capture.md` carry those settings. Plan on about **20 minutes of
kept video** per traveler across 16 nights, which is roughly one 75-second clip a day.

**Kelby confirmed these volumes on 2026-08-15.** The photo count and the video minutes above
were a planning guess. Kelby has now confirmed them as realistic upper bounds, so the numbers
below rest on the owner's own answer, not on judgment alone.

The arithmetic, in one line: **16 Mbps ÷ 8 = 2 MB per second; 20 min = 1200 s; 1200 × 2 MB =
2400 MB; 2400 MB + 900 MB photos = about 3.3 GB per traveler; × 4 travelers = about 13 GB.**

Each traveler backs up their own scope, so **3.3 GB** is the number that meets a personal quota.
The **13 GB** total lands on one account only where a scope pools all four travelers' media,
which is Scope A in the table above.

**The capacity picture, settled for every traveler (2026-08-15).** Kelby's own account carries a
5 TB plan, confirmed, and Kelby's Drive is the destination for Scope A. Against 5 TB, the pooled
**13 GB** is about 0.3%, so capacity is a non-issue for Scope A. Jill is believed to hold a 5 TB
plan too, though that is not yet confirmed; if so, her scope is settled as well. Clint and
Dawnell each hold 400 GB, confirmed by Kelby on 2026-08-15. Against 400 GB, one traveler's
**3.3 GB** is under 1%, so capacity is a non-issue for their scopes too. Capacity is now settled,
or believed settled, for every traveler in this party.

**The free-tier comparison below is now a rule for a case nobody in this party is in.** Keep it
in full, because a future traveler may join this app on the free tier, and the quota report must
still hold for that person. It is not a live concern for Kelby, Jill, Clint, or Dawnell today.
A 5 GB account holds one traveler's media and little else, and mail plus a phone backup can take
the rest. A 15 GB account holds one traveler comfortably and holds the pooled 13 GB with almost
no margin. Video raised these figures by about 3.7 times, so the quota check earns its place for
a scope on either tier. It carries a real number, so it reports a real shortfall rather than a
guess, whenever a scope is on that tier.

**None of this weakens the general-case rules above.** They hold for any scope on any plan, not
only for a scope short on room: the app never requires a paid Google plan and never pushes one;
the space report in rule 5 informs and never blocks; a traveler with no room relies on their
device (rule 3), and a scope with no destination is not backed up, stated plainly rather than
defaulted; and the purge guard in section 10.6 rule 7 withholds a purge suggestion from a scope
with no offsite backup, for media held only on the device and the server. That every current
traveler now has room removes no traveler's need for these rules later.

These are planning figures, not limits. The app never caps what a traveler keeps. A traveler who
films more sees a larger number in the same report.

**The arithmetic above rests on the video settings, so the two move together.** The 16 Mbps and
the 3-minute cap come from the Smooth default in `app-spec.md` §6.3, which design brief 15 fixes
in K5. That brief ships two settings, Smooth and Standard, and defers 4K until a Settings brief
exists. A 4K setting would multiply the video figure by about three. Whoever changes a bit rate,
a default, or a clip cap recomputes this paragraph in the same edit.

**That report is information, not a gate.** It blocks nothing. The app never requires a paid
Google plan, and it never pushes a traveler toward one.

**Kelby ruled the shortfall on 2026-08-15: "If they don't have room on Google Drive, then
they just have to rely on their phone."** A traveler with no room keeps their media on their
device and on SERVER-2019. They hold no offsite copy. Rule 3 above governs that state, and
the app says so plainly. Section 10.6 rule 7 protects the two copies that remain.

### 14.7 The scope model needs care in PocketBase

The existing health tracker uses per-user records with a `shares_data_with` relation. That
is a simpler model than this app needs. Section 2 requires a `scopes` collection, a
membership join, and API rules that filter every collection on scope membership.

**This is the single highest-risk implementation detail in the project.** A wrong API rule
exposes a private scope to another traveler. Every collection needs an explicit rule, and
the rules need a test suite that asserts each traveler sees exactly their own scopes and
nothing else.

---

## 15. Phasing

**Superseded for the first release by section 17.3,** which re-cuts this around the
26 September departure. The order below is the steady-state plan after that trip.

**Phase 1 — the planner.** Accounts, scopes, trip and day model, occasions, the proactive
prompt engine, budget, document vault, offline architecture, and conflict handling.

**Phase 2 — ports and movement.** Effective time ashore, things to do, cash planning, and
the return-to-transport engine with offline maps and routing. High value, and it is what
prevents the disaster case.

**Phase 3 — wardrobe.** Item library, packing recommender, per-occasion outfits, quota
engine, and generative try-on.

**Phase 4 — intelligence.** The enrichment pipeline, deck plan parsing and cabin scoring,
NCL rule set, and the flight sandbox.

**Phase 5 — memory.** Journal, clock normalization, voice capture, drafted entries, purge,
per-audience albums, and the retrospective loop back into Phase 3.

**Phase 6 — road trips.** Same model. Drive-time realism, fuel and charging, detour cost,
seasonal closures, and cargo-volume packing.

Health and medication (section 8) builds alongside Phase 1, because its prompts need the
longest lead time.

---

## 16. Shared component libraries

TripPlanner is the second app on this stack. It will not be the last. Extract the common
layer into libraries now, while there are two real consumers to shape them.

### 16.1 Extract at boundaries, not by hunting duplicates

The rule from the coding standards applies directly: get the module boundary right first,
deduplicate second. Two consumers is the minimum evidence for a real abstraction, and it is
still thin evidence. Extract a component only when both apps need the same **capability**,
not merely when they contain similar code.

### 16.2 Candidates, in order of confidence

| Library | Contents | Confidence |
|---|---|---|
| **Sync** | PocketBase client, offline queue, replay, conflict records | High. Both apps need identical behavior. |
| **Store** | SQLite schema management, migrations, scoped queries | High |
| **Auth** | Account onboarding, session handling, key storage | High |
| **`media-capture`** | One `MediaCapture` API for photo, voice, and video: capture, local cache, upload queue, thumbnails | **Scheduled, not a candidate.** Kelby ruled it on 2026-08-15. |
| **`speech`** | Operating-system speech recognition, owner arbitration, and a null back end where a platform has none | **Scheduled, not a candidate.** Adopted from the health tracker. |
| **`face-index`** | On-device face detection, embedding, and per-scope match index | **Scheduled, not a candidate.** Section 10.8 states the design. |
| **Packaging** | Android build, signing, deploy, release script | High. Already proven twice. |
| **Screening** | On-device classifiers from section 10.7 | Medium. Useful anywhere media is shared. |
| **UI kit** | Shared QML components | **Low. Extract last, or not at all.** |

**`media-capture` is scheduled work, not a candidate.** Kelby ruled on 2026-08-15 that one
static library covers photo, voice, and video, behind one `MediaCapture` API. A medium is a
table row, never a class and never a library, per invariant I3
(`docs/tdd-01-architecture.md` §4). There is no separate voice library and no separate media
library.

**Two libraries, one clause apart.** `media-capture` produces files, and `speech` produces
text. Both ship for this trip. TripPlanner adopts the health tracker's working
implementation at `D:\Projects\Diet\src\platform\speech\speechcontroller.h` rather than a
new one.

**The recording is the memory. The transcript is a convenience.** A failed transcription
never loses the audio. Section 10.3 states the same rule for the journal.

### 16.3 Why the UI kit is last

A nutrition tracker and a trip planner look nothing alike and want different components. A
premature shared UI layer becomes the thing every app fights. Let both apps grow their own
views, then extract only the primitives that genuinely converge.

### 16.4 What stays out

Domain logic stays in its app. There is no shared "model" library. The health tracker's
food entities and TripPlanner's itinerary entities have nothing in common, and a shared
domain layer would couple two apps that should be able to change independently.

### 16.5 Sequencing

Do not stop and refactor the health tracker first. Build TripPlanner against the health
tracker's patterns, and extract a library at the moment the second real use appears and the
shape is clear. Extracting from one consumer is guessing.

**One caution:** the health tracker is a working, shipped app. Every extraction is a chance
to break it. Each library lands with the health tracker's test suite green before
TripPlanner adopts it.

---

## 17. Resolved and open

### 17.1 Resolved

| Question | Answer |
|---|---|
| Server | SERVER-2019. Specifications in 14.1. |
| Remote access | Tailscale, already running, plus a public HTTPS front. |
| Local generative try-on | Not on the server. Worker on dad2023's RTX 4070. See 14.3. |
| Platform | Windows and Android, from one codebase. No iOS. Kelby reversed the earlier Android-only decision on 2026-08-12 and confirmed the reversal on 2026-08-15. `docs/app-spec.md` §0.1 records the reversal. |
| Media retention | Not a constraint. 25 TB free. Purge is for attention, not storage. |
| Stack | Qt / QML / C++ with PocketBase, matching the existing app on this server. |

### 17.2 Decisions required

Three decisions remain. Each one has an owner, a recommendation, and a stated cost of silence.

| The decision | Who owns it | The recommendation | If nobody answers |
|---|---|---|---|
| **The API vendor for the text fallback, and the monthly spend cap.** | Kelby | Provision one pay-per-token key, text only, and set the cap before the first paid call. §14.5 settled text-only on 2026-08-11. | Step 3 of the ladder in §14.5 stays empty. A port question falls to the cached fact store, and a gap in that store has no second path. |
| **The backup destination for each private scope of the other three travelers.** | Jill, Clint, and Dawnell, one each | Each person names a destination before the first trip photos land, or states plainly that they accept no offsite copy. | Rule 3 of §14.6 applies. An unnamed scope holds no offsite copy, and the app says so. Fire, theft, or a bad delete loses that person's private rows for good. |
| **The network path for group members outside the tailnet.** | Kelby | Keep the tailnet for the family devices, and add one public HTTPS front for Clint and Dawnell's phones. §14.4 and §17.1 already name that front. | Clint and Dawnell reach the server only from the tailnet. Their phones need a Tailscale account each, or they get no sync at all. |

**Settled 2026-08-15 — account provisioning outside the tailnet.** The invite design of §2.5
covers it. An owner mints a username and a four-word invite code. The person installs the
app and redeems the code once, at first run. The code is single-use, it names one user and
one home scope, and it grants no scope by itself. Only the network path stayed open, and it
sits in the table above.

**Settled 2026-08-15 — generation worker scheduling.** The rule: **dad2023 drains the queue
when it is awake, and it never runs continuously.** The reason: try-on runs before the trip,
so nobody waits during the sailing. Continuous operation buys no responsiveness on the ship
and costs idle power at home. §14.3 holds the worker design.

**Settled — push delivery for standing document watches (§4.3).** The channel exists. The
parts are in the tree today:

- `host/pb_migrations/003_reminders.js` creates the `watch_rule` field on `documents`, plus the
  `push_tokens` and `notice_log` collections.
- `host/pb_hooks/reminders.pb.js` registers the daily `reminder-eval-daily` cron. It evaluates
  standing watches on the server, with no trip and no open app.
- `host/tools/deliver-notices.mjs` sends through FCM and writes one `notice_log` row per attempt.
- `host/tools/register-deliver-task.ps1` registers that worker as a Windows scheduled task on
  SERVER-2019, and `host/firebase-service-account.json` holds the credential.

**One part remains: the client registers no device token.** No file under `client/`, Features, or
`client/qml/` writes a `push_tokens` row. Trip data is fixture-first; the artwork and caption
channel is the one network exception. Until an Android build registers a token, the worker
finds none and logs `no enabled push_tokens for task recipients`. Token registration belongs
to the client sync slice, not to a product decision.

**Moved out — the return flight from Barcelona.** It is a trip expense, and this
specification does not track trip expenses. Kelby tracks it outside this document.

### 17.3 The first target — the Escape crossing sets the order

**Norwegian Escape, 26 September 2026.**

The trip is the deadline. Features earn their place by whether they help on this sailing,
and the ship does not move for a slipped build. The itinerary in section 9.7 is the fixture
set: real ports, real currencies, real clock changes, real weather.

The work splits at departure.

#### Before the ship sails

Everything here has a hard date and real consequences if it misses. The table orders the
work by dependency and by those hard dates, never by elapsed time.

| Priority | Capability | Why it cannot wait |
|---|---|---|
| 1 | Document and entry prompts (§4) | Passport renewal needs the whole window. Check it before anything else. |
| 2 | Cash planner (§6.3) | Four currencies, and banks order foreign cash rather than stock it. |
| 3 | Trip, day, and occasion model (§3) | Everything else needs it. |
| 4 | Packing recommender (§7.2) | Two climates in one suitcase. Useful from about two weeks out. |
| 5 | Offline pre-download (§13.1) | Must be tested before the connectivity disappears, not during. |
| 6 | Port plans and excursions (§6.2) | Ten ports. Bookable now. |

#### While at sea — sixteen nights

This is the only chance to test these against real conditions before the next trip.

| Capability | Why it must be aboard |
|---|---|
| Voice journal capture (§10.3) | The trip is the data. It cannot be recreated afterwards. |
| Photo capture with device clock records (§10.2) | The eastbound clock advance happens once. |
| Return-to-ship alerts (§6.4) | Ten ports of live testing, including tender calls. |
| Offline operation, everything | Several consecutive mid-Atlantic sea days. |

Even a rough version of the journal and clock capture is worth shipping. **Raw captured data
with correct timestamps is recoverable later; data never captured is gone.** If the drafted
entries, albums, and purge tools are not finished by departure, capture anyway and process
after.

#### After the trip

Wardrobe learning, albums, retrospective, and the enrichment pipeline all build against a
complete real trip rather than an invented one. Try-on and the private module follow, with
the next sailing as their target.

#### What this displaces

The flight sandbox, road trips, deck plan parsing, and the shared library extraction all
move behind the departure date. None of them helps on 26 September.

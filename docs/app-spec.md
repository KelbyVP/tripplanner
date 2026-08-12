# TripPlanner — App Specification (client)

**Working name:** TripPlanner
**Author:** Kelby
**Written:** 2026-08-12
**Status:** Design only — no client code exists yet
**Companion document:** `D:\projects\tripplanner\docs\product-spec.md` (master, authoritative on behavior)

---

## 0. What this document is

`product-spec.md` says **what the app does**. This document says **what the user sees and
touches**. It covers the navigation model, the design system, every screen, every state, and
the acceptance check that proves each screen is correct.

Rules of precedence:

1. `product-spec.md` wins on behavior, data model, and privacy.
2. `access-control-contract.md` wins on who may read or write a row.
3. This document wins on layout, wording, and interaction.

**Where this document changes an earlier decision, it says so in bold.**

### 0.1 Platform decision — changed

`product-spec.md` §17.1 and `HANDOFF.md` §4 record **Android only**. **Kelby reversed that on
2026-08-12. The client targets Android and Windows from one Qt/QML codebase.** The layout
system in section 3 carries the whole cost of that reversal. There is no second codebase and
no second design.

### 0.2 Server state this client builds against

Build Briefs 01–05 run on production port 8091. The client can bind to real data today for
scopes, trips, days, occasions, activities, tasks, documents, entry requirements, cash plans,
and expenses. Section 12 maps each screen to its collection and marks the screens that have
no server behind them yet.

---

## 1. Design principles for the client

These five rules decide every argument about a screen.

1. **The answer, then the evidence.** Each screen opens with the plain answer in the largest
   type on the screen. Detail sits below it. The user reads "Three hours ashore" before any
   table.
2. **Every recommendation explains itself in one tap.** The reason is never missing and never
   standing on the screen. A `?` sits beside the answer, and one tap gives one sentence. A
   recommendation the app cannot explain is a defect.
3. **Offline is the normal state.** No screen shows a blocking spinner. No screen shows an
   error because a network is absent. The local database answers, always.
4. **The scope is visible before the user types.** Every create action names its scope on
   screen. A private row never looks like a shared row.
5. **The critical screen works in sun, at arm's length, with one hand.** The leave-by
   countdown and the day view are read on a pier at noon. They are designed for that, not for
   a desk.

---

## 2. Visual design system

The direction is the brochure look already built in `docs\brochure`: deep navy ground, cream
paper panels, gold rules, serif headings, tabular numerals. It reads as a ship's printed
programme, not as a generic utility app.

### 2.1 Color tokens

| Token | Hex | Use |
|---|---|---|
| `navy/900` | `#0B1B2E` | App ground on the dark surface |
| `navy/800` | `#12283F` | Section band, sheet ground |
| `navy/700` | `#1C3A57` | Raised card on a dark ground |
| `navy/600` | `#2A5075` | Hairline and disabled edge on dark |
| `paper/50` | `#FAF6EE` | Light ground, printed panel |
| `paper/100` | `#F2EADA` | Card on a light ground |
| `paper/300` | `#E0D3BC` | Rule and divider on paper |
| `gold/500` | `#C19A4B` | Rules, key numerals, active state |
| `gold/300` | `#DCC189` | Accent text on navy |
| `ink/900` | `#14202C` | Primary text on paper |
| `ink/600` | `#4A5A6B` | Secondary text on paper |
| `cream/50` | `#F7F2E7` | Primary text on navy |
| `alert/500` | `#B3402F` | Past a hard limit. Escalated state. |
| `warn/500` | `#C57B1E` | Inside the remediation window. Conflict. |
| `ok/500` | `#2F6B4F` | Confirmed. Packed. Settled. |
| `info/500` | `#2D6180` | Neutral system state, sync activity |

**Gold is not a text color on paper.** `gold/500` on `paper/50` measures about 2.4:1. Gold on
paper is permitted only for rules, borders, icons over 24 dp, and numerals set at 32 dp or
larger. All body text on paper is `ink/900` or `ink/600`. Gold on navy measures about 5.9:1
and is permitted for text.

### 2.2 Surfaces

The app uses two surfaces and switches between them by purpose, not by taste.

| Surface | Ground | Purpose |
|---|---|---|
| **Programme** | `paper/50` | Read the plan. Timeline, day view, packing list, journal, albums. |
| **Bridge** | `navy/900` | Act now. Leave-by countdown, live capture, alerts, sign-in. |

A screen is one surface end to end. It never mixes the two grounds in one scroll, because the
mixed result reads as a rendering fault.

Surface is a property of the screen. **The skin decides what each surface looks like.** In the
Port skin both surfaces paint white with black text; in the Deck skin both paint dark. A
screen never asks which skin is active. See section 2.7.

### 2.3 Type

| Role | Family | Size (dp) | Weight | Notes |
|---|---|---|---|---|
| Display numeral | Serif | 56 | 600 | Countdown, cash total. Tabular figures. |
| Title | Serif | 28 | 600 | Screen title, day heading |
| Section | Serif | 22 | 600 | "Ashore", "Dinner" |
| Subhead | Sans | 18 | 600 | Card heading |
| Body | Sans | 16 | 400 | Default. Never smaller for content. |
| Why text | Sans | 15 | 400 italic | Popover only. Never on a screen at rest. |
| Label | Sans | 14 | 500 | Field labels, chips |
| Micro | Sans | 12 | 500 | Timestamps, sync state only |

Rules:

- Bundle the fonts in the application package. A device font is not guaranteed offline.
- All figures are tabular. A countdown must not shift width as it ticks.
- Body text holds to 66 characters per line on the wide layout.
- Type scales to 200% of the user's system setting without a clipped screen.

#### Which serif — decision and alternatives

**Decision (Kelby, 2026-08-12): serif headings stay.** The face itself is open. All
candidates below carry the SIL Open Font License, so the app may bundle them and ship them on
both platforms at no cost and with no attribution screen.

| Face | Voice | Numerals | Holds up in the Port skin | Verdict |
|---|---|---|---|---|
| **Source Serif 4** | Warm, sturdy, drawn for screens | Tabular, all weights | Yes | **Recommended.** Widest weight range, best screen fit, safest at 56 dp and at 15 dp. |
| **Spectral** | Slightly cooler, generous spacing | Tabular, excellent | Yes | Strong second. Best pure numerals of the set. Consider it for the countdown alone. |
| **Libre Baskerville** | Traditional, printed-book | Lining, not tabular | Yes | Good voice, but the missing tabular figures rule it out for the countdown. |
| **EB Garamond** | Closest to the engraved brochure look | Old-style, decorative | **No** | Thin strokes vanish in glare. Use it only if Programme is the whole point and Port drops the serif anyway. |
| **Playfair Display** | High-contrast display face | Weak at small size | **No** | Headings only. It cannot carry a reason line. |

**The pairing:** Source Serif 4 for display numerals, titles, and sections; **Inter** for all
sans roles. Inter was drawn for interface text, holds up at 12 dp, and has tabular figures.
Source Sans 3 is an acceptable substitute if a single family family is wanted for both roles.

**A split is permitted and may be right:** EB Garamond for the Programme and Deck skins, and
Source Serif 4 or none for Port, Night ashore, and Plain. Section 2.7 already lets a skin turn
ornament off, and the serif is ornament. The cost is one extra bundled family, about 400 KB.

### 2.4 Space, shape, and target size

- Base grid is 8 dp. The half-step of 4 dp is permitted inside a component only.
- Screen margin is 16 dp on the phone and 24 dp on the wide layout.
- Card radius is 4 dp. The app uses a printed-panel shape, not a rounded pill.
- The gold rule is 1 dp on paper and 1 dp `gold/500` on navy.
- Minimum touch target is 48 × 48 dp. A primary action on a live screen is 56 dp tall.
- No two targets sit closer than 8 dp.

### 2.5 Elevation

The app has three levels and no more:

1. **Flat** — the ground.
2. **Panel** — a card on the ground. A 1 dp rule marks it on paper. A lighter navy marks it
   on the dark surface. No drop shadow on paper.
3. **Sheet** — a modal that rises from the bottom edge on the phone and centers on the wide
   layout. It carries a 16 dp scrim at 60% opacity.

### 2.6 Iconography

- One stroke weight of 2 dp, one corner radius, one 24 dp box.
- The app uses a small set: anchor, ship, plane, car, suitcase, coin, pill, camera,
  microphone, bell, lock, cloud, warning, check.
- **An icon never carries a state on its own.** Every status shows a word beside the icon.
  Color-blind users and sunlight both defeat an icon-only status.

### 2.7 Skins

A cream page with gold rules is the right look at a dining table. It is the wrong look on a
pier at noon, where glare defeats it. **The app therefore ships a set of skins and lets the
user change skin at any time.**

#### What a skin is, and what it is not

A skin is **a token set plus five scalar knobs**. It is not a second design.

| A skin may change | A skin may never change |
|---|---|
| Every color token in section 2.1 | The layout of any screen |
| Type weight, one step up or down | Which controls exist |
| Type size, one step up or down | The wording of any label or reason line |
| Minimum touch target | The order of any list |
| Ornament: rules, serif headings, flourishes on or off | Which rows a scope allows |
| Surface style: paper, flat, or dark | Any behavior at all |

This rule is what keeps skins cheap. A user who learns a screen in one skin knows the same
screen in every other skin, because only its paint changed.

#### The skins

| Skin | Made for | Ground | Text | Accent | Ornament |
|---|---|---|---|---|---|
| **Programme** *(default)* | Indoors, planning, an unhurried read | `paper/50` `#FAF6EE` | `ink/900` | `gold/500` on rules only | Full: serif headings, gold rules, printed panels |
| **Port** | Direct sun, outdoors, one hand, moving | `#FFFFFF` | `#000000` | `#00408A` blue, `#A31400` red | None. No rules, no serif, no tint. |
| **Deck** | Evening indoors, the theatre, dinner | `navy/900` | `cream/50` | `gold/300` | Full, on the dark surface |
| **Night ashore** | A dark pier, night vision preserved | `#05070B` | `#C9BFAE` | `#B34A2F` warm red | None. No white, no blue light. |
| **Plain** | Maximum legibility, low vision, low ink | `#FFFFFF` | `#000000` | `#000000` | None. One weight, one size scale. |

#### Skin token overrides

Only the deltas are listed. Anything not named keeps its section 2.1 value.

**Port** — the sunlight skin. Glare, not darkness, is the enemy here.

| Knob | Value | Reason |
|---|---|---|
| Ground | `#FFFFFF` | Maximum reflected contrast under sun |
| Primary text | `#000000` | 21:1. Nothing else survives noon. |
| Secondary text | `#33383D` | Still 11:1 |
| Body size | 18 dp (one step up) | Read at arm's length |
| Body weight | 500 (one step up) | Thin strokes wash out in glare |
| Minimum target | 56 dp | Moving, one hand, no attention |
| Ornament | Off | A gold hairline is invisible in sun and costs contrast |
| Status colors | `#A31400`, `#8A4B00`, `#0B5C36`, `#00408A` | Darkened for a white ground |

**Deck** — the same elegance as Programme, on the dark surface. It is the Bridge surface
extended over the whole app, so a user reading a plan at dinner does not light the table.

**Night ashore** — no blue, no white, low luminance. It preserves night vision on a dark
pier. It suppresses every non-critical notice. **The leave-by countdown and the capture
buttons stay fully active in this skin**, because the skin exists for exactly that moment.

**Plain** — one type weight, one flat scale, no color-carried meaning at all. It is the
accessibility answer and the answer for a user who dislikes the whole nautical look.

#### Contrast rule, restated per skin

Section 2.1 forbids gold text on paper. The general form of that rule is:

> Every skin must pass the same gate: 4.5:1 for body text, 3:1 for large text and for any
> border that carries meaning.

The build checks each skin's token set against that gate. **A skin that fails the gate does
not ship.** This is a build check, not a review.

#### How the user changes skin

- **Phone:** a skin control sits at the top of Today, next to the day heading. One tap opens
  a row of named swatches. The change applies instantly, with no restart and no reload.
- **Windows:** `Ctrl+T` cycles skins; the full list sits in Settings.
- The current skin is **a property of the device, not of the account**. Kelby's phone in the
  sun and Kelby's desktop at home hold different skins at the same time. The skin does not
  sync, because it describes where a device is, not who a user is.

#### Automatic switching

The app proposes a skin change; it does not impose one. **Decision (Kelby, 2026-08-12): the
proposal reads three signals, not one — light, time, and place.** One signal alone gets it
wrong. A bright cabin window is not a pier, and a dark theatre at 21:00 is not a night ashore.

**The three signals:**

| Signal | Source | Values |
|---|---|---|
| **Light** | Ambient light sensor, 20-second median | Sun (> 8,000 lux) · Bright (1,000–8,000) · Indoor (50–1,000) · Dark (< 50) |
| **Time** | Ship time, plus local sunrise and sunset for the day's place | Day · Dusk · Night |
| **Place** | Whether the user is aboard or ashore | Aboard · Ashore · Unknown |

**How the app decides aboard against ashore, with no network:**

1. The distance from the ship's berth or anchorage, from the cached port record and the GPS
   fix. Within 150 m of the berth counts as aboard.
2. At sea, or with no fix, the device is aboard. There is nowhere else to be.
3. The day's kind decides the default: a sea day is aboard, and a port day before the call
   window is aboard.
4. Where the fix is old or weak, the place is Unknown and the app falls back to light and
   time alone.

**The proposal table:**

| Light | Time | Place | Proposal |
|---|---|---|---|
| Sun | Day | Ashore | **Port** — "Sunlight ashore. Switch to Port?" |
| Sun | Day | Aboard | **Port** — a top deck is as bright as a pier |
| Bright | Day | Aboard | None. A cabin or a dining room is fine in Programme. |
| Indoor | Day or Dusk | Any | None |
| Indoor | Night | Aboard | **Deck** — "Evening aboard. Switch to Deck?" |
| Dark | Night | Ashore | **Night ashore** — "Dark ashore. Preserve your night vision?" |
| Dark | Night | Aboard | **Deck**, not Night ashore. A lit corridor is not a dark pier. |
| Any | Any | Any, with the leave-by screen open and Light = Sun | **Port applies at once**, and the app says it switched |

Rules:

1. The proposal is one line at the foot of the screen with a Yes control. It never covers
   content and it never steals focus.
2. A manual choice holds for the rest of the day. The app does not argue with a user who
   picked a skin.
3. The app proposes the same skin at most once per hour, and at most three times a day.
4. The user turns automatic switching off in one place, and the app then never proposes
   again.
5. **The leave-by rule in the last row is the one automatic change the app makes without
   asking.** An unreadable countdown is a missed-ship risk, so the app switches and reports
   it rather than asking a user who is walking.
6. Every signal reads from the device and the local cache. **No proposal needs a network.**
7. Windows has no ambient light sensor in the general case. **Automatic switching is a phone
   feature.** Windows keeps the manual control only.

#### Skins and the private module

A skin changes paint. It never changes which rows are visible. **No skin reveals, hides, or
re-labels a scoped row.** The lock glyph and the scope accent bar render in every skin, and
they are part of the contrast gate above, because they carry meaning.

#### Acceptance check for skins

For each skin, the build produces a screenshot of every screen at the default and at 200%
text scale, then measures: text contrast against ground, smallest touch target, and the
presence of the scope accent bar on a scoped row. All five skins pass, or the build fails.
An eyeball check is not evidence.

### 2.8 The app is not this document

**Decision (Kelby, 2026-08-12): the app must never look like a word processor or a
spreadsheet.** This specification uses tables because a specification is read once, at a desk.
The app is held on a pier, at dinner, and in a taxi. It carries the same information as
pictures, numbers, and chips.

**Nothing in the app renders as a table, a paragraph, or a form** unless the user opened an
editor on purpose.

#### The word budget

Every visible string has a ceiling. The ceiling is a build check, not a style note.

| Element | Ceiling | Example |
|---|---|---|
| Screen title | 3 words | "Ponta Delgada" |
| Card heading | 4 words | "Cash for Portugal" |
| The answer | A number and a unit | "€180" · "3 h 10 m" |
| Button | 2 words | "Approve 42" |
| Chip | 2 words | "Tender port" |
| Empty state | 12 words, plus one action | |
| Notification | 6 words | |

Longer text is not deleted. **It moves behind a tap.**

#### Three layers, every screen

```
   THE ANSWER      always visible, the largest thing on the screen
   ?               a quiet glyph beside it
   ▸ tap  → the reason, one sentence
   ▸ tap  → the evidence, the numbers behind it
```

A screen that shows the evidence before the answer has failed, however complete it is.

#### Instead of a table, use this

| The data | Never render it as | Render it as |
|---|---|---|
| A breakdown of a number | Rows of figures | One big numeral, then a stacked bar the user taps to open |
| A share of a total | A percentage in text | A ring |
| A set of requirements | A checklist of sentences | A row of chips with each traveler's face |
| A comparison | A grid | Two cards side by side, the winner larger |
| A reason | A paragraph | One reason line, plus a "why" tap |
| A form | Labelled fields down a page | One question per step, with a wheel, a stepper, or a photo |
| A status | A word in a cell | A chip with a color, a glyph, and one word |
| A list of days | A date column | A stack of photo cards |

**Field labels are banned where the value can carry its own meaning.** Write "€180 for two,
across two port days", never "Amount: 180 / People: 2 / Days: 2".

#### Images carry the app

- **Every day, port, occasion, wardrobe item, and album chapter has an image.** A content card
  with no image is an unfinished card.
- **No gray boxes.** Where no photograph exists, the app draws a plate in the scope accent
  color with one line-art glyph. It looks deliberate, because it is.
- Port and place photography ships in the curated pack and pre-downloads at the dock, so the
  app is full of pictures at sea with no network.
- **The user's own photographs replace the stock ones as the trip runs.** By day 12 the
  timeline shows their trip, not a brochure. This is the single best thing the app can do to
  stop feeling like a database.
- Images crop to 3:2 and fill their frame. Nothing letterboxes and nothing distorts.
- One hero image per screen, at most. A wall of images is its own kind of noise.

#### Delight, in small amounts

Each module gets **one** moment of motion that is not strictly functional. The countdown
digits flip. The day card's hero shifts slightly as the list scrolls. The cash ring fills once
when the plan is first built. That is the budget. A second flourish in the same module is
removed, and every one of them obeys the system's reduce-motion setting.

#### Acceptance check

For each primary screen, the gate counts the words visible at rest, excluding user content,
and counts the content cards that carry an image.

- **40 words maximum** of app copy visible at rest on any screen.
- **Every content card carries an image or a drawn plate.** Zero gray placeholders.
- No screen renders more than one hero image.

An eyeball check is not evidence. The gate parses the QML string set and the rendered capture.

### 2.9 Word audit — where the words were, and what replaced them

The first draft of this specification described screens that read like a report. This is the
audit of every offender and the device that removed it.

| Screen | Was | Now | The device that did it |
|---|---|---|---|
| Today | ~70 words: four occasion rows with weather and outfit in prose | **~20** | Hero photo. Occasions became a swipeable rail of image cards with a time, a temperature, and one outfit glyph. |
| Task card | ~28 words across four lines | **~6** | The traveler became a face. The act-by date became the headline. The remediation reason went behind the `?`. |
| Cash plan | ~60 words: four labelled rows plus a four-line breakdown | **~12** | One numeral. Four glyph chips. The breakdown became a stacked bar that expands in place. |
| Entry requirements | ~45 words per country card | **~10** | A face per traveler with one tick or warning glyph. Conditions became two-word chips. |
| Packing | One reason sentence on each of 40 lines, so 200+ words | **~14** | Garment photographs in a grid. The wear count replaced the sentence. "Leave" collapsed to a count. |
| Port plan | ~35 words: a headline and two judgement sentences | **~12** | The time ashore is the only large text. Candidates became photo cards with duration, cost, and a fit glyph. |
| Leave-by | ~30 words: four labelled subtraction rows | **~8** | A draining arc. The arithmetic moved behind the `?`. |
| Sync state | A full sentence in a strip on every screen | **1** | A glyph and a count in the top bar. The sentence is a popover. |
| Share gallery | ~30 words: group labels, three reasons, a promise line | **~8** | Two count tabs. One word per held tile. The promise shows once, ever. |
| Every recommendation | One standing reason line, everywhere | **0** | §5.1. The `?`. |

**The five moves, reusable anywhere in the app:**

1. **A picture replaces a description.** A garment, a port, a face, a dish.
2. **A number replaces a sentence.** "Covers three dinners" becomes `✓ 3`.
3. **A bar or an arc replaces a set of figures.** Slack, bag fill, budget, a draining window.
4. **A glyph plus one word replaces a labelled row.** `💶 small notes`, not
   "Denominations: small notes; vendors rarely break a 50".
5. **A `?` replaces the reason.** Available always, visible never.

**What must never be cut to save words:** a gap the user has to close, a held-back photo's
one-word reason, a task past its act-by date, and the breakdown behind any number. Section 5.1
lists the standing exceptions. Everything else is a candidate for a glyph.

---

## 3. Layout system — one design, two devices

### 3.1 Breakpoints

| Class | Width | Device | Structure |
|---|---|---|---|
| **Compact** | < 600 dp | Phone, portrait | One pane. Bottom navigation bar. Sheets rise from the bottom. |
| **Medium** | 600–1039 dp | Phone landscape, tablet, small desktop window | Two panes. Navigation rail on the left. |
| **Expanded** | ≥ 1040 dp | Windows desktop | Three panes: navigation, list, detail. Sheets center as dialogs. |

Every screen declares its behavior at all three widths. A screen with no wide-layout rule is
incomplete.

### 3.2 The three-pane rule on Windows

The wide layout does not invent new screens. It places existing screens side by side:

```
┌──────────┬──────────────────┬───────────────────────────┐
│ Nav rail │ List pane        │ Detail pane               │
│ 88 dp    │ 360 dp           │ remainder                 │
│          │ days, tasks,     │ the day, the task,        │
│ Today    │ expenses, albums │ the expense, the album    │
│ Plan     │                  │                           │
│ Prepare  │                  │                           │
│ Money    │                  │                           │
│ Memories │                  │                           │
└──────────┴──────────────────┴───────────────────────────┘
```

### 3.3 What differs on Windows

Windows is a planning machine, not a port-day machine. The differences are functional, not
cosmetic.

| Area | Phone | Windows |
|---|---|---|
| Photo, video, and voice capture | Primary input. Section 6.3. | Import only. No capture control. |
| Leave-by alerts | Primary feature | Read-only view of the party. No alert. No GPS. |
| Item library build | One garment at a time | Bulk import from a folder. Drag and drop. |
| Packing recommender | Review the result | Build, compare, and lock the set |
| Album edit | **Full editor.** Same capability as Windows. | Full editor, with a mouse and a large canvas |
| Keyboard | Not assumed | Full shortcut set. Section 3.4. |
| Sign-in | Device registration. No password. Section 3.5. | Device registration. No password. |

### 3.4 Keyboard shortcuts, Windows only

| Key | Action |
|---|---|
| `Ctrl+1` … `Ctrl+5` | Move to Today, Plan, Prepare, Money, Memories |
| `Ctrl+K` | Open the command search |
| `Ctrl+N` | Create in the current module |
| `Ctrl+S` | Commit the open editor |
| `Ctrl+Shift+S` | Open the scope switcher |
| `/` | Focus the filter field |
| `Esc` | Close the sheet or dialog |
| `J` / `K` | Move down and up the list pane |
| `Space` | Toggle the selected row |

### 3.5 Sign-in — device registration, no password

**Decision (Kelby, 2026-08-12): the app has no password on any platform.** A device
registers once and stays registered. There is no login screen, no password field, and no
password recovery path.

#### Why a join code exists

With no password, a new device cannot prove anything about itself. The app therefore asks a
device that is **already trusted** to vouch for the new one. The join code is that vouching,
made into something a person can carry across a room or read down a phone line.

It is needed exactly four times in the life of this app, and each time is real:

| Case | How it happens |
|---|---|
| Jill's phone joins | Kelby's phone shows the code. Jill's phone scans it. Nothing is typed. |
| Kelby adds his Windows desktop | His phone shows the code. The desktop's camera or the typed words take it. |
| Clint joins from his house | Kelby reads six words over the telephone. Clint types them. |
| A lost phone is replaced | The new phone joins from any other device the user still holds. |

#### How a device joins

1. A trusted device creates a join code. The app shows a QR code and the same code written as
   **six words**, for the case where the two devices are not in one room.
2. The new device scans the QR code, or the user types the six words.
3. The device generates a key pair, keeps the private key in the platform key store, and
   registers the public key with the server.
4. The server issues a long-lived device token bound to that key and to one user.
5. The device appears in Settings on every other device of that user, with its name, its
   platform, and the date it joined.

**Decision (Kelby, 2026-08-12): six words from the EFF short word list.** That list holds
1,296 short, common, unambiguous English words that no two of which share their first three
letters, so a mis-heard word is caught rather than accepted. Six of them carry about 62 bits,
which is far past any guess.

```
Read these six words to Clint:

    river · nacho · gulp · plywood · deny · frost

This code stops working in 14:38, or as soon as it is used once.
```

- The code expires in **15 minutes** and works **once**.
- The code grants one device to one user. **It never grants scope membership.** A scope owner
  adds a member separately, so a leaked code cannot open a private scope.
- The creating device shows a plain line naming what it is about to authorize: "This adds one
  device for Clint. It does not share anything."

Rules:

- **The device credential never leaves the key store.** The app holds a token, not a secret
  the user could recite.
- The device unlocks with the platform lock the user already set: fingerprint, face, or PIN
  on Android, and Windows Hello or the account credential on Windows. The app adds no second
  lock, because a second lock invites a written-down password.
- Any device of the same user revokes another device in one action. A revoked device loses
  its token at the next contact and clears its local database.
- A device with no contact for 90 days keeps working offline and re-proves itself on the next
  contact. **A revoked or expired token never deletes data the user has not yet synced.** It
  blocks the sync and says so.
- Clint and Dawnell join the same way, from the public HTTPS front, with no tailnet account.

#### Windows distribution — an unsigned installer

**Decision (Kelby, 2026-08-12): an installer, and it is unsigned.** No code-signing
certificate exists and none is bought for this release. The release script produces one
installer per version. It installs per user, needs no administrator right, and updates in
place.

**What the user sees, and it is not optional.** Windows SmartScreen stops an unsigned
installer with a blue panel:

```
Windows protected your PC
Microsoft Defender SmartScreen prevented an
unrecognised app from starting.

                          [ Don't run ]
```

The "Run anyway" control is hidden behind a **More info** link on that panel. A user who does
not know that gives up and reports the app as broken.

Therefore:

1. **The download page carries the exact steps and a picture of the panel.** Click
   **More info**, then **Run anyway**. Four of you install this. Four people can be told.
2. The page publishes the installer's SHA-256 hash so a user can check the file is the one
   Kelby built.
3. **The app never asks a user to turn SmartScreen off.** Turning off a protection to install
   one app is a worse habit than clicking through one panel.
4. Every version after the first updates in place from inside the app, so the panel appears
   once per machine, not once per release.

**The upgrade path, when it is worth it.** A certificate removes the panel. Azure Trusted
Signing costs roughly ten dollars a month and needs a verified identity. A conventional
certificate runs a few hundred dollars a year. Neither is worth it for four private users.
Buy one when a person outside the party installs the app.

---

## 4. Information architecture

### 4.1 Five destinations, nine modules

The specification names nine modules. Nine tabs is not a navigation bar; it is a menu. The
client presents **five destinations** and files the nine modules under them.

| Destination | Answers | Modules it carries |
|---|---|---|
| **Today** | "What do I do in the next few hours?" | Live day, return-to-transport alerts, capture, medication due |
| **Plan** | "What does this trip look like?" | Trip timeline, days, occasions, ports, excursions, flight sandbox, group coordination |
| **Prepare** | "What must I do before we sail?" | Task inbox, documents, entry requirements, health and medication, packing, wardrobe |
| **Money** | "What will it cost and what has it cost?" | Budget, cash plan, expenses, packages, settle-up |
| **Memories** | "What happened, and who may see it?" | Capture review, purge, journal, albums, sharing, retrospective |

**Today is the default destination during a trip. Prepare is the default before it.** The
switch happens at the first segment start date.

### 4.2 The persistent frame

Every screen carries the same three-part frame.

```
┌───────────────────────────────────────────────┐
│ ⚓ Escape · Day 6            [Scope A ▾]  🔔3  │   top bar
├───────────────────────────────────────────────┤
│                                               │
│                screen content                 │
│                                               │
├───────────────────────────────────────────────┤
│  Offline · 3 changes saved on this device     │   status strip
├───────────────────────────────────────────────┤
│  Today   Plan   Prepare   Money   Memories    │   navigation
└───────────────────────────────────────────────┘
```

- **Top bar, left:** the trip and the day. **With two or more trips it is a button that opens
  the trip list. With exactly one trip it is plain text and does nothing** (Kelby,
  2026-08-12). A control that opens a list of one teaches the user that the control is
  useless. The button appears the moment a second trip exists.
- **Top bar, right:** the scope chip, then the inbox bell with an unread count.
- **Status strip:** present only when the state is not "synced". Section 5.2.
- **Navigation:** bottom bar on the phone, left rail on the wide layout.

### 4.3 The scope chip — the most important control in the app

Scope is the privacy boundary. It must never be implicit.

- The chip shows the active **write scope**. Reads always cover the union of the user's
  scopes; writes always land in exactly one scope.
- Each scope carries an accent color and a one-word label. The chip shows both.
- **Accent colors: the app assigns a legible default; the owner may change it or reset it**
  (Kelby, 2026-08-12). The app assigns from a fixed ordered set that it has already tested
  against every skin. The picker offers only colors that pass the contrast gate of section
  2.7, so an owner cannot choose an unreadable accent. "Use the default" is always one tap
  away.

  | Order | Default accent | Typical scope |
  |---|---|---|
  | 1 | `#1F5C8B` deep blue | The trip scope |
  | 2 | `#8A5A17` bronze | A couple scope |
  | 3 | `#2F6B4F` green | A personal scope |
  | 4 | `#6B3D6E` plum | A second couple scope |
  | 5 | `#8A3324` rust | Next |
  | 6 | `#3E5C4B` slate green | Next |

- A row that belongs to a scope other than the trip scope carries a 3 dp accent bar on its
  leading edge. The user sees, at a glance, which rows are private.
- A **private module** scope carries a lock glyph beside the label, always.
- Changing the write scope needs one tap and shows a confirmation line: "New items go to
  Kelby & Jill. Clint and Dawnell cannot see them."

**The app never guesses a scope for a create action.** Where a screen is unambiguous — a
medication belongs to a personal scope — the app preselects and states the choice on screen.

---

## 5. Global patterns

### 5.1 The why — available always, visible never

**Decision (Kelby, 2026-08-12): the reason never stands on the screen.** The app must be able
to justify every recommendation, and the earlier draft did that by printing a sentence under
each one. Across a packing list of 40 items that is 40 sentences, and the screen turns into a
report.

**The reason lives behind a `?`.**

```
   ▣ Navy blazer                    ?
   ▣ Rain shell                     ?
   ▣ Water shoes                    ?
```

Tapping the `?` opens a small popover anchored to that row:

```
      ┌──────────────────────────────┐
      │ Covers three dinners and the │
      │ dress-up night.              │
      │                              │
      │ ▸ show the numbers           │
      └──────────────────────────────┘
              ▼
   ▣ Navy blazer                    ?
```

Rules:

1. **One sentence in the popover.** 12 words maximum. Longer belongs under "show the numbers".
2. The popover closes on the next tap anywhere. It never becomes a screen and never takes a
   navigation step, so the user does not lose their place.
3. The `?` is `ink/600` at 40% opacity, 24 dp, on the trailing edge. It is findable and it is
   quiet. **It never uses an alert color.**
4. **Tapping the row itself also opens the why**, so the user does not have to hit a small
   target. The `?` exists to teach that an explanation is there.
5. On Windows, hovering a row shows the reason in a tooltip after 400 ms. No tap needed.
6. **Every recommendation has one.** A row with no reason available is a build failure, not a
   blank popover.

**Three exceptions stay on the screen as standing text**, because in these three the reason
is the safety of the thing:

| Case | Why it stays visible |
|---|---|
| A held-back photo or clip (§10.2) | The user is about to share it. One word on the tile: "document", "screenshot". |
| A task past its act-by date (§5.4) | The consequence is the message. |
| A gap the packing recommender cannot close (§8.5) | An unspoken gap is a gap the user will not fix. |

Even here the text is a chip or one short line, never a paragraph.

### 5.2 Network and sync state

The app has four states and one strip.

| State | What shows | Color |
|---|---|---|
| Synced | *(nothing)* | — |
| Changes queued | `⟳ 3` | `info/500` |
| Offline | `⛅ off · 3` | `info/500` |
| Sync failed | `⚠ 3` | `warn/500` |

**The strip is a chip, not a sentence.** It sits at the trailing end of the top bar and
carries a glyph and a number. Tapping it opens the sentence:

```
   ┌────────────────────────────────┐
   │ No connection.                 │
   │ 3 changes are safe on this     │
   │ phone and will send later.     │
   └────────────────────────────────┘
```

Rules:

- The chip never blocks the screen and never takes focus.
- No screen shows a spinner over content. A pending row shows a small clock glyph on its
  trailing edge.
- **A failed sync is never phrased as data loss,** because it is not. The popover wording
  above is fixed copy, not a suggestion.
- **Words visible at rest: 1.**

### 5.3 Conflict presentation

A contested field renders with a 2 dp `warn/500` underline and a small `2` badge. Tapping it
opens the conflict sheet, which is two faces and two times:

```
   Dinner · Le Bistro

   (👤) Kelby        (👤) Clint
      19:30             20:00
      Tue 14:02         Tue 14:19

   ──────────────────────────────
   💬 Clint: show starts 21:15
   [ reply ]
```

Tapping a time selects it. There is no "Keep 19:30" button, because the time is the button.

- Only the users who entered a version see the conflict and receive the notice.
- The field shows the contested state on **every** screen that renders it until resolution.
- A money or booking field has no auto-resolve control at all. The sheet offers the versions
  and the thread only.

### 5.4 The task card

Tasks drive the whole Prepare destination and the inbox. One card design serves all of them.

```
┌────────────────────────────────────────┐
│  (👤)  PASSPORT                     ?  │   traveler's face, not a name
│        Kelby                           │
│                                        │
│        ACT BY 19 AUG                   │   the answer, large
│        ▓▓▓▓▓▓▓▓▓▓▓░░░░░  7 days        │   the window, draining
│                                        │
│        ✓ done      ⏰ later      ✕      │
└────────────────────────────────────────┘
```

- The traveler is a face, not a name in a field. Four travelers means four faces, and a face
  is read faster than a word.
- **The act-by date is the answer** and it is the largest thing on the card.
- The remediation window is a draining bar. "Renewal takes up to 11 weeks" sits behind the
  `?`, with the expiry date and the source under "show the numbers".
- Three controls, glyph-first: done, later, dismiss.
- **Dismiss always asks for a reason** and records it. A dismissal with no reason is not
  possible, because the engine re-raises the task and the user then blames the app.
- **Words visible at rest: 6.**

**Escalation is a change of color and of the bar, never a change of layout or of word count.**

| Slack remaining | Card | On the card | In the `?` |
|---|---|---|---|
| Comfortable | `paper/300` border, bar full | `ACT BY 19 AUG` | "Renewal can take 11 weeks." |
| Inside remediation | `warn/500` border, bar draining | `ACT BY 19 AUG` | "Act now to renew in time." |
| Past the act-by date | `alert/500` fill, bar empty | `⚠ 4 DAYS LATE` | "Renewal may not arrive before you sail." |

The only escalated screen text is the headline itself. **The app raises its voice by color and
by a number, not by adding a sentence.**

### 5.5 Empty states

An empty state is a drawn plate, six words, and one action. Never a paragraph, and never an
illustration alone.

```
        ⚓
   No ports yet
   [ Build the trip ]
```

An empty **shared** pool is a correct and expected state, so its plate says "Nothing shared
yet" and its `?` carries the promise: "Every photo stays on your phone until you approve it."

### 5.6 Destructive and outward-facing actions

Three actions get an explicit confirmation with a typed or held gesture:

1. Share media to a scope or a link.
2. Delete media past the trash retention.
3. Remove a member from a scope.

Every other action is undoable and is not confirmed. A confirmation dialog on a reversible
action trains the user to dismiss dialogs.

---

## 6. Screens — Today

### 6.1 Today, at a glance

**Surface:** Programme, unless a live countdown is running. Then the countdown panel is a
Bridge-surface panel inside the Programme scroll.

```
┌───────────────────────────────────────────┐
│                                           │
│   ███ hero photo of Ponta Delgada ███     │  full-bleed, 3:2
│   ███  (your photo once you take one) ███ │
│                                           │
│   PONTA DELGADA                           │  over the image
│   Day 6                    ☀ 20°          │
└───────────────────────────────────────────┘

        ┌─────────────────────────┐
        │     LEAVE BY  14:35     │            one dark panel
        │  ▓▓▓▓▓▓▓▓▓▓▓░░░░  2h41m │            slack as a bar
        └─────────────────────────┘

  ┌──────┐ ┌──────┐ ┌──────┐ ┌──────┐         a rail of cards
  │ ▣img │ │ ▣img │ │ ▣img │ │ ▣img │         one per occasion
  │09:30 │ │13:00 │ │19:30 │ │21:30 │         swipe sideways
  │Sete  │ │Lunch │ │Dinner│ │Show  │
  │Cida… │ │      │ │      │ │      │
  │🧥 18°│ │👕 20°│ │🎩dress│ │🧥cold│         outfit as a glyph
  └──────┘ └──────┘ └──────┘ └──────┘

        ● ○ ○  💊 2 due          ← two chips, not a list

        (      ● hold to record     ▣ camera      )
```

- **The day is a photograph, not a heading.** The hero fills the top third. Stock at first,
  the user's own photo the moment they take one that day.
- Occasions are a **horizontal rail of image cards**, one per occasion, swiped with a thumb.
  Each card carries a time, a short name, one weather figure, and one glyph for the outfit.
  Everything else about that occasion is one tap away.
- **Slack is a bar, not a sentence.** It drains left to right across the day.
- Medication renders as a chip with a count. Tapping it opens the day's doses.
- The capture pair is fixed at the bottom edge. They are the only fixed controls in the app,
  because they must work with one hand and no attention.
- **Words visible at rest: about 20.** Everything else is picture, number, or glyph.
- **On Windows the capture pair does not render.** The rail becomes a row of larger cards.

**Acceptance check.** Cold-start the app in airplane mode with the reference trip loaded. The
Today screen paints complete content within 2.0 s, with no spinner frame and no empty
placeholder, measured from process start to first complete frame.

### 6.2 The leave-by screen

**Surface:** Bridge. This is the screen from `product-spec.md` §6.4 and it is the app's most
important live view.

```
        LEAVE BY
         14:35                    ?

     ╭───────────────╮
     │   ▓▓▓▓▓▓░░░   │            slack as an arc
     │    2h 41m     │            draining to the leave-by
     ╰───────────────╯

  ┌──────────────────────────────┐
  │  offline map                 │
  │  you ●- - - - - -▲ pier      │
  │                       1.4 km │
  └──────────────────────────────┘

     ⚓ 17:00        🚤 38 min

  [ Start back ]          [ ☎ ]
```

The `?` opens the whole subtraction, because a user must be able to disagree with an input:

```
   ┌────────────────────────────┐
   │ all aboard      17:00      │
   │ tender          −20        │
   │ queue           −12        │
   │ walk            − 6        │
   │ your buffer     −15        │
   │ ──────────────────────     │
   │ leave by        14:35      │
   └────────────────────────────┘
```

Rules:

- The leave-by time is the largest element and never moves position as the clock ticks.
- **The subtraction lives behind the `?`, not on the screen.** It is the one place in the app
  where the evidence is a plain column of figures, because a user checking a return time wants
  arithmetic, not prose.
- **The screen runs on ship time and labels it.** Device local time appears in Micro type at
  the foot, never in place of ship time.
- Slack under 30 minutes turns the panel border `warn/500`. Past leave-by turns it
  `alert/500` and the primary button changes to "Take a taxi", with the port agent number
  raised to a primary control.
- The map uses cached offline tiles. **The screen renders in full with the radio off.** A
  missing tile draws a gray grid, never an error.
- The group strip at the foot shows each party member's slack, sorted with the least first.

**Acceptance check.** With the device in airplane mode and location simulated 1.4 km from the
pier, the screen renders the leave-by time, all four subtraction lines, and the map pane with
no network request logged. Escalation to `warn` and `alert` states is verified by advancing
the simulated clock, not by inspection.

### 6.3 Capture — voice, photo, and video

**Decision (Kelby, 2026-08-12): the app captures video as well as photos.** Video is a first
class memory, not an import. The camera does not hand the user off to another app.

Two fixed controls sit at the bottom edge of Today:

```
[ ● Record ]              [ ▣ Camera ]
  voice                     photo and video
```

**Voice.** Press and hold to record; release to stop. A lock control slides up for a long
entry. The waveform confirms input. The recording saves to disk before any transcript is
attempted, because the recording is the memory and the transcript is a convenience.

**Camera.** One tap opens the camera. Inside it:

- **Tap the shutter for a photo. Press and hold the shutter for video.** Release to stop.
  This is the gesture users already know, and it needs no mode switch.
- A mode strip offers Photo and Video for a deliberate long take.
- The app records audio with the video and keeps it. A clip with unusable audio is a purge
  candidate, not a silent clip.
- The per-clip cap is 3 minutes by default, because a 20-minute clip is never watched and
  never edited. Settings raise the cap.

#### Video quality — smooth by default

**Decision (Kelby, 2026-08-12): 1080p 60 is the default. The user may drop to 30 or raise to
4K.** The setting names the effect, not the specification, and states the cost in plain words.

| Setting | Records | One hour | Use it for |
|---|---|---|---|
| **Smooth** *(default)* | 1080p 60 | ~7 GB | Everything on a ship. A moving horizon, a tender, water, a running child. |
| **Standard** | 1080p 30 | ~4 GB | A still subject, or a device short of space |
| **Sharp** | 4K 60 | ~22 GB | A view you will print a frame from, or crop hard later |
| **Sharp and steady** | 4K 30 | ~12 GB | 4K on a device that cannot hold 4K 60, or to halve the size |

**Why 60 is the default here.** The horizon moves for 16 nights. A pan at 30 judders against a
moving sea, and almost every shot on this trip is a pan against a moving sea. Fast motion
smears at 30. The default should be right for the trip the app was built for, and the user who
wants the smaller file changes it once.

**What 60 costs.** Roughly 75% more storage than 30, and a little more battery. Section 14
carries the budget, and the storage line names video separately so the cost stays visible.

Rules:

- The setting is per device, not per account. Jill's phone and Kelby's phone hold different
  settings.
- The app records **HEVC** where the device supports it, and H.264 where it does not. HEVC
  roughly halves the size at the same quality. Every export and every share link renders
  H.264, because HEVC is not safe to assume on a family member's television.
- Raising the setting shows the new one-hour figure and the device's free space on the same
  screen. The user changes a storage decision, so the app shows the storage number.
- The trip cache budget in section 14 counts video separately, and the storage line names it.

**What every capture stamps, at capture and not later:** wall time, ship time, local port
time, coordinates and fix accuracy, the resolved place name, the ship's position and heading
at sea, the day record, the occasion in progress, the weather, and the device identifier for
the `DeviceClock` solve.

Rules:

- All three write to the user's **personal scope**. The screen says so on first use and then
  shows the scope chip only.
- No capture needs a network, a login refresh, or a sync.
- Video counts against the trip cache budget separately from photos, and the storage line in
  Settings names it, because one hour at the default setting is roughly 7 GB.
- **A video is screened by the same rules as a photo before it may be shared.** Section 10.2
  applies to both. The screen samples frames on the device and never uploads a frame.

**Acceptance check.** In airplane mode: record a 30-second voice note with the screen locked,
take one photo, and hold the shutter for a 20-second video. All three files exist on the
device, each carries a ship-time stamp and a device identifier, and all three appear in
Memories after a process restart. No network request is logged.

### 6.4 The skin control

The skin swatches sit at the top of Today, beside the day heading. Section 2.7 defines the
skins and the switching rules. Three of them earn their place on this screen:

- **Port** for a sunlit pier. The app proposes it when the light sensor says so.
- **Night ashore** for a dark pier. It preserves night vision and silences everything except
  the countdown and the capture buttons.
- **Programme** for everything else.

The control is on Today because that is the screen a user holds when the light changes.

---

## 7. Screens — Plan

### 7.1 Trip timeline

The vertical list of days, matching the brochure itinerary mockup.

A stack of photo cards, one per day. It is scrolled, not read.

```
   NEW YORK → BARCELONA          16 nights

 ┌───────────────────────────────────┐
 │ ███████ Manhattan skyline ███████ │
 │ 1 · Fri 26 Sep                    │
 │ NEW YORK                🇺🇸 embark │
 └───────────────────────────────────┘
 ┌───────────────────────────────────┐
 │ ~~~~~~~~ open ocean ~~~~~~~~~~~~~ │   sea days are a
 │ 2 · Sat 27 Sep         AT SEA     │   quieter, wider card
 └───────────────────────────────────┘
 ┌───────────────────────────────────┐
 │ ███████ Halifax harbour ████████  │
 │ 3 · Sun 28 Sep                    │
 │ HALIFAX                🇨🇦 8–5     │
 └───────────────────────────────────┘

        ─────  🇨🇦 CAD → 🇵🇹 EUR  ─────    a currency divider,
                                            drawn between days
```

- **A day is a picture with a date on it.** No columns, no grid, no repeated labels.
- A sea day gets a wider, calmer card and no call window. The rhythm of the stack shows the
  crossing without a word.
- A country change draws a **currency divider** between two cards. The user sees the change
  coming, and the cash planner is one tap from it.
- Booked, planned, and empty days differ by a single dot on the card, not by a status word.
- The wide layout puts the card stack in the list pane and the day in the detail pane.

### 7.2 Day detail

The day's occasions in time order, each with dress code, exposure, activity level, weather,
cost, and booking reference. This is the `Occasion` model made visible, and it is the screen
the packing recommender and the outfit engine both read from.

Each occasion row opens an occasion sheet with: kind, start, end, place, dress code, exposure,
activity level, cost, booking reference, cash required, and the assigned outfit.

### 7.3 Port plan

The port day answer screen. It opens with the effective time ashore in Display type:

```
   ███ port photograph, full bleed ███

        3h 10m ashore            ?

   ┌──────────┐ ┌──────────┐ ┌──────────┐
   │ ▣ photo  │ │ ▣ photo  │ │ ▣ photo  │
   │ Old town │ │ Sete Cid.│ │ Volcano  │
   │ 2h · €0  │ │ 4h · €45 │ │ 6h · €80 │
   │ ✓ fits   │ │ ✓ fits   │ │ ✕ too far│
   └──────────┘ └──────────┘ └──────────┘
        ⚓ ship    👤 local     👤 local
```

- **The time ashore is the answer** and it is the only large text on the screen. The `?` gives
  "Nine-hour call, less the tender and the walk back."
- Each candidate is a photograph with three facts: duration, cost, and whether it fits. The
  glyph under it is the independence class — ship excursion, independent operator, or
  self-guided — and its missed-ship risk opens from the card.
- A candidate that does not fit stays visible with a grey cross. Ruling something out is an
  answer too, and hiding it makes the user search for it.

Where the party's interests diverge, the screen renders a **split suggestion** band naming
who goes where.

### 7.4 Flight sandbox

A what-if list. Each option shows the price, the connection count, the arrival buffer against
all-aboard, and a missed-ship risk score with its reason line. The fly-in-early option always
renders beside the same-day option with its true cost stated as one hotel night against the
price of a missed cruise.

**Not backed by the server yet.** Section 12 marks it.

### 7.5 Group coordination

Cabins and who sleeps where, meeting points held offline, excursion votes, packing
assignments, and the live party view on a port day. The party view is the same component as
the leave-by group strip, expanded.

---

## 8. Screens — Prepare

### 8.1 The inbox

The task list from section 5.4, grouped by urgency and then by traveler. This is the screen
the bell opens and the screen a notification lands on.

Filters: all, mine, this trip, standing watches, confirmed.

**A standing document watch appears here with no trip in the system.** The inbox is not a
trip subsystem, and the screen must render correctly with zero trips.

### 8.2 Documents

One row per document per traveler: kind, number, expiry, and the watch state. A row opens the
document detail with the stored file, the expiry, the watch offsets, and the confirmation
history ("Checked 2026-09-02, expires 2031-04-11").

Documents live in a personal scope by default. The scope chip and the leading accent bar make
that visible on every row.

### 8.3 Entry requirements

One card per country on the itinerary, in itinerary order. Each card lists the requirements
for each traveler, with the source and the observation date, because these values are `Fact`
rows and not constants.

```
 ┌─────────────────────────────────┐
 │ ███ Ponta Delgada photo █████   │
 │                                 │
 │  🇵🇹 PORTUGAL          Schengen  │
 │                                 │
 │      (👤)      (👤)              │  a face per traveler
 │       ✓         ⚠               │  one glyph each
 │     Kelby      Jill             │
 │                                 │
 │   📷 biometrics on arrival   ?   │  one chip per note
 │   ⏳ ETIAS — check              ?  │
 └─────────────────────────────────┘
```

- **A traveler is a face with one glyph under it.** Green tick, amber warning, or grey
  not-checked. Four faces answer "are we all clear" in one look.
- Tapping a face opens that traveler's requirement list for the country.
- Each unusual condition is one chip of two or three words. The `?` on the chip gives the
  sentence and the source with its observation date, because these values are `Fact` rows and
  not constants.
- **Words visible at rest: about 10.**

### 8.4 Health and medication

- **Supply:** quantity for the trip length plus a delay margin, and the refill timing against
  departure.
- **Schedule:** the dosing plan drawn against the ship's clock changes, with a clear marker on
  each night the clock moves. An interval-critical drug shows a conflict flag, not a guess.
- **Safety:** refrigeration, sharps documents, disposal, and the carry-on rule as a checklist.
- **Emergency card:** one page per traveler, offline, opt-in to the trip scope.

Every schedule screen carries the fixed line: "Confirm any change with your prescriber."
Export produces a one-page plan to take to that appointment.

### 8.5 Packing

The recommender's output is a list with a reason on each line, split by bag, and it names
what to leave out.

The list is a grid of garment photographs, not a column of sentences.

```
   TAKE  24                     ▓▓▓▓▓▓▓░░ bag 78%

   ┌────┐ ┌────┐ ┌────┐ ┌────┐
   │ ▣  │ │ ▣  │ │ ▣  │ │ ▣  │      the user's own
   │photo│ │photo│ │photo│ │photo│      garment photos
   └────┘ └────┘ └────┘ └────┘
    ✓ 3    ✓ 5    ✓ 2    🔒          a wear count, or a lock

   LEAVE  6  ▸                        collapsed by default

   ⚠ 2 dress-up nights uncovered  ?   the one standing warning
      → one dark jacket
```

- **A garment is its photograph.** The name appears on the tile only if the photo is
  ambiguous, and never above three words.
- The small figure under each tile is how many occasions that item covers. It replaces the
  sentence "covers three dinners and the dress-up night", and the `?` still gives that
  sentence on tap.
- **"Leave" is collapsed to a count.** It matters, and it does not need to be open.
- The bag fill is a bar. Weight and volume are the same bar, whichever binds first.
- **A gap keeps its words**, per §5.1. An unspoken gap is a gap the user will not fix.
- Controls: bag volume, weight limit, laundry on or off, and a lock on any item. Locking an
  item and regenerating is the primary interaction, done by long-press on the tile.
- **Words visible at rest: about 14.**

**On Windows this screen is the builder.** The phone shows and checks off the result.

### 8.6 Wardrobe and outfits

- **Item library:** a photo grid with category, attributes, and state. Windows imports a
  folder; the phone photographs one garment at a time.
- **Outfit per occasion:** the day's occasions down the left, the assigned outfit on the
  right, each with its reason line. The user locks a piece and regenerates around it. A
  rejection asks for a reason, and the reason adjusts that traveler's weights.
- **Try-on:** a queued job, not a live control. The screen shows the queue state plainly:
  "Queued. Runs when dad2023 is awake." Results cache to the device before departure.
- **Quota engine:** a target distribution with a feasibility bar and the item that closes a
  shortfall.

### 8.7 The private module

It renders only in Scope B, and only on devices whose user belongs to Scope B. It is not
listed in Prepare for anyone else, and the module list itself is scoped.

Client rules, which restate `product-spec.md` §7.7:

- Jill reads the scale and the targets in full. She cannot edit them.
- Jill corrects a tag on her own item.
- The module plans. It shows no score, no deviation report, and no history.
- Its rows never appear in an album builder, an export, a share sheet, or a backup to another
  person's destination.
- A per-device switch disables the module locally, as every module has.

---

## 9. Screens — Money

### 9.1 Budget

Category plan against actual, with the onboard credit balance. The NCL specifics render as
break-even calculators: the drink package, Wi-Fi, and specialty dining. Each calculator opens
with its answer:

```
Drink package pays off at 6 drinks a day.
You averaged 4 on the Epic in 2025.
```

EU VAT on onboard purchases in EU waters appears as a line, because it applies on this
sailing.

### 9.2 Cash plan

One card per country, in itinerary order, from `product-spec.md` §6.3.

A card per country, swiped sideways. It is one number and four glyphs.

```
 ┌─────────────────────────────────┐
 │ ███ Azores coastline photo ███  │
 │                                 │
 │  🇵🇹  PORTUGAL              ?    │
 │                                 │
 │         €180                    │   the answer
 │      👤👤 · 2 days               │   who and how long
 │                                 │
 │   💶 small notes   🏦 order early│   four glyph chips
 │   💳 restaurants   🪙 round up   │
 │                                 │
 │   ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░░░           │   tap to open the split
 └─────────────────────────────────┘
```

- **One number, large.** Everything that was a labelled row is now a chip with a glyph and one
  or two words.
- The stacked bar is the breakdown. Tapping it expands the bar in place into its four parts —
  tour €90, taxis €35, tips €30, reserve €25 — as segments with figures, not as a list.
- The `?` gives the sentence: "Taxis and the tour take cash only."
- **The breakdown must stay reachable.** A number the user cannot check is a number they
  cannot correct. It is one tap away, not gone.
- After the port day the card flips to reconcile: what was actually spent, entered on a
  number pad, which improves the next estimate.
- **Words visible at rest: about 12.**

### 9.3 Expenses

A quick-entry sheet: amount, currency, payer, category, split rule, and day. The currency
defaults to the day's country. A photo of the receipt attaches in one tap.

Settle-up produces one line per person: who owes whom, and how much.

**A split or an amount never auto-resolves a conflict.** Section 5.3 applies here first.

---

## 10. Screens — Memories

### 10.1 Day review and purge

The end-of-day pass, over photos and video together. Near-duplicate clusters render as a
strip with the app's pick enlarged and the rest small. The user confirms the cut.

Video adds two candidate classes of its own: a long clip where nothing changes, and a clip
with unusable audio. Each renders with its first frame, its length, and its reason line.

Fixed rules on screen:

- The app proposes; it never deletes. The primary button reads "Move to trash".
- Trash keeps items for the retention period, and the screen states the date they leave.
- Protected items — a hero photo, an album photo, a photo linked to a wardrobe item — render
  with a lock and are not proposed.
- The result line is explicit: "Reviewed 480 photos, proposed 210, kept 270. 1.9 GB
  recovered."

### 10.2 The share flow — default deny

This is the highest-risk screen in the app. Its shape is fixed.

```
   Share to  The four of us

   ┌ 42 ready ┐  ┌ 7 held ┐            two tabs, counts only
   └──────────┘

   ┌────┬────┬────┬────┐
   │ ▣  │ ▣  │ ▣  │ ▣  │               the photos are the screen
   ├────┼────┼────┼────┤
   │ ▣  │ ▣  │ ▣  │ ▣  │
   └────┴────┴────┴────┘

           [ Approve 42 ]
```

The held tab shows why on the tile itself, in one word:

```
   ┌────┬────┬────┐
   │ ▣  │ ▣  │ ▣  │
   │📄doc│📱shot│🔒int│           one word per tile, not a sentence
   └────┴────┴────┘
```

- **Nothing is preselected for sharing that the screen has not shown the user.**
- A held-back tile carries one word and a glyph. The full sentence is on the `?`. The user may
  override it; the app does not warn a second time.
- The line "Nothing moves until you approve" appears **once, the first time** a user opens
  this screen, and never again. A promise repeated on every visit becomes furniture.
- Screening runs on the device. **No screening label ever syncs**, because the label is as
  sensitive as the photo.

#### How a video is screened

A photo is one image. A three-minute clip is about 5,400 of them, so the app must choose how
many frames to look at. Every frame costs battery and minutes. One frame misses a passport
that sits on the table for two seconds.

**Decision (Kelby, 2026-08-12): sample, do not stream.**

| Rule | Value |
|---|---|
| First and last frame | Always |
| Clip up to 60 s | One frame each second |
| Clip beyond 60 s | One frame every two seconds |
| Scene change | Always, in addition to the schedule |
| Verdict | **One flagged frame holds back the whole clip** |

- The reason line names the moment: "Held back: a document is visible at 0:12." Tapping it
  jumps the preview to that second, so the user checks the app's claim in one tap.
- The user may trim the clip and screen it again. A trim that removes the flagged second
  clears the hold.
- A 3-minute clip screens in a few seconds on the device, with the radio off.
- **A clip that has not finished screening cannot be shared.** The share control is disabled
  with the line "Still checking this clip." It is never enabled by a timeout.
- Approval is per item and per audience. The screen names the audience in its title.
- A shared item carries a revoke control that removes it from every album and link built from
  it.

**Acceptance check.** With the radio off, place a passport photo and a screenshot in the
promotion set. Both land in "Held back" with the correct reason, and no network request is
logged during screening.

### 10.3 Journal

The drafted entry, from the day's place, weather, plan, spend, route, and photos. The draft is
editable text, not a proposal to accept. The voice notes for that day play in place inside the
entry.

### 10.4 Albums

One album per audience. The build screen runs chapter by chapter: hero photo, journal text,
photos and video clips in time order, voice notes in place, and the map story front and back.

The curation step proposes a cut to a target length. The user accepts, adds, or removes.

**Decision (Kelby, 2026-08-12): the phone edits albums in full.** There is no
approve-only mode and no capability the desktop holds alone. Both platforms run the same
editor with the same actions:

| Action | Phone | Windows |
|---|---|---|
| Reorder a chapter or a photo | Long press, then drag | Drag, or `Alt+↑` / `Alt+↓` |
| Set the hero photo | Tap, then "Make hero" | Right click, then "Make hero" |
| Add or remove media | Tap to select, then act | Click and shift-click a range, then act |
| Edit the chapter text | Full editor | Full editor |
| Trim a video clip | Two handles on a filmstrip | Two handles, plus arrow-key nudge |
| Change the target length | Slider, then review the proposed cut | Same |

The difference is canvas, not capability. Windows shows more chapters at once and edits faster
with a mouse. **A user on a sea day with no laptop can still finish an album.** That is the
point: the album gets built while the trip is fresh.

Share output: web album, print book, video reel, and plain export. Each link carries an
expiry, a revoke control, and an optional passcode. A link exposes the album only.

#### The print book — the app makes the file, the user picks the printer

**Decision (Kelby, 2026-08-12): the app exports a print-ready PDF against a chosen vendor
profile. It does not lock the user to one printer.** A profile is data: page size, bleed,
safe margin, color profile, and spine rule. A new vendor is a new profile, not new code.

The app ships these profiles, and the export screen states what each one is good at:

| Vendor | Why choose it | Cost band | Takes a PDF? |
|---|---|---|---|
| **Blurb** | The photo-book standard. Good paper, layflat options, ships from both the US and the EU. Its PDF pipeline is documented and stable. | Middle | **Yes**, its main path |
| **Lulu** | The only one with a real ordering API, so the app could one day order the book itself. Plain but sound. | Low to middle | **Yes**, plus an API |
| **Printique** | Excellent color and true layflat pages. The right choice when the photographs carry the book. | High | Yes |
| **Artifact Uprising** | The most beautiful object of the set. Thick paper, restrained design. | Highest | Limited. Its own editor. |
| **Mixbook** | Easy, frequently discounted, decent quality. A good first book. | Low | Its own editor |
| **Shutterfly** | Cheapest of the set, constant sales, thinner paper. **Required by Kelby, 2026-08-12.** | Lowest | Its own editor |

**Recommendation:** default the profile to **Blurb, 10 × 8 inch landscape**. Landscape suits
a coastline and a harbour. Blurb takes the PDF the app already produces, so nothing is
retyped into a vendor's editor. Keep **Lulu** as the second profile, because its API is the
only route to "order the book" as a button inside the app.

#### Two kinds of vendor, and the app supports both

Blurb, Lulu, and Printique accept a finished file. Shutterfly, Mixbook, and Artifact Uprising
want the user in their own editor. **A vendor that takes no PDF is still a supported vendor.**
The export produces what that vendor's editor needs:

| Export kind | Vendor | What the app writes |
|---|---|---|
| **Print-ready** | Blurb, Lulu, Printique | One PDF: correct page size, bleed, safe margin, color profile, and spine |
| **Editor pack** | **Shutterfly**, Mixbook, Artifact Uprising | A folder of full-resolution images, numbered in book order, plus `layout.pdf` and `captions.txt` |

The editor pack exists so the vendor's editor becomes a layout tool, not a second curation
job. Its parts:

- Images named `001_hero.jpg`, `002.jpg`, and so on, in the order the album already holds.
  The user drags them in and the book is in the right order with no thinking.
- `layout.pdf` — one page per book page, showing where each numbered image sits and what text
  goes with it. The user follows it, page by page.
- `captions.txt` — the chapter text and every caption, ready to copy. Nobody retypes a
  journal entry into a web form.

**Shutterfly specifics.** It is the cheapest route and it runs frequent sales, which is a real
reason to choose it. Its paper is thinner than Blurb's, so the profile keeps the page count
lower and prefers full-bleed photographs over dense photo grids, which is where thin paper
shows through. The export screen states this trade in one line.

Rules:

- The export names the page count and the estimated price band before it renders.
- A photo below the profile's resolution floor renders a warning in place, before the order,
  not after the book arrives.
- **The private module and any held-back media cannot enter a print export or an editor
  pack**, by the same scoped query that guards the album builder. An editor pack is a folder
  on a disk, which makes this rule more important, not less.

### 10.5 Retrospective

Planned against actual spend, items packed and never worn, excursions with ratings, the cabin
verdict, cash spent per country against the plan, and notes to the next trip. Each line
carries a "use this next time" control that writes the lesson into the next trip's defaults.

---

## 11. Notifications

The delivery rule already shipped on the server: **notification text is always generic**.
Title and body are both "Something needs your attention".

The client obeys that and makes it work:

- Tapping a notification opens the inbox, not a deep link to a private row.
- The lock screen never carries a concern, a traveler name, or a document type.
- The **leave-by escalation is the one exception**, and it is a local notification the device
  raises from its own timer. It carries the time only: "Start back in 30 minutes." It never
  names a place or a person.
- Every notification is mirrored in the inbox. The user who dismisses a notification loses
  nothing.

---

## 12. Screen-to-collection map

| Screen | Collections | State |
|---|---|---|
| Today, occasions | `trips`, `days`, `occasions`, `activities` | **Live** (Brief 05) |
| Inbox, task card | `tasks`, `notice_log` | **Live** (Brief 02) |
| Documents | `documents` | **Live**, `watch_rule` field not built |
| Entry requirements | `tasks` with `source=entry`, entry pack | **Live** (Brief 03) |
| Cash plan | `cash_plans` | **Live** (Brief 04) |
| Expenses, settle-up | `expenses` | **Live** (Brief 04) |
| Scope chip, member list | `scopes`, membership, `visible_peers` | **Live** (Brief 01) |
| Notifications | `push_tokens`, `notice_log` | **Live**, tokens disabled |
| Packing, wardrobe, outfits | `items`, `outfits` | Brief 06, not built |
| Leave-by | `segments`, `places`, offline tiles, routing | Not built |
| Capture, journal, purge | `memories` (photo, **video**, audio), `device_clocks` | Not built |
| Albums and sharing | `albums` | Not built |
| Device registration, revoke | `devices` | **Live** (Brief 01), registration flow not built |
| Flight sandbox | — | Not built |
| Conflict sheet | `conflicts` | Not built |

**A screen with no server behind it does not ship a fake.** It ships as a disabled entry with
one line naming the brief that will fill it.

---

## 13. Client architecture

| Layer | Contents | Rule |
|---|---|---|
| View | QML, one file per screen, plus a component library | Qt types live here only |
| ViewModel | C++, no Qt UI types | Unit tested with no QML and no signal spies |
| Domain | C++ entities and engines | Pure. Same code on both platforms. |
| Store | SQLite, scoped tables | Local database is the source of truth |
| Sync | PocketBase client, offline queue, replay, conflict records | Background only. Never on the UI thread. |

Rules:

1. **The local database only ever holds the user's own scopes.** The client does not filter
   for privacy; the server does. The client mirrors what the server returned.
2. **No screen calls the network directly.** A screen reads the store.
3. Each engine — leave-by, cash, packing, quota, screening — is a pure function over inputs
   with a test suite covering the expected, edge, and error cases.
4. The QML component library is app-local. The shared UI kit stays out, per
   `product-spec.md` §16.3.

---

## 14. Non-functional targets

| Target | Value | How it is measured |
|---|---|---|
| Cold start to complete Today screen | ≤ 2.0 s, offline | Process start to first complete frame, logged |
| Screen change | ≤ 100 ms | Frame timestamps |
| Leave-by tick accuracy | ± 1 s against ship time | Compared to a simulated clock |
| Battery, port day | ≤ 12% for eight hours with the countdown running | Measured on a real port day |
| Trip cache size | ≤ 2 GB for a 17-day trip before media | Store size on the device |
| Media budget warning | The app warns at 80% of free device storage | Storage line in Settings, split by photo, video, and audio |
| Video capture | 1080p 60 default, 3-minute clip cap, audio kept, user may change both | Recorded file inspected in the gate |
| Video screening | A 3-minute clip screens in ≤ 10 s on the device, radio off | Timed in the gate against a fixture clip |
| Works with the radio off | Every screen except sync state | Verified in airplane mode |
| Text scale | Renders at 200% with no clipped content | Screenshot check per screen |
| Contrast | 4.5:1 for all text | Token check in the build |
| Words on screen | ≤ 40 app words visible at rest, per screen | Gate parses the QML string set and the capture |
| Image coverage | Every content card carries a photo or a drawn plate | Gate counts cards against images |
| Why coverage | Every recommendation has a `?` with a reason | Gate fails on a recommendation with an empty reason |
| Touch targets | ≥ 48 dp | Layout check in the build |

Kelby's verification standard applies: each item above is a check the build gate runs and
reports, not a claim a person makes by looking.

---

## 15. Client build order

Each row becomes an app brief. The order follows `product-spec.md` §17.3 and the 26 September
departure.

| Brief | Contents | Why here |
|---|---|---|
| **A01** | Frame, navigation, design system, **skin engine and all five skins**, scope chip, **device registration**, store, sync, offline strip, Windows installer | Everything else sits inside it. A skin retrofitted later means repainting every screen. |
| **A02** | Inbox, task card, documents, entry requirements | Hard dates. The passport check cannot wait. |
| **A03** | Plan timeline, day detail, occasion sheet | The other screens read from it |
| **A04** | Cash plan and expenses | Four currencies; banks order cash rather than stock it |
| **A05** | Capture: voice, photo, **and video**, with device-clock records | Must be aboard. The clock advance happens once. |
| **A06** | Leave-by, offline maps and routing | Ten ports of live testing |
| **A07** | Packing and outfits | Two climates in one suitcase |
| **A08** | Offline pre-download and the dock check | Test before the connectivity disappears |
| **A09+** | Memories, albums, share flow, retrospective, flight sandbox, private module | After the sailing |

**A05 outranks A06 and A07 despite being less finished as a product.** Raw captured data with
correct timestamps is recoverable later. Data never captured is gone.

---

## 16. Client decisions — settled 2026-08-12

Kelby settled these. Reopen one only with a new argument.

| Decision | Answer | Where it lives |
|---|---|---|
| Platform | Android and Windows, one Qt/QML codebase | §0.1, §3 |
| Sign-in | **No password. Device registration only.** | §3.5 |
| Join code | QR code first; six words from the EFF short list as the read-aloud fallback. 15 minutes, one use. Grants a device, never a scope. | §3.5 |
| Windows distribution | **An unsigned installer**, per user, no administrator right. The download page teaches the SmartScreen panel. | §3.5 |
| Trip switcher | **A trip list, but only when two or more trips exist** | §4.2 |
| Serif | **Keep the serif.** Source Serif 4 recommended; EB Garamond is the brochure-faithful alternative | §2.3 |
| Skins | Five: Programme, Port, Deck, Night ashore, Plain | §2.7 |
| Skin switching | **Propose from light, time, and place** (aboard against ashore). One automatic switch only, on the leave-by screen in sun. | §2.7 |
| Leave-by on Windows | Read-only party view. No desktop alert. | §3.3 |
| Scope accent colors | **App-assigned legible defaults. The owner may change or reset.** | §4.3 |
| Album edit | **Full editor on the phone and on Windows.** Canvas differs; capability does not. | §10.4 |
| Capture | **Voice, photo, and video, all in the app.** | §6.3 |
| Look and density | **No screen may read like a document or a spreadsheet.** Pictures, numerals, bars, and glyphs carry the information. 40 app words per screen, enforced by the gate. | §2.8, §2.9 |
| The why | **Never standing on the screen.** One tap on a `?`, or on the row, or a hover on Windows. Three safety exceptions only. | §5.1 |
| Video quality | **1080p 60 default.** The user drops to 30 or raises to 4K. HEVC where supported; H.264 for every export. | §6.3 |
| Video screening | Sample frames: every second up to 60 s, every two seconds beyond, plus first, last, and each scene change. One flagged frame holds the clip. | §10.2 |
| Print book | Per-vendor profiles. Blurb 10 × 8 landscape is the default; Lulu second for its ordering API. **Shutterfly is required** and ships as an editor pack. | §10.4 |

## 17. Still open

1. **A code-signing certificate, later.** Not for this release. Buy one when a person outside
   the party installs the app. Azure Trusted Signing is the cheap route.
2. **Whether the app orders the print book itself.** Lulu has an API. That turns "export a
   PDF" into "order the book", and it adds a payment path the app does not otherwise need.
3. **Transcript engine on device.** Voice capture ships in A05 and keeps the audio. Which
   on-device model produces the transcript, and on which platform, is unsettled.
4. **Offline map and routing source.** Self-hosted tiles and a routing engine are the plan in
   `product-spec.md` §14.4. A06 needs the tile pack size per port before it can budget the
   pre-download.

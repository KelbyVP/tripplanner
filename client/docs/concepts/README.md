# Today screen — visual concepts

These are visual studies, not app code. Concept E shipped as
`D:\projects\tripplanner\client\qml\screens\TodayScreen.qml`.
The five standalone QML Windows were removed so they do not rot next to
the product tree.

PNGs in this folder are the captures from those studies.

All five studies used the same five entries for Day 6 in Positano, and
presented them as one calendar, not five peer cards. "Back aboard 3:40 PM"
is the only entry with a consequence, so each concept lifts that one line
by colour, weight, and a rule or a surface, while it stays in the same
list as the other four.

## Contrast

Every text/background pair below is a measured WCAG 2.1 ratio, not an
estimate. The floor is **4.5:1**, or **3:1** for text at 24px and above
in bold. No pair in any concept is under the floor. Colours used only as
shapes (Concept D's orange sun) never carry text.

---

## A — Timeline spine  (on-brief)

A single vertical rail runs the whole day. Times sit right-aligned in a
left gutter, the rail carries a coloured node per entry, and the titles
hang to the right of it. The photograph gets 272 px and no banner chrome
sits on top of it. The critical entry keeps its node on the same rail;
only its content block becomes a blush surface with a coral edge bar, so
it lifts without leaving the calendar.

| token | hex | use |
|---|---|---|
| cream | `#FFF8F0` | page ground |
| white | `#FFFFFF` | — |
| ink | `#1B3A4B` | entry titles |
| muted | `#55656F` | subtitles, section labels |
| teal | `#0D7377` | times, nodes, active nav |
| blush | `#FDE8E6` | critical surface |
| coral | `#B23A2B` | critical text and edge bar |
| gold | `#E9C46A` | excursion node |
| hairline | `#E3D9CD` | the rail, nav rule |

| pair | ratio |
|---|---|
| ink on cream | 11.37:1 |
| muted on cream | 5.73:1 |
| teal on cream | 5.34:1 |
| coral on cream | 5.64:1 |
| coral on blush | 5.06:1 |
| ink on blush | 10.19:1 |
| white on the hero scrim (≥0.62 alpha over `#1A3A4A`) | >7:1 |

---

## B — Brochure sheet  (on-brief)

A 360 px photograph, then the whole day printed on one white sheet that
lifts 34 px over the photo. No cards and no tiles: hairline rules
separate the entries the way a printed programme does. Times set in a
fixed left column. The critical entry becomes a full-bleed blush band
across the sheet with a coral bar at the edge — the loudest line of the
same table. Source Serif sets the place name and the entry titles; Inter
sets everything else.

| token | hex | use |
|---|---|---|
| cream | `#FFF8F0` | page ground |
| white | `#FFFFFF` | the sheet |
| ink | `#1B3A4B` | entry titles |
| muted | `#55656F` | subtitles |
| teal | `#0D7377` | times |
| blush | `#FDE8E6` | critical band |
| coral | `#B23A2B` | critical text and bar |
| gold | `#E9C46A` | masthead rule |
| hairline | `#E8E1D8` | entry rules |

| pair | ratio |
|---|---|
| ink on white | 11.98:1 |
| muted on white | 6.04:1 |
| teal on white | 5.62:1 |
| coral on blush | 5.06:1 |
| ink on blush | 10.19:1 |

---

## C — Shore clock  (on-brief)

The day has a deadline, so the deadline gets a header. A deep-teal panel
carries the port, the shore-time bar, the minutes left, and a gold
"ALL ABOARD 3:40 PM" pill. The photograph shows through that panel at
55% under a horizontal teal wash, so the screen keeps its warmth without
a large hero. Below it the whole day prints as one compact agenda sheet
with a "NOW" line drawn inside the sheet. Past entries darken instead of
fading — an opacity fade would have dropped them under the floor.

| token | hex | use |
|---|---|---|
| cream | `#FFF8F0` | page ground |
| white | `#FFFFFF` | agenda sheet |
| ink | `#1B3A4B` | greeting, entry titles |
| past ink | `#54636C` | titles of entries already gone |
| muted | `#55656F` | subtitles |
| teal | `#0D7377` | upcoming times, nodes |
| deep teal | `#264653` | shore-clock panel |
| pale teal | `#A8DADC` | secondary text on the panel |
| gold | `#E9C46A` | eyebrow, progress fill, aboard pill |
| blush | `#FDE8E6` | critical row |
| coral | `#B23A2B` | critical text, NOW marker |

| pair | ratio |
|---|---|
| white on deep teal | 10.08:1 |
| gold on deep teal | 6.03:1 |
| pale teal on deep teal | 6.59:1 |
| deep teal on the gold pill | 7.61:1 |
| ink on white | 11.98:1 |
| past ink on white | 6.22:1 |
| muted on white | 6.04:1 |
| teal on white | 5.62:1 |
| coral on blush | 5.06:1 |

---

## D — Liner poster  (WILDCARD, off Jill's language)

Mid-century travel poster. Flat geometric art replaces the photograph: a
marine sky, an orange sun with gold rings, gulls, stacked sea bands, and
a three-funnel liner drawn on a `Canvas`. The type sits on a flat marine
plinth, never on the sea. Below it the day is set as a ship's printed
daily programme — one ruled table with a heavy rule top and bottom.
"Back aboard" is the reversed line of that table: oxblood fill, cream
type, pale-gold eyebrow.

| token | hex | use |
|---|---|---|
| marine | `#0E2E45` | poster sky, plinth, nav |
| cream | `#F6ECD9` | paper, reversed type |
| gold | `#F2B441` | eyebrow on marine, active nav |
| pale gold | `#F7D08A` | eyebrow on oxblood |
| oxblood | `#8C2F1D` | the reversed line, hull stripe, funnels |
| sea | `#1B6E6A` | upper sea band |
| sea deep | `#12505A` | lower sea band |
| brown | `#5C4A2E` | subtitles on paper |
| sun | `#E2571F` | **shape only — never carries text** |

| pair | ratio |
|---|---|
| marine on cream | 11.98:1 |
| cream on marine | 11.98:1 |
| gold on marine | 7.61:1 |
| brown on cream | 7.24:1 |
| cream on oxblood | 7.06:1 |
| pale gold on oxblood | 5.65:1 |

`#F2B441` on oxblood measures 4.48:1, so the eyebrow on the reversed
line uses `#F7D08A` instead. `#E2571F` measures 3.19:1 on cream, so it
stays a shape.

---

## E — Travel journal  (WILDCARD, off Jill's language)

Kraft paper with a grain wash, a photograph taped down at two corners, a
rubber passport stamp, and the day written out as one page of a diary: a
red margin rule, times in the margin, ruled lines under every entry,
notes in serif italic. "Back aboard" is the line the traveller ringed in
red pen — a double red rule and a 7% red wash, still line four of the
same page. Only the tape and the stamp are tilted. Every piece of text
sits square, so the fun costs no legibility.

| token | hex | use |
|---|---|---|
| kraft | `#E8DCC6` | page ground |
| card | `#F2E9D6` | diary sheet |
| frame white | `#FBF7EC` | photo frame |
| ink | `#2B2A26` | entry titles |
| muted | `#5A5347` | notes, caption |
| red | `#A3301E` | stamp, margin rule, critical entry |
| navy | `#1F3A5F` | times, journal head, inactive nav |
| rule | `#D6C8AC` | ruled lines |
| tape | `#C9B98E` | tape at the corners |

| pair | ratio |
|---|---|
| ink on card | 11.90:1 |
| ink on kraft | 10.59:1 |
| navy on kraft | 8.47:1 |
| muted on card | 6.30:1 |
| red on card | 5.80:1 |
| red on kraft | 5.16:1 |

---

## Notes on the mechanics

- **No tofu.** Nothing depends on a glyph the bundled fonts lack. The
  nav icons are drawn from `Rectangle` and `Column` primitives. Concept
  D draws its liner and gulls on a `Canvas`. The only non-ASCII
  characters used are `·` (U+00B7), `—` (U+2014), `–` (U+2013) and `★`
  (U+2605), all of which Source Serif 4 and Inter carry.
- **Rounded corners need a mask.** `clip: true` on a `Rectangle` clips
  to the bounding box, not the radius. Concept C masks its photo panel
  with `MultiEffect` + `maskSource`; a plain `clip` left square corners
  on the artwork.
- **No `MultiEffect` shadows.** A `MultiEffect` whose `source` is a live
  scene item takes the item over and the original stops drawing where
  you expect. Concept B gets its lift from a short gradient drawn under
  the sheet edge instead.
- **Do not fade text with `opacity`.** A blend against the ground
  changes the effective ratio. Concept C states a second explicit colour
  (`#54636C`) for entries already gone.

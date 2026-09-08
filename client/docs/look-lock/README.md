# Brief 06 Jill look-lock

**Purpose:** Kelby visual review — Qt client matched to Jill mockups (`docs/jill-review/mockups/screens.html`).
**Data:** design fixture - not sync (`client/fixtures/escape_day6.json` — the day on `liveDate`).
**Chrome:** phone-width centered column, bottom tabs (Today / Ports / Pack / Memories). Not the brochure left rail.

## Live captures

| Screen | File |
|---|---|
| Today | [jill-today-live.png](jill-today-live.png) |
| Leave-by | [jill-leaveby-live.png](jill-leaveby-live.png) |

## Today plates

`today-programme.png`, `today-port.png`, `today-deck.png`, `today-night.png`,
`today-chartroom.png` - five skins, re-captured 2026-09-06.

The set they replaced was written on 2026-08-12, before this script existed. It did not
show the Programme skin and it did not show this screen: `today-programme.png` was
titled `Brief 06 look lock (Plain)` and held an 1116x759 desktop layout with a left
sidebar. Nine briefs had rebuilt the screen underneath it. Nothing caught that, because
`today` was not a page the script could take and nothing looked for a plate whose page
the script could not take. Both halves are closed now: `today` is in the page table, and
`everyPlateOnDiskNamesAPageTheScriptCanTake` fails on a plate for any page that is not.

Today's skin sample is `(186, 886)`, not the `(64, 878)` the tab pages use: that pixel is
inside the Today nav icon, and on this page the Today icon is the **selected** one, drawn
in `penRed`. The sample moves to the middle bar of the Ports glyph, which is navy on
every page where Ports is not selected.

## Leave-by plates

`leaveby-programme.png`, `leaveby-port.png`, `leaveby-deck.png`, `leaveby-night.png`,
`leaveby-chartroom.png` — one per skin, in `SkinCatalogue::ids()` order.
`jill-leaveby-live.png` and `live-now.png` are the Programme capture.

## Ports, Pack, Memories and Screening plates

`ports-*.png`, `pack-*.png`, `memories-*.png`, `screening-*.png` — five skins each,
re-captured 2026-09-05, same `SkinCatalogue::ids()` order. Each shows its screen's honest
empty plate: `No ports yet`, `No plan on the server.`, `Nothing captured.`, and for the
Brief 19 proposed-share gallery `No screening model yet, so nothing is proposed.` beside two
empty groups. Look-lock has no live repository, so these screens paint empty by design
(Brief 16 K8), and that empty state is what the plates lock.

The 2026-08-31 set of the first three was captured from the stale `client\_workuild`
binary. Its skin-assertion pixel, `(450,750)`, was navy on that build and is kraft on this
tree, so the assertion those plates passed was not run against the app that ships. The page
table samples the bottom nav's inactive Today icon now — a nav coordinate, not a page one,
so it does not move when a page's layout does.

These pages write **no** fixture record. They paint no fixture day, so a record taken from
them would pin data their plates never showed. Today and leave-by write one each —
`today-fixture.json` and `leaveby-fixture.json` — because those two paint the fixture's
live day.

## How to re-capture

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\capture-look-lock.ps1 -Page leaveby
```

`-Page` takes `leaveby` (the default), `today`, `ports`, `pack`, `memories` or
`screening`. One script, one page table — a second copy per page is the exact shape
this script exists to prevent. Which pixel names the skin, and whether the page writes a
fixture record, are columns in that table rather than branches in the body.

Build the client first. The script opens a real window, drives Ctrl+T to walk the skins,
and captures each with `PrintWindow`. It does not trust the keystroke: it reads one pixel
back and retries until the skin it asked for is the skin on screen. That pixel is always a
`Skin.navy` one, because navy is the only colour that names a skin uniquely — on leave-by
it is the page ground itself (`LeaveByScreen.qml:13`), and on the three tab pages it is the
navy chrome beside the kraft card. **Kraft cannot do this job**: Port and Plain are both
`#ffffff`, so a kraft sample would confuse those two skins and mislabel a plate, which is
the original defect this script was written to end. Do not type into another window while
it runs.

On a page that paints the fixture's live day, the same run writes `<page>-fixture.json`
— the day row of `client/fixtures/escape_day6.json` as it stood when the PNGs were
taken, holding the keys that page paints. It is read out of the fixture FILE, not off the
window, so what it pins is the data version the plates were captured beside. Do not
hand-edit those files; re-run the capture.

## Why the plates are gated

Nothing in the build produces a PNG, so before `leaveby-fixture.json` existed nothing knew
when a plate stopped telling the truth. The walk pipeline moved the Halifax fixture from 18
to 17 minutes and all six plates went on painting `18 min walk + buffer`, silently. The five
skin plates were also each shifted one skin — `leaveby-programme.png` held Plain,
`leaveby-port.png` was a byte-for-byte copy of it — because a `Ctrl+T` was dropped during a
hand capture and nothing checked.

`features/leave-by/tests/tst_look_lock_plates.cpp` reads both records back and compares
every recorded string to the live fixture. Edit `travelMeta` and the client gate fails, naming the
key, the captured value and the live one. It does not compare pixels — a pixel gate fails on
a font hint or a driver update and teaches everyone to ignore it. What a plate owes the tree
is the data version it was captured from.

That comparison holds the fixture side. The other half — that each recorded key still
reaches the page — is its own case in the same file: it drives `LeaveByViewModel` under
look-lock and asserts every recorded value comes out of the painted properties. Without
it, a key that quietly stopped being fixture-bound would paint the engine's answer while
the record went on agreeing with the fixture, which is the same silent divergence the
plates already suffered once. Today needs no such case: `LeaveByViewModel::applyLookLock`
is the only look-lock substitution in the tree, so Today's strings come off the day row by
construction.

Because the record is only ever written beside a fresh set of PNGs, the gate cannot be
greened without actually re-capturing.

# Brief 06 Jill look-lock

**Purpose:** Kelby visual review — Qt client matched to Jill mockups (`docs/jill-review/mockups/screens.html`).
**Data:** design fixture - not sync (`client/fixtures/escape_day6.json` — the day on `liveDate`).
**Chrome:** phone-width centered column, bottom tabs (Today / Ports / Pack / Memories). Not the brochure left rail.

## Live captures

| Screen | File |
|---|---|
| Today | [jill-today-live.png](jill-today-live.png) |
| Leave-by | [jill-leaveby-live.png](jill-leaveby-live.png) |

## Leave-by plates

`leaveby-programme.png`, `leaveby-port.png`, `leaveby-deck.png`, `leaveby-night.png`,
`leaveby-plain.png` — one per skin, in `SkinCatalogue::ids()` order.
`jill-leaveby-live.png` and `live-now.png` are the Programme capture.

## How to re-capture

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\capture-look-lock.ps1
```

Build the client first. The script opens a real window, drives Ctrl+T to walk the skins,
and captures each with `PrintWindow`. It does not trust the keystroke: the leave-by page
ground is `Skin.navy` (`LeaveByScreen.qml:13`), so it reads one pixel back and retries
until the skin it asked for is the skin on screen. Do not type into another window while
it runs.

The same run writes `leaveby-fixture.json` — the leave-by day row of
`client/fixtures/escape_day6.json` as it stood when the PNGs were taken. It is read out of
the fixture FILE, not off the window, so what it pins is the data version the plates were
captured beside. Do not hand-edit that file; re-run the capture.

## Why the plates are gated

Nothing in the build produces a PNG, so before `leaveby-fixture.json` existed nothing knew
when a plate stopped telling the truth. The walk pipeline moved the Halifax fixture from 18
to 17 minutes and all six plates went on painting `18 min walk + buffer`, silently. The five
skin plates were also each shifted one skin — `leaveby-programme.png` held Plain,
`leaveby-port.png` was a byte-for-byte copy of it — because a `Ctrl+T` was dropped during a
hand capture and nothing checked.

`client/tests/tst_look_lock_plates.cpp` reads `leaveby-fixture.json` back and compares every
recorded string to the live fixture. Edit `travelMeta` and the client gate fails, naming the
key, the captured value and the live one. It does not compare pixels — a pixel gate fails on
a font hint or a driver update and teaches everyone to ignore it. What a plate owes the tree
is the data version it was captured from.

That comparison holds the fixture side. The other half — that each recorded key still
reaches the page — is its own case in the same file: it drives `LeaveByViewModel` under
look-lock and asserts every recorded value comes out of the painted properties. Without
it, a key that quietly stopped being fixture-bound would paint the engine's answer while
the record went on agreeing with the fixture, which is the same silent divergence the
plates already suffered once.

Because the record is only ever written beside a fresh set of PNGs, the gate cannot be
greened without actually re-capturing.

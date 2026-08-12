# Brief 06 Jill look-lock

**Purpose:** Kelby visual review — Qt client matched to Jill mockups (`docs/jill-review/mockups/screens.html`).
**Data:** design fixture - not sync (`client/fixtures/escape_day6.json` — Halifax Day 4).
**Chrome:** phone-width centered column, bottom tabs (Today / Ports / Pack / Memories). Not the brochure left rail.

## Live captures

| Screen | File |
|---|---|
| Today | [jill-today-live.png](jill-today-live.png) |
| Leave-by | [jill-leaveby-live.png](jill-leaveby-live.png) |

## How to re-capture

```powershell
$exe = "D:\Projects\TripPlanner\client\build\TripPlannerApp.exe"
# Today default; Leave-by: --page leaveby  OR tap teal Today card / Ports tab
& $exe
& $exe --page leaveby
```

Automation: `PrintWindow` into `client/docs/look-lock/jill-*-live.png`.

# Brief 06 look-lock matrix

**Purpose:** Kelby visual review of A01 visual core (Today + Leave-by × five skins).  
**Data:** design fixture - not sync (`client/fixtures/escape_day6.json`).  
**Captured:** 2026-08-12 on dad2023 Windows, Qt `C:\Qt\6.8.3\msvc2022_64`, default window ~1100×720.

## Matrix

| Skin | Today | Leave-by |
|---|---|---|
| Programme (default) | [today-programme.png](today-programme.png) | [leaveby-programme.png](leaveby-programme.png) |
| Port | [today-port.png](today-port.png) | [leaveby-port.png](leaveby-port.png) |
| Deck | [today-deck.png](today-deck.png) | [leaveby-deck.png](leaveby-deck.png) |
| Night ashore | [today-night.png](today-night.png) | [leaveby-night.png](leaveby-night.png) |
| Plain | [today-plain.png](today-plain.png) | [leaveby-plain.png](leaveby-plain.png) |

## How to re-capture

```powershell
# Build Release, then:
$exe = "D:\Projects\TripPlanner\client\build\TripPlannerApp.exe"
# Today: launch, Ctrl+T to cycle skins, PrintWindow / Snipping Tool each skin
# Leave-by: launch with --page leaveby, then Ctrl+T per skin
& $exe --page leaveby
```

Automation used for this set: `PrintWindow` + `Ctrl+T` SendKeys (see agent session).  
**Still for Kelby:** 200% text-scale pass if desired; warn/alert Leave-by border states (ComboBox on Leave-by); phone-width crop optional.

## Review checklist

- [ ] Programme Today hero + Bridge panel + occasion rail
- [ ] Port glare readability (larger body / 56dp)
- [ ] Deck / Night ashore dark surfaces
- [ ] Plain single-weight legibility
- [ ] Leave-by large 14:35 fixed; gray-grid map; `?` subtraction
- [ ] Disabled nav pointers only (no fake lists)
- [ ] Fixture never reads as live sync

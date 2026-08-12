# TripPlanner client (Brief 06 — A01 visual core)

Qt/QML shell for look-lock: persistent frame, Programme theme (PR1), design-fixture Today.

## Hard rule

**design fixture - not sync.** No PocketBase, no HTTP to `:8091`, no half-sync.
See `fixtures/escape_day6.json`.

## Qt kit (dad2023)

- **Primary:** `C:\Qt\6.8.3\msvc2022_64` (documented default)
- Also installed: 6.10.3, 6.11.1 — do not switch without noting it here.

## Build (VS 2022+/MSVC + Ninja)

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S client -B client/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build client/build --config Release
client\build\TripPlannerApp.exe
```

## Verify

```powershell
client\tools\verify-ui.ps1
```

Server gate stays separate: `tools\verify.ps1` (do not fold UI checks into it).

## Next slices (not this tree yet)

- **Brief 06b** — registration, store, sync, Windows installer
- **Brief 07** — packing recommender

# TripPlanner client (Brief 06 — A01 visual core)

Qt/QML shell retargeted to **Jill mockups** (`docs/jill-review`): phone-width cream Today + dark Leave-by, bottom tabs Today/Ports/Pack/Memories. Skins still cycle via Ctrl+T; Programme default is Jill cream.

## Hard rule

**design fixture - not sync.** No PocketBase, no HTTP to `:8091`, no half-sync.
See `fixtures/escape_day6.json`. Calling the network is a Brief 06 defect.

## Qt kit (dad2023)

- **Primary:** `C:\Qt\6.8.3\msvc2022_64` (documented default for this slice)
- Also installed: 6.10.3, 6.11.1 — do not switch without noting it here.
- Toolchain: Visual Studio 2026 (MSVC 14.51) + Ninja from `C:\Qt\Tools\Ninja`.

## Build

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S client -B client/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build client/build --config Release
client\build\TripPlannerApp.exe
```

Optional look-lock page: `TripPlannerApp.exe --page leaveby`

## Skins

Jill/Programme (default cream), Port, Deck, Night ashore, Plain — **Ctrl+T** cycles. Look-lock launch forces Jill/Programme.

## Verify

```powershell
client\tools\verify-ui.ps1
```

Server gate stays separate: `tools\verify.ps1` (do not fold UI checks into it).

## Look lock

Screenshot matrix: [`docs/look-lock/`](docs/look-lock/README.md).

## Next slices (not this tree yet)

- **Brief 06b** — device registration, SQLite store, PocketBase sync, Windows installer
- **Brief 07** — packing recommender (after look lock)

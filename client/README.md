# TripPlanner client (Brief 06 fixture journal + Brief 06b channel)

Qt/QML shell for **Windows and Android**: phone-width Today + Leave-by, four tab stubs
(Today / Ports / Pack / Memories). Colour from the `Skin` singleton. `Theme.qml` holds
geometry, motion, and derived alphas only. **Ctrl+T** cycles skins. Programme (Journal)
is the look-lock default.

## Hard rule

**design fixture — not sync.** No PocketBase, no HTTP to `:8091`, no half-sync.
Trip data is `fixtures/escape_day6.json`. Layering: `ITripRepository`
(`FixtureRepository` implements it; `FixtureTrip` is the JSON loader, not a QML type)
→ ViewModels (`TodayViewModel`, `LeaveByViewModel`) → the QML singletons `Today`,
`LeaveBy`, and `Skin`. QML reads properties; it does not compute.

**Exception (Brief 06b, shipped):** `host/` may use `QNetwork` for artwork and
captions. Everywhere else, network is a defect. The channel still must not hardcode
`:8091`, `100.102.12.105`, or `PocketBase`.

## Qt kit (dad2023)

- **Primary:** `C:\Qt\6.11.1\msvc2022_64`
- Also installed: 6.8.3, 6.10.3 — do not switch without noting it here.
- Language standard: **C++20**. `CMakeLists.txt` sets it and requires it.
- Sibling app `D:\Projects\Diet` uses the same kit and standard so the two apps can
  share static C++ libraries.
- Toolchain: Visual Studio 2026 (MSVC 14.51) + Ninja from `C:\Qt\Tools\Ninja`.
- ONNX Runtime pin `1.21.0` in `CMakeLists.txt`. The Windows zip does not enter the tree.

## Build (Windows)

Configure from the **repo root** (`cmake -S .`), not `-S client`.

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S . -B _work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build _work/build --config Release
app\tools\launch.ps1
```

Look-lock: `app\tools\launch.ps1 --page leaveby`. Add `--look-lock` to start on
Programme and ignore the saved skin.

`--page` takes a tab (`today`, `ports`, `pack`, `memories`) or an overlay
(`leaveby`, `capture`, `screening`), and those are the rows of
`kit/DestinationCatalogue`. Anything else exits 2, naming the id and the pages
there are; a mistyped page used to open Today and look like a working build.

## Launch

The build deploys the compile-kit Qt runtime beside `TripPlannerApp.exe` (`qt.conf` +
local DLLs). `verify-ui.ps1` proves a hostile PATH still loads the right kit
(`check-qt-runtime.ps1`).

**Start Menu / taskbar:** must target the **exe**, not `launch.cmd`. Windows will not
pin a batch shortcut. After a build, refresh the entry:

```powershell
client\tools\repair-start-menu-shortcut.ps1
```

That writes `%APPDATA%\Microsoft\Windows\Start Menu\Programs\TripPlanner.lnk` the same
way KVP Health Tracker points at `KVPHealthTracker.exe` in Programs.

**Terminal dev** (extra args, look-lock flags): `app\tools\launch.ps1`.

## Android (Phase P, done)

`app\tools\build-android.ps1` — stage 1 (no device) is the wave-1 exit.
Models: `app/assets/models/` (`yunet.onnx`, `sface.onnx`, `ocec.onnx`, `probe_face.jpg`).
`FaceProbe.cpp` is Android-only.

## Skins

Programme (Journal), Port, Deck, Night ashore, Chartroom — **Ctrl+T** cycles. The choice
persists. `--look-lock` ignores it and starts on Programme.

## Verify

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Needs `C:\Program Files\CMake\bin\ctest.exe` (`-CTestExe`) and OpenCppCoverage
(`C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe` or
`C:\Users\kelby\Tools\OpenCppCoverage\OpenCppCoverage.exe`; `-CoverageExe`).
Floor: 99% lines. No branch number. Server gate stays `tools\verify.ps1`.

## Look lock

Screenshot matrix: [`docs/look-lock/`](docs/look-lock/README.md).

## Next

Project state — what has shipped and what comes next — lives in
[`docs/HANDOFF.md`](../docs/HANDOFF.md). Read it there, not here; this file does not
restate the wave plan. Design briefs 10–18 own the remaining screens.

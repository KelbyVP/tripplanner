# TripPlanner client (Brief 06 — fixture-only journal)

Qt/QML shell: phone-width Today + dark Leave-by, and four tab stubs (Today / Ports / Pack / Memories). Every screen reads colour from the `Skin` singleton. `Theme.qml` holds geometry, motion, and derived alphas only. **Ctrl+T** cycles skins. Programme (Journal) is the look-lock default.

## Hard rule

**design fixture - not sync.** No PocketBase, no HTTP to `:8091`, no half-sync.
See `fixtures/escape_day6.json`. Calling the network is a Brief 06 defect.

## Qt kit (dad2023)

- **Primary:** `C:\Qt\6.11.1\msvc2022_64` (documented default for this slice)
- Also installed: 6.8.3, 6.10.3 — do not switch without noting it here.
- Language standard: **C++20**. `CMakeLists.txt` sets it and requires it.
- The sibling app in `D:\Projects\Diet` uses the same kit and the same standard.
  The two apps must share static C++ libraries, so both toolchains must match.
- Toolchain: Visual Studio 2026 (MSVC 14.51) + Ninja from `C:\Qt\Tools\Ninja`.

## Build

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S client -B client/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build client/build --config Release
client\tools\launch.ps1
```

Optional look-lock page: `client\tools\launch.ps1 --page leaveby`. Add `--look-lock` to start on
Programme and ignore the skin saved on the device.

## Launch

Do not double-click `D:\projects\tripplanner\client\build\TripPlannerApp.exe`.
Windows can load Qt from another folder on PATH. `C:\Program Files\Perforce` ships Qt 6.5.3. That kit does not match this build.

Start the app with one of these:

- `D:\projects\tripplanner\client\tools\launch.ps1`
- `D:\projects\tripplanner\client\tools\launch.cmd`
- the pinned Start or taskbar shortcut (it points at `launch.cmd`)

The build writes `qt.conf` beside the exe. The Prefix is the kit that compiled the binary. The build also copies that kit's Qt DLLs next to the exe. `verify-ui.ps1` starts the exe with a wrong kit first on PATH and requires `--smoke` to exit 0.

Kits on this machine:

- Primary: `C:\Qt\6.11.1\msvc2022_64`
- Also installed: 6.8.3, 6.10.3. Do not switch without a note here.

## Skins

Programme (Journal), Port, Deck, Night ashore, Plain — **Ctrl+T** cycles. The choice persists on the device. A `--look-lock` launch ignores the saved choice and starts on Programme.

## Verify

```powershell
client\tools\verify-ui.ps1
```

The script needs:

- `C:\Program Files\CMake\bin\ctest.exe` (override with `-CTestExe`)
- OpenCppCoverage at `C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe`
  or `C:\Users\kelby\Tools\OpenCppCoverage\OpenCppCoverage.exe`
  (override with `-CoverageExe`)

MSVC and OpenCppCoverage report line coverage only. The gate floor is 99
percent lines. There is no branch number.

Server gate stays separate: `tools\verify.ps1` (do not fold UI checks into it).

## Look lock

Screenshot matrix: [`docs/look-lock/`](docs/look-lock/README.md).

## Next slices (not this tree yet)

- **Brief 06b** — device registration, SQLite store, PocketBase sync, Windows installer
- **Brief 07** — packing recommender (after look lock)

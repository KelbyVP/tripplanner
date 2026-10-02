# tp-19 verify-ui on Dad2023 — WIP

Target commit: ae573056 (master, app version 0.6.8). Script: D:\projects\TripPlanner\tools\verify-ui.ps1.
Host: Dad2023 (kelby@100.124.92.80 / house Windows). Run in progress.

First attempt with the script's default QtPrefix `C:\Qt\6.11.1\msvc2022_64` failed at
`cmake configure` (no Qt6Config.cmake under that mount). C:\Qt\6.11.1\msvc2022_64
exists but is an untrusted/empty mount, while the working kit is
D:\SDKs\Qt\6.11.1\msvc2022_64 (Q `Qt6Config.cmake` present there). Re-running with
`-QtPrefix D:\SDKs\Qt\6.11.1\msvc2022_64`; the pre-existing _work/build cache then
pointed cmake at C:\Qt\6.11.1\msvc2022_64\include\QtCore and the build failed with
"ninja: error: FindFirstFileExA(... untrusted mount point)". Wiping the build dirs
and re-running clean.


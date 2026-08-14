# Review — Brief 06b artwork channel

**Status:** ready to implement  
**Date:** 2026-08-13  
**Reviewer:** review agent  
**Product code:** none. This file is the review only.

History: 2026-08-13 first review blocked on B1 (`portTitle` parse) and B2 (production transport test). Both briefs were patched. This file is a fresh review.

**Read in full:**

- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md`
- `D:\projects\tripplanner\docs\build-brief-06b-artwork-channel.md`

**Checked against the tree:**

- `D:\projects\tripplanner\client\src\fixture\TripData.h`
- `D:\projects\tripplanner\client\fixtures\escape_day6.json`
- `D:\projects\tripplanner\client\tools\verify-ui.ps1`
- `D:\projects\tripplanner\client\CMakeLists.txt`
- `D:\projects\tripplanner\client\tests\CMakeLists.txt`

---

## Kelby ruling 2026-08-13

| Lock | Result | Where |
|---|---|---|
| Client talks to PocketBase | Met | Design **K2**. Channel uses `:8091` over HTTP. |
| Stop needs picture → client requests | Met | `ArtworkChannel::ensurePostcard()`. Client POSTs `requested`. |
| dad2023 generates | Met | **K3**. Client never calls ComfyUI. |
| Image returns to server and client | Met | Worker upload. Client file GET to app data. |
| Cache per stop; no generate if live | Met | **K4** **K5**. Seam 3 skip cases. |
| No human approve | Met | **K6**. Worker writes `approved`. Reject later. |
| Artwork channel only | Met | **K1**. No store, installer, or full sync. |

---

## Former blockers — closed

### B1 — `portTitle` last-comma split

**Closed.** Not fake `country` / `port_name` fixture keys.

`D:\projects\tripplanner\client\src\fixture\TripData.h` line 59 has `portTitle` only. The fixture has no `country` and no `port_name`. Halifax is `"portTitle": "Halifax, Canada"`.

Design **K21** and build §7.3 lock the same parse: last comma, trim both sides, keep case. Pin table includes Halifax, Sydney NS, Ponta Delgada, Gibraltar, no-comma sea titles, and `Foo, Bar, Baz`. Empty `country` means no request. The stamp still splits on the first comma and uppercases. That is display only. The channel must not send `HALIFAX`.

### B2 — production transport test and UI-gate greps

**Closed.** The named file is `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp`. It constructs `QNetworkArtworkTransport`. It talks to a local `QTcpServer` on `127.0.0.1` with an ephemeral port. It never opens `:8091`. Register it in `D:\projects\tripplanner\client\tests\CMakeLists.txt`. Link `Qt6::Network` on that test.

`D:\projects\tripplanner\client\tools\verify-ui.ps1` lines 41–65 match the brief:

1. C++ `src`: `QNetwork|QHttp|PocketBase|:8091|http://|https://`
2. QML: `XMLHttpRequest|WebSocket|http://|https://`
3. CMake: `find_package(Qt6.*Network|Qt6::Network|Qt6::Http|http://|https://` except `FATAL_ERROR`

§9.2 keeps those patterns. It splits `client\src\artwork\` and `tst_artwork_channel.cpp` so `QNetwork` is allowed there. It still fails `:8091` in both. It keeps QML and CMake `https://`. Lines 348–360 still fail if `QNetworkArtworkTransport.cpp` is never loaded.

---

## MAJOR

1. **`ensurePostcard()` can block the GUI thread.** `get` / `post` are sync. Poll is 5 s for 15 min. Build §7.3 names `pollIntervalMs` and `pollTimeoutMs` but does not lock a timer. Intermediate `artworkState` values imply a return. Implement with `QTimer`. Do not sleep on the GUI thread. Tests must set both intervals to 1 ms. CTest timeout is 120 s.

---

## MINOR

- Fake replies are “keyed by method + path”. Seam 3 needs two GETs on one path. Use a FIFO queue per key.
- Design does not classify `review`. Build §5 treats it as in-flight. Follow the build table.
- Copy `slugPart` from `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` lines 150–156. Do not invent a second slug.
- Cache names always `.webp`. Server MIME also allows PNG and JPEG. Keep the server file name, or sniff bytes.
- Keep `RemoteObjects` in the CMake `FATAL_ERROR` when you split Network out.

---

## First failing test

File: `D:\projects\tripplanner\client\tests\tst_artwork_transport.cpp`

Assertion: a scripted GET returns status 200 and a JSON body the channel can parse. No throw.

This test fails first because `ArtworkTransport` and `FakeArtworkTransport` do not exist.

Then write `D:\projects\tripplanner\client\tests\tst_artwork_channel.cpp` Seam 1b: construct `QNetworkArtworkTransport`, bind `QTcpServer` to `127.0.0.1` on an ephemeral port, assert GET list 200 parses and the bound port is not 8091.

VERDICT: ready to implement

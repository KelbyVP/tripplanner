# Slow update download — diagnosis

| Field | Value |
|---|---|
| **Date** | 2026-09-23 |
| **Channel** | `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` |

## Verdict

The phone felt slow because the APK was **~148 MiB**, not because the serve path or `UpdateService` throttled. Cloudflare serves the APK with byte ranges and edge cache; a Cloud Agent full GET of 0.6.9 finished in **~0.38 s** once warm (`cf-cache-status: HIT`). Payload size dominated wall time on cellular / hotel Wi‑Fi.

Hard shrink shipped as **0.6.10** (**77.4 MiB**). Detail: `docs/apk-shrink.md`.

## Measured evidence

### Channel / size

| Version | Bytes | MiB |
|---|---:|---:|
| 0.6.7 | 155,012,908 | 147.8 |
| 0.6.8 | 155,066,156 | 147.9 |
| 0.6.9 | 155,107,116 | 147.9 |
| **0.6.10** | **81,171,700** | **77.4** |

### Serve path (0.6.9 APK HEAD)

- URL: `…/TripPlanner-0.6.9-arm64.apk`
- `server: cloudflare`, `accept-ranges: bytes`, `cache-control: max-age=14400`
- First HEAD: `cf-cache-status: MISS`; after GET: `HIT`
- Origin publish dest: `\\server-2019\…\HealthTracker\pb_public\updates-tripplanner` (PocketBase public files behind CF)

### UpdateService

`host/UpdateService.cpp` `downloadUpdate`: one `QNetworkAccessManager::get`, write `.part`, full-file SHA-256, rename. No parallel connections, no Range resume, no intentional throttle. Progress is honest `bytesReceived/bytesTotal`. Bottleneck is bytes on the wire.

### What’s big (0.6.9)

- `libTripPlannerApp` ~106 MiB zip — mostly RCC `clip_vision_int8.onnx` (~89 MB) + `sface.onnx` (~37 MB)
- Unused Qt Controls style plugins + QtTest also rode along

## Safe speedups

| Done in 0.6.10 | Effect |
|---|---|
| Omit CLIP on Android | ~70 MiB off the update |
| Strip unused Controls styles / QtTest | smaller native set; Basic style forced |

| Later (safe, not shipped) | Notes |
|---|---|
| OTA / on-demand CLIP | Restores share without re-bloating every update |
| Split `sface.onnx` download on first enroll | Another ~37 MB off baseline APK |
| Range resume in `UpdateService` | Helps flaky networks; does not shrink first download |
| bsdiff / delta APKs | Needs channel + client support |

Do **not**: gzip the APK at the edge (already a zip), add Play AAB (this channel is not Play), or weaken SHA-256 verify.

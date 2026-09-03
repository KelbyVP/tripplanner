# Session handoff 2026-09-03 — Brief 19 Screening PRs 1, 3, 4, 5

Give the next session this file. Do not push. Do not open or touch a PR. Do not deploy.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, built locally, **not pushed**
this session. `docs/SESSION-HANDOFF-2026-08-31.md` is the prior stamp (Briefs 15-18 pushed,
Ports singleton fix). This file adds Brief 19 Screening PRs 1, 3, 4, 5 on top.

| What | State |
| --- | --- |
| Work | Brief 19 Screening PRs 1, 3, 4, 5 built. PR 2 and PR 6 unbuilt, blocked on Kelby. |
| Origin tip | Unmoved this session (`f39e790`, per the prior handoff). Local branch is now ahead of origin by five commits: `52253ee`, `2dd81c0`, `d1b2ef2`, `e97d5a7`, `a607b02`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`, migration `016`. `017_face_enrollment.js` is in the tree only, still blocked by network topology (see below). Untouched this session. |

## What shipped this session

**`52253ee` — docs only.** Corrected stale Status headers on design briefs 15-18 (they read as
unbuilt after those briefs had already shipped).

**Brief 19 PR 1 (`2dd81c0`) — the screening seam.** `client/screening/`: `ScreenVerdict.h/.cpp`,
`IScreenBackend.h`, `NullScreenBackend.h/.cpp`, `ScreeningService.h/.cpp`. Seven categories,
severity from the `ScreenCategory` enum ordinal (no second table), worst-wins. `ScreenVerdict`
persists on the Brief 15 `index.json` row as `entries[].screen = {outcome, classified,
categories[]}`; `reason` is derived on load, never stored. Gate: `PASS verify-ui tests 80/80
coverage line 99.2 floor 99`.

**Brief 19 PR 3 (`d1b2ef2`) — Tier 0.** `MetadataScreenRule.h/.cpp`, `Tier0Screen.h/.cpp`.
`Screenshot` from metadata alone: an EXIF Make or Model is disqualifying on its own, then 16
device panel sizes in either orientation, or a PNG whose source is `imported`. `Unflattering`
reuses the vendored OCEC `EyeState`, so the ONNX half stays app-target behind `TP_HAS_ORT`.
`Tier0Screen` is deliberately **not** an `IScreenBackend` — it has no `ready()` and returns
`QVector<ScreenFinding>`, so it structurally cannot report a state. Gate: `tests 81/81 line 99.2
floor 99`.

**Brief 19 PR 4 (`e97d5a7`) — video.** `VideoSampler.h/.cpp` (pure; no decode, no file, no
Multimedia) plus `ScreeningService::screenClip` / `worst` / `worstOf`. K9 cadence: walk from 0,
1000 ms step while t < 60000, 2000 ms after, last frame appended unconditionally, all rules
sorted and uniqued so a coincident scene change is one sample. A scene change outside
[0, durationMs] is dropped, not clamped. Duration < 0 or > 4 h samples nothing; an empty frame
set holds back. Gate: `tests 82/82 line 99.21 floor 99`.

**Brief 19 PR 5 (`a607b02`) — the proposed-share gallery.** `ScreeningViewModel.h/.cpp`,
`IScreenMediaSource.h`, `FileScreenMedia.h/.cpp`, `client/qml/ScreeningScreen.qml`. QML singleton
`Screening`, module `TripPlanner.Screening`, its own static lib mirroring Ports/Pack/Memories.
Reachable today only via `--page screening`. Override is per id, no bulk form;
`noBulkOverrideIsReachable` asserts off the metaobject. `client/tools/word_budget_check.py`
gained the Screening screen in SCAN, its binds in CHROME, and `Screening` in BIND_RE — at-rest
chrome words stayed 4. A real defect was found by the first red run: an unreadable still was
handed to the backend as empty bytes and a ready backend answered "nothing detected", reaching
Proposed; fixed at the cause — an unreadable still now takes `screenClip({}, meta)`. Gate:
`tests 84/84 line 99.18 floor 99`.

**Mutation-checked, not merely asserted.** The K3/K7 fail-closed property: dropping
`backendReady &&` fails `unreadyBackendNeverProposes`; setting `reading.state = Classified` in
the Tier 0 merge fails `tier0AloneNeverProposes`; passing `true` for readiness in `screenClip`
fails `anUnreadyBackendNeverProposesAClip`.

## What is blocked, and why

**PR 2 needs Kelby to choose the screening model (K8).** No model enters the tree without that
decision — criteria are in `docs/design-brief-19-screening.md` K8: redistributable licence,
runs on-device through pinned ONNX Runtime `1.21.0`, small enough to sit beside the three
existing models, covers at minimum Nudity, IntimateContext, Document, Medical.

**PR 6 is transitively blocked on PR 2 and must be last.** Once a model exists, PR 6 must: flip
`MemoriesViewModel::shareDayEnabled()` to `ScreeningService::ready()` and clear
`shareDayBlockedLine()`; open the gallery from that control instead of the `--page screening`
route and call `screenDay(dayDate)` rather than `screenAll()`; decide whether a verdict is
persisted to the `index.json` row (deliberately unwritten today — a cache has no model version to
invalidate against until PR 2 exists); supply an app-target `IScreenMediaSource` that decodes
video, or clips stay held back; and capture the look-lock crops.

`Share this day with the trip` is **still disabled** and still reads "Screening is not ready."
(`client/memories/MemoriesViewModel.cpp:352`), untouched by every commit this session.

**Production `017` is still blocked, unchanged from 2026-08-31.** No `Z:` on this machine, no
SMB, no WinRM — only HTTP to `:8091`. Needs RDP to SERVER-2019. Must not go through the
superuser HTTP API (would break `_migrations` history). Full probe table and unblock sequence in
`docs/SESSION-HANDOFF-2026-08-31.md`, unchanged.

## Next session

1. Screening now has an owner and four of six PRs are built. PR 2 (K8, model choice) is the
   single blocking decision — nothing else in Brief 19 can proceed without it.
2. Do not open PR 2/6 work without that decision landing first from Kelby.
3. Local branch is five commits ahead of origin (`52253ee` through `a607b02`). Pushing is
   Kelby's call, same standing rule as before.
4. Do not deploy. Production stays at `016`. Applying `017` is still an ops step blocked by
   network topology, requiring RDP to SERVER-2019.
5. Root `handoff.md` stays untracked.

## Traps (unchanged from 2026-08-31, still apply)

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files
  deliberately.
- Screening lives in `client/screening/`. No Feature folder. `tp_forbid_network` applies;
  Client must not gain a network or Multimedia link from it.
- `Tier0Screen` is not an `IScreenBackend` — do not give it a `ready()`.
- The null backend holds everything back by construction (K3); do not add a separate "share
  enabled" flag anywhere.
- `ready()` stays false on Tier 0 alone (K7) — do not let a partial screen fill `Proposed`.
- Screening never runs on the capture path (K11).
- Labels never sync to the server (K10) — nothing new on the wire from this brief.

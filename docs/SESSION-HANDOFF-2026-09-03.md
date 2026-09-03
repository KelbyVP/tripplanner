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

### `5e5ab76` — W4, the Windows clock question

Brief 15 ranks W4 first among the remaining work (line 1174): it decides whether Windows may
run K39 rungs R1, R2 and R5 at all. It is **still open, and the gate is unchanged** —
`clockJumpRungsAvailable()` still returns false on Windows.

**The brief asked it backwards, in three places.** W4's row, K39 (line 172) and the risk row
all asked whether `QueryInterruptTime()` *excludes* suspend time, which names the defect as the
passing condition. K39 needs a counter that *includes* sleep. Microsoft's interrupt-time page
settles it: the bias in "unbiased" *is* sleep and hibernation, so `QueryInterruptTime` includes
suspend and `QueryUnbiasedInterruptTime` excludes it. The tree already called the right one; only
the question was inverted. All three places corrected.

**Measured on this machine, uptime 96.252 h**: `QueryInterruptTime` 346,508,472 ms against
`QueryUnbiasedInterruptTime` 346,508,473 ms — a bias of −1 ms, and 0 ms on the precise pair.
That is a **null result, and it is explained rather than assumed**: zero `Kernel-Power` 42/107
events across the whole retained log, `powercfg /a` reports hibernation disabled and S0
unsupported, and wall-clock elapsed tracks the biased counter to 121 ms over four days. This
machine has never slept, so the two counters could not disagree.

**To close W4**: one sample of both counters on any Windows machine that has already slept since
boot. The bias is cumulative, so nothing needs suspending. Prefer a Modern Standby laptop —
Microsoft's interrupt-time pages never mention Modern Standby, which is the state a traveler's
laptop will actually be in.

**Two guard defects fell out of the work, both fixed test-first.**
`QueryUnbiasedInterruptTime` — one word from the correct call — was forbidden nowhere; it is now
refused by name (`tst_clock_anchor.cpp::unbiasedCallIsForbiddenEverywhere`). And the
`verify-ui.ps1` forbidden-call sweep covered `client/capture` only, which never contained the
clock read; it now also covers `client/platform`. Separately, `GetTickCount64` was banned for
"stopping during sleep", which is false on Windows — the same Microsoft page directs
sleep-inclusive callers to it. The ban stands, on resolution.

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

**W4 needs a Windows machine that has slept.** Not a decision, and not hard — one sample of the
two counters, taken anywhere. This machine cannot supply it. Until then R1, R2 and R5 stay off on
Windows and the ladder falls to R3, R4 and R6.

**Production `017` is still blocked, unchanged from 2026-08-31.** No `Z:` on this machine, no
SMB, no WinRM — only HTTP to `:8091`. Needs RDP to SERVER-2019. Must not go through the
superuser HTTP API (would break `_migrations` history). Full probe table and unblock sequence in
`docs/SESSION-HANDOFF-2026-08-31.md`, unchanged.

## Next session

1. Screening now has an owner and four of six PRs are built. PR 2 (K8, model choice) is the
   single blocking decision — nothing else in Brief 19 can proceed without it.
2. Do not open PR 2/6 work without that decision landing first from Kelby.
3. W4 closes as soon as anyone samples both interrupt-time counters on a Windows machine that
   has slept since boot. That unlocks rungs R1, R2 and R5, and the brief requires the gate
   removal and the W4 result to land in the same change (line 2539).
4. Local branch is seven commits ahead of origin (`52253ee` through `5e5ab76`). Pushing is
   Kelby's call, same standing rule as before.
5. Do not deploy. Production stays at `016`. Applying `017` is still an ops step blocked by
   network topology, requiring RDP to SERVER-2019.
6. Root `handoff.md` stays untracked.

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

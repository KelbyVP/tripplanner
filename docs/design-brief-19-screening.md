# Design: Brief 19 — Screening

Status: **written 2026-08-31. PRs 1, 3, 4, 5 built 2026-09-03** (`2dd81c0` PR 1 the screening
seam, `d1b2ef2` PR 3 Tier 0, `e97d5a7` PR 4 video, `a607b02` PR 5 the proposed-share gallery).
**PR 2 built 2026-09-05** (`f8af903`, reviewed and extended in `I-3 review 1`): zero-shot CLIP
ViT-B/32 int8 against a committed prompt table, fetched under a pinned sha256 and gitignored.
**PR 6 built 2026-09-05** (`c4d5419` the share gate, the verdict cache and the clip decoder;
`1811210` the look-lock plates). Every PR of this brief is built. `Share this day with the trip`
now reads `ScreeningService::ready()`, so on a machine with a runtime and the weights it is live
and on one without either it is disabled and still reads "Screening is not ready." - the desktop
build defines no `TP_HAS_ORT`, so that is what a desktop run shows today, and the one thing left
between the traveler and a working control is the named follow-up below. This brief exists to end the ownership loop recorded in
TDD 01 §6.6: Brief 15 handed Screening to Brief 18 (**Brief 15 K10**), Brief 18 handed it back
(**Brief 18 K5**), and both handed it to a brief nobody had written. **Brief 19 is that brief.
Screening now has an owner.**

## Overview

On-device screening of captured and imported media, and the proposed-share gallery that stands
between a traveler and a shared scope. Until this brief ships, `Share this day with the trip`
stays disabled and reads **"Screening is not ready."**

This is the highest-risk screen in the product. product-spec §10.7: *"The cost of one mistake is
permanent."* A photograph that reaches four people cannot be unseen.

## Background and motivation

### Current state

- Brief 15 stamps every capture `screened = false` / `screen_state = "unscreened"`. Both mean
  **not classified**. Neither has ever meant clean (**Brief 15 K10**).
- Brief 18 ships the review tray and the day headers, with `Share this day with the trip`
  present but **disabled** (**Brief 18 K29**).
- **Zero classifier implementations exist.** No screening model is in the tree. The three
  vendored ONNX models under `app/assets/models/` are YuNet (face detect), SFace (face
  recognize), and OCEC (open/closed eye). None of them classifies content.

### Pain this brief closes

A traveler photographs their passport for safekeeping, then shares the day it was taken.
product-spec §10.7 calls this *"may be the highest-value check in the whole feature."* Today the
app cannot catch it, and correctly refuses to offer sharing at all.

### What this is not

Not a content moderator, not a hosted vision call, and not a gate on capture. **Raw capture with
correct timestamps is the thing nobody can recreate** (**Brief 15 K10**), so screening never
blocks, delays, or alters a capture. It runs at promotion time only.

## Goals and non-goals

### Goals

1. Classify a still or a video **on the device**, against the seven categories of §10.7.
2. Build the **proposed-share gallery**: `Proposed` (screened, nothing detected) and
   `Held back` (the app recommends against, with a reason).
3. Let the traveler **override** a held-back item. The app states its reason once and does not
   argue twice (§10.7).
4. Unlock `Share this day with the trip` — and only when a real backend reports ready.
5. Keep every label **on the device**.

### Non-goals

- No hosted vision. **Brief 15 K10** and §10.7 forbid it on trip media.
- No screening label on PocketBase (**Brief 18 K5**). No new collection, no new field.
- No auto-share, no auto-reject. Screening recommends; the traveler decides.
- No percentage on screen (**Brief 18 K29**).
- Not a re-screen of already-shared media.

## Key Decisions

| # | Decision | Because |
|---|---|---|
| **K1** | **Screening lives in `client/screening/`. No Feature folder.** Consistent with Briefs 15-18. `tp_forbid_network` applies; Client must not gain a network or Multimedia link. | Keel unique homes. Brief 15-18 precedent. |
| **K2** | **The classifier is a seam, not a class.** `IScreenBackend` is pure and lives in Core. `OnnxScreenBackend` is **app-target only**, behind `TP_HAS_ORT`, exactly as `OnnxFaceBackend.cpp` and `OcecEyeBackend.cpp` already are. Tests inject a fake. | Brief 15 PR 6/9 established the shape. `verify-ui.ps1` coverage-skips those exact names. |
| **K3** | **The null backend holds everything back. It never passes anything.** With no model present, `classify()` returns `CannotClassify` for every item, so every item lands in `Held back` and the Proposed set is empty. **Share therefore stays unavailable by construction, not by a separate flag.** | This is the safety inversion the whole brief turns on. `screened = false` must never become "clean" (**Brief 15 K10**; Brief 18 risk table: *"Treat `screened: false` as clean then share — High"*). A default that fails open would be the one defect that cannot be walked back. |
| **K4** | **`Share this day with the trip` enables only when `IScreenBackend::ready()` is true.** Until then the control keeps Brief 18's disabled state and its reason string. The string stays **"Screening is not ready."** (4 words, already in the Brief 18 word budget). | **Brief 18 K29** ships the control disabled. This brief flips one condition, not the copy. |
| **K5** | **Seven categories, one worst-wins verdict.** `Nudity`, `IntimateContext`, `Document`, `Medical`, `Screenshot`, `Unflattering`, `OtherChildren`. An item carries every category that fired, and the **most severe** decides Proposed vs Held back. The reason line names the category. | §10.7 lists exactly these. A single boolean would lose the reason, and §10.7 requires the app to state its reason. |
| **K6** | **Tier 0 needs no model and ships first.** `Screenshot` is decided from metadata alone: no EXIF `Make`/`Model`, dimensions matching a known device screen, or PNG from the camera roll. `Unflattering` (eyes closed) reuses the **OCEC** backend already vendored and already wired by Brief 15 PR 9. **Corrected 2026-09-03:** that backend read its `prob_open` tensor the wrong way, so on an ORT build `Unflattering` fired on the frames where every eye was open. Brief 15 W1 measured the polarity and `bdb028e` fixed it; Tier 0 is the second consumer of that fix, `client/capture/OcecEyeBackend.cpp` the first. | Two of seven categories are reachable with what is already in the tree. Shipping them first proves the pipeline end to end before a model lands. |
| **K7** | **Tier 0 does NOT unlock share.** `ready()` stays false while only Tier 0 is present, because Tier 0 cannot see a passport or a nude. A partial screen that fills the `Proposed` column would be a lie with permanent consequences. | §10.7's `Proposed` means *"Screened, nothing detected."* Tier 0 cannot make that statement. **K3** and **K7** together are why this brief cannot be half-shipped. |
| **K8** | **The image model is chosen in PR 2 against stated criteria, and the choice is Kelby's.** It must be: redistributable under a licence Kelby accepts, runnable on-device through the pinned ONNX Runtime `1.21.0`, small enough to sit beside the three existing models, and covering at minimum `Nudity`, `IntimateContext`, `Document` and `Medical`. **No model enters the tree without that decision.** | Vendoring a classifier is a supply-chain and product decision, not an implementation detail. Working agreement 5 weighs controls against accidents; this one is squarely on the earns-its-place side, but the artifact is Kelby's call. |
| **K9** | **Video sampling is fixed and comes from Brief 15 K10 verbatim:** every 1 s up to 60 s, every 2 s after, plus the first frame, the last frame, and each scene change. Worst frame decides the clip. | **Brief 15 K10** already specified this for "the owning brief". This is the owning brief. |
| **K10** | **Labels never sync and never persist to the server.** They live in the Brief 15 `index.json` beside the row. Brief 18's ingest denylist already drops `screen`, `screening`, `held_back`, `reason`, `screenFlags`, `screened`, `screen_state`; this brief adds nothing to the wire. | **Brief 18 K5**. §10.7 rule 2. A screening label is a derived artifact and stays on the device that made it, like the face index (**Brief 15 K36**). |
| **K11** | **Screening never runs on the capture path.** It runs when the traveler opens the proposed-share gallery, on the set being promoted. A capture is never delayed, altered, or dropped by it. | **Brief 15 K10**: capture is the irreplaceable act. |
| **K12** | **Test first, every seam.** Expected, edge, and error cases for: the metadata screenshot rule, the OCEC eye path, the null backend, the fake backend, worst-wins severity, video sampling, the override path, and the `ready()` gate on the share control. | `CLAUDE.md` agreements 1 and 2. |

## Proposed design

```
CaptureIndex row --> ScreeningService --> IScreenBackend --> NullScreenBackend   (default, K3)
                          |                              \-- OnnxScreenBackend  (app only, TP_HAS_ORT)
                          |
                          +-- MetadataRules   (Screenshot, K6 - no model)
                          +-- OcecEyeBackend  (Unflattering, K6 - already vendored)
                          +-- VideoSampler    (K9)
                                  |
                                  v
                          ProposedShareModel  -->  Proposed | Held back (+ reason)
```

`ScreeningService` is pure and lives in `client/screening/`. It owns severity ordering and the
worst-wins rule. It never opens a file itself; it is handed bytes, exactly as `FaceIndex` is.

## PR plan

| PR | What | Ships | State |
|---|---|---|---|
| 1 | `IScreenBackend`, `NullScreenBackend`, `ScreeningService`, severity + worst-wins, `ScreenVerdict` on the index row. **Nothing user-visible.** | Everything held back, share still disabled. | **Built** `2dd81c0`. |
| 2 | **The model (K8): zero-shot CLIP ViT-B/32, int8, MIT.** `OnnxScreenBackend` app-only behind `TP_HAS_ORT` **and** `TP_HAS_SCREEN_MODEL`. `ready()` becomes true only when the weights on disk hash to the prompt table's own `model_sha256`. | Nudity, intimate context, document, medical, other children. | **Built** `f8af903`. Weights are fetched by `app/tools/fetch-models.ps1`, never committed. The desktop build defines no `TP_HAS_ORT`, so `ready()` is false there - see "wire ONNX Runtime for Windows", the named follow-up. |
| 3 | Tier 0: metadata screenshot rule plus OCEC eye reuse (**K6**). | Screenshot, unflattering. | **Built** `d1b2ef2`. |
| 4 | `VideoSampler` (**K9**) and the worst-frame rule. | Video clips screened. | **Built** `e97d5a7`. |
| 5 | The proposed-share gallery: two groups, reason lines, the override path (§10.7). | The screen itself. | **Built** `a607b02`. Reachable today only via `--page screening`. |
| 6 | Flip `Share this day with the trip` on `ready()` (**K4**). Look-lock crops. | Sharing becomes possible. | **Built** `c4d5419` + `1811210`. The control reads the service; it opens the gallery on ONE day through `screenDay()`; the overlay rests over Memories; verdicts persist keyed on `model_id` + `model_sha256` + `prompts_version`, and a verdict whose key differs from the live backend's is discarded and re-screened; `QtScreenMedia` decodes clips through `QVideoSink` on the app target. Five screening plates, five skins. |

**PR 6 must be last.** Any other order ships a share path over media the app cannot classify.

## Risks

| Risk | Severity | Control |
|---|---|---|
| A partial screen fills `Proposed` and a passport is shared | **Highest** | **K3**, **K7**. Null and Tier-0-only both keep `ready()` false. |
| A screening label reaches the server | High | **K10**. Brief 18 ingest denylist already covers every key. |
| Hosted vision creeps in for accuracy | High | **K1** `tp_forbid_network`, **K2** on-device seam, §10.7. |
| Screening delays or drops a capture | High | **K11**. Screening is not on the capture path. |
| An override becomes a habit | Medium | §10.7: state the reason once, never argue twice. No bulk override. |

## What this brief does not unblock on its own

Writing this brief gives Screening an owner, which is what **Brief 15 K10** names as the
condition. PR 2 landed the model, so **K8 is closed**, PR 6 landed the control, and sweep 1
closed the last item, so nothing now stands between a desktop traveler and a live share control.

- **ONNX Runtime is wired for Windows. Done, sweep 1 lens 0.** `TP_HAS_ORT` was set only inside
  the Android deployment branch, so the desktop app could not run the image encoder however many
  weights were on disk - while the screen-model block, which asked only whether the file existed,
  embedded all 89 MB of them into `TripPlannerApp.exe` and then reported "this build carries no
  screening model". Discovery is now one block for both platforms, ahead of the block that
  decides what to ship, and a build that cannot run the weights does not carry them. The Windows
  runtime arrives the way the weights do - `app/tools/fetch-models.ps1`, the pinned sha256 that
  had been recorded in `CMakeLists.txt` since Phase P and read by nothing, a machine cache, never
  in the tree - and `onnxruntime.dll` is copied beside the exe on every build. Defining it also
  switches YuNet, SFace and OCEC on in the desktop app for the first time, as this paragraph
  predicted.
  Two defects fell out of the wiring, both of them the same shape as the wiring itself - an arm
  no build ever compiled. `OnnxScreenBackend::classify` did not compile at all: `QVector<float>
  embedding(int(count))` is a function declaration, not a vector, so the tensor path had been
  sitting there reading like working code. And the refusal sentence named the wrong half, sending
  the one person who could fix it to re-download a file that was already on disk.
  `app/tests/tst_screen_runtime.cpp` is the structural fix: on any build that found a runtime it
  runs the shipped weights over the shipped passport fixture and holds the margin to 0.0848 plus
  or minus 0.005, which is the number `app/tools/make-screen-fixtures.py` recorded from the
  Python side of the same model.

PR 6 also closed a Brief 15 hole it ran into. `canPromote` reads
`screen_state == "screened"`, and nothing had ever written that state - screening had no owner,
so the state had no writer, and the method was false for every row that has ever existed.
`CaptureIndex::setScreenVerdict` writes it now: `screened` for a proposed item, `held_back` for
one the app held back.

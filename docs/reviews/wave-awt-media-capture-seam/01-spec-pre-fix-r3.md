# wave-awt-media-capture-seam — 01 spec: the shared media capture seam (picture / video / voice)

One lifecycle — **arm → capture/record → harvest → commit → toast/outcome** — that picture, video, and voice all implement, with kind differences pushed into named tables and source implementations, never into a fork of the shared path. This spec is the contract for the wave that makes the seam Brief 15 built (K4/K20/K34) *explicit*, and pins the post-save-empty fixes inside it so they cannot grow a second path.

**Spec only.** This job writes no product code, opens no PR, publishes nothing. §8 is the suggested implement stack, plans only.

---

## 0. Measurement basis (what this document was measured against, honestly)

1. **The brief named by the prompt is absent on disk.** `docs/reviews/wave-awt-media-capture-seam/00-brief.md` does not exist in this tree (measured: the directory did not exist before this spec wrote into it). The prompt's six "spec must define" items stand in as the authority; every one is covered and cross-referenced in §2–§8. Nothing about the missing brief is invented.
2. **The working tree is stale for capture files.** The checkout is `docs/awt-memories-capture-v2-amend-r1` (tip `76868cc8`), which predates the #101 merge: here `closeCamera` refuses during saving, `onCaptureTick` uses a single 300-tick window (`CaptureSession.cpp:542`), and there is no `retryStill`, no `cameraToast`, no commit-failure wording. The **newest capture surface** is branch `feat/awt-memories-post-save-empty` (tip `ae313142`, 02-open-pr report `5ab15c3f`) on top of `1ef2edef` (= channel 0.6.13, #101). Every cite marked **(feat)** is measured from that branch via `git show`; unmarked cites are the working tree. **The implement slice must rebase on `feat/awt-memories-post-save-empty` (or master after that PR merges) and re-measure before writing code** — the same absorb-don't-fork rule the capture-v2 spec set for PRs #90–#94.
3. Sisters measured for method and law: `docs/reviews/wave-awt-memories-post-save-empty/00-survey.md` and `01-implement.md` (the fixes this seam must carry), `docs/design-brief-15-capture.md` (**K4/K8/K13/K16/K17/K18/K20/K27/K33/K34/K37**), `docs/design-brief-18-memories.md` (**K10/K14/K17/K20**), and `docs/reviews/wave-awt-memories-post-save-empty/00-survey.md` §A–§D (the shutter→disk trace and the silent-failure classification).

---

## 1. Problem / why now

The enum and the abstract seam already exist: `enum class MediaKind { Voice, Photo, Video }` (`client/capture/CaptureSources.h:20`) and one `MediaSource` serving all three media (Brief 15 **K4**, **K34**; `CaptureSources.h:32–47`). What does **not** exist is a written lifecycle contract — and the post-save-empty wave just proved why one is needed. Its survey (00-survey §B) classified the empty-Memories failure as a **seam property** (silent write failures, invisible outcomes, an implicit park-and-harvest contract), and its fixes landed with deliberate kind asymmetries:

- a **photo-only** stall rescue (`retryStill`, one-shot, (feat) `CaptureSources.h:52`),
- a **photo-only** backstop count inside the pinned expression `m_saveKind == kPhoto ? 150 : 300` ((feat) `CaptureSession.cpp:552`),
- a **photo-only** dismiss-during-saving branch in `closeCamera` ((feat) `CaptureSession.cpp:645`, the #101 fix),
- kind-branched refusal wording (`"Need the camera"` / `"Need the mic"`), kind-branched success sentences, and a voice-only post-commit transcript hook.

None of that is wrong. But the shared path is now held together by convention and scattered `if (kind == …)` legs. The next media kind — or the next device failure class, which the survey showed can hit any kind's harvest or commit — forks the path unless the lifecycle, the common spine, and the kind tables are pinned in one place. That is this wave. Why now: the fixes are fresh, their tests are green, and this is the cheapest moment to name the contract while every asymmetry has a known owner.

---

## 2. The seam contract (must-define #1)

### 2.1 C++ boundary — `MediaSource` ends at harvest; commit is never on the source

`MediaSource` (`client/capture/CaptureSources.h`) stays the one sensor seam (Brief 15 **K4**, **K20**, **K34**). Its methods are grouped into exactly three lifecycle phases, and the spec pins that grouping:

| Phase | `MediaSource` methods | Contract |
|---|---|---|
| **arm** | `permitted(kind)`, `start(kind)`, `setVideoOutput`, `setQuality` | `start` arms the hardware for the kind. Camera kinds share one preview impl: `startPhoto` keeps an already-previewing camera (`QtMediaSource.cpp:542–562`), and `startVideo` reuses it via the `keep` branch (`:571–598`). Voice arms fresh per take (`startVoice` builds a new `Impl`, `:498–540`). |
| **capture / record** | `captureStill(take)` (photo), `stop(take)` (voice/video stop half), `level()`, `sample()` | **The parking contract, now named:** `captureStill` *always* returns `false` and parks the take on `pendingStop` (`QtMediaSource.cpp:753–769`); `stop` returns `false` + `pendingStop()==true` when finalization is async. A `false` return is ambiguous between *refused* and *parked* — the session MUST distinguish via `pendingStop()`, never by return value alone. This is the implicit contract that made the 0.6.13 stall read as a dead button; it is now seam law. |
| **harvest** | `pendingStop()`, `takePending(take)`, `abort()`, `retryStill()` | `takePending` pulls the finished `MediaTake` and clears the park (non-consuming per `MediaTake` docs). `abort` discards and restores preview where possible. `retryStill` is the optional rescue capability — see §4.2. |

**`commit` has no `MediaSource` method and must never gain one.** Commit belongs to `CaptureSession` → `CaptureIndex` (Brief 15 **K8** stamp-at-capture, **K33** one ledger). The source hands back bytes or a temp file and its job is done. This boundary is what keeps one writer: `commitTake` (`CaptureSession.cpp:324–441`) is the only builder of `CaptureRecord`, and `FileCaptureIndex::commitFile` (`CaptureIndex.cpp:543–612`) is the only writer of media bytes + index row + clock observation.

### 2.2 The kind payload — `MediaTake`

`MediaTake` (`CaptureSources.h:24–30`) is the kind-agnostic hand-off: `bytes` (voice, photo — photo never touches disk before commit, survey §A.3), `tempPath` (video — the recorder file, relocated at commit, `CaptureSession.cpp:334–343`), `poster` + `durationMs` + `clipCapped` (video/voice metadata, photo leaves them empty). One struct, no per-kind take types (**K37**: the class is a field, never a second type).

### 2.3 Session-side lifecycle — one state machine, one tick, one commit

`CaptureSession` owns the shared spine. States are common strings: `idle / recording / preview / saving / denied / full` (`CaptureSession.cpp:20–25`). Every kind's take flows:

```
arm          permitted? → start(kind) → state preview (camera) / recording (voice)
capture      takePhoto | shutter-hold stopVideo | stopVoice        (QML verbs, §2.4)
park         state = saving, m_saveKind = kind, 50 ms m_tick runs
harvest      onCaptureTick: pendingStop? → count ticks → backstop → takePending
commit       finishHarvest → commitTake → CaptureIndex::commitFile → clock anchor
outcome      toast sentence (C++ only) → refreshRecent → recentChanged → Memories
```

The tick loop (`onCaptureTick`, `CaptureSession.cpp:515–552`) is one loop for all kinds. The backstop is one branch with per-kind numbers. `finishHarvest` (`:554–576` working tree; (feat) adds the `timedOut` param and logging) is one function for all kinds.

### 2.4 QML boundary — verbs and read-only state on the `Capture` singleton

Brief 15 **K16**: `CaptureController` is the QML singleton `Capture` (`CaptureController.h:20–21`). QML never sees `MediaKind`; the QML-facing projection is the `mode` string (`"photo"` / `"video"`, `setMode` gates to exactly those, `CaptureSession.cpp:133–141`) plus gesture-driven voice. The full verb surface, measured:

| QML caller | Verbs | Kind |
|---|---|---|
| `features/today/qml/CaptureBar.qml:67–100` | hold-to-talk `startVoice` / `lockVoice` (slide-up ≥ 24 px) / `stopVoice`; `openCamera` | voice, camera-arm |
| `client/qml/capture/CameraView.qml:116–140` | shutter tap = `takePhoto` or `startVideo`/`stopVideo` by `mode`; press-and-hold = `startVideo`; `closeCamera` | photo, video |
| `client/qml/MemoriesScreen.qml` (take row, `1ef2edef:22–63`) | `openCamera` | camera-arm |

QML reads only: `state`, `toast`, `level`, `clipRemainS`, `voiceLocked`, `cameraOpen`, `mode`, `quality` (`CaptureController.h:23–31`). No capture logic in QML; every sentence is authored in C++ (K1: a toast is not a write; the QML toast-literal ban stands — the post-save-empty verify swept it, 01-implement §Verify).

### 2.5 Lifecycle by kind — the table that is the seam

| | **Photo** | **Video** | **Voice** |
|---|---|---|---|
| arm | `openCamera` → `start(Photo)`, preview camera persists across takes | same preview camera; `startVideo` adds recorder (keep-branch) | `startVoice` arms mic + recorder fresh per take |
| capture/record | `takePhoto` → `captureStill` parks | recorder runs; 180 s auto-stop via `durationChanged` (`QtMediaSource.cpp:273–282`) | hold-to-talk; `lockVoice` detaches from the press |
| park trigger | `pendingStop` set at capture; `imageCaptured`/`errorOccurred` resolve it | `stopVideo` → recorder `stop()` parks until `StoppedState` | `stopVoice` → `stop()` resolves sync or parks |
| harvest | tick → `takePending` (JPEG bytes in RAM, q92 + EXIF splice, `QtMediaSource.cpp:133–147, 362–370`) | tick → `takePending` (mp4 tempPath; poster from still grab, `:677–678`) | tick or direct `finishHarvest` (m4a bytes read + temp removed, `:344–350`) |
| commit | `mime image/jpeg`, ext `.jpg`, sha over bytes | `.mp4` + poster row + `durationMs` clamp ≤ 180000 + file relocation (`CaptureSession.cpp:334–343, 397–409`) | `.m4a`, `audio/mp4`; transcript request post-commit (`:438–439, 443–456`) |
| backstop | **150 ticks (7.5 s)** + one `retryStill` rescue | 300 ticks (15 s) | 300 ticks (15 s) |
| outcome sentences | "Photo saved" / "Camera stalled" (timed-out, (feat) `:594`) / "Could not save" | "Video saved" / "Clip limit 3 min" / "Could not save" | "Voice saved" / "Could not save" |
| after-save | back to `preview` if camera open (`m_afterSave`) | back to `preview` if camera open | back to `idle` |

---

## 3. What stays common vs what is kind-specific (must-define #2)

### 3.1 Common spine — one path, no kind branch allowed

These belong to exactly one implementation each; a kind-specific copy of any of them is a defect this spec exists to prevent:

1. **The state machine** and every `setState` transition (§2.3).
2. **The saving tick loop** (`m_tick`, 50 ms) and backstop accounting (`m_saveTicks`).
3. **`finishHarvest`** — empty-take handling, commit call, state restore.
4. **`commitTake`** — record build (all Brief 15 **K8** required fields), storage gate (`storageRefused`), sha256, `CaptureIndex::commitFile`, `writeClockAnchor`, first-use detection ("Saved to you only."), `refreshRecent()`.
5. **The index** — one `FileCaptureIndex`, one `index.json` (**K33**, Brief 18 **K14**). Kind is `row.kind`, a field (**K37**).
6. **Toast authoring** — every sentence set in C++ via `setToast` (K1). QML only renders.
7. **The refresh wire** — `refreshRecent` → `CaptureRecentModel` reset → `CaptureController::recentChanged` (`CaptureController.cpp:32–37`) → (a) the direct C++ connection in `app/SessionAttach.cpp:85–91` **(feat)** and (b) the AppFrame `Connections` block — kind-agnostic, fires for every committed kind.
8. **Log markers** — `capture committed / capture commit failed / capture take lost` ((feat) `CaptureSession.cpp:422, 601, 584, 718`) and the `commitFile refused/failed` legs (`CaptureIndex.cpp:550–600` **(feat)**). All kind-parameterized by `%s`, none kind-branched.
9. **The retry-policy hook pattern** — the session asks the source whether a rescue exists before aborting (§4.2). The hook is common; per-kind limits differ (§3.2).

### 3.2 Kind-specific — owned by tables or source implementations (Brief 15 **K34**: a medium is a table row)

| Concern | Owner | Law |
|---|---|---|
| Extension / MIME | `extFor` / `mimeFor`, `CaptureSession.cpp:30–46` | Already tables. New kinds add rows, not branches. |
| Backstop tick count | the pinned expression `m_saveKind == kPhoto ? 150 : 300` ((feat) `:552`) | The expression's shape is pinned by the post-save-empty verify (01-implement §Verify). If this wave moves it into a table, the move and the pin update travel in the same PR (§8 PR 2). |
| Rescue capability | `MediaSource::retryStill` default `false` ((feat) `CaptureSources.h:52`) | Optional-capability pattern: default means "abort as before" (§4.2). A future kind's rescue is a new default-false method, never a parameter blob. |
| Refusal wording | `"Need the camera"` / `"Need the mic"` branches (`CaptureSession.cpp:566–567`, `:630`, `:644`, `:487`) | May consolidate into a kind→sentence table in this wave (§8 PR 2); behavior byte-identical. |
| Harvest mechanics | `QtMediaSource::Impl` — JPEG q92 + EXIF in RAM; m4a temp + `LevelSink` meter; mp4 temp + poster + duration + clip cap + quality/codec choice (`QtMediaSource.cpp:151–371, 571–680`) | Stays the one thin wrapper (**K20**). FakeMediaSource mirrors the knobs, test seam only. |
| Voice transcript | `requestTranscript` post-commit (`CaptureSession.cpp:438–439`) | Voice-only by product decision (Brief 15 **K11**); lives in `commitTake`'s tail as the one allowed kind leg there. |
| Video commit metadata | poster / durationMs clamp / `tempPath` relocation (`CaptureSession.cpp:334–343, 397–409`) | Video-only legs inside `commitTake`, table-driven by `MediaTake` contents (a filled `tempPath` selects the path — not a `kind ==` test at the top of the branch). |
| QML gestures | CaptureBar hold/lock for voice; CameraView tap/hold shutter | Per-surface affordance; both funnel into the same singleton verbs. |

---

## 4. The post-save-empty fixes behind the seam, without a second path (must-define #3)

Each fix, the seam element that owns it, and the pin that keeps it single-path:

### 4.1 Toast render (`cameraToast`)
One property, `Capture.toast` (`CaptureController.h:23`), many surfaces: CaptureBar's `flash()` toast (`features/today/qml/CaptureBar.qml:40–52`, the Today surface that existed first) and CameraView's persistent `cameraToast` label ((feat) `CameraView.qml:54–65`, `objectName: "cameraToast"`). **No kind branch in QML; no literals; no third surface** without this spec's §2.4 table gaining a row. Pin: `client/tests/qml/tst_camera_view.qml` `test_toast_label_renders_capture_sentences` (landed, feat) — extended in this wave to iterate every sentence of the §2.5 table through a fake controller.

### 4.2 Still re-request (`retryStill`)
The rescue is a **seam capability, not a second capture path**: `MediaSource::retryStill()` default `false` ((feat) `CaptureSources.h:49–52`); `QtMediaSource` implements it only while a take is parked, unharvested, on a still-active camera — it re-issues `imageCapture->capture()` on the same impl and never aborts, resets, or harvests empty ((feat) `QtMediaSource.cpp:818–832`); `FakeMediaSource` mirrors it with test knobs (`setRescueDelivers`/`setRescueStalls`/`rescues()`). Session-side, the policy is one branch in the existing backstop: one-shot `m_stillRetried`, counter reset, then abort exactly as before ((feat) `CaptureSession.cpp:559–565`). The re-requested frame re-enters the **same** parked-take harvest loop — `pendingStop` never cleared, `takePending` still the only pull. Pins already landed: `stalledStillRescueReRequestsAndCommits`, `stalledStillRescueStallsAgainAborts` (`tst_capture_photo.cpp`), `stillRescueReRequestsOnTheLiveCamera` (`tst_qt_capture_sources.cpp`). This wave adds: a session test that a kind whose source answers `false` (video, voice, or default impl) aborts byte-identically to pre-fix behavior.

### 4.3 Commit-failure wording + logs
`"Could not save"` with the `kFull` suppression rule is set in **`finishHarvest`'s common commit-failure leg** and `takePhoto`'s synchronous leg ((feat) `CaptureSession.cpp:601–607, 718–721`) — both all-kind paths. Success (`capture committed kind=…`), loss (`capture take lost`), and the `commitFile` legs are likewise common. **Pin that it is not photo-only:** a voice-take commit-failure test (fake source delivers, index refuses) must see state restore + "Could not save" + the `capture commit failed kind=voice` marker. This test is the wave's proof there is no second path.

### 4.4 `recentChanged` → Memories direct wire
`pointMemoriesAt` connects `CaptureController::recentChanged` → `g_memories->refresh()` in C++, disconnected on null-session and re-pointed on re-attach ((feat) `app/SessionAttach.cpp:26, 70–71, 85–91`); the AppFrame `Connections` block stays as the second, QML-side path. Kind-agnostic by construction (it fires on model changes from `refreshRecent`, which `commitTake` calls for every kind). Pin: `memoriesRefreshesOnRecentChangedWithoutQml` (`app/tests/tst_session_attach.cpp`, landed) — extended this wave to cover a **voice** commit refreshing Memories without a tab switch.

### 4.5 `commitFile` early-failure logging
Index-level, kind-agnostic ((feat) `CaptureIndex.cpp:550–600`). No seam change; listed here because the survey (§B.2) named the silent blocked-index case as the killer this wave must keep visible.

### 4.6 Named asymmetry kept honest: dismiss during saving is photo-only
`closeCamera`'s saving branch ((feat) `:645`, the #101 fix) dismisses a parked **photo** take ("Capture discarded"); video/voice finalization still refuses close. That is a product asymmetry with a rationale (recorder finalize is destructive to interrupt), not a seam accident — but it must be written down as chosen. **Open to Kelby** (§7): whether video gets dismiss-during-finalize. Until he rules, no code changes here and the seam doc records the asymmetry as deliberate.

---

## 5. Non-goals (must-define #4)

- **No MediaStore / gallery export.** Survey §A.8/§B.6: no MediaStore writer exists anywhere, rows are `backup=local_only` (Brief 15 **K13**), and Android-Photos absence is by design. A gallery-insert seam is a separate product decision wave, never folded into this one.
- **No new network sync.** `tp_forbid_network` holds on the core libraries; the only channel stays the GET-only memories descriptor (Brief 18 **K6/K7**). The seam touches zero transport.
- **No Spark model changes.** No `assigned_model`/`prefer` edits, no model switches — standing hard lock.
- **No second capture stack, index, or per-medium library.** One `MediaSource`, one `CaptureIndex`, one `CaptureController` (**K20/K33/K34**; Brief 18 **K14/K20**). A fourth media type is a `MediaKind` row + table rows + a source-impl section, never a target.
- **No import-path changes.** `MediaImport` ingest is the `imported` class with its own deliberately separate path (**K37**); the seam covers `app_capture` only.
- **No permission-consent work.** The OS-prompt-before-refusal item stays the capture-v2 spec's PR 1; `permitted()` semantics untouched here.
- **No new QML capture surface** and no Destinations tab (**K17**); the take row and CaptureBar route to the one host as already built.
- **No backstop-window retuning.** Durations (7.5 s / 15 s) were device-verified by the post-capture-hang wave; this wave moves ownership, not numbers.
- **No performance work on the double ledger rewrite** per commit (survey §A.6) — real, named, and out of scope.

---

## 6. Done-when, verify plan, risks (must-define #5)

### 6.1 Done-when checklist (testable)

- [ ] `CaptureSources.h` documents the three lifecycle phases (§2.1) on `MediaSource`, and the parking contract (false ≠ refused) is written where `captureStill`/`stop` are declared.
- [ ] §2.5's lifecycle table exists in the tree (spec header comment or wiki copy referenced from `CaptureSources.h`), and `extFor`/`mimeFor`/refusal wording/backstop limit are reachable from one kind-table location (§3.2, §8 PR 2).
- [ ] Every commit-failure leg produces "Could not save" for **all** kinds — pinned by the new voice commit-failure test (§4.3).
- [ ] `retryStill` semantics pinned: default-false sources abort identically to pre-fix behavior (new session test, §4.2); the landed rescue tests stay green.
- [ ] The pinned backstop expression survives or its table move lands with the pin update in one PR (§3.2).
- [ ] Voice commit refreshes Memories with no tab switch and no QML delegate alive (extends `tst_session_attach.cpp`, §4.4).
- [ ] `cameraToast` renders every sentence of the §2.5 outcome table; QML toast-literal sweep clean; CaptureBar `flash` unchanged.
- [ ] No kind branch added to the common spine items of §3.1 (code review check + the tests above are the enforcement).
- [ ] `tst_capture_photo`, `tst_capture_session`, `tst_capture_video`, `tst_capture_voice`, `tst_qt_capture_sources`, `tst_capture_index`, `tst_memories_view_model`, `tst_session_attach`, `tst_qml_client` all green; `all_qmllint` exit 0; the known base failures (`tst_artwork_pipeline_log`, `tst_qml_today`) reproduce identically on the untouched base commit, as the post-save-empty wave recorded.

### 6.2 Verify plan

1. **Local offscreen (Linux, Qt 6.11, Release):** full `ctest` per §6.1; touched binaries named and counted as 01-implement did. Red-first: the two new tests (voice commit-failure, default-false rescue abort) must fail before their seam moves.
2. **Static gates:** `verify-ui.ps1` on the dev machine — multimedia-scope allowlist untouched (`client/capture/` + `client/qml/capture/` only, **K27**), no-network tokens clean, no QML toast literals, capture-monotonic clean, and the pinned wait expression checked wherever it lives after PR 2.
3. **Device shutter path (Kelby, channel build from the implement branch):** for each kind — photo shutter, video start/stop, hold-to-talk — expect the rendered sentence in the viewfinder chrome, thumbnail/row in Memories with no restart, and the logcat verdict: `capture committed kind=… id=… path=… bytes=…` on success; `capture commit failed …` + a named `commitFile` leg on write failure; `capture take lost kind=… timedOut=…` after a second stall. CameraView Close tappable through every saving window; "Capture discarded" still renders on photo dismiss.

### 6.3 Risks

| Risk | Severity | Control |
|---|---|---|
| Implement rebases on the stale docs branch and "fixes" already-fixed code (re-introduces the 7.5 s single backstop, un-renders toasts) | High | §0.2 rebasing law + §6.1 checklist re-runs the landed post-save-empty tests first |
| Table refactor of the pinned expression breaks the backstop silently | Medium | Expression move and pin update in one PR; `tst_capture_session` backstop tests red-first |
| "Could not save" generalization changes a photo-specific behavior someone pinned | Low | Suppression rule (`kFull` stays silent-winner) unchanged; new test is additive |
| Rescue-hook pattern invites speculative rescue methods for video/voice | Low | §4.2 law: rescue exists only where a source capability exists; default false; no method without a failing-behavior test |
| Dismiss-during-saving asymmetry "unified" without a Kelby ruling | Medium | §4.6: recorded as deliberate; changing it is an open decision, not a refactor |

---

## 7. Open Kelby decisions (do not invent policy)

1. **Dismiss during video/voice finalization.** Photo-only today (§4.6). If he wants Close to discard a finalizing clip or voice take, that is a small product change on the same seam — his call, not derived.
2. **Whether the §2.5 lifecycle table lives as a header comment, a `docs/` page, or both.** The contract is fixed either way; only its home is open.

Everything else in this spec is law, not proposal: the phase grouping, commit-off-the-source, the common spine, the table ownership, and all five §4 pins.

---

## 8. Suggested PR stack (must-define #6 — small PRs, plans only)

Each PR lands green and shippable alone, on top of `feat/awt-memories-post-save-empty` (§0.2).

| PR | Focus | Closes |
|---|---|---|
| 1 | **Absorb + document.** Rebase the wave branch on the post-save-empty tip; write the lifecycle-phase comments on `MediaSource` (§2.1) and add the §2.5 table where §7.2 puts it. Zero behavior change; full capture suite green unchanged. | The seam exists on paper where the code can see it. |
| 2 | **One kind table.** Consolidate `extFor`/`mimeFor`, the refusal-wording branches, and the backstop limit into one kind-table location (§3.2); move the pinned expression with its pin update in the same PR. Byte-identical outcomes, proven by the existing suite plus the new voice commit-failure test (red-first). | Must-define #2: common vs kind-specific is structural, not tribal. |
| 3 | **Rescue-hook semantics pinned.** Session test that a default-false source aborts identically to pre-fix (§4.2); QtMediaSource rescue test extended to pin "never aborts/resets/harvests the parked take" for the second-stall path. | Must-define #3 for the re-request fix. |
| 4 | **QML boundary pins.** `cameraToast` iterates every §2.5 sentence; CaptureBar `flash` regression test untouched-verified; QML literal sweep; voice-commit-refreshes-Memories test in `tst_session_attach` (§4.4). | Must-define #3 for toast render + memories wire. |
| 5 | **Device shutter pass + report.** §6.2 step 3 script on the physical phone, all three kinds; logcat verdict per outcome; the wave report records the §4.6 asymmetry as confirmed-deliberate or re-opens §7.1. | Done-when device items; the survey's "verdict from logcat" discipline carried forward. |

---

## 9. Coverage of the prompt's must-define items

1. **Shared seam / interface, one lifecycle, explicit `MediaKind`** — §2 (enum already at `CaptureSources.h:20`; phases, parking contract, kind table).
2. **Common vs kind-specific** — §3, with the enforcement law (K34) and the one-allowed kind leg in `commitTake`.
3. **Post-save-empty fixes behind the seam** — §4, each fix mapped to its owner with its landed or new pin.
4. **Non-goals** — §5 (MediaStore export, network sync, Spark models all named first).
5. **Done-when + verify + risks** — §6.
6. **Suggested PR stack** — §8.

## Hard locks respected

Live house evidence wins (all cites measured from refs named in §0; the missing brief is recorded absent, not reconstructed); no Spark model switches; no `assigned_model`/`prefer` edits; TripPlanner only; spec only — no product code, no branch, no push, no publish.

FL_AWT_MEDIA_SEAM_SPEC_DONE

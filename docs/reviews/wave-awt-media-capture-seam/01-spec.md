# wave-awt-media-capture-seam - 01 spec: the shared media capture seam (picture / video / voice)

**Hand rewrite (Cody desk, 2026-09-24 ~23:30 PT)** — closes adversarial majors M1–M6 from `02-spec-review-r1.md`. Door fix-r1/r2/r3 were no-ops; this file must differ in SHA256 from `01-spec-pre-fix-r3.md` (baseline `3933C224434133319489EE9B6804B89157D29F4A9522CFE9B0E8F7BEB328C95F`). Pre-rewrite backup kept at `01-spec-pre-fix-r3.md`.

## Change log (M1–M6)

- **M1:** §3.2 inventories every kind leg on the common spine (L1-L10) with owner / allowed-or-migrate. Hand-r2 narrowed residual closed here: L7-L10 cover `commitTake` videoPath (:326) + video duration/poster (:398-409), success-sentence chain (:434-438), `finishHarvest` cameraKind (:580), and `closeCamera` photo-only saving discard (:645). §3.2b video-commit law now cites L3+L7 (not L3 alone). End-state sentence lists all post-PR-2 intentional legs. Rescue `kPhoto` session guard still migrates to capability-only in PR 2 (L2).
- **M2:** §6.2 red-first for pin tests is mutation-based (break then restore), not "fail against feat base."
- **M3:** §2.1 parking has three outcomes; new §2.6 harvest/commit failure truth table + §6.1 done-when items.
- **M4:** §2.5 + §4.6/§4.7 document mid-**recording** Close (video silent discard today; voice silent refuse); §7 open decision; device pass covers recording Close.
- **M5:** §6.1 gains device-pass, rebase re-measure, falsifiable kind-table artifact, and wave-report asymmetry owner; §8 PR 5 closes those named checkboxes only.
- **M6:** §5 + §2.1: fourth kind may require a new default-false `MediaSource` verb (`retryStill` precedent); phase-comment entry rule for new methods; "table rows only" claim removed.

---

## 0. Measurement basis (what this document was measured against, honestly)

Measured against working-tree TripPlanner and `feat/awt-memories-post-save-empty` (PR #102 tip `5ab15c3f` / implement tip recorded in prior reviews). Cites that say **(feat)** mean that branch. `00-brief.md` exists in the wave folder as of this rewrite. Line numbers drift; prefer symbol names over absolute lines when implementing.

### 0.2 Rebase law

Every implement measurement and code edit for this wave starts on a branch rebased onto the landed `feat/awt-memories-post-save-empty` tip (or master once that PR merges). Re-run the landed post-save-empty capture tests green **before** any seam edit. Do not "fix" behavior that branch already owns.

---

## 1. Problem / why now

Memories capture already has one `MediaSource` / `CaptureSession` / `CaptureIndex` path for photo, video, and voice. Post-save-empty made picture outcomes observable and rescued stalled stills — still as kind-special cases living on the shared spine. Kelby asked overnight for a **shared modular seam** so picture / video / voice are adapters behind one contract, without a second stack. This spec is that contract. Picture lands against it first; video and voice follow as adapters on the same seam.

---

## 2. The seam contract (must-define #1)

### 2.1 C++ boundary - `MediaSource` ends at harvest; commit is never on the source

`MediaSource` (`client/capture/CaptureSources.h`) stays the one sensor seam (Brief 15 **K4**, **K20**, **K34**). Methods group into three lifecycle phases. That grouping is law, not only a comment:

| Phase | `MediaSource` methods | Contract |
|---|---|---|
| **arm** | `permitted(kind)`, `start(kind)`, `setVideoOutput`, `setQuality` | `start` arms hardware for the kind. Camera kinds share one preview impl. Voice arms fresh per take. |
| **capture / record** | `captureStill(take)` (photo), `stop(take)` (voice/video), `level()`, `sample()` | **Parking contract (three outcomes):** (1) return `true` — finished synchronously (rare); (2) return `false` **and** `pendingStop()==true` — parked, session waits on the tick; (3) return `false` **and** `pendingStop()==false` — **plain refusal** (recorder never opened, camera died before park). Session MUST distinguish (2) vs (3) via `pendingStop()`, never by return value alone. Outcome for (3): restore prior state, set a C++ toast sentence, emit `capture take refused kind=.` log marker — take never enters `saving`. |
| **harvest** | `pendingStop()`, `takePending(take)`, `abort()`, `retryStill()` | `takePending` pulls finished `MediaTake` and clears the park. `abort` discards. `retryStill` is optional rescue (default `false`) — §4.2. |

**Entry rule for new verbs:** a new `MediaSource` method must declare its phase in the class comment **and** land with a default that preserves prior behavior for kinds that do not implement it (default-false / no-op). Methods must not land outside the three phases. Capability additions follow the `retryStill` pattern (M6), not "table row only."

**`commit` has no `MediaSource` method and must never gain one.** Commit belongs to `CaptureSession` → `CaptureIndex`. `commitTake` is the only `CaptureRecord` builder; `FileCaptureIndex::commitFile` is the only writer of media bytes + index row + clock observation.

### 2.2 The kind payload - `MediaTake`

`MediaTake` is the kind-agnostic hand-off: `bytes` (voice, photo), `tempPath` (video), `poster` + `durationMs` + `clipCapped` (video/voice metadata). One struct, no per-kind take types (**K37**).

### 2.3 Session-side lifecycle - one state machine, one tick, one commit

`CaptureSession` owns the shared spine. States: `idle / recording / preview / saving / denied / full`. Flow:

```
arm → capture/record → park (saving + tick) → harvest → commit → outcome toast + refreshRecent
```

One tick loop for all kinds. One `finishHarvest`. Backstop is one branch with per-kind limits from the kind table (§3.2).

### 2.4 QML boundary

`CaptureController` is QML singleton `Capture`. QML never sees `MediaKind`; it sees `mode` + gestures. Verbs: `startVoice` / `stopVoice` / `takePhoto` / `startVideo` / `stopVideo` / `openCamera` / `closeCamera`. QML reads `state`, `toast`, `level`, `clipRemainS`, `voiceLocked`, `cameraOpen`, `mode`, `quality`. Every toast sentence authored in C++ only.

### 2.5 Lifecycle by kind - the table that is the seam

| | **Photo** | **Video** | **Voice** |
|---|---|---|---|
| arm | `openCamera` → `start(Photo)`, preview persists | same preview; `startVideo` adds recorder | `startVoice` arms mic + recorder fresh |
| capture/record | `takePhoto` → `captureStill` parks | recorder runs; 180 s auto-stop | hold-to-talk; `lockVoice` |
| park trigger | `pendingStop` at capture; callbacks resolve | `stopVideo` parks until StoppedState | `stopVoice` sync or park |
| harvest | JPEG bytes in RAM (q92 + EXIF) | mp4 tempPath + poster | m4a bytes; temp removed |
| commit | `image/jpeg` / `.jpg` | `.mp4` + poster + duration clamp ≤ 180000 + relocate | `.m4a`; transcript post-commit |
| backstop | 150 ticks (7.5 s) + one `retryStill` | 300 ticks (15 s) | 300 ticks (15 s) |
| outcome sentences | "Photo saved" / "Camera stalled" / "Could not save" / "Capture discarded" | "Video saved" / "Clip limit 3 min" / "Could not save" | "Voice saved" / "Could not save" |
| after-save | back to `preview` if camera open | back to `preview` if camera open | back to `idle` |
| **Close during saving** | discard take + "Capture discarded" | refuse close (finalizing) | refuse close (finalizing) |
| **Close during recording** | n/a (not recording) | **today: abort + discard, no sentence** (deliberate until §7) | **today: silent refuse** (no camera; return) |

### 2.6 Harvest / commit failure truth table (M3)

Every failure leg must leave a visible sentence and/or log marker; a take must not vanish into empty Memories silently.

| Failure | Session behavior | Sentence | Log |
|---|---|---|---|
| Park refusal (§2.1 outcome 3) | no `saving`; restore prior state | kind refusal / "Could not start" | `capture take refused kind=.` |
| `takePending` empty after park resolved | `finishHarvest` empty-take path | timed-out photo → "Camera stalled"; else existing empty wording | `capture take lost kind=. timedOut=.` |
| Empty video poster | commit row with empty poster **allowed** only if bytes/tempPath present; else treat as commit failure | "Could not save" if no media payload | `capture commit failed` + reason |
| `durationMs == 0` on video with valid file | commit with measured duration from file probe if possible; else clamp path still runs; do not invent length | success sentences unchanged | warn if probed |
| EXIF splice failure | commit JPEG bytes without EXIF rather than drop the take | success | `capture exif splice failed; committing raw` |
| `tempPath` relocate failure mid-`commitTake` | fail commit; best-effort delete orphan temp | "Could not save" | `capture commit failed` + relocate reason |
| `commitFile` partial (bytes vs index vs clock) | existing rollback; surface "Could not save" | "Could not save" | existing `commitFile` markers |

Done-when: one automated test per table row that asserts the take never disappears without a sentence (§6.1).

---

## 3. What stays common vs what is kind-specific (must-define #2)

### 3.1 Common spine - one path; kind legs only as enumerated in §3.2

These belong to exactly one implementation; a *new* undeclared kind branch here is a defect:

1. State machine and every `setState` transition.
2. Saving tick loop and backstop accounting.
3. `finishHarvest` — empty-take handling, commit call, state restore.
4. `commitTake` — record build, storage gate, sha256, `commitFile`, clock anchor, first-use toast, `refreshRecent()`.
5. One `FileCaptureIndex` / `index.json`.
6. Toast authoring in C++ only.
7. Refresh wire: `recentChanged` → SessionAttach C++ + AppFrame Connections.
8. Log markers parameterized by `%s` kind, not branched.
9. Retry-policy **hook**: session asks the source whether a rescue exists before aborting (§4.2). Per-kind *limits* differ via the kind table.

### 3.2 Kind-leg inventory on the spine (M1) — exhaustive

Every `kind ==` / kind-shaped branch that today sits on the common spine is listed below (L1-L10). No "one allowed leg" fiction. Measurement basis: `feat/awt-memories-post-save-empty` tip `5ab15c3f` `CaptureSession.cpp`.

| # | Location (feat) | Kind shape today | Owner | Law this wave |
|---|---|---|---|---|
| L1 | `finishHarvest` timed-out toast: photo-only "Camera stalled" | `kPhoto` | outcome table / kind→sentence | **Allowed** as table row (PR 2 moves wording into kind-sentence table). |
| L2 | `onCaptureTick` rescue: `m_saveKind == kPhoto && retryStill()` | session-side `kPhoto` guard | rescue capability | **Migrate in PR 2:** drop session `kPhoto` test; call `retryStill()` for all kinds; non-photo sources keep default `false` (capability already encodes photo-only). `m_stillRetried` stays session one-shot for whatever kind answered true. |
| L3 | `commitTake` clip-limit toast: `kind == kVideo && (clipCapped || m_clipAutoStopped)` (~:432) | `kVideo` | video metadata / `MediaTake` | **Migrate in PR 2:** select by `take.clipCapped` / session auto-stop flag without top-level `kind ==` (filled video fields), matching existing tempPath law. Scope is **toast only** - not the whole `commitTake` video selection (see L7). |
| L4 | `commitTake` `requestTranscript` | voice | Brief 15 **K11** | **Allowed** - product voice-only; stays the explicit voice post-commit leg. |
| L5 | Backstop limit expression `m_saveKind == kPhoto ? 150 : 300` | photo vs other | kind table | **Migrate in PR 2** with pin update (already planned). |
| L6 | Refusal wording camera vs mic | kind | kind→sentence table | **Migrate in PR 2** (byte-identical). |
| L7 | `commitTake` video path + metadata: `kind == kVideo` for `videoPath` (~:326) and duration/poster clamp (~:398-409) | `kVideo` | `MediaTake` fields / kind table | **Migrate in PR 2:** drive path selection and duration/poster from filled `MediaTake` / tempPath (same field-driven law as L3 toast). L3 does **not** deliver this; L7 is the owning migration. |
| L8 | `commitTake` success-sentence chain (~:434-438): `kVoice` → "Voice saved", `kPhoto` → "Photo saved", else → "Video saved" | all kinds | kind→sentence table | **Migrate in PR 2:** whole outcome chain becomes kind-sentence table lookup (not L1/L6 only). L3 clip-limit toast is adjacent but separate. |
| L9 | `finishHarvest` `cameraKind = (kind == kPhoto || kind == kVideo)` (~:580) driving state restore / empty-take preview vs denied | camera vs voice | kind table / lifecycle | **Migrate in PR 2:** replace with kind-table `isCameraKind` (or equivalent) used for `back` state and empty-take UI; L6 still owns refusal *wording* only. |
| L10 | `closeCamera` photo-only discard while `kSaving`: `m_saveKind == kPhoto` (~:645) → "Capture discarded" | `kPhoto` | deliberate per §4.6 / §2.5 | **Allowed** - deliberate asymmetry (video/voice refuse close while finalizing). Inventory row points at §4.6 rationale; §7 if Kelby wants change. |

**After PR 2 end-state (intentional raw / table-backed legs on the spine):**
- **L4** remains an explicit voice post-commit call (`requestTranscript`).
- **L10** remains the deliberate photo-only saving-dismiss branch (until §7 changes it).
- **L1 / L6 / L8** become kind-sentence table lookups (no raw `kind ==` for those wordings).
- **L3 / L7 / L9 / L2 / L5** are migrated off raw session `kind ==` onto fields / capabilities / kind-table accessors as named above.

Review checkbox: no *new* raw spine `kind ==` outside this inventory without a wave amend. The static check fails on **new** legs; L1-L10 are the blessed set.

### 3.2b Kind-specific owners (tables / source impl)

| Concern | Owner | Law |
|---|---|---|
| Extension / MIME | `extFor` / `mimeFor` | New kinds add rows. |
| Backstop ticks | kind table (after PR 2) | Numbers unchanged (7.5 s / 15 s). |
| Rescue capability | `MediaSource::retryStill` default `false` | Optional capability; new rescues = new default-false methods (M6). |
| Harvest mechanics | `QtMediaSource::Impl` | One thin wrapper (**K20**). |
| Video commit metadata | `MediaTake` fields | Field-driven, not `kind ==`, after **L3 + L7** migrations (L3 = clip-limit toast only; L7 = `videoPath` + duration/poster). |
| QML gestures | CaptureBar / CameraView | Funnel into singleton verbs. |

---

## 4. Post-save-empty fixes behind the seam (must-define #3)

### 4.1 Toast render (`cameraToast`)
One property `Capture.toast`; CaptureBar `flash` + CameraView `cameraToast`. No kind branch in QML; no literals.

### 4.2 Still re-request (`retryStill`)
Seam capability, not a second path. Default `false`. Session asks source before abort; after L2 migration, no session `kPhoto` guard. Pins: landed rescue tests + new session test that default-false sources abort identically (mutation-red per §6.2).

### 4.3 Commit-failure wording + logs
`"Could not save"` on common commit-failure legs for **all** kinds. Pin with voice commit-failure test (mutation-red).

### 4.4 `recentChanged` → Memories direct wire
SessionAttach C++ connection; kind-agnostic. Extend pin to voice commit.

### 4.5 `commitFile` early-failure logging
Index-level, kind-agnostic. Keep visible.

### 4.6 Dismiss during **saving** (photo-only discard)
Photo: "Capture discarded". Video/voice: refuse close while finalizing. Deliberate; §7 if Kelby wants change. Record confirmation in wave report (PR 5 deliverable), not only this spec.

### 4.7 Close during **recording** (M4)
Feat `closeCamera` already: video mid-clip → `abort()`, discard, idle, **no sentence**; voice mid-recording → silent return. This **is** seam behavior and belongs in §2.5. Until §7 rules otherwise: keep behavior; add explicit outcome rows; device pass must exercise Close mid-recording for video and voice; prefer adding a C++ sentence for video discard in a follow-on only if Kelby chooses (do not invent tonight).

---

## 5. Non-goals (must-define #4)

- No MediaStore / gallery export.
- No new network sync / `tp_forbid_network` intact.
- No Spark model / `assigned_model` / `prefer` changes.
- **No second capture stack.** One `MediaSource`, one index, one controller. A fourth media type adds: `MediaKind` row, kind-table rows, source-impl section, **and** any new default-false `MediaSource` verbs its capture shape requires (`retryStill` precedent). It is never a parallel target/stack. (Closes M6 contradiction.)
- No import-path / MediaImport changes.
- No permission-consent redesign.
- No new QML capture surface.
- No backstop duration retuning.
- No double-ledger rewrite performance work.

---

## 6. Done-when, verify plan, risks (must-define #5)

### 6.1 Done-when checklist (testable)

- [ ] Branch rebased onto post-save-empty tip; landed post-save-empty capture tests re-measured green **before** seam edits (§0.2).
- [ ] `CaptureSources.h` documents three phases + three-outcome parking + new-verb entry rule (§2.1).
- [ ] Kind-table artifact named in tree: `client/capture/CaptureKindTable.h` (or equivalent header/namespace) owning ext/mime/refusal/backstop/sentence lookups; `verify-ui.ps1` (or equivalent static check) fails if a new raw spine `kind ==` appears outside §3.2 inventory comments.
- [ ] §3.2 L2/L3/L5/L6/L7/L8/L9 migrations landed or explicitly deferred with inventory rows still accurate.
- [ ] §2.6 failure-table legs each have a test asserting non-silent outcome.
- [ ] Commit-failure "Could not save" for all kinds — voice pin test (mutation-red).
- [ ] `retryStill` default-false abort pin (mutation-red); landed rescue tests green.
- [ ] Voice commit refreshes Memories without QML Connections.
- [ ] `cameraToast` covers §2.5 outcome sentences; QML literal sweep clean.
- [ ] §2.5 recording-Close rows documented; wave report (PR 5) records saving + recording asymmetries as deliberate or points at §7.
- [ ] **Device pass** (§6.2 step 3) completed for photo, video, voice — including Close-during-saving and Close-during-recording — with logcat verdicts.
- [ ] Named ctest binaries green; `all_qmllint` exit 0; known base failures reproduce on untouched base.

### 6.2 Verify plan

1. **Local offscreen:** full `ctest` per §6.1. **Pin-test red protocol (M2):** for voice commit-failure and default-false rescue tests — write the test, deliberately mutate production (e.g. make commit-failure toast photo-only; force rescue branch to ignore default-false) and show the new test goes red, then revert the mutation. Do **not** require the pin test to fail against unmodified feat (behavior already present).
2. **Static gates:** `verify-ui.ps1` on Dad; multimedia-scope allowlist; no-network; no QML toast literals; kind-table check.
3. **Device (Kelby):** photo shutter, video start/stop, hold-to-talk; Close during saving; Close during recording (video + voice). Logcat: `capture committed` / `capture commit failed` / `capture take lost` / `capture take refused` as applicable.

### 6.3 Risks

| Risk | Severity | Control |
|---|---|---|
| Rebase on stale base re-breaks post-save-empty | High | §0.2 + §6.1 first checkbox |
| Table move breaks backstop | Medium | Same-PR pin update |
| L2 migration changes rescue timing | Medium | Existing rescue tests + default-false pin |
| Recording-Close "fixed" without Kelby | Medium | §4.7 / §7 — document only tonight |
| Fourth-kind adds a parallel stack | High | §5 + new-verb entry rule |

---

## 7. Open Kelby decisions (do not invent policy)

1. Dismiss during video/voice **finalization** (saving) — photo-only today (§4.6).
2. Video Close mid-**recording**: keep silent discard, or add "Capture discarded" / keep-clip — §4.7.
3. Voice Close mid-recording: keep silent refuse, or show a sentence.
4. Where the §2.5 table lives long-term (header vs docs page vs both).

---

## 8. Suggested PR stack (must-define #6)

Each PR green alone, on top of post-save-empty (§0.2).

| PR | Focus | Closes §6.1 items |
|---|---|---|
| 1 | Absorb + document phases/parking/entry rule on `MediaSource`; zero behavior change | docs/phases checkboxes |
| 2 | Kind table + L2/L3/L5/L6/L7/L8/L9 migrations; L10 stays allowed; pinned expression move | kind-table artifact; inventory migrations |
| 3 | Rescue-hook + failure-table tests (mutation-red pins) | §2.6 tests; retryStill pin |
| 4 | QML toast + Memories voice refresh pins | toast / SessionAttach items |
| 5 | Device shutter + recording-Close pass; wave report records §4.6/§4.7 asymmetries | **device-pass checkbox** + asymmetry report owner |

PR 5 must not claim checkboxes that §6.1 does not list.

---

## 9. Coverage of the prompt's must-define items

1. Shared seam / lifecycle / `MediaKind` — §2 (incl. parking trio, recording Close, failure table).
2. Common vs kind-specific — §3 + exhaustive inventory.
3. Post-save-empty behind the seam — §4.
4. Non-goals — §5 (incl. fourth-kind verb rule).
5. Done-when + verify + risks — §6 (mutation-red; device checkbox).
6. PR stack — §8 (honest closures).

## Hard locks respected

Evidence over vibes; no Spark model switches; no `assigned_model`/`prefer`; TripPlanner only; this rewrite is spec-only (no product code in this step). Hold draft PR #102 — no un-draft/merge/publish from this wave tick.

FL_AWT_MEDIA_SEAM_SPEC_M1_NARROW_PATCH
FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE
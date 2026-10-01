# wave-awt-media-capture-seam — 03 PR drafts

Basis: `01-spec.md` (hand rewrite + m1-narrow patch, sha256 `3d6a7a88…`), latest clearing review `02-spec-review-m1-narrow.md` (M1–M6 all CLOSED; spec cleared to advance to this stage), `00-brief.md`, and post-save PR context (#102 draft, tip `5ab15c3f`, mergeable_state unstable, HOLD publish/merge per overnight watch 23:46 PT).

**r2 revise (drafts-side only):** hand-cleared majors from `04-pr-review-r1.md` / job `j_01M3BTCN00V35AAGG8GH943EAP`. P1 (refusal-marker owner + outcome-3 `kDenied` pin) and P2 (video/voice backstop after L2 + :184–185 message + real pin string) closed here. Nits 1–6 swept. Spec `01-spec.md` is **not** reopened — drafts decide the tip-faithful pins so implementer has one decision. Do not File Door 03-pr-drafts-r2; next gate is `04-pr-review-r2`.

**r3 revise (drafts-side only):** clearing review `04-pr-review-r2.md` / job `j_01M3BWANQ7K7B9YBESEQFJW99H`. **P3 closed here** — §2.6 row 5 marker `capture exif splice failed; committing raw` owned by **PR 3** (emission + session-side path so the pin is satisfiable; **not** deferred to PR 6; **not** source-side silent-only). P1/P2 closures survive verbatim. Two r2 nits swept opportunistically (named stop-refusal marker tests; PR 3 branch title). Spec `01-spec.md` stays **CLOSED** / unread-to-edit. Do not File Door 03-pr-drafts-r3; next gate is `04-pr-review-r3`.

## 0. Standing laws every PR inherits

- **Rebase law (§0.2):** every PR branches off `feat/awt-memories-post-save-empty` @ `5ab15c3f` (rebase onto master the moment #102 merges). Landed post-save capture tests re-run green **before** any seam edit on that branch. Do not "fix" behavior that branch owns.
- **No second stack (§5):** one `MediaSource`, one `CaptureSession` spine, one `FileCaptureIndex`/`index.json`, one `Capture` singleton. "Adapter" here means **kind-table rows + `QtMediaSource::Impl` section + default-false capability verbs behind the one seam** — never per-kind classes, targets, or parallel paths (K20/K37). A fourth kind adds table rows and entry-rule verbs only.
- **Green alone:** each PR builds and passes the named suites on top of the previous PR; sentences that migrate (L6) move byte-identical.
- **Static gate:** `tools/verify-ui.ps1` runs on Dad for every PR; the kind-table check from PR 2 onward fails on any **new** raw spine `kind ==` outside the inventory comments. **Post-PR-2 blessed set** = the **L1-folded / L4 / L10** inventory comments still present on the spine (not an "L1–L10" blanket — L2/L3/L5–L9 legs are deleted by the migrations themselves).
- **Commit style** follows the tree (lowercase wave prefix): `awt capture seam: …`.

## 1. Draft-PR mechanics decision (prompt condition)

**Drafts-on-disk now; GitHub draft PRs opened per-PR at 05-implement.** The project does use a draft-PR workflow for waves (#102 proves it), but this wave has no branches yet — wave order puts branch/PR creation in 05-implement, and the hard locks hold #102 as draft with no publish/un-draft this tick. Opening empty PRs ahead of code would create dead branches before 04-pr-review has even vetted this breakdown. So: this file is the stack contract; when 05-implement lands each branch it opens the matching draft PR (same flow as #102: draft → review → Dad verify-ui → Kelby device pass → un-draft only when clear). (`gh` is also not installed on this Linux box; PR ops happen from the Windows desk.)

## 2. Stack order (this wave — seam + picture-first hardening)

| # | Branch | Title | Base |
|---|---|---|---|
| 1 | `feat/awt-capture-seam-1-phases` | `awt capture seam: document MediaSource phases, parking trio, verb entry rule` | post-save tip |
| 2 | `feat/awt-capture-seam-2-kind-table` | `awt capture seam: kind table owns kind legs (L2/L3/L5/L6/L7/L8/L9 migrations)` | PR 1 |
| 3 | `feat/awt-capture-seam-3-failure-pins` | `awt capture seam: failure-table + rescue pins, refusal + EXIF-splice markers, mutation-red` | PR 2 |
| 4 | `feat/awt-capture-seam-4-toast-refresh-pins` | `awt capture seam: cameraToast coverage + voice Memories refresh pin` | PR 3 |
| 5 | `feat/awt-capture-seam-5-device-report` | `awt capture seam: device pass + wave report asymmetries` | PR 4 |

Picture-first note: the red pins in PR 3 are picture's legs (still rescue, still refusal, still backstop); the table in PR 2 carries all three kinds from day one so video/voice never re-platform — their follow-on PRs (§4) add rows/pins behind the same seam, not structure.

### PR 1 — phases + parking + entry rule (docs-only, zero behavior change)

Closes §6.1 items 1–2 (rebase re-measure; `CaptureSources.h` phase docs).

- **Touches:**
  - `client/capture/CaptureSources.h` — `MediaSource` class comment gains the three-phase table (arm / capture-record / harvest) with the method grouping as law; the **three-outcome parking contract** (`true` = done; `false` + `pendingStop()` = parked, wait on tick; `false` + no pending = plain refusal → tip-faithful **`kDenied`** (see PR 3 pin below; "restore prior state" wording deferred this wave), C++ sentence, `capture take refused kind=…` marker, never enters `saving`); the **new-verb entry rule** (phase declared in comment, default-false/no-op default preserving prior behavior, `retryStill` as the capability precedent; methods never land outside the phases). `commit`-never-on-source noted.
  - `client/capture/CaptureSession.h` / `CaptureSession.cpp` — header comments cross-referencing the spine ownership (§3.1 items 1–9); comments only.
- **Test plan:** no new tests; full existing capture sweep green (`tst_capture_session`, `tst_capture_photo`, `tst_capture_video`, `tst_capture_voice`, `tst_capture_index`, `tst_capture_storage`, `tst_capture_controller`, `tst_qt_capture_sources`, `tst_capture_transcript`); `all_qmllint` exit 0; rebase re-measure recorded in PR body.

### PR 2 — kind table + inventory migrations (behavior-identical)

Closes §6.1 items 3–4 (kind-table artifact; L2/L3/L5/L6/L7/L8/L9 migrations). L10 stays allowed; L4 stays the explicit voice leg. **Behavior-identical claim intact** — no new log markers or state changes land here (refusal-marker emission is PR 3).

- **Touches:**
  - **new** `client/capture/CaptureKindTable.h` — header/namespace owning per-kind rows for `Voice/Photo/Video`: `extFor` / `mimeFor` (absorbing `extFor`/`mimeFor` rows), `backstopTicks` (150/300/300 — numbers unchanged), `refusalSentence` (camera vs mic wording, byte-identical), `successSentence`, `isCameraKind`.
  - `client/capture/CaptureSession.cpp` — migrations: **L2** drop the `m_saveKind == kPhoto` rescue guard, call `m_media->retryStill()` for all kinds (`m_stillRetried` stays the session one-shot; non-photo sources answer default-false); **L3** clip-limit toast selects by `take.clipCapped` / `m_clipAutoStopped` fields (toast only); **L5** backstop limit from `backstopTicks` (same-PR pin update); **L6** refusal wording via table (byte-identical); **L7** `videoPath` selection + duration/poster clamp driven by filled `MediaTake` (`tempPath`/`poster`/`durationMs`), not `kind ==`; **L8** whole success chain via `successSentence` lookup; **L9** `cameraKind` via `isCameraKind` for back-state + empty-take UI. Remaining legs L1 folds into the sentence table, L4 and L10 stay with inventory-row comments.
  - `client/tests/tst_capture_session.cpp` — move the source-text pin at :182 — measured string **`"m_saveKind == kPhoto ? 150 : 300"`** (not `"m_saveTicks < 300"`) — onto the kind-table expression; in the **same commit that drops the L2 guard**, update the :184–185 pin message from "the photo backstop must try one bounded re-request" to all-kind wording (session asks every kind; non-photo sources answer default-false); add inventory-marker assertions for the static check (new-`kind ==` detector's blessed comments).
  - `tools/verify-ui.ps1` — new check step: scan `CaptureSession.cpp` spine functions for raw `kind ==` outside `// seam-inventory L#` comments; fail on any row not in the **post-PR-2 blessed set** (L1-folded / L4 / L10 inventory comments). Seeded-fake-leg failure demo in the PR description must use a leg outside that set.
- **Test plan:** all capture suites green with byte-identical sentences and state flow (diff-verified toasts); rescue timing pinned by existing rescue tests; updated backstop pin **and** updated :184–185 message green; `verify-ui.ps1` green **with the new check active** (prove it fails on a seeded fake leg outside L1-folded/L4/L10 in the PR description); `all_qmllint` 0.

### PR 3 — failure truth table + rescue-hook pins (mutation-red) + refusal + EXIF-splice markers

Closes §6.1 items 5–7 (§2.6 row tests; voice commit-failure pin; `retryStill` default-false pin). Also lands FakeMediaSource parity's test home (r1 nit 5) and **owns the refusal-marker emission** (r1 P1) plus **video/voice stalled-take backstop pins** (r1 P2) plus **§2.6 row 5 EXIF-splice-failure marker** (r2 P3).

**P1 decisions (drafts pin; spec not reopened):**
- **Refusal-marker owner = PR 3.** Emit one `qWarning` with `capture take refused kind=…` on plain park refusal — outcome-3 legs (~`CaptureSession.cpp:712`) and the voice/video stop-refusal legs. Minimal production change; leaves PR 2's behavior-identical claim intact.
- **Outcome-3 state = `kDenied`.** Tip-faithful pin: tip unconditionally `setState(kDenied)` at `CaptureSession.cpp:712`. Spec's "restore prior state" wording is **deferred** this wave; implementer has one decision (`kDenied`), no amend of `01-spec.md`.

**P2 additions:**
- FakeMediaSource gains a knob so `retryStill` can answer `true` for a **non-photo** kind (today tip is photo-gated at `CaptureSources.h` ~:207).
- Named **video** and **voice** stalled-take tests assert: no still re-request after the all-kind ask, abort at backstop with §2.6 row-2 wording/marker (`capture take lost kind=… timedOut=…`).

**P3 decision (drafts pin; spec not reopened; NOT deferred to PR 6):**
- **EXIF-splice-failure marker owner = PR 3.** Spec §2.6 row 5 requires log marker `capture exif splice failed; committing raw`. Tip has **no** marker and no session-side splice handling; source-side `appendExifOrientation` / `encodeJpeg92` bad-prefix branch silently returns the JPEG unchanged (`QtMediaSource.cpp`). Silence is wrong; deferral to PR 6 is rejected.
- **Session-side path (required so the pin is satisfiable without a `QtMediaSource` production touch this wave):** on the photo commit path, before writing the take, detect an unsplicable / splice-failed payload (field/payload-driven — e.g. a take flag or fabricated bytes shape from the fake's "unsplicable EXIF" knob — never a raw spine `kind ==` that would trip the PR 2 static check). Emit one `qWarning("capture exif splice failed; committing raw")`, then commit the raw JPEG exactly as today's success path (sentence stays success / `capture committed`). Do **not** drop the take. Source-impl splice stays untouched this wave; the fake fabricates the failing **input**; the **session** owns the audible marker so PR 3's own EXIF pin goes green on the stacked tree.
- Named tests cover the marker half **and** the raw-commit half.

- **Touches:**
  - `client/capture/CaptureSession.cpp` — **production:** (1) emit `capture take refused kind=…` on outcome-3 / stop-refusal legs; keep tip `kDenied` (no prior-state restore this wave); (2) **P3:** session-side splice-failure path on photo commit — emit `capture exif splice failed; committing raw`, then commit raw JPEG (no take drop). Payload/field-driven; no new spine `kind ==`.
  - `client/capture/CaptureSources.h` — `FakeMediaSource` knobs only: refusal-outcome injection; knobs that fabricate failing **inputs** (unsplicable EXIF / splice-failed take shape, payload/`tempPath` that fails `commitFile`) — **never** a switch that reaches into session commit behavior (§2.1); **`retryStill` answers-true-for-non-photo** knob for P2 video/voice backstop rides. No other production behavior change on the fake. Fake does **not** emit the production splice marker — session does.
  - `client/tests/tst_capture_photo.cpp` — park-refusal outcome 3 (no `saving`, refusal sentence, `capture take refused` marker, state **`kDenied`**); **EXIF-splice failure:** raw-JPEG commit **+** `capture exif splice failed; committing raw` marker (P3); **default-false `retryStill` abort pin** (source that answers `false` aborts identically to today).
  - `client/tests/tst_capture_voice.cpp` — commit-failure `"Could not save"` pin (all-kind law); empty-`takePending` lost-take leg with `capture take lost kind=… timedOut=…`; **named voice stalled-take / backstop test** (P2): after L2 all-kind rescue, fake answers true once then stalls — assert no second still re-request path beyond the one-shot, abort at backstop with row-2 marker/wording; **named voice stop-refusal marker test** (r2 nit 1): assert `capture take refused` on the voice stop-refusal emission leg.
  - `client/tests/tst_capture_video.cpp` — empty poster with valid payload still commits; `durationMs == 0` probe-warn path; `tempPath` relocate failure → `"Could not save"` + orphan temp best-effort delete; **named video stalled-take / backstop test** (P2): same assertions as voice (no still re-request beyond one-shot; abort at backstop with `capture take lost kind=… timedOut=…`); **named video stop-refusal marker test** (r2 nit 1): assert `capture take refused` on the video stop-refusal emission leg.
  - `client/tests/tst_capture_session.cpp` — park-refusal → `kDenied` + refused marker; take-lost marker; any §2.6 rows not covered per-kind above.
- **§2.6 row → named-test mapping (auditable for §6.1 item 5):**
  | §2.6 row | Named test home |
  |---|---|
  | 1 Park refusal (outcome 3) | `tst_capture_photo` park-refusal + `tst_capture_session` park-refusal (`kDenied` + `capture take refused`); voice/video stop-refusal marker tests (r2 nit 1) |
  | 2 `takePending` empty / stalled | existing photo stall pins (`tst_capture_photo` ~:385/:425) + **new** video stalled-take + **new** voice stalled-take (P2) + `tst_capture_voice` empty-`takePending` lost-take |
  | 3 Empty video poster | `tst_capture_video` empty-poster-with-payload commits; failure half → `"Could not save"` |
  | 4 `durationMs == 0` | `tst_capture_video` probe-warn path |
  | 5 EXIF splice failure | `tst_capture_photo` raw-JPEG commit **+** `capture exif splice failed; committing raw` (PR 3 owns emission + session-side path) |
  | 6 `tempPath` relocate failure | `tst_capture_video` relocate-failure → `"Could not save"` + orphan delete |
  | 7 `commitFile` partial | existing `tst_capture_index` rollback suite (~:255–260); surface `"Could not save"` |
- **Test plan (mutation-red protocol, §6.2 step 1):** write the voice commit-failure pin, deliberately mutate production (make the failure toast photo-only) → pin goes red → revert; force the rescue branch to ignore default-false → abort pin red → revert; drop the refused-marker `qWarning` → photo park-refusal pin red → revert; break video/voice backstop abort → P2 pins red → revert; drop the EXIF-splice-failure `qWarning` (or skip the session-side path) → photo EXIF pin red → revert. Do **not** require these pins to fail against unmodified feat (behavior already present except the new markers). Show mutation runs in the PR body.

### PR 4 — cameraToast coverage + voice Memories refresh pin

Closes §6.1 items 8–9 (voice refresh without QML Connections; cameraToast covers §2.5 sentences, QML literal sweep clean).

- **Touches:**
  - `client/qml/capture/CameraView.qml` — only if the pin exposes a gap; `cameraToast` (`objectName: "cameraToast"`, `text: Capture.toast`) already landed on post-save; expected zero-diff.
  - `client/tests/tst_capture_controller.cpp` — toast-sentence pins walking §2.5 outcomes per kind (refusal / stalled / discarded / saved), all authored in C++. **Explicitly assert *no* toast** on the §2.5 / §4.7 recording-Close legs (video silent discard, voice silent refuse) — so a future sentence addition is a visible diff, not a silent omit.
  - `app/tests/tst_session_attach.cpp` — extend `memoriesRefreshesOnRecentChangedWithoutQml` with a **voice** commit → Memories refresh via the direct `SessionAttach.cpp` wire.
  - `app/SessionAttach.cpp` — expected zero-diff; touch only if the pin exposes a dedup/ordering gap (dual wire stays per spec §4.4).
- **Test plan:** extended `tst_session_attach` green; `tst_capture_controller` green including **no-toast** asserts on recording-Close; QML literal sweep (no toast strings in `.qml`); `all_qmllint` 0; `verify-ui.ps1` multimedia-scope allowlist + no-network gates green.

### PR 5 — device pass + wave report

Closes §6.1 items 10–12 (recording-Close rows documented + wave report owns the asymmetry record; device pass; named binaries green / base failures reproduce). **Closes nothing else** — guard rail from §8.

- **Touches:**
  - **new** `docs/reviews/wave-awt-media-capture-seam/wave-report.md` — records §4.6 saving-dismiss asymmetry (photo discard vs video/voice refuse while finalizing) and §4.7 recording-Close asymmetry (video abort+discard silent, voice silent refuse) as deliberate, pointing at §7 for any change Kelby rules later.
  - Device-pass section of the same report: photo shutter, video start/stop, hold-to-talk, **Close during saving** and **Close during recording** (video + voice), with logcat verdicts (`capture committed` / `capture commit failed` / `capture take lost` / `capture take refused`).
- **Test plan:** §6.2 step 3 checklist executed on device (Kelby); named ctest binaries green; known base failures reproduced on untouched base; `all_qmllint` 0.

## 3. Risks carried into the stack (§6.3 mapping)

| Risk | Control in this stack |
|---|---|
| Rebase on stale base re-breaks post-save-empty | PR 1 re-measure step; every PR rebases on the current tip before opening draft |
| Table move breaks backstop | PR 2 same-PR pin update (`tst_capture_session.cpp`) |
| L2 migration changes rescue timing | PR 2 existing rescue tests + PR 3 default-false abort pin (mutation-red) + PR 3 video/voice stalled-take pins (P2) |
| Refusal marker missing after pins land | PR 3 owns emission; park-refusal pins require `capture take refused` |
| EXIF-splice marker promised but unowned (r2 P3) | PR 3 owns session-side emission of `capture exif splice failed; committing raw` + raw commit; photo EXIF pin requires both |
| Recording-Close "fixed" without Kelby | PR 5 documents only; §7 holds the decisions; PR 4 asserts no toast on those legs |
| Fourth kind adds a parallel stack | §0 laws + entry rule in PR 1 docs; verify-ui kind-table check from PR 2 |

## 4. Follow-on PRs (video, then voice — filed only after this wave clears, brief step 3)

Same seam, no new structure; each inherits §0 laws and re-measures the rebase first. Draft outlines now so 03 review can veto scope early.

| # | Branch | Title | Scope | Touches | Test plan |
|---|---|---|---|---|---|
| 6 | `feat/awt-capture-seam-6-video-adapter` | `awt capture seam: video adapter completion` | Video rides the PR-2 field-driven commit end to end; completes any video kind-table rows device pass exposed; §7 decision 2 (video Close-mid-recording sentence) **only if Kelby rules**; new verbs only via entry rule (default-false) | `CaptureKindTable.h`, `CaptureSession.cpp`, `QtMediaSource.{h,cpp}` if an impl gap is proven, `tst_capture_video.cpp` | Video §2.6 rows + any new pin mutation-red; device verdicts appended to wave report |
| 7 | `feat/awt-capture-seam-7-voice-adapter` | `awt capture seam: voice adapter completion` | Voice rides the seam; L4 transcript post-commit stays the explicit voice leg; transcript/error-path pins; §7 decision 3 only if ruled | `CaptureSession.cpp` (`requestTranscript` leg untouched unless pinned), `tst_capture_voice.cpp`, `tst_capture_transcript.cpp` | Voice commit/refresh/transcript pins; device verdicts appended |

Order is video then voice per the brief. Neither PR may re-introduce raw spine `kind ==` (static check enforces), split the source into per-kind classes, or touch import/permission surfaces (§5 non-goals).

FL_AWT_MEDIA_SEAM_PR_DRAFTS_DONE

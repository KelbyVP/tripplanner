# wave-awt-media-capture-seam — 02 spec review r1 (adversarial)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md` (tip of this tree, `76868cc8`).
Basis: every load-bearing cite re-measured from the working tree and from `feat/awt-memories-post-save-empty` (tip `ae313142`, verified present locally; `5ab15c3f` verified present) via `git show`. The brief (`00-brief.md`) was absent when the spec wrote (its §0.1 says so) and **is still absent at review time** — the prompt's six must-define items remain the only authority, and §9's mapping to them was checked line-by-line. Nothing below takes the spec's word for a cite without re-measuring it.

**Verdict: the spec's skeleton is sound and its citations are real — but it carries 6 majors: the "one allowed kind leg" law is already violated by code the spec itself blesses, the red-first verify requirement is unachievable for both of its new tests, the parking contract omits a whole failure leg, a built-in mid-recording Close asymmetry is missing from the lifecycle table entirely, PR 5 closes done-when items that §6.1 does not contain, and §5's fourth-kind claim contradicts the interface evolution law the spec itself sets.**

---

## Major findings

### M1 — The spine's "one allowed kind leg" accounting is wrong; picture-only leakage sits in the common path, unsanctioned and unmigrated (attack: picture-only leakage)

§3.1 bans kind branches on the common spine; §9.2 and §3.2 grandfather exactly **one** kind leg (voice transcript in `commitTake`). Measured, the spine carries at least **four**:

1. `finishHarvest`'s timed-out wording: `if (timedOut && kind == kPhoto) setToast("Camera stalled")` ((feat) `CaptureSession.cpp:594`) — inside spine item 3, with the camera/mic refusal split two lines below it.
2. `onCaptureTick`'s rescue branch: `if (m_saveKind == kPhoto && !m_stillRetried && m_media && m_media->retryStill())` ((feat) `:558–564`; spec cites `:559–565`) — inside spine item 2, with the photo-only `m_stillRetried` member and `m_saveTicks = 0` reset.
3. `commitTake`'s outcome leg: `else if (kind == kVideo && (take.clipCapped || m_clipAutoStopped)) setToast("Clip limit 3 min")` ((feat) `:432–433`) — inside spine item 4, and it directly contradicts §3.2's own law for `commitTake` video legs ("a filled `tempPath` selects the path — not a `kind ==` test").
4. The voice transcript leg (the one the spec does name, `:438–439`).

Why this matters: the rescue branch's `kPhoto` guard is **redundant leakage** — the capability pattern already encodes it (video/voice sources answer `retryStill() == false`, default-false, (feat) `CaptureSources.h:52`), so the session-side photo test duplicates what the source contract provides, exactly the "kind test in the shared path" this spec exists to prevent. And PR 2's table move covers `extFor`/`mimeFor`/refusal wording/backstop limit but **not** the rescue branch's guard, the timed-out wording, or the clip-limit leg — so after this wave, the spine still carries three raw kind tests the spec's own §6.1 checkbox ("no kind branch added to the common spine") cannot adjudicate: they predate the wave, the spec blesses them, and the law as written calls them defects.

**Fix:** inventory every kind leg in the spine exhaustively in §3.2, give each an owner ("allowed, rationale") or a migration PR row, and either move the rescue branch's kind decision into the capability contract (source answers `false` for non-photo) or schedule its migration alongside the PR 2 table move. "One allowed kind leg" must become a complete, enumerated list or it is not law.

### M2 — The red-first verify requirement is impossible for both named tests (attack: test gaps)

§6.2 step 1 and §6.1 require the two new tests to "fail before their seam moves." Measured against the rebase target:

- The voice commit-failure behavior **already exists and is all-kind** on feat: the "Could not save" leg in `finishHarvest` ((feat) `:601–607`) has no kind test. A voice-take commit-failure test written against feat passes on arrival.
- The default-false-rescue-abort behavior is **pre-fix behavior by definition**: `retryStill()` default `false` → the rescue branch is skipped → `abort()` + `finishHarvest({}, true)` exactly as before ((feat) `:558–564`). A test pinning it passes on arrival.
- PR 3 is test-only ("Rescue-hook semantics pinned") — there is no product change for a pin test to be red *against*.

An implementer following §6.2 literally will either stall waiting for an impossible red or fake one.

**Fix:** restate red-first for pin tests as a mutation check: write the test, then deliberately break the behavior (make `finishHarvest`'s commit-failure leg photo-only; delete the default-false early-exit in the rescue branch) and show the test goes red, then revert. Red-against-a-mutation is meaningful and achievable; red-against-the-base is not, because the base already contains the behavior.

### M3 — The parking contract has three outcomes; the spec defines two, and the post-park failure paths are all silent (attack: silent failure paths, unsafe defaults)

§2.1's parking law says a `false` return "is ambiguous between *refused* and *parked*" and the session MUST distinguish via `pendingStop()`. That enumerates **true**, and **false + parked** — but not the third leg, **false + not parked** (plain refusal: recorder never opened, camera died between park and resolution). No session behavior is named for it: no toast, no state restore, no log marker. The next "empty Memories" class lives precisely in this leg and in the post-park failures the spec never mentions:

- `takePending` returning false after a resolved park (harvest race) — `onCaptureTick` would hand an empty `MediaTake` to `finishHarvest`; which sentence fires? Not specified.
- Video poster still-grab failure → is an empty-`poster` row committed? Not specified.
- `durationMs` read failure → `MediaTake::durationMs{0}` default (WT `CaptureSources.h:24–30`) would commit a 0-duration video; the ≤ 180000 clamp never sees it. Unsafe-by-default, unhandled.
- EXIF splice failure ((feat) `QtMediaSource.cpp:133–147, 362–370`) — commit anyway or drop the take? Not specified.
- `tempPath` relocation failure mid-`commitTake` ((feat) `:397–409`) — which leg fires, and does the recorder file get cleaned up? Not specified.
- `commitFile` partial failure ordering (bytes vs index row vs clock anchor) — §4.5 logs the failure but the seam never states the recovery contract.

§4.3's proof-test only covers *index refuses*; §4.5 covers *logging*; neither covers the harvest-side truth table. §6.1 has no item for any of it.

**Fix:** add the third parking leg to §2.1 with its session behavior (state restore + sentence + log marker), and add a harvest/commit failure-truth-table subsection to §2 or §4 with a done-when item: one test per leg (empty `takePending`, empty poster, 0 duration, relocation failure) asserting the take never vanishes without a sentence.

### M4 — A built-in mid-recording Close asymmetry is missing from the spec entirely: video discards silently, voice refuses (attack: video/voice half-specs, silent failure paths)

The spec's §4.6/§7.1 treat dismiss-during-**saving** as the only Close asymmetry (photo discards, video/voice refuse). Measured, feat `closeCamera` already contains a second, *undocumented* asymmetry for the **recording** state ((feat) `:664–672`):

```cpp
// Viewfinder Close must dismiss even mid-clip. Voice (no camera) stays.
if (m_state == kRecording) {
    if (!m_cameraOpen)
        return;              // voice Close during recording: refused, silently
    if (m_media)
        m_media->abort();    // video Close mid-clip: recorder aborted,
    ...                      // take discarded, state → idle, NO sentence
}
```

Video Close mid-clip destroys the in-progress take **with no outcome sentence** (photo's saving-dismiss at least says "Capture discarded", (feat) `:655`); voice Close mid-recording is a silent no-op. This behavior contradicts §2.5's lifecycle table (no discard-during-recording leg exists in it), is absent from §4.6, absent from §7.1's open decisions, and §6.2's device pass only exercises "Close tappable through every saving window" — never mid-recording. The table that is supposed to *be* the seam does not describe the seam's actual pre-park half.

**Fix:** add the recording-state Close leg to §2.5 (per kind: arm fate, state, sentence — including "no sentence" as an explicit, chosen row), record the video-silent-discard as deliberate or open a second §7 decision for it, and extend the §6.2 device pass to Close-during-recording for video and voice.

### M5 — PR 5 closes "Done-when device items" that §6.1 does not contain (attack: missing done-when)

§6.1 has nine checkboxes, all code/test-level; **none** covers the device shutter pass. Yet §8 PR 5's closure claim is literally "Done-when device items." An implementer tracking §6.1 alone ships without the device pass. Related gaps in the same checklist: no checkbox asserts the §0.2 rebase onto `feat/awt-memories-post-save-empty` actually happened before measurement/code (the highest-severity risk in §6.3 has no done-when control, only a "law" reference); checkbox 2's "reachable from one kind-table location" is unfalsifiable as written (a comment satisfies "reachable"); and §4.6's "the seam doc records the asymmetry as deliberate" is satisfied by the spec itself — circular, with no artifact and no owner.

**Fix:** add checkboxes: device pass completed per §6.2 step 3 with logcat verdicts for all three kinds (closes PR 5 honestly); branch base re-measured post-rebase (§0.2) with the landed post-save-empty tests green before any edit; the kind-table artifact named (header/namespace + `verify-ui.ps1` check, not "reachable"); the §4.6 asymmetry recorded in the wave report (PR 5's deliverable), not just this spec.

### M6 — §5's fourth-kind claim contradicts the interface evolution law the spec itself sets (attack: dual stacks vs evolving MediaSource)

§5: "A fourth media type is a `MediaKind` row + table rows + a source-impl section, never a target." But the spec's own §3.2 rescue row establishes that new capabilities arrive as **new default-false `MediaSource` methods** (`retryStill` is the precedent), and the verb surface is not table-shaped: `captureStill` is photo-verb-shaped, `stop` is recorder-shaped. A fourth kind whose capture is neither still nor recorder-stop needs **new verbs**, i.e. interface evolution, not rows. Meanwhile §2.1 pins the phase grouping as a fixed method list documented in a comment — with no rule for where a new verb enters the grouping, and comment-pins are not law (nothing mechanically prevents a new method landing outside any phase). The result is a predictable dual-stack drift: the pinned three-phase comment rots as method-per-capability accretion continues, and the next author cannot tell whether `retryStill`-style additions are "table rows" (§5) or interface changes (§3.2).

**Fix:** restate the fourth-kind claim honestly — "row + table rows + source impl + possible new `MediaSource` verbs" — and add an entry rule to §2.1: every new `MediaSource` method must name its phase in its declaration comment and come with the failing-behavior test §3.2 already demands. Optionally add a static/verify check that every `MediaSource` method declaration carries a phase tag.

---

## Nits

1. **(feat) line cites drift ±1–2 lines.** Rescue branch is `:558–564` (spec: `:559–565`); `closeCamera`'s saving branch starts `:644` (spec: `:645`); "Clip limit" is `:432–433` (not cited). Harmless given §0.2's re-measure law, but a spec that headlines "measured" should caveat line precision or the drift will erode trust in the cites that matter.
2. **Dual refresh wire can double-fire.** §4.4 keeps both the direct C++ connection (`SessionAttach.cpp:85–91`, measured, including its in-code rationale comment) and the AppFrame `Connections` block. When the memories delegate is alive, both fire on `recentChanged` → `g_memories->refresh()` twice per commit. The code comment justifies the *existence* of the dual wire, not the *dedup*. Pin the expectation (idempotent + cheap, or a debounce) or the spec is endorsing a two-path pattern it elsewhere exists to kill.
3. **§3.1 item 9 mischaracterizes `retryStill` as a query.** "The session asks the source whether a rescue exists" — it is a side-effecting *action* (re-issues `imageCapture->capture()`), not a query. Pin the postcondition of `true` (a new still is in flight; `pendingStop()` remains set; the session may reset `m_saveTicks`) or a future impl can return `true` without parking anything and desync the loop.
4. **§7.2's "or both" is a doc dual-stack with no drift control.** Header comment + docs page for the same contract *will* diverge. Name one canonical home; the other is generated from or explicitly subordinate to it.
5. **FakeMediaSource parity is manual.** Feat added rescue knobs to both sources (`CaptureSources.h:113–118`, measured); nothing in done-when keeps the fake behaviorally aligned with `QtMediaSource` as the seam grows. A small parity test (same knob matrix through both sources) belongs in PR 3.
6. **§2.3 lists `recording` as a state; §2.5 has no state column.** Measured: video recording does occupy `kRecording` (feat `:750`) and auto-stop polls `sample().durationMs` in the session tick (`m_clipAutoStopped`, feat `:537`) while §2.5 cites the source-side `durationChanged` — two auto-stop mechanisms, one sentence trigger (`take.clipCapped || m_clipAutoStopped`, feat `:432–433`). One column binding each §2.5 row to its state and trigger would have caught M4 and this.
7. **The brief is still absent.** §0.1 recorded its absence honestly; the wave record should keep noting it until the brief materializes, since the six prompt items remain the spec's only authority (§9's coverage mapping was verified accurate).

---

## Attack-dimension coverage

| Attack item | Result |
|---|---|
| Missing done-when | **Major M5** (PR 5 closes nonexistent items; rebase + artifact gaps) |
| Hand-wavy interface | **Major M6** (evolution law vs pinned phases); nits 3, 6 |
| Picture-only leakage | **Major M1** (rescue guard, timed-out wording, clip-limit leg) |
| Video/voice half-specs | **Major M4** (mid-recording Close absent); nit 6 (auto-stop triggers) |
| Silent failure paths | **Major M3** (third parking leg + post-park table); M4's silent video discard |
| Test gaps | **Major M2** (impossible red-first); nits 1 (M2 fix), 5 |
| Scope creep (MediaStore) | **No issue.** §5 fences MediaStore/gallery export, network sync, Spark models, import path, permission work, backstop retuning, perf; all five §8 PRs stay inside the fence. Verified, not assumed. |
| Unsafe defaults | **Folded into M3** (`durationMs{0}` committing a 0-duration video; empty-poster rows). `retryStill` default-false is safe and correctly law'd. |
| Dual stacks vs evolving MediaSource | **Major M6**; nits 2 (dual refresh wire), 4 (doc dual-stack) |

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_DONE

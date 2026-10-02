# wave-awt-media-capture-seam — 02 spec review hand-r2 (adversarial, post-hand-rewrite)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md` (Cody hand rewrite, 2026-09-24 ~23:30 PT).
Basis: every load-bearing claim re-measured on THIS tree against `feat/awt-memories-post-save-empty` (tip `5ab15c3f`, verified present locally) via `git show` — `CaptureSession.cpp`, `CaptureSources.h`, `CaptureIndex.cpp`, `QtMediaSource.cpp`. The archived `02-spec-review-hand-r1-skew-noop.md` was **not** treated as a review. `00-brief.md` now exists in the wave folder (r1 nit 7 resolved).

## Sync gate: PASS

| Check | Result |
|---|---|
| sha256 of `01-spec.md` on this tree | `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` — **equals** required Cody hand-rewrite hash |
| Must NOT equal baseline | ≠ `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f` ✓ |
| Marker | `FL_AWT_MEDIA_SEAM_SPEC_HAND_REWRITE_DONE` present (line 255) ✓ |
| Change log naming M1–M6 | Present (lines 5–12) ✓ |

## Verdict

**5 of 6 majors CLOSED (M2, M3, M4, M5, M6 — each with re-measured cites). M1 remains OPEN in narrowed form: the rewrite replaced "one allowed kind leg" with a claimed-*exhaustive* inventory, and measurement falsifies the exhaustiveness claim — `commitTake` and `finishHarvest` carry kind branches with no §3.2 row and no scheduled migration, and §3.2's own end-state sentence is false as written.**

Per the refile instructions: **an OPEN major means the filer must STOP — no auto fix job.** The residual M1 work is spec-text-only (add/reconcile inventory rows), then re-review.

---

## Major re-score

### M1 — Kind-leg inventory: OPEN (narrowed) — the "exhaustive" claim is falsified by measurement

What the rewrite got right (verified): L1–L6 exist with owners; the rescue branch (r1's headline leak) migrates to the capability contract in PR 2 (§3.2 L2 — measured `CaptureSession.cpp:559–567`, and dropping the session `kPhoto` test is behavior-preserving because non-photo sources answer default-false `retryStill()`, `CaptureSources.h:52`); L5 backstop ternary (`:552`) and L6 refusal wording (`:607`) are real and scheduled; the closing "no *new* raw `kind ==` outside the inventory" checkbox is a real law.

Why it is still OPEN: §3.2 declares "**Every** `kind ==` / kind-shaped branch that today sits on the common spine is listed" and closes with "After PR 2, the only remaining intentional kind legs on the spine are **L4** … and whatever the kind-sentence table lookup replaces for **L1/L6**." Both statements are false. Measured kind branches on the spine (spine items 3–4 per §3.1) with **no L-row and no owner row**:

1. `commitTake` **:326** — `const bool videoPath = kind == kVideo && !take.tempPath.isEmpty();` Path *selection* in spine item 4. No L-row. Worse, §3.2b asserts video commit is "Field-driven, **not `kind ==` after L3 migration**" — but L3's migration is scoped to the clip-limit *toast* (`:432`) only; **no listed migration touches `:326`**, so the §3.2b law column is not delivered by the PR stack it cites.
2. `commitTake` **:398–409** — `if (kind == kVideo) { row.durationMs clamp ≤ 180000; poster = take.poster; … }`. Spine item 4. No L-row; §3.2b's "not `kind ==` after L3 migration" claim likewise has no delivering migration row.
3. `finishHarvest` **:580** — `const bool cameraKind = kind == kPhoto || kind == kVideo;`. Spine item 3. It drives the state restore (`back = cameraKind ? m_afterSave : kIdle`, `:583`), the empty-take state (preview vs denied, `:591–592`), and the refusal wording (`:607` — only the wording output is L6). The state outputs are unowned.
4. `closeCamera` **:645** — `if (m_state == kSaving && m_saveKind == kPhoto)` (photo-only discard, "Capture discarded"). Documented as deliberate in §4.6/§2.5, but §3.2 — the document that claims to inventory *every* spine kind branch — has no row pointing at that rationale.
5. `commitTake` **:434–438** — success-sentence chain (`kVoice` → "Voice saved", `kPhoto` → "Photo saved", else → "Video saved"). The closing line scopes sentence-table replacement to "L1/L6" only, leaving this chain's dispatch unaccounted (L3 covers only the clip-limit leg of the chain).

Consequence: these legs predate the wave, so §6.1's static check ("fails if a **new** raw spine `kind ==` appears outside §3.2 inventory comments") can never flag them; they persist after PR 2 unblessed and unmigrated — the exact defect class r1 M1 named ("they predate the wave, the spec blesses them, and the law as written calls them defects"), now wearing an "exhaustive" label that erodes trust in the inventory as the law's adjudication basis.

**Exact remaining gap (spec-text only):** add rows L7–L10 (and one for the success chain, or explicitly scope the sentence-table replacement to the whole `:432–438` outcome chain): each with an owner ("allowed — deliberate per §2.5/§4.6") or a PR 2 migration. Reconcile §3.2b row 6 by either widening L3's migration to the whole `commitTake` video selection (`:326`, `:398`) or correcting its law column. Fix §3.2's closing end-state sentence. Then the exhaustiveness claim is true and M1 closes.

### M2 — Red-first for pin tests: CLOSED

§6.2 step 1 is the mutation protocol r1 prescribed, almost verbatim: "write the test, deliberately mutate production (e.g. make commit-failure toast photo-only; force rescue branch to ignore default-false) and show the new test goes red, then revert… **Do not** require the pin test to fail against unmodified feat (behavior already present)." The `(mutation-red)` tag is applied consistently where the pins live (§4.2, §4.3, §6.1 items 6–7). Both mutations are concrete and feasible against the measured code (`finishHarvest` commit-failure leg `:609–617` is all-kind; rescue default-false early-exit `:559`).

### M3 — Parking trio + failure truth table: CLOSED

§2.1 now enumerates the three outcomes, with outcome (3) (false + `pendingStop()==false`) fully behaved: restore prior state, C++ toast sentence, `capture take refused kind=.` marker, "take never enters `saving`". §2.6 covers every post-park leg r1 listed — empty `takePending` (row 2; measured empty path exists at `:581–608` with `capture take lost kind=%s timedOut=%d`, `:582–583` — the row's "existing empty wording" is accurate: `Need the camera`/`Need the mic`), empty poster, `durationMs == 0`, EXIF splice (helper measured in `QtMediaSource.cpp` ~:130–147), `tempPath` relocate, and `commitFile` partial. The "existing rollback" cite is **true**: `CaptureIndex.cpp:592–618` removes media/poster and rolls back entry + clock with a `commitFile rollback %s` marker. Done-when lands in §6.1 ("§2.6 failure-table legs each have a test asserting non-silent outcome") and PR 3 carries it.

### M4 — Mid-recording Close asymmetry: CLOSED

§2.5's "Close during recording" row matches measurement exactly (feat `closeCamera`: `if (m_state == kRecording) { if (!m_cameraOpen) return; if (m_media) m_media->abort(); … setState(kIdle); }` — video abort + discard + idle with **no** sentence; voice silent return): the row honestly labels both as "today" behaviors held deliberate until §7. §4.7 documents; §7 decisions 2–3 hold the policy (no invented policy); §6.2 step 3 device pass and the §6.1 device checkbox both include Close-during-recording for video and voice.

### M5 — Done-when/device checkbox honesty: CLOSED

§6.1 now contains what PR 5 claims: the **device-pass checkbox** ("completed for photo, video, voice — including Close-during-saving and Close-during-recording — with logcat verdicts"), the **rebase re-measure checkbox** (§0.2, first in the list — the §6.3 High risk finally has a control), a **falsifiable kind-table artifact** (`client/capture/CaptureKindTable.h` or equivalent + `verify-ui.ps1` static check, replacing the unfalsifiable "reachable"), and the **wave-report asymmetry owner** (§4.6: "Record confirmation in wave report (PR 5 deliverable), not only this spec" — the circularity r1 flagged is gone). §8 PR 5 closes "device-pass checkbox + asymmetry report owner" — both real §6.1 items — and the guard rail "PR 5 must not claim checkboxes that §6.1 does not list" is stated.

### M6 — Fourth-kind / MediaSource verb evolution: CLOSED

§5's fourth-kind claim now reads "…and **any new default-false `MediaSource` verbs its capture shape requires (`retryStill` precedent)**. It is never a parallel target/stack." — the contradiction with the interface-evolution law is gone. §2.1 adds the entry rule: phase declared in the class comment, prior-behavior-preserving default (default-false / no-op), "Methods must not land outside the three phases." Residual (nit, not a resurrected contradiction): r1's prescribed "comes with the failing-behavior test" clause and the optional per-method phase-tag static check are absent — a new default-false verb could land without a test pinning its default.

---

## Nits (none blocking)

1. **§3.1 item 9 / §4.2 still describe `retryStill` as a query** ("asks the source whether a rescue exists"). Carried from r1 nit 3: it is a side-effecting action; the postcondition of `true` (new still in flight, `pendingStop()` remains set, `m_saveTicks` reset — measured `:559–567`) is still unpinned.
2. **Dual refresh wire dedup still unpinned** (§3.1 item 7, §4.4). Carried from r1 nit 2; the AppFrame Connections block still double-fires `g_memories->refresh()` when the delegate is alive.
3. **FakeMediaSource parity still has no test home** in PR 3. Carried from r1 nit 5.
4. **§2.5 still has no state column** binding rows to §2.3's states (`recording` etc.). Carried from r1 nit 6.
5. **§2.6 `durationMs == 0` row wording**: "warn if probed" is ambiguous — presumably "warn when a probe was needed because `durationMs` arrived 0"; if the probe fails the row reads as commit-with-0 plus "clamp still runs" (0 passes the clamp). Say what the marker is and that it fires whenever the leg is exercised, or the leg can pass without a visible marker.
6. **Line-drift caveat added** (§0: "Line numbers drift; prefer symbol names") — r1 nit 1 resolved by policy.
7. **§7.4 keeps "header vs docs page vs both" as an open Kelby decision** — acceptable under §7's do-not-invent discipline (r1 nit 4 downgraded accordingly).

---

## Attack-dimension coverage (same axes as r1)

| Attack item | Result |
|---|---|
| Kind-leg inventory | **M1 still OPEN (narrowed)** — L1–L6 real and correctly owned/migrated, but `:326`, `:398–409`, `:580`, `:645`, `:434–438` sit on the spine uninventoried; §3.2's "exhaustive" claim and its end-state sentence are falsified; §3.2b's "not `kind ==` after L3 migration" is undelivered by L3's scope |
| Mutation-red for pins | **M2 CLOSED** — §6.2 step 1 mutation protocol, consistently tagged in §4.2/§4.3/§6.1 |
| Parking trio + failure table | **M3 CLOSED** — §2.1 three outcomes with behaved refusal leg; §2.6 covers all r1 legs; `commitFile` rollback cite verified real |
| Recording Close | **M4 CLOSED** — §2.5 row matches measured `closeCamera`; §4.7 + §7.2/7.3 + device pass |
| Done-when/device checkbox honesty | **M5 CLOSED** — PR 5 claims only §6.1 items; all four r1 gaps have checkboxes |
| Fourth-kind / verb evolution | **M6 CLOSED** — §5 includes new default-false verbs; §2.1 entry rule (test-clause residual = nit) |
| Scope creep / unsafe defaults | **No issue.** §5 fences intact; PRs 1–5 inside the fence; `retryStill` default-false law'd; §0.2 rebase law restated with a §6.1 control |

## Filer instruction

**STOP. No auto fix job.** One major (M1, narrowed) remains open. The fix is spec-text-only: complete the §3.2 inventory with rows for the five measured legs (owner or PR 2 migration each), reconcile §3.2b row 6 with L3's actual scope, and correct §3.2's closing sentence. M2–M6 need no further work. Then refile for a targeted re-review of §3.2/§3.2b only.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_HAND_DONE

# wave-awt-media-capture-seam — 04 PR review r2 (adversarial re-review of the r2-revised drafts)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/03-pr-drafts.md` (r2 revision)
Basis: `01-spec.md` (hand rewrite + m1-narrow patch, sha256 `3d6a7a88…`, **not reopened, not edited by this review**), `04-pr-review-r1.md` (P1/P2 + nits 1–6), and re-measurement at `feat/awt-memories-post-save-empty` tip — re-verified `5ab15c3f363f4fec3bda6536448357aa93bd7a7f` via `git rev-parse`. Working tree is on `docs/awt-memories-capture-v2-amend-r1`, so all code cites below were measured with `git show 5ab15c3f:…`, not the checkout.

## Sync gate: PASS

| Check | Result |
|---|---|
| sha256 of `03-pr-drafts.md` on this tree | `10b47a1b1883720c5702f68cc34bad7257961762f0d6cb25d12adf747fa0393f` — matches the r2 job's hard gate ✓ |
| r1 hash (for diff reference) | r2 revises in place from `2e51ab68…`; diffs below cite r2 line numbers |
| Marker | `FL_AWT_MEDIA_SEAM_PR_DRAFTS_DONE` present (line 124) ✓ |
| r2 header claims (line 5) | "P1 … and P2 … closed here. Nits 1–6 swept" — verified true, with one new exception found (P3 below) |
| Stack shape | Unchanged: PRs 1–5 per spec §8, follow-ons 6/7 outlines only ✓ |

## Focus verdict: P1 CLOSED, P2 CLOSED — but the same unsatisfiability shape r1 called P1 survives one §2.6 row over (new P3 below)

### P1 — refusal-marker owner + outcome-3 state: CLOSED

- **Owner named.** Drafts :53 ("owns the refusal-marker emission (r1 P1)"), :55–56 ("Refusal-marker owner = PR 3. Emit one `qWarning` … on plain park refusal — outcome-3 legs (~`CaptureSession.cpp:712`) and the voice/video stop-refusal legs"), and :64 put a production touch on `CaptureSession.cpp` in PR 3. The pin ("refusal sentence, `capture take refused` marker, state `kDenied`") is now satisfiable: PR 3 owns the emission; PR 2's behavior-identical claim is explicitly preserved (:42 — "refusal-marker emission is PR 3"). Re-measured: `capture take refused` still exists nowhere at tip (grep over `5ab15c3f:client/` — only `capture committed`, `capture take lost`, `capture commit failed`), so the emission is real, owned work. Risk table row 4 updated accordingly (:109).
- **Outcome-3 decided, spec untouched.** Drafts pin tip-faithful `kDenied` (:36, :57, :64) with the spec's "restore prior state" wording **deferred this wave** and `01-spec.md` not amended. Re-measured: tip outcome-3 is unconditionally `setState(kDenied)` + "Need the camera" (feat `CaptureSession.cpp` :711–713) — the drafts' "tip-faithful" claim is accurate. Named tests assert `kDenied` (:66, :69). Implementer has one decision, as the r1 filer instruction demanded.

### P2 — video/voice rescue/backstop pins + knob + stale pin message: CLOSED

- **Knob.** :60 and :65 add the `retryStill` answers-true-for-non-photo knob to `FakeMediaSource`. Re-measured: the fake is photo-gated at tip (`m_active != MediaKind::Photo → false`, `CaptureSources.h` ~:207), and the real impl's gate is at `QtMediaSource.cpp:818–822` — the knob is genuinely required, and `QtMediaSource` itself stays untouched (tests pin the session law, not the impl accident).
- **Named video AND voice stalled-take tests.** :67 (voice: "fake answers true once then stalls — assert no second still re-request path beyond the one-shot, abort at backstop with row-2 marker/wording") and :68 (video: "same assertions as voice"). Semantics check out against the tip spine: rescue success sets `m_stillRetried` + `m_saveTicks = 0` (feat `CaptureSession.cpp` :559–565), the second stall skips rescue and aborts → `finishHarvest({})` → row-2 marker. That marker exists at tip: `qWarning("capture take lost kind=%s timedOut=%d", …)` at feat :584 — the wording/marker assertion is pinnable. Mutation-red protocol extended to "break video/voice backstop abort → P2 pins red" (:80); risk row 3 lists the P2 pins (:108); §2.6 row-2 mapping includes both new tests (:74).
- **PR 2 pin-message update in the L2 commit.** :47 requires the :184–185 message update "in the **same commit that drops the L2 guard**". Re-measured the exact strings at tip: :182 is `QVERIFY2(session.contains("m_saveKind == kPhoto ? 150 : 300"), …)` — the drafts now quote the **real** pin and call out the r1 mis-cite ("not `m_saveTicks < 300`", which appears only as the negative controller assertion at :176); :183–185's message is verbatim "the photo backstop must try one bounded re-request before it discards the take" — the drafts' quote matches. Post-L2 the `retryStill()`/`m_stillRetried` contains-pins still hold (the all-kind call keeps both symbols); only the message goes stale, and the same-commit rule closes it.

### Nits 1–6 (r1) — all swept, verified

1. Pin mis-cite → corrected to the measured ternary string (:47). ✓
2. :184–185 stale message → same-commit update with all-kind wording (:47). ✓
3. §2.6 row→test map → all seven rows enumerated (:70–79); row 2's "existing photo stall pins `~:385/:425`" re-measured as exactly the two "Camera stalled" asserts, row 7's `tst_capture_index` rollback suite re-measured at :255–262 (`commitFileSaveFalseRemovesMediaAndPoster`, `commitFileSaveFalseAfterRenameRestoresSrc`, …). ✓
4. Knob wording vs §2.1 → "fabricate failing **inputs** … never a switch that reaches into session commit behavior" (:65). ✓
5. Blessed-set wording → §0 :12 and :48 state the post-PR-2 set as L1-folded/L4/L10 with the seeded-fake-leg demo outside it. ✓
6. PR 4 recording-Close → explicit *no-toast* asserts on those legs (:88). ✓

---

## Attack vectors re-run (weighted on P1/P2 residue)

**"Stack order wrong" — FAILS.** PR 3 now carries a production delta (refusal-marker emission; keep `kDenied`), which is the r1-mandated shape: PR 2 stays behavior-identical with the claim explicitly fenced (:42), and the additive log lands with the pins that require it. PR 1's docs reference the marker + `kDenied` as target-state law — forward reference only, no PR 1 test asserts the marker, so no unsatisfiability.

**"Picture/video/voice coupling" — FAILS.** All-kind rescue in PR 2, default-false from real non-photo sources, PR 3's knob rides the same seam for the fake only; no per-kind session branches introduced. The P2 tests exercise the seam law through the one `MediaSource` contract.

**"Missing tests" — LANDS ONCE (new, narrow).** P2's video/voice face is closed, but §2.6 **row 5's log marker is promised by a pin no PR can satisfy** — see P3 below. Also minor: the voice/video *stop-refusal* legs are named as emission points (:56) but no named test asserts the marker on those legs (row 1's named tests cover the photo face only) — nit, since the emission owner is named and tip's voice/video stop-refusal shape is thin.

**"Dual stacks" — FAILS.** Knobs stay on the existing fake with an explicit fence ("No other production behavior change on the fake", :65); `CaptureKindTable.h` remains the spec-named artifact; blessed set narrowed correctly.

**"Scope creep" — FAILS.** PR 3's growth is exactly the r1 fix. One cosmetic residue: the branch title (§2 row 3, "failure-table + rescue pins, mutation-red") no longer mentions the refusal-marker emission it now owns — nit.

---

## P3 (new major, r2) — §2.6 row 5's `capture exif splice failed; committing raw` marker is promised by PR 3's pin but owned by no PR

Same unsatisfiability shape r1 called P1, one §2.6 row over:

- Spec §2.6 row 5's log column requires **`capture exif splice failed; committing raw`**; the preamble makes every failure leg non-silent ("sentence and/or log marker"). Re-measured at `5ab15c3f`: **the marker exists nowhere**, and there is no session-side splice handling either — the splice is source-side (`appendExifOrientation`, `QtMediaSource.cpp:97–100`), and its bad-prefix branch silently returns the JPEG unchanged (tip `encodeJpeg92` always emits a valid `FF D8` prefix, so the leg is only reachable via a fabricated take).
- Yet PR 3 pins "EXIF-splice failure commits raw JPEG **with marker**" (:66) and the §6.1 item 5 mapping row 5 promises "raw-JPEG commit **+ marker**" (:77). PR 3's production touches own **only** the refusal marker (:64); no PR in the wave touches `QtMediaSource`; the fake's "unsplicable EXIF" knob (:65) fabricates the input but cannot truthfully emit a production marker. **The raw-commit half of the pin is satisfiable; the marker half is not.** As drafted, PR 3 fails its own EXIF pin on the stacked tree.
- Severity is tempered — the raw-commit behavior-preservation point (commit is never on the source; the take is not dropped) is real and pinnable, and row 5's *sentence* column ("success") arguably keeps the leg non-silent — but the drafts' own mapping table (the nit-3 fix) now explicitly promises the marker, so the gap is documented drift, not an implicit one.

**Fix (drafts r3, cheap; spec stays shut — the spec already requires the marker, the drafts must own it or explicitly defer it):** either (a) add the splice-failure emission to PR 3's production touches — one `qWarning` on the splice-failure leg, most naturally where the splice decision is visible (source-impl leg with the fake mirroring the contract, or a payload-driven pre-commit check — note a photo-shaped pre-commit branch would need to be field/payload-driven to survive the PR 2 static check), or (b) re-word the pin and mapping row 5 to "raw-JPEG commit + success sentence + `capture committed` marker" and state the splice-failure log marker is **deferred with the source-impl touch** (PR 6 conditional), using the same explicit-deferral wording pattern as the `kDenied` decision. Silence is the only wrong answer — it would make the freshly auditable §6.1 item 5 map wrong.

## Remaining nits (non-blocking)

1. Voice/video stop-refusal emission points (:56) have no named marker test; row 1's named tests cover the photo face. Acceptable; note for the implementer.
2. PR 3's branch title understates its content now that it owns a production change; body/title should surface the refusal-marker delta for draft-PR review.

## Verdict

**1 major (new, narrow), 2 nits. P1 and P2 from r1 are closed; nits 1–6 are swept.** The r2 revision did its job: the refusal marker is owned, `kDenied` is decided tip-faithfully without reopening the spec, the video/voice backstop face is pinned with a real knob and named tests against a marker that exists at tip, and the PR 2 pin cites are now measured strings updated in the L2 commit. The one blocker is P3 — a single §2.6 row's log cell promised by an unowned emission — fixable in a short drafts r3 with no spec reopen.

**Filer instruction:** revise `03-pr-drafts.md` (r3) to close P3 (own the splice-failure marker in PR 3 or defer it explicitly in the mapping row); sweep the two nits opportunistically. P1/P2 closures must survive verbatim. Then proceed to 05-implement per the wave order; branch/PR creation stays in 05 (drafts §1, #102 hold intact).

Hard locks respected: `01-spec.md` read-only (hash `3d6a7a88…` untouched); no `05-implement` artifacts written; no Door jobs filed; PR #102 untouched.

FL_AWT_MEDIA_SEAM_PR_REVIEW_DONE

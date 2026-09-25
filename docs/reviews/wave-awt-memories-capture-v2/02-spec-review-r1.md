# Spec Review r1 — AWT Memories Capture v2

Adversarial review of `01-spec.md` (Memories capture on 0.6.11). Every claim attacked against the sources on disk: git state, all file:line citations, brief K-decisions, storage spine, and the mandate's ten items.

## Verdict

**Open: 6 (0 Major / 2 Minor / 4 Nit) — wave-ready.** Every citation I attacked resolved to real text on disk — the storage spine, the z-order claims, the launch-arg-only overlay, the toast-only permission refusal, the K-decisions, the PR-state honesty. The contract is right: one capture entry routing to the one Brief 15 host, filters visually severed from capture verbs, refresh keyed to the take-close path, share untouched behind `ScreeningService::ready()`. What remains are six precision defects — one quote cited to the wrong file, one inference stated as measured fact, and four line-level slips — all one-line fixes that do not move the contract.

## Majors (must fix before implement)

None.

## Minors

1. **§1.4 item 4 cites the exporter quote to the wrong document.** The spec writes: 'The TDD gap register records "The exporter that reads it is unbuilt" (`docs/design-brief-15-capture.md` rev table, 1.11 row)'. The quote is verbatim-true, but it lives at `docs/tdd-01-architecture.md:643` (TDD-01 gap C27, closing section 1.11), not in Brief 15's rev table — Brief 15 contains no such sentence. The claim itself survives independent measurement (no OAuth / Google Drive / `google_drive` code exists under `client/`; grep clean). Fix the attribution line. In a document whose §1 preamble stakes its authority on "measured on disk today, not recalled", a dead citation inside the storage section the wave singles out must not survive to implement.
2. **§2.1 states the dual-row mechanism as measured fact when it is an inference.** The paragraph opens by conceding the 0.6.11 UI "is not in any ref reachable from this sandbox", then asserts "both rows drew their labels from the same ViewModel strings" as fact. What is measured: `photoLabel()`/`videoLabel()`/`voiceLabel()` return plain `"Photo"`/`"Video"`/`"Voice"` (`client/memories/MemoriesViewModel.cpp:296–300`) and no filter or take row exists in any local ref (`client/qml/MemoriesScreen.qml`, 153 lines). Whether the GitHub-side 0.6.9+ work reused those exact strings is not measurable here — it is the most plausible mechanism, nothing more. Fix: label the shared-string mechanism as the working hypothesis pending the §11 re-measure of #90–#94. The §7 hard rule (no label string shared between the two rows, test-enforced) is correct under either answer.

## Nits

3. **§1.1 contradicts itself on the version lineage.** "No local ref carries a version bump past **0.6.3**" is false as written: `git show master:app/CMakeLists.txt` and the clean working tree at branch tip both commit `QT_ANDROID_VERSION_NAME "0.6.6"` (line 314). The operative claim — no local ref reaches 0.6.7–0.6.11, so the phone lineage exists only on GitHub and Kelby's device — survives intact. Reword to "no local ref pins ≥ 0.6.7; the last version string present in any local ref is 0.6.6".
4. **§1.1 branch tip is stale by one commit.** `tp-2-emergency-sheet` tips at `bb404a47` (2026-09-23, docs-only skin-category-map commit); `c2c51289` is its parent. Immaterial to the argument; correct the hash.
5. **§3 non-goal cites the wrong product-spec sections.** Albums / print book / share links / retrospective live in §10.8–§10.10; §10.4–§10.5 are the wardrobe link and the drafted entry. The non-goal substance is right; the pointer is not.
6. **§1.4 item 1 over-attributes to K33.** Brief 15 **K33** is the one-index / no-second-type lock; the ledger path and no-sidecar law are **K3** (plus Brief 18 **K14**'s "One ledger … No sidecar"). Split the attribution.

## What is locked / must not be re-litigated

- **Drive destination, 2026-08-15** (product-spec `:1340`; app-spec §3.5 `:653–659`); Drive ≠ Photos split (`:1345–1350`); OneDrive `E:\OneDrive` demoted the same day (`:1362–1364`; HANDOFF `:277–278`) and Kelby's shortfall ruling (`:1452`). Nothing in this wave touches it; the exporter is separate unbuilt work (TDD-01 C27).
- **One `CaptureIndex`** — Brief 15 seam lock (line 23) + **K33**; Brief 18 **K14**; code-confirmed single `FileCaptureIndex` handed to Memories (`app/SessionAttach.cpp:73–75`).
- **One write path / one host** — Brief 18 **K20** as read in §1.2-bis: capture implementation stays off the tab; an *entry* that routes to the Brief 15 host violates neither half. Settled by Kelby's later dated 2026-09-23 ask.
- **Share fail-closed** — Brief 19 **K3/K4**; `ScreeningService::ready()` the only author (`MemoriesViewModel.h:256`, `app/main.cpp:216`, shell routing `app/qml/AppFrame.qml:427–432`). Untouched by this wave.
- **Word budget 24** — `client/tools/word_budget_check.py:25`; new take verbs are ViewModel binds, budget not raised (§9 holds this line explicitly).
- **GET-only memories descriptor on the one `AssetChannel`** — Brief 18 **K6/K7/K22**; `tp_forbid_network` verified at `kit/CMakeLists.txt:31,40,53,66`.

## Explicit open items

| # | Item | Severity |
|---|---|---|
| 1 | Fix exporter-quote citation: `docs/tdd-01-architecture.md:643`, not Brief 15 rev table (§1.4 item 4) | Minor |
| 2 | Label §2.1's shared-string mechanism as inferred, pending the §11 GitHub re-measure | Minor |
| 3 | Reword §1.1 version-lineage sentence (local refs carry 0.6.6, none ≥ 0.6.7) | Nit |
| 4 | Correct `tp-2-emergency-sheet` tip hash to `bb404a47` (§1.1) | Nit |
| 5 | Repoint §3 non-goal to product-spec §10.8–§10.10 | Nit |
| 6 | Split K33 vs K3/K14 attribution in §1.4 item 1 | Nit |

## Mandate checklist (what was attacked and what held)

| Mandate item | Result |
|---|---|
| Inventory completeness (briefs 15/18/19, TP-21, product/app specs, PRs #90–#94, `wave-memories*`) | **Holds.** All cited docs exist; `awt-memories-about-fix.md` correctly reported absent; exactly 8 SESSION-HANDOFF files as dated; `wave-memories-capture-spec/` siblings match; PR rows say "not measurable here" instead of guessing, per `HANDOFF.md:13–14`. |
| Storage claims evidence-based | **Holds** (one wrong file cite → Minor 1). Drive/Photos/OneDrive quotes verified at cited lines; migration `020` verified (`access-control-contract.md:361–363`; brief-26 `:68`); no Drive/OAuth under `client/`; capture explicitly does not depend on Drive — local_only per Brief 15 **K13**. |
| 0.6.11 failures named | **Holds.** Dual rows, no-op taps, stuck empty state — §2 in Kelby's words; TP-21 spec confirmed silent on all three (grep clean). |
| One capture entry into Brief 15 Capture | **Holds.** K20 conflict quoted both ways (brief-18 `:127`, `:154`) and settled in §1.2-bis by the later dated ask; no second shutter stack anywhere in §3/§6/§11. |
| Filters stay, cannot be mistaken for capture | **Holds.** §7 hard rule + checklist item 1 forbid shared label strings, test-enforced. |
| CaptureIndex → thumbnails, refresh path named | **Holds.** §6.3 keys `Memories.refresh()` to the take-close path (today only tab activation, `AppFrame.qml:219–220` — verified: no other refresh caller exists in the file). |
| Share fail-closed on `ready()` only | **Holds.** §8; gate verified in brief-19 **K4** and the wiring chain end to end. |
| Tree citations real | **Holds** for every claim I opened: `AppFrame.qml` 32/50/65/130/156–175/219–220/250–254/343–360/427–432; `Capture.cameraOpen`; `Capture.mode` (real property, `CaptureController.h:25`); `CaptureSession.cpp:588–602`/`:478–494`; `QtMediaSource.cpp:409–425` (permitted = device probe, no OS prompt); `MemoriesViewModel` labels/ABI lines; `PlatformCapabilities.h:33`; `word_budget_check.py:13/:25`. In-tree MemoriesScreen correctly reported as having **no** takeRow/filterRow. Two citation slips → Minors 1, 5. |
| Diagnosis separates UX duplication from wiring no-op | **Holds.** §2.1 names two defect classes with measured seams each (z-order 156–175, launch-arg-only overlay, toast-only refusal, stale refresh). |
| Non-goals; word budget; PR plan | **Holds.** No Drive work, no second stack, no screening change; budget 24 not raised; §11 plans-only, gap-first ordering, device pass last as proof. |


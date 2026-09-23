# Spec Review r2 — AWT Memories Capture v2 (adversarial)

This is the r2 adversarial review of the amended AWT Memories capture v2 spec (`03-spec.md` as amended by `03-spec-fix-r1.md`), re-attacked against the same checklist used in r1 (`02-spec-review-r1.md`). The mandate for this pass is narrow: confirm every Major finding from r1 is actually cleared in the amended spec — with particular scrutiny on inventory completeness and whether the storage/Drive claims are now grounded in evidence rather than assumption — and then re-attack for any new Majors introduced by the amendments themselves. No implementation, no PR, no publishing happens in this job; the only artifact is this findings file. Verdicts below cite specific sections of `03-spec.md` so Kelby can verify each clearance claim independently.

## Verdict

**Open: 1 (0 Major / 1 Minor / 0 Nit) — wave-ready for Kelby's read. Implement remains blocked until Kelby says so.**

All six r1 findings are applied and verified in `03-spec.md`; the inventory and the storage/Drive claims survive a fresh measurement pass at every line I opened. One new Minor: the §1.1 git-state paragraph (and one dependent cite in §1.3 row #91) went stale hours after fix-r1 verified it — the tree moved the same day (skin-category-map wave published, plus a `version bump: 0.6.12` commit), so five of its measured facts no longer hold. The operative conclusion re-measures true — the 0.6.9–0.6.11 GitHub-side Memories UI is absent from every local ref — so this does not stop the line; it needs a re-measure and re-pin before Kelby reads the spec as "measured on disk today."

## Clearance of r1 findings

r1 raised **0 Majors** (nothing to clear at Major severity) and left 2 Minors + 4 Nits open. Each was re-verified in `03-spec.md` against the tree:

| r1 # | Was | Cleared? | Where / re-measured evidence |
|---|---|---|---|
| 1 (Minor) | Exporter quote cited to Brief 15's rev table | **Cleared** | §1.4 item 4 (03-spec:76) now cites `docs/tdd-01-architecture.md:643` — measured: that line is gap C27, "The exporter that reads it is unbuilt," close half 1.11. `grep exporter` in `design-brief-15-capture.md`: no match. `grep -i 'oauth\|google_drive\|google drive'` under `client/`: no match. §1.5, §3, §12 carry the same corrected cite. |
| 2 (Minor) | §2.1 stated the shared-label mechanism as fact | **Cleared** | §2.1 (03-spec:99) now says "working hypothesis … not measurable from this sandbox … the §11 re-measure of #90–#94 settles it." Tightened cite `MemoriesViewModel.cpp:297–310` verified: `photoLabel()`/`videoLabel()`/`voiceLabel()` return bare `"Photo"`/`"Video"`/`"Voice"` at exactly those lines. §7's no-shared-label hard rule unchanged. |
| 3 (Nit) | §1.1 version lineage mis-worded | **Cleared as written, then overtaken** | §1.1 (03-spec:27) carries the corrected wording; a fresh measurement makes it stale again — this is new Minor 7 below, not a failure of the fix. |
| 4 (Nit) | Branch tip hash stale | **Cleared as written, then overtaken** | §1.1 tips `bb404a47` with parent `c2c51289` — both hashes exist and the parent relation measures true — but the tip has since moved (Minor 7). |
| 5 (Nit) | §3 cited wrong product-spec sections | **Cleared** | §3 (03-spec:118) cites §10.8–§10.10; measured: `product-spec.md:1028` "### 10.8 Albums — one per audience, not one per trip", `:1084` "### 10.9 Sharing and output", `:1096` "### 10.10 Resurfacing and retrospective". §10.4/§10.5 are indeed the wardrobe link (`:885`) and drafted entry (`:890`). |
| 6 (Nit) | §1.4 item 1 over-attributed to K33 | **Cleared** | §1.4 item 1 (03-spec:73) splits the attribution; measured: Brief 15 **K33** (line 166) is the one-index/no-second-type lock; **K3** (line 136) carries the ledger path and atomic write; line 303 "No per-file sidecar. `index.json` is the only ledger (**K3**)"; Brief 18 **K14** (line 148) "One ledger … No sidecar … Brief 15 K3 / K33." |

## Majors

None.

## New findings

**Minor 7 — §1.1's git-state paragraph (plus one dependent cite in §1.3 row #91) is stale after same-day tree movement; re-measure and re-pin before Kelby reads the spec.** Fix-r1 verified these facts on 2026-09-23; the tree then moved later the same day. Measured now:

- **(a) `master` tip.** Spec: `b41449e9` (2026-09-20). Measured: `master` tips `ea360cf4` (2026-09-23, "skin category map: publish report"); `b41449e9` is now seven commits back.
- **(b) Branch tip.** Spec: `tp-2-emergency-sheet` tips `bb404a47`, parent `c2c51289`. Measured: the branch tips `ea360cf4`; `bb404a47` is three commits back (`ea360cf4` → `9d848b38` → `0e3e76f0` → `bb404a47`). The parent relation (`c2c51289`) held.
- **(c) "Docs-only" label is false.** §1.1 calls `bb404a47` "a docs-only skin-category-map commit" — a label r1 (Nit 4) and fix-r1 both repeated. Measured: `bb404a47` "skin category map: device-local settings control for the §2.7 proposal table" carries code — `client/SettingsModel.cpp` (+85), `app/qml/AppFrame.qml` (+17), `client/CMakeLists.txt`, `app/tests/qml/tst_shell.qml`. The §2.1 measurements on `AppFrame.qml` still hold in the current file (re-verified at :32, :156–175, :219–220, :250–254), so nothing downstream breaks — but the label is wrong.
- **(d) Version lineage now false.** Spec: "No local ref pins ≥ 0.6.7; the last version string in any local ref is 0.6.6 (`app/CMakeLists.txt:314`) … last commit worded as a version bump is 0.6.3." Measured: `master` and `tp-2-emergency-sheet` pin `QT_ANDROID_VERSION_NAME "0.6.12"` at `app/CMakeLists.txt:314`, from `9d848b38` "version bump: 0.6.12 (versionCode 612)" (2026-09-23 05:43 −0700); the other five local branches still pin 0.6.6; the last version-bump commit is now 0.6.12, not 0.6.3.
- **(e) Working tree no longer clean.** Spec: "master and the clean working tree both commit … 0.6.6." Measured: 17 modified files plus untracked emergency/PB work (incl. `docs/access-control-contract.md`, `host/pb_migrations/020_phase1_schema.js`), and the working tree's `app/CMakeLists.txt:314` reads 0.6.12. §1.3 row #91's parenthetical "`app/CMakeLists.txt:314` pins 0.6.6" inherits the staleness. The access-control cites still resolve at :328/:329/:340/:361–363 in the modified file (the edits add Brief-20/TP-18 rows around them) — no citation drift.

**Why this is not a Major:** the operative claim re-measures true. The 0.6.9–0.6.11 GitHub-side Memories UI is absent from every local ref — `client/qml/MemoriesScreen.qml` has zero take/filter rows in all seven local refs (153 lines in the working tree); no OAuth/`google_drive`/`PermissionController` anywhere under `client/`. The three new tip commits are skin-map wave docs, a settings control, and a version-string bump (3 insertions across two CMakeLists files) — none touches capture or Memories. The framing "the 0.6.7–0.6.11 build lineage exists only on GitHub and Kelby's phone" still holds in substance, and §1.3/§11 already force a fresh GitHub re-measure before implement. The fix is a re-measured §1.1 block (tips, lineage, tree state), a corrected "docs-only" label on `bb404a47`, and a repointed §1.3 #91 parenthetical — or the paragraph re-dated with the same-day movement noted.

## Re-attack (same checklist as r1) — what was re-measured and held

| Mandate item | Result |
|---|---|
| Inventory completeness | **Holds.** Exactly 8 `SESSION-HANDOFF` files as dated (08-23/24/25/27/30/31, 09-03/09-06); `awt-memories-about-fix.md` absent as reported; `wave-memories-capture-spec/` contains exactly the six named files and no other `wave-memories*` folder exists; Brief 27 :27 corroborates the bare in-tree Memories screen; `HANDOFF.md:13–14` (measure law), :119 (K-6 nine drafts closed), :121 (K-8 shipping check), :277–278 (OneDrive), :303 (sailing 2026-09-26) all resolve. No local commit mentions #90–#94; PR rows stay "not measurable here." |
| Storage/Drive claims evidence-based | **Holds.** TDD-01 :643 (C27, exporter unbuilt); Brief 15 :23 (seam lock), :136 (K3 ledger path), :146 (K13 `local_only`), :166 (K33), :303 (no sidecar), :9 (status "Locked. Built, 2026-09-02."), :29 ("media never captured is gone"); Brief 18 :127/:154 (K20), :148 (K14), :9 (status quote incl. `c121f4c` — hash exists locally); Brief 19 :76/:77 (K3/K4), :113 (gate built `c4d5419`); access-control-contract :328/:329/:340/:361–363; product-spec :984/:1340/:1345–1350/:1362–1364/:1452; app-spec §3.5 :651–659 (two controls), :676 ("information, not a gate"), :683–696 (Drive/Photos table); brief-26 :68 (migration 020). Every line opened. |
| §1.2-bis conflict settlement | **Holds.** Both K20 quotes verified verbatim (brief-18 :127, :154); the "one write path vs entry placement" reading is the later dated Kelby ask applied to measured text; no second shutter stack anywhere in §3/§6/§11. |
| Wiring diagnosis (§2.1) | **Holds.** Launch-arg-only (`AppFrame.qml:32`; every other write false at :50/:65/:130/:284/:314/:372); z-order 2/10/20 (:156–175); refresh on activation only (:219–220); toast-only refusal (`CaptureSession.cpp:588–601` "Need the camera"; `:478–494` "Need the mic"); `QtMediaSource.cpp:409–422` permitted = device probe, no OS prompt; no `PermissionController` under `client/`; 1.5 s toast (`CaptureBar.qml:123–127`). |
| Share fail-closed | **Holds.** `ScreeningService::ready()` sole author chain re-measured: `MemoriesViewModel.h:131/:200/:256`, `app/main.cpp:216`, routing `AppFrame.qml:427–432`; Brief 19 K3/K4 quoted correctly. Untouched by the amendments. |
| Consume ABI / one index | **Holds.** `CaptureController.cpp:275–276` one static `FileCaptureIndex`; `SessionAttach.cpp:73–78` hands the same instance to Memories and registers the GET-only descriptor; `CaptureIndex.h:103–124` ABI matches the named operations; `tp_forbid_network` ×4 at `kit/CMakeLists.txt:31/40/53/66`. |
| Word budget / chrome law | **Holds.** `word_budget_check.py:13` BIND_RE, :25 `CHROME_BUDGET = 24`; §9's 5-word verb arithmetic is right; verbs-as-binds rule intact. |
| Done-when / PR plan | **Holds.** §4 items testable from tree/tests/device; §11 plans-only, gap-first, device pass last; the PR-1 GitHub re-measure is the step that also settles §2.1's hypothesis and (now) Minor 7. |

## Locked (unchanged from r1)

- **Drive destination 2026-08-15** (product-spec :1340; app-spec §3.5 :653–659); Drive ≠ Photos (:1345–1350); OneDrive `E:\OneDrive` demoted (:1362–1364; HANDOFF :277–278); shortfall ruling (:1452). Exporter is separate unbuilt work (TDD-01 C27).
- **One `CaptureIndex`** — Brief 15 seam lock/:23 + K33/:166; Brief 18 K14/:148; `SessionAttach.cpp:73–75`.
- **One host / one write path** — §1.2-bis reading of K20, settled by Kelby's 2026-09-23 ask.
- **Share fail-closed** on `ScreeningService::ready()` — Brief 19 K3/K4; wiring chain re-verified.
- **Word budget 24**; verbs are binds, not literals.
- **GET-only memories descriptor** on the one `AssetChannel`; `tp_forbid_network` holds.

## Open items

| # | Item | Severity |
|---|---|---|
| 1 | Re-measure §1.1's git-state block (tips, version lineage, tree cleanliness), correct the `bb404a47` "docs-only" label (it carries `SettingsModel.cpp`/`AppFrame.qml` code), and repoint §1.3 #91's "`app/CMakeLists.txt:314` pins 0.6.6" parenthetical — or re-date the paragraph with the same-day movement noted | Minor |

**Verdict: Open: 1 (0 Major / 1 Minor / 0 Nit) — wave-ready for Kelby's read.** A fix-r2 applying item 1 is a pure §1.1/§1.3 re-measure and moves no contract text. Implement remains blocked until Kelby says so.

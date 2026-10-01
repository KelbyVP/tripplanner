# Spec Review r3 — AWT Memories Capture v2 (adversarial, final happy-path)

This is the r3 adversarial review of `05-spec.md` (the full 03-spec as amended by fix-r1 and fix-r2). The mandate: confirm the r2 open item is actually cleared, then re-attack inventory, storage evidence, and the 0.6.11 gap checklist. Every fact below was re-measured on disk 2026-09-23 in this sandbox — no recall, no GitHub (still unreachable: no `gh`, `git fetch origin` answers `Repository not found`). No implementation, no PR, no publishing; the only artifact is this findings file.

## Verdict

**Open: 2 (0 Major / 0 Minor / 2 Nit) — wave-ready for Kelby's read.** The r2 Minor is genuinely applied; every load-bearing measured fact in `05-spec.md` re-measures true in this sandbox, and no contract text fails any check. The two new Nits are one-line §1.3 cite re-points; neither stops the line. A fix-r3 applying them verbatim (no contract text moves) lands **Open: 0**, at which point this review names `docs/reviews/wave-awt-memories-capture-v2/05-spec.md` — which carries §1 "What we already have" — as **the final house artifact Kelby reads**. Implement, PRs, and publishing remain blocked until Kelby says so after reading it.

## Clearance of the r2 open item

r2 raised **0 Majors** — nothing to clear at Major severity. The single open item was Minor 7 (stale §1.1 git-state block + one dependent §1.3 cite). Fix-r2 claims a re-measure and re-pin; each claim was re-measured here:

| r2 fact | Fix-r2's 05-spec says | Re-measured now | Cleared? |
|---|---|---|---|
| `master` / `tp-2-emergency-sheet` tip | `ea360cf4` (2026-09-23, "skin category map: publish report") | Same hash, date, subject on both refs | **Yes** |
| Tip chain | `ea360cf4` → `9d848b38` → `0e3e76f0` → `bb404a47`, `c2c51289` below | Exact chain confirmed (`git log --oneline -6 tp-2-emergency-sheet`) | **Yes** |
| `b41449e9` distance | Six commits back, with the 6-vs-7 count note vs r2's prose | `git rev-list --count b41449e9..master` = **6** — the count note is correct | **Yes** |
| `bb404a47` label | Code-carrying, not docs-only: `SkinCategoryMap.cpp/.h` (+232/+101), `SettingsModel.cpp/.h` (+85/+84), `SettingsScreen.qml` (+209), `AppFrame.qml` (+17), `client/CMakeLists.txt`, both test files | `git show --stat bb404a47` matches the fix's list exactly. (The commit also carries `kit/DestinationCatalogue.cpp` +8, `kit/tests/tst_destination_catalogue.cpp` +2, `client/tests/CMakeLists.txt` +2, `client/tools/word_budget_check.py` +16, `docs/keel-layer3-review.md` +1 — the fix table names a subset, which is fine: nothing downstream breaks, and §9's `word_budget_check.py:13/:25` cites still resolve in the working tree) | **Yes** |
| Version lineage | 0.6.12 at `app/CMakeLists.txt:314` on `master`/`tp-2-emergency-sheet`, from `9d848b38` (3 insertions, two CMakeLists); other five branches pin 0.6.6 | 0.6.12 confirmed at :314 on both refs and in the working tree; `9d848b38` confirmed (2 files, 3 insertions). The five others all pin **0.6.6** — but see Nit 1: tp-9's string sits at :320, not :314 | **Yes, with Nit 1** |
| Tree cleanliness | 17 modified files + untracked emergency/PB work (45 porcelain entries) | 45 entries, exactly 17 ` M` files, matching the named set (incl. `docs/access-control-contract.md`, `host/pb_migrations/020_phase1_schema.js`) | **Yes** |
| Access-control cites | :328/:329/:340/:361–363 still resolve in the modified file | All resolve; the Brief-20/TP-18 edits sit around them; no citation drift | **Yes** |
| Operative conclusion | 0.6.9–0.6.11 Memories UI absent from every local ref | `MemoriesScreen.qml` = 153 lines in **all seven** local refs, zero take/filter/chip strings (regex sweep); `grep -ri 'oauth\|google_drive\|Google Drive\|PermissionController' client/` = **0**; `client/memories/` holds only BannerPolicy/MemoriesViewModel/VoyageStatsService (+ VoyageStatsService) — no `CaptureIndex.h` | **Yes** |

The "why this is not a Major" framing survives re-measure: `0e3e76f0` is skin-map wave docs only, `ea360cf4` touches one publish-report doc, `9d848b38` touches two CMakeLists version strings — none touches capture or Memories.

## Re-attack (mandate checklist) — what was re-opened and held

| Mandate item | Result |
|---|---|
| Inventory completeness | **Holds.** `docs/awt-memories-about-fix.md` absent as reported; exactly 8 `SESSION-HANDOFF-*` files (08-23/24/25/27/30/31, 09-03/09-06); `wave-memories-capture-spec/` contains exactly the six named files and no other `wave-memories*` folder exists; Brief 27 :27 corroborates the bare in-tree screen; `HANDOFF.md:13–14` (measure law), :119 (K-6 nine drafts closed), :121 (K-8 shipping check), :277–278 (OneDrive machine inventory), :303 (sailing 2026-09-26) all resolve. `--grep='#9[01234]'` returns 0 commits — see Nit 2 for the `-S` half. |
| Storage / Drive claims evidence-based | **Holds.** Brief 15 :9 ("Locked. Built, 2026-09-02."), :23 (seam lock), :29 ("media never captured is gone"), :136 (K3 ledger path/atomic write), :140 (K7 clocks[]), :142 (K9 offset order locked), :143 (K10 unscreened never clean), :146 (K13 `local_only`), :149 (K16 singleton), :151–:152 (K18/K19 voice), :154 (K21 one device id), :155 (K22 ship_at formula), :156 (K23 coords optional), :166 (K33 one index), :303 (no sidecar). Brief 18 :9 (`c121f4c`), :127 (K20 non-goal), :139 (K5 labels never sync), :140 (K6 descriptor), :141 (K7 GET-only), :144 (K10 empty chrome), :148 (K14), :151 (K17 paint path), :154 (K20 + rationale verbatim), :93 (K28 no source badge), :96/:99 (K29). Brief 19 :76/:77 (K3/K4), :113 (`c4d5419`). TDD-01 :643 (C27 exporter unbuilt). Brief 26 :68 (migration 020). Access-control :328/:329/:340/:361–363. Product-spec :984, :1340, :1345–1350 (Drive ≠ Photos), :1362–1364 (OneDrive superseded), :1452 (shortfall ruling), :1028/:1084/:1096 (§10.8–§10.10). App-spec :651–659 (two controls, `backup_targets` row), :676 ("information, not a gate"), :683–696 (Drive/Photos table). Every line opened. |
| §1.2-bis conflict settlement | **Holds.** Both K20 quotes verbatim (brief-18 :127, :154); the one-write-path-vs-entry reading stands; no second shutter stack anywhere in §3/§6/§11. |
| 0.6.11 gap checklist (§2.1/§4/§5/§6 wiring) | **Holds.** Launch-arg-only: `captureOpen` bound once at `AppFrame.qml:32`; every other write false at :50/:65/:130/:284/:314/:372 (grep-confirmed complete; :252 is the loader's `active:` read, not a write). Z-order 2/10/20 at :156–175. Refresh on activation only :219–220. Toast-only refusal: `CaptureSession.cpp:588–602` (`denied` + "Need the camera"), :478–494 ("Need the mic"); `QtMediaSource.cpp:409–425` `permitted` = device probe, no OS prompt; no `PermissionController` under `client/`; 1.5 s toast `CaptureBar.qml:123–127`, `Capture.openCamera()` :100, `TodayScreen.qml:37` `Platform.hasCamera` gate, `PlatformCapabilities.h:33`. Bare kind labels at `MemoriesViewModel.cpp:297–310`; `emptyLine` :24–27/:262–265; header cites :105–108/:131/:151/:200/:212/:241/:256/:280–281. |
| Share fail-closed | **Holds.** `MemoriesViewModel.h:131/:200/:256`, `app/main.cpp:216`, routing `AppFrame.qml:427–432` → `openScreening` :61–67. Untouched by the amendments. |
| Consume ABI / one index | **Holds.** `CaptureController.cpp:275–276` one static `FileCaptureIndex`; `SessionAttach.cpp:73–75` hands the same instance to Memories, :78 the GET-only descriptor; `CaptureIndex.h:103–124` contains all eight named consume ops; `CaptureController.h:20–21` singleton, :62–73 the eight write verbs; `tp_forbid_network` ×4 at `kit/CMakeLists.txt:31/:40/:53/:66`. |
| Word budget / chrome law | **Holds.** `word_budget_check.py:13` BIND_RE, :25 `CHROME_BUDGET = 24` — both still resolve after `bb404a47`'s +16 to that file; verbs-as-binds intact. |
| Done-when / PR plan | **Holds.** §4 items testable from tree/tests/device; §11 plans-only, gap-first, device pass last; the PR-1 GitHub re-measure remains the step that settles §2.1's shared-label hypothesis. |

## Majors

None.

## Nits

**Nit 1 — §1.3 row #91's "`app/CMakeLists.txt:314` pins 0.6.12 on `master`/`tp-2-emergency-sheet` and 0.6.6 on the other five branches" over-attaches :314 to tp-9.** Measured: tp-1/tp-4/tp-5/tp-8 pin 0.6.6 at :314, but `tp-9-intown-interview` pins 0.6.6 at **:320** (its :314 reads `set(QT_ANDROID_ABIS "arm64-v8a")`). §1.1's own phrasing is precise (it attaches :314 only to the two 0.6.12 refs); row #91's compressed phrasing is the overbroad one — the same class r1 called Nit 4. The row's substance re-measures true: no local ref carries a 0.6.9–0.6.11 bump. Fix: attach :314 to `master`/`tp-2-emergency-sheet` only (or note tp-9's :320).

**Nit 2 — §1.3's "(`git log --all --grep` and `-S` sweeps return nothing)" is half-false as literally run.** The `--grep` sweep returns nothing (verified). But bare `git log --all -S'#90'` (likewise #91–#94) returns 2–3 commits each — the hits are byte coincidences inside binary assets (`client/assets/models/yunet.onnx`/`sface.onnx` from `a5fa5eca`, `client/docs/look-lock/memories-night.png` from `1811210c`, a brochure PNG from `0a9568c9`), not PR mentions. The sentence's substance ("No local commit mentions any of #90–#94") is true. Fix: scope the claim to the `--grep` sweep, or add "the `-S` hits are binary-asset coincidences (onnx/png), not references."

## Locked (re-verified, unchanged from r2)

- **Drive destination 2026-08-15** (product-spec :1340; app-spec :651–659); Drive ≠ Photos (:1345–1350); OneDrive demoted (:1362–1364; HANDOFF :277–278); shortfall ruling (:1452). Exporter separate unbuilt work (TDD-01 C27).
- **One `CaptureIndex`** — Brief 15 seam lock :23 + K33 :166; Brief 18 K14 :148; `SessionAttach.cpp:73–75`; no `client/memories/CaptureIndex.h`.
- **One host / one write path** — §1.2-bis reading of K20, settled by Kelby's 2026-09-23 ask.
- **Share fail-closed** on `ScreeningService::ready()` — Brief 19 K3/K4; wiring chain re-verified.
- **Word budget 24**; verbs are binds, not literals.
- **GET-only memories descriptor** on the one `AssetChannel`; `tp_forbid_network` holds ×4.

## Open items

| # | Item | Severity |
|---|---|---|
| 1 | Row #91: stop attaching `app/CMakeLists.txt:314` to the 0.6.6 branches (tp-9's string is at :320) | Nit |
| 2 | §1.3: the `-S` sweep does not "return nothing" — five commits match, all binary onnx/png coincidences; scope the claim to `--grep` or note the binary hits | Nit |

**Verdict: Open: 2 (0 Major / 0 Minor / 2 Nit) — wave-ready for Kelby's read.** A fix-r3 applying items 1–2 is two one-line §1.3 re-points and moves no contract text; on its completion this review names `docs/reviews/wave-awt-memories-capture-v2/05-spec.md` as the final house artifact Kelby reads (it carries §1 "What we already have"). Implement remains blocked until Kelby says so after reading.

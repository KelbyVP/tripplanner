# Spec fix r1 — AWT Memories capture v2 (01-spec → 03-spec)

Review `02-spec-review-r1.md` verdict: **Open: 6 (0 Major / 2 Minor / 4 Nit) — wave-ready.** No Majors were raised, so this pass applies both Minors and all four Nits. Result: `03-spec.md`, the full amended spec (not a patch). No code, no PR, no publish.

Every fix was re-measured on disk before being written (2026-09-23):

1. **Minor 1 — exporter citation fixed (§1.4 item 4).** "The exporter that reads it is unbuilt" is now cited to `docs/tdd-01-architecture.md:643` (TDD-01 gap C27, close half 1.11). Measured: the sentence does not exist in `docs/design-brief-15-capture.md` (grep for "exporter" clean); the no-Drive/OAuth/`google_drive`-under-`client/` claim stands. §1.5 and the §3/§10 Drive rows now also name TDD-01 C27.
2. **Minor 2 — inference labeled (§2.1).** The shared-label mechanism is now a **working hypothesis**, not measured fact. Measured facts kept and tightened: `photoLabel`/`videoLabel`/`voiceLabel` return bare `"Photo"`/`"Video"`/`"Voice"` (`client/memories/MemoriesViewModel.cpp:297–310`, replacing the loose "296–300+"), and no filter/take row exists in any local ref of `MemoriesScreen.qml`. The §11 re-measure of #90–#94 settles the hypothesis before implement; §7's no-shared-label hard rule is unchanged and holds under either answer.
3. **Nit 3 — version lineage reworded (§1.1).** Now reads: no local ref pins ≥ 0.6.7; the last version string present in any local ref is 0.6.6 (`master` and the clean working tree both commit `QT_ANDROID_VERSION_NAME "0.6.6"`, `app/CMakeLists.txt:314` — verified both ways); the last commit worded as a version bump is 0.6.3 (`29cf0310`, 2026-09-20).
4. **Nit 4 — branch tip corrected (§1.1).** `tp-2-emergency-sheet` tips `bb404a47` (2026-09-23, skin-category-map docs commit); `c2c51289` is its parent (verified `git rev-parse` / `git log`).
5. **Nit 5 — product-spec sections repointed (§3).** Albums / print book / share links / retrospective now cite §10.8–§10.10 (Albums; Sharing and output; Resurfacing and retrospective). §10.4–§10.5 are the wardrobe link and the drafted entry.
6. **Nit 6 — attribution split (§1.4 item 1).** Brief 15 **K33** (line 166) = the one-index / no-second-type lock; the ledger path and no-sidecar law = **K3** (lines 136, 303), reinforced by Brief 18 **K14** ("One ledger … No sidecar", citing K3/K33).

Unchanged by design: the 0.6.11 dual-row + no-op + empty-state problem statement (§2) stays front and center immediately after the inventory; share stays fail-closed on `ScreeningService::ready()`; one `CaptureIndex`; GET-only channel; no Drive/backup policy invented; no implement code.

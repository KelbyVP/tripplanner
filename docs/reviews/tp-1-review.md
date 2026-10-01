# TP-1 Adversarial Review — PortEmergencyViewModel + 10-port phrasebook (Brief 23 PR 1 / PR #70)

**Scope:** adversarial review of the TP-1 change set (commit `77dc4aea` + docs commit `c2c51289` on branch `tp-1-viewmodel-phrases`, worktree `_work/wt-tp1`). Review focus per brief: access discipline (fail closed on access accidents), diary data integrity (no fake diary rows / invented placeholders), network confinement to `host/`, and test coverage. Findings graded major vs nit.

## Gate

PASS. `docs/reviews/tp-1-finish.md` exists, and the open work has workable commits: `77dc4aea "TP-1 ViewModel and 10-port phrases"` plus docs commit `c2c51289`, both on branch `tp-1-viewmodel-phrases` (tip of the worktree). The branch is clean (no uncommitted drift in `_work/wt-tp1`). Note: `gh` is not installed and `git fetch origin` fails with "Repository not found" from this box, so the GitHub PR #70 title/state could not be independently confirmed here; the local branch/commit content is verified and is what this review is based on.

## Design gate (re-run this run)

- `ctest -R "tst_port_emergency_vm|tst_port_phrasebook|tst_ports_view_model"` in `_work/build-tp1`: **3/3 pass**.
- Targeted add `tst_today_view_model`: **pass**.
- Full `ctest`: **126/130**; the 4 failures are `tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app`, `tst_qml_width_matrix`. None of these test TP-1 files (TP-1 touches no QML, no artwork, no InTown code); `tst_qml_*`/`tst_artwork_pipeline_log` are the known pre-existing master failures and `tst_qml_width_matrix` is the known missing-InTown-module env failure. **No TP-1 regression.**
- Word budget (`client/tools/word_budget_check.py`): **PASS** (chrome 24; TP-1 adds no QML, so chrome is unchanged).
- No-network sweep: no `QNetwork*` in any production client file. The only "network-ish" call in the new VM is `QDesktopServices::openUrl(QUrl("tel:..."))` (an RFC 3966 intent, not a network request) plus `QGuiApplication::clipboard()`. `Qt6::Network` is not linked into `TripPlannerClient`. **Client stays offline.**

## Verdict

**APPROVED — no major defects.** The PR is a clean, in-scope, well-tested client-only slice that matches the Brief 23 PR-1 spec (K2, K4, K6, K7, K11). It introduces no host/server changes, no new access-control surface, and no network I/O; it adds no QML, so the word budget is unaffected.

### K11 — language mapping (client/PortPhrasebookService.cpp)
`languageForPort()` now resolves all 10 Escape ports: es = Barcelona/Motril/Melilla/Ibiza/Palma de Mallorca; pt = Ponta Delgada/Madeira/Funchal; fr = Halifax/Sydney NS/Nova Scotia; en otherwise. The 5 previously-missing ports (Madeira pt; Motril/Melilla/Ibiza/Palma es) are now covered and asserted by `testAllTenPortsLanguageMapping` (asserts both the code and each port's own "Thank you" row). No substring collisions among the 10 names (e.g. "Melilla" does not contain "Ibiza"; "Ponta Delgada" does not contain "Palma"). Gibraltar and unknown ports fall through to `en` and correctly yield an **empty** phrase table (English is the app's native language, so no foreign table ships) — asserted by `testGibraltarResolvesEnglishWithNoForeignTable` and `testOperatorEqualsAndUnknownPort`.

### K2/K6/K7 — PortEmergencyViewModel (client/PortEmergencyViewModel.{h,cpp})
- `selectPort` is a true no-op on re-select (guard `if (m_portName == portName) return;`) and correctly resets a non-empty category filter when switching ports, emitting `categoryChanged`+`phrasesChanged` only when the filter actually changes. Verified by `testPortSelection` (spy count stays 3 on re-select) and `testCategoryFiltering`.
- `dialNumber` sanitizes per K6 (strips space/`-`/`(`/`)`/`.`) and, on desktop or when `openUrl` fails, falls back to copying the sanitized number and emitting `numberCopied()`. Verified for `+34 958 60 12 11`→`+34958601211`, `+1 (902) 423-8136`→`+19024238136`, and the empty-input no-op.
- `copyAddress` copies and emits `addressCopied()`; guarded against empty address.
- Unknown port falls back to "Ship Guest Services"/"Dial 0" with an empty phrasebook and empty emergency number — a legitimate directory fallback, not a fabricated record.

### K4 — TodayViewModel (features/today/TodayViewModel.*)
`isLandDay()` = valid date + non-empty port + kind ∈ {port, embark, disembark}; `portName()` returns `visiblePortName()`. This mirrors the existing `PortsViewModel::isLandDay` (client/PortsViewModel.cpp:24) exactly, so the new property is consistent with the established client-side land-day rule rather than introducing a divergent one. Both are `NOTIFY journalChanged`, consistent with every other day-derived property on this VM, and `notifyAll()` (wired to the repo's `changed`) plus `selectDate`/`restoreLastDate` keep them fresh; day-flip behavior is exercised by `landDayAndPortNameFollowsTheDayFlip` / `isLandDayFollowsTheDayFlip`.

### Diary / placeholder integrity
No diary/journal rows are fabricated. The new VM only reads `ITripRepository::visibleDay()`; `PortEmergencyViewModel` reads two static, compiled-in services. No invented diary rows or placeholders were introduced (the "Dial 0"/"Ship Guest Services" values are the real agent-directory fallback, not diary data).

### Access discipline / host confinement
TP-1 modifies nothing under `host/` and adds no PocketBase access or permissions surface; it is read-only client presentation logic. Access-control contract is untouched (as required). No fail-closed access path is introduced or regressed by this PR.

## Findings

- **MAJOR: none.**
- **NIT 1 (docs/commit-message accuracy):** the commit message and `docs/reviews/tp-1-finish.md` claim "tst_port_emergency_vm (7)" and "seven added tst_port_phrasebook tests." Actual counts are **5** slots in `tst_port_emergency_vm.cpp` and **6** new slots in `tst_port_phrasebook.cpp`. The `tst_today_view_model` count of 8 is correct. Non-functional; correct the numbers when the PR description is finalized.
- **NIT 2 (test gap):** `copyAddress()`'s early-return guard (`if (m_contact.address.isEmpty()) return;`) has no dedicated test asserting that `addressCopied()` is **not** emitted (and the clipboard is left untouched) for an unknown/empty-address port. `testUnknownPortFallback` uses a non-empty address ("Deck 5 Midship"), so the empty-address branch is unexercised. Low risk; add a small assertion if the suite is touched again.
- **NIT 3 (informational, out of scope):** `isLandDay()`/`languageForPort()`/`countryForPort()` each hard-code the port/kind vocabulary client-side, while `host/pb_hooks/day_kind_lib.js` keeps the canonical `day_kind_flags` table. This mirrors the pre-existing `PortsViewModel::isLandDay` hard-coding and is acceptable for PR 1, but three client copies of the port/language/kind vocabulary are a drift risk if the pack grows a new land kind or port. Not a defect for this PR.

## Residual / owed (from finish ticket, carried forward)
- Push + open PR #70 is still blocked on credentials (`origin` unreachable, no `gh`/token here). One-command finish from a credentialed box: `git push -u origin tp-1-viewmodel-phrases`, then open PR base `master`, title exactly `TP-1 ViewModel and 10-port phrases`.
- `tools/verify-ui.ps1` (Windows, 99% line floor) still owes one run on the Windows house box before merge.

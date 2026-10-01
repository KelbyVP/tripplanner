# Spec Review R2 — wave-flight-enter-share (adversarial, post 03-spec-fix-r1)

This round attacks the r1 amendments to determine whether each prior major from 02-spec-review-r1 is genuinely resolved rather than merely restated, with per-major clear/not-clear verdicts, cited evidence (docs/reviews/wave-flight-enter-share/01-spec.md, 03-spec-fix-r1.md), and any newly introduced defects classified as major or nit.

## Verdict

**All eight prior majors are cleared.** Each fix resolves its major by an explicit decision (migration split, network pin, side (a) of the seam contradiction, seat/confirmation semantics, edge-case behaviors, seam contract + acceptance mechanism, card added to shared surfaces) rather than by restatement, and the r1-fix note's claims about the amended spec check out against the current text of `01-spec.md`. No new majors found; three new nits (A–C below). Per-major adjudication follows, each with the attack attempt and the citation that closes it.

### M1 — Baseline coverage misstated — CLEAR

`01-spec.md:14` now states what `tst_travel_item_store.cpp` actually covers (clone-for-one/N :87–150, single-leg `shareText` :224–248, multi-leg persistence :250–312, lookup :314–336), flags the original "zero coverage" claim as corrected, and narrows the real gaps to multi-leg share **output**, `shareItem`, the N-assign entry point, and hotel-branch output pinning. The migration question r1 demanded is decided, not deferred: existing cases stay in the store test (01-spec.md:59, :73) and exact goldens live only in the new target while the store smoke stays loose `contains()` (01-spec.md:87; 03-spec-fix-r1.md:7, :25). Attack — two test binaries drifting apart: closed by that explicit ownership split. **CLEAR.**

### M2 — Test plan hits the production backend — CLEAR

`01-spec.md:86` pins `TP_TRAVEL_SYNC_URL` to an unreachable local endpoint in the new target's `main()` **before any store is constructed**, names both leak paths (ctor `loadLocal()`+`refreshRemote()`, per-save push), and asserts the env var is read per call so the fix is a test-side pin needing no production change; mirrored in Risks (01-spec.md:79) and carved out of the sync-protocol non-goal (01-spec.md:19); 03-spec-fix-r1.md:8. Attacks: (1) a store constructed before the pin — the "before any store construction" ordering covers fixture/static-init construction; (2) persistence leakage — the `QTemporaryDir` + `setStoragePath` line covers it. Residual observation (not part of the prior major, not verdict-changing): the pre-existing `tst_travel_item_store` target is not covered by this isolation plan; if it already runs green today that is today's accepted state, but the spec could say so. **CLEAR.**

### M3 — Seam vs hotel boundary contradiction — CLEAR

The spec picks side (a) and rewrites every clause r1 flagged as contradictory: the hotel branch of `shareText` is this wave's to move behind the seam with its **output** frozen byte-identical (01-spec.md:18), done-when 4 now says "not 'untouched'" (01-spec.md:59), done-when 5 covers both branches (:60), and done-when 6's baseline is anchored by a committed merge order — "sequencing is decided, not conditional" (01-spec.md:77, :61; 03-spec-fix-r1.md:9). Attack — the hotel wave could later claim `shareText`: the coordination section records the symbol-ownership split and flags the one hotel-side gap (the card) instead of editing that spec (03-spec-fix-r1.md:29), which is correct scope discipline for a review fix. No contradiction remains. **CLEAR.**

### M4 — Multi-leg share format lossy by design — CLEAR

`01-spec.md:34` requires each leg line to carry the leg's persisted `airline`/`flightNumber` when non-empty, explicitly forbidding synthesis from the header, and done-when 1 embeds that requirement (01-spec.md:56). The per-leg dates half of M4 is resolved as a recorded decision, not silence: the data model persists no per-leg date (01-spec.md:22, citing `saveFlightWithLegs` :381–401 and the lookup prompt :293–296), so dates stay top-level and a schema change is explicitly deferred. Attack — is the date deferral actually viable? Confirmed against the code: the leg objects persisted in `saveFlightWithLegs` (`host/TravelItemViewModel.cpp:381–401`) carry dep/arr airports, times, and seat but no date field, so emitting per-leg dates this wave would require inventing data. **CLEAR.**

### M5 — Assign seat/confirmation/legs semantics — CLEAR

`01-spec.md:46` pins all three gaps r1 identified: a non-empty seat replaces top-level `data.seat`, **every** `data.legs[*].seat`, and the rebuilt `details` seat segment (the lossy string splice at :543–548 is named and replaced); an **empty seat clears** all three, killing the unsafe silent-inheritance default; **confirmation is cleared** in every clone with a stated rationale (PNRs are per-passenger, 01-spec.md:47). All are test-pinned (01-spec.md:91: replace/clear across all three locations; done-when 3 at :58). Attack — does the code confirm the r1 diagnosis was real and the fix complete? Yes: `cloneForTraveler` (`host/TravelItemViewModel.cpp:524–552`) never touches `legs[*].seat` and never clears `confirmation`, so both fixes are necessary and D3's "rebuild the whole seat list" is the right shape (the existing splice at :543–548 truncates/overwrites a single joined string). **CLEAR.**

### M6 — Chooser edge cases — CLEAR

All five r1 edge cases now have defined behavior and a verification path: zero selection → confirm disabled (01-spec.md:48, :62); self (active traveler) excluded (:48); the `all` pseudo-traveler excluded (:48, with the store-side traveler model as the precedent); double assign → two cards as an explicit no-dedup decision matching today's clone-swap semantics (01-spec.md:23, :62, tested at :91); undo → out of scope with N per-item `deleteRemote` deletes named as the manual path and the confirm step as the only guard (01-spec.md:23). Empty `targets` → VM no-op is unit-pinned (01-spec.md:62, :91). Attack — is "no undo" defensible? It is recorded as a decision with its blast radius (N deletes, each syncing), not an omission. **CLEAR.**

### M7 — Unverifiable seam done-when — CLEAR

D4 now supplies both halves r1 demanded. Contract: anonymous-namespace helpers taking plain values (display name, data map, normalized leg list), with leg normalization re-homed into the seam and the non-reusability of `mapFromTravelItem`'s synthesis stated rather than glossed (01-spec.md:50). Acceptance mechanism: exact golden strings owned by exactly one target plus a concrete grep gate over the format-string literals (01-spec.md:52, :93), and the re-home is added to Touch points (01-spec.md:68). Attack — is the grep gate mechanically decidable? It greps a fixed literal set and requires matches only inside the seam block; "inside the seam block" is judged by a human against the anonymous-namespace region rather than by script, which is soft but checkable, and the goldens carry the hard verification. Residual softness is filed as new nit A (literal-list mismatch), not a verdict change. **CLEAR.**

### M8 — TravelItemCard.qml missing from shared-surface risk — CLEAR

The card is now in the Risks shared-surface list with the concrete rationale (it renders hotel cards; type chip at `TravelItemCard.qml:60`) (01-spec.md:77) and flagged in its Touch-points row (01-spec.md:69); the fix note additionally records that the hotel wave's §5 table omits the card too and that the flag is carried on this wave's side (03-spec-fix-r1.md:14, :29). Attack — the hotel-side gap is still open since the hotel spec was not edited, but a review fix note flagging it is the correct remedy within this job's scope; the merge-order commitment (hotel first, then rebase, 01-spec.md:77) bounds the exposure window. **CLEAR.**

## New findings from the r2 attack

### Nit A — Grep-gate literal list disagrees with the D4 list — NIT
D4's acceptance mechanism lists seven literals (`Are We There Yet`, `Departure: `, `Leg `, `Seat: `, `Confirmation: `, `Check-in: `, `Check-out: `) at `01-spec.md:52`, but the Test plan's grep at `01-spec.md:93` also includes `Arrival: `. Harmless (superset is stricter), but the two lists should match so the gate is one canonical copy.

### Nit B — Vague dependency on the hotel wave's `saveItem` change — NIT
Touch points says the store has "no changes in this wave (the hotel wave owns the `saveItem` acceptance-result change; this wave consumes it)" (`01-spec.md:72`), but no done-when or test states what is actually consumed — whether the new `tst_travel_item_viewmodel` is written against the amended `saveItem` signature/return, and what happens if the hotel wave's change shifts. One sentence naming the consumed symbol would close it.

### Nit C — Caption wording is "e.g." in D1 but "agreed wording" in the smoke — NIT
D1 offers the caption text as an example ("e.g. 'Saved items sync to the party automatically'", `01-spec.md:30`), while the manual smoke verifies "the agreed wording" (`01-spec.md:94`) and done-when 2 makes the copy the acceptance artifact (`01-spec.md:57`). Since the smoke is done-when 2's only verification path, pin the exact string (or drop "agreed" for "the D1 wording").

## Attack-vector coverage (r2)

| Attack vector | Result |
|---|---|
| Are prior majors merely restated? | No — each major maps to a decision + a checkable mechanism (goldens, grep gate, unit pins, smoke steps), not just prose. |
| Contradictions introduced by the fix | None found; the non-goals/Touch-points/done-whens now agree on the seam boundary and merge order (`01-spec.md:18`, :59–61, :72, :77). |
| Unsafe defaults remaining | None in the assign flow (empty seat clears, confirmation cleared, self/`all` excluded); test network isolation ordered before construction. |
| Fix-note accuracy | `03-spec-fix-r1.md` claims match the amended `01-spec.md` text; spot-checked code anchors held (`TravelItemStore.cpp:28–34`, `:96–101`; `TravelItemViewModel.cpp:381–401`, `:524–552`, `:554–601`). |
| Residual exposure | Nit A (list mismatch), Nit B (vague dependency), Nit C (unpinned copy); hotel-side card gap flagged, owned by cross-wave coordination. |

**Review status:** complete. 8/8 prior majors **cleared**; 0 new majors, 3 new nits. Review-only job: no code implemented, spec not edited by this review.

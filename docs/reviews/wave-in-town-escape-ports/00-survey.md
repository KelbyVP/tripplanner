# Wave: In-Town Escape Ports — Survey

This is a survey of existing work toward "In Town" escape plans for Halifax, Sydney NS, Azores (Ponta Delgada), Madeira, Gibraltar, and Barcelona. We are reviewing the design brief (docs/design-brief-20-in-town.md), the prior TP-20 wave output under docs/reviews/wave-remaining-drain/tp-20/, docs/in-town-prs.md, and the seeds/fixtures/content for these ports, plus open PRs/branches. The goal of this document is to establish what already exists per port and recommend whether to continue from existing work or write a new 01-spec.

## Sources surveyed (2026-09-23)

- `docs/design-brief-20-in-town.md` (rev 8, K1–K48, PR Plan 1–9) — the normative product spec.
- `docs/in-town-prs.md` — engineering PR specs for the same nine PRs (branch/verification per PR).
- `docs/reviews/wave-remaining-drain/tp-20/` — 01-spec, 02-spec-review-r1 (NOT execute-ready, 2 blockers), 05-implement (blocked, not executed), 06-code-review (APPROVED the stop). Also `00-inventory.md` for branch/PR provenance.
- Git state: local branches, `git log`, `git show` of the tp-9 branch and its report (`docs/reviews/tp-9-intown-interview.md`, branch-only).
- Content/seed files: `kit/data/intown/packs/2026.08.1.json`, `host/pb_hooks/intown_pack.js`, `kit/data/walk_methods/packs/2026.08.1.json`, `kit/data/vocabulary/packs/2026.09.1.json`, `client/fixtures/escape_full_journey.json` + `escape_day6.json`.
- Implementation tree: `kit/InTownFit.{h,cpp}`, `client/intown/*`, `client/qml/InTownScreen.qml`, `host/pb_hooks/intown_lib.js`, host tests.

## What already exists (product, not content)

Brief 20 PRs 1–9 are **implemented on master** (commits `9015c4a9` PRs 1–3, `5db6dc10` PRs 1–9, plus adversarial-review fixes `cd58575a`, `2ea619e3`, `b41449e9`):

- Kit: `InTownFit.{h,cpp}` with `InTownDay`/`PlaceWindow`/`assembleInTown`, tests `kit/tests/tst_intown_fit.cpp` and `tst_intown_assemble.cpp`.
- Client: `client/intown/` (InTownViewModel, InTownVoteService, TasteProfile/Service), `client/qml/InTownScreen.qml` (empty plate), `ITripRepository.h:178` `inTownWindows()` seam.
- Host: migration `022_intown.js` (tree-only per K40), `intown_lib.js` (`groupWindows`, `rebuildInTownWindows`, `mayCommit`, `postCommit`), `intown_pack.js` twin, `routes` commit tests, `intown_provider` tests (fake + spacexai).

In flight, not yet on master: branch **`tp-9-intown-interview`** (commits `1db9cc50` + `c15ef9a6`) adds Brief 20 PR 2 + the client half of PR 5 — `InTownPack` reader, `InTownInterviewSession` (14 questions, T4 projection), pack-backed shortlist with K41 auto-cant, K24 rank cycle with fourth-up refusal, K25 status copy, interview/shortlist QML plates. Local gates green (22+15+7 C++ tests, word budget 24/24); Windows `verify-ui.ps1` not run (sandbox is Linux). Its report lives only on that branch.

Known product gap (from tp-20, unrelated to per-port content): `INTOWN_DESCRIPTOR` in `host/pb_hooks/pipeline/descriptors.js` and `host/tests/schema/intown_schema.test.js` are missing. TP-20's spec was blocked by two verified spec bugs (descriptor demands `restamp-and-supersede`/`lastGoodStatuses` but `intown_windows` has **no `status` column**; the natural key in `022:49` is `(scope, place_name, country, first_date, last_date)`, not `(trip, …)`). A revised spec is the prerequisite. Also: `client/qml/intown/InTownCard.qml` (PR5 component) was never split out, and the uncommitted `country`→`text` edit in `022_intown.js` noted by tp-20 06-code-review is still riding in the working tree.

## Per-port state and gap (the wave's six ports)

Place keys are consistent between the fixture (`portTitle`) and the pack twins (`country:place_name`). Windows derive from vocabulary day-kind flags: `port` = ashore+deadline, `disembark` = ashore, no deadline (Barcelona disembark is in per K27), `embark`/`sea` are out.

| Port (place key) | Fixture days | Kit pack options | Host twin options | Walk berth | Gap |
|---|---|---|---|---|---|
| **Halifax** (`Canada:Halifax`) | day 6 fully dressed: `allAboardHhmm 16:30`, gangway 08:00, offset −180, leaveBy/travelMeta | 5 (3 activities, 2 dining) | 4 (2+2) | Pier 22 (17 min golden H1/H2) | Best served. Options still below the brief's 8–16/place and the 8–12-card shortlist target; needs dining that exercises meal-chain goldens |
| **Sydney NS** (`Canada:Sydney NS`) | day 7 bare ("A day ashore") | **0** | **0** (town pair only) | coords present | Entire option catalog missing; fixture day undressed |
| **Azores** (`Portugal:Ponta Delgada`) | day 12 bare | **0** | **0** (town pair only) | coords present | Entire option catalog missing; fixture day undressed |
| **Madeira** (`Portugal:Madeira`) | day 14 bare | **0** | **0** (town pair only) | coords present | Entire option catalog missing; fixture day undressed |
| **Gibraltar** (`UK territory:Gibraltar`) | day 15 bare | **0** | **0** (town pair only) | coords present | Entire option catalog missing; fixture day undressed |
| **Barcelona** (`Spain:Barcelona`) | disembark day 20 + stay day 21 ("stay in Barcelona") | 5 (3+2) | 3 (2+1) | none — stay origin is the pack `town` pair (K18/K43) | Has content but under-filled for a multi-day stay window (12–18 cards target); no stay-window golden content |

Out of this wave but present in the same packs: Motril, Melilla (host twin has 2 Motril rows; Motril 59-min walk is a golden), Ibiza, Palma de Mallorca.

## Pack drift to reconcile before adding content

The kit pack (`kit/data/intown/packs/2026.08.1.json`) and host twin (`host/pb_hooks/intown_pack.js`) have **diverged in shape**, not just content:

1. **Option ids differ** (`halifax-citadel` vs `hfx_citadel`) — votes/options reference option ids, so twins must agree.
2. **Tag vocabularies differ**: kit uses the closed interview vocab (K34/K44 with `veto_on_cant`); host twin uses free-form tags (`history`, `fort`, `views`, `must_see`) that `assertInTownTags`/generation would refuse or ignore, and carries no `veto_on_cant`.
3. **Field shapes differ**: kit `hours_open` in minutes + `cost_amount`/`cost_currency`; host twin `hours_open: "09:00"` strings, no costs.
4. Per the brief (Data model changes) the twin should be derivable/identical; today it is a hand-maintained second source.

Any content wave must land each port's rows in **both** files consistently (or reconcile first), else the client shortlist (pack-driven, per tp-9) and host generation disagree.

## Open PRs / branches (verified — nothing invented)

`origin` (git@github.com:KelbyVP/tripplanner.git) is **unreachable from this box** ("Repository not found"; `gh` not installed), so remote PR numbers cannot be re-verified now. Verified local state:

- `tp-9-intown-interview` — **in-town relevant**, unmerged, 2 commits (`1db9cc50`, `c15ef9a6`). Report on the branch names the intended PR: "TP-9 In Town interview and shortlist".
- `tp-4-sync-pull` (`672b22de`), `tp-5-voyage-stats-vm` (`5ef19a98`), `tp-8-prepare-readiness-cards` (`90a7dfd4`) — unmerged, 1 commit each. The wave-remaining-drain inventory (older) associated these with PRs #69/#72/#71 and TP-1 with #70; TP-1's commits (`77dc4aea`, `c2c51289`) have since **landed on master**, so that PR is likely merged/closed.
- `tp-2-emergency-sheet` — current branch; TP-2 emergency-sheet work is **uncommitted** in this worktree (client/qml/emergency/, PortEmergencyViewModel edits, docs/reviews/tp-2-emergency-sheet.md and many other untracked review docs).
- `master` — carries brief-20 PRs 1–9 and the skin-category-map work.

## Recommendation: continue from existing — do NOT write a new product 01-spec

The product (schema, kit fit/assemble, votes, commit route, interview+shortlist client) is built and tested; a fresh 01-spec for the feature would blindly re-spec Brief 20. The real gap for this wave is **content and one blocked seam**:

1. **Content wave (this wave's core)**: populate option rows for Sydney NS, Ponta Delgada, Madeira, Gibraltar — and top up Barcelona (stay window) and Halifax — to the brief's 8–16 rows/place, in **both** pack files, on reconciled ids/tags/fields, using the closed vocabulary and `veto_on_cant`. Dress the bare fixture days (gangway/allAboard/offset) so port-call windows actually derive, mirroring the Halifax day-6 shape.
2. **Reconcile the kit/host pack twins first** (one small spec/PR: shared shape, ids, tag vocab, hours format).
3. **TP-20 revision, not re-spec**: finish `INTOWN_DESCRIPTOR` + `intown_schema.test.js` from a corrected spec per `02-spec-review-r1.md`'s three revisions (drop `restamp-and-supersede`/status or give the subject one; natural key `(scope, place_name, country, first_date, last_date)`; assert ENQUEUE/ALL + `assertAgainstSchema`). Until the descriptor exists, host-side option *generation* is missing — pack rows still paint client-side via tp-9's pack reader, so content work is not blocked.
4. **Land the in-flight client work**: tp-9-intown-interview merge (after the Windows gate) is what turns the added content into a visible interview → shortlist → vote flow.

Suggested next artifact for this wave: a `01-spec.md` scoped to items 1–2 (per-port content + twin reconciliation), citing Brief 20 K8/K11/K32/K34/K44 for closed vocab and facts-only rules — not a re-spec of the product.

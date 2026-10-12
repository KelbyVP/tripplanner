# 02-spec-fix r1 — wave-embark-pack-money

Result note for the spec-fix pass on `docs/reviews/wave-embark-pack-money/01-spec.md`, folding the seven majors and nine nits from `02-spec-review-r1.md`. Spec text only: no code, no migrations, no `:8091` writes, no seed run, no production, no GUI, no PR. Branch `wave/embark-pack-money-spec-fix` cut from `origin/master` at `87ed0898`; the review and the original spec were read from `origin/master` via `git show` (the working tree was on another wave branch at start).

## Majors

- **M1 — Money empty-plate condition.** All three assertions of "empty plate only when no itinerary exists" restated as *plate shows iff there are no foreign-cash-bearing day rows (`!Money.hasForeignCashNeeds`)*: intro paragraph, the Problem/Money bullet, and the Money done-when. The Problem bullet now cites `client/qml/money/MoneyScreen.qml:10` and `client/money/money_view_model.cpp:104-123` and calls out explicitly that a repository full of day rows whose countries all map to USD legitimately shows "No foreign cash needed". Verified against the tree: `showingEmpty: !Money.hasForeignCashNeeds` and the country→currency if/else.
- **M2 — Day-row inventory done-when.** New done-when 3: record the repository's actual day rows (count, countries, kinds) before judging any Money grouping, against the exact strings in `money_view_model.cpp` — `"UK territory"`/`"Gibraltar"` → GBP, `"Spain"`/`"Portugal"` → EUR, `"Canada"` → CAD, anything else → USD (`:111-118`), port days only for `kind == "port" | "disembark"` (`:106`). Off-vocabulary spellings are a data finding, not a code failure. The old OQ2 "Step 2 must pin this" dangling reference now points at this done-when, as does the Money-data-ambiguity risk.
- **M3 — `item_states` schema pre-check.** Done-when 2 now requires fetching the target server's `packing_plans` collection schema and asserting `item_states` before any check-off claim; the wrapper's field check (`ops-brief07-packing.ps1:15-20`) covers only trip/traveler/user_edited/lines/gaps. If `020` is unapplied the pre-check fails and is reported as an ops blocker — this wave does not apply migrations (kept consistent with the existing non-goal).
- **M4 — Production-write posture.** Done-when 1 now requires, before the seed: a `pb_data` backup (rollback is a pb_data copy, `restore-rehearsal.ps1:8-11`), the resolved Base URL recorded with the results (default `http://100.102.12.105:8091`, overridable, `ops-common.ps1:15,44`), and a rollback note. This job performed no seed.
- **M5 — `--force-pack` ordering.** Done-when 1 pins: run without `--force-pack` first; if refused, record the refused plan ids, gap reasons, and explicit `user_edited` impact before any forced run (`escape-packing.mjs:198` — forced runs overwrite traveler-edited plans). The bare "`--force-pack` as needed" phrasing is gone.
- **M6 — Transcript redaction.** The result done-when requires all captured commands/output redacted before committing: no `TP_ADMIN_PASSWORD`, no auth tokens, no superuser `Authorization` headers.
- **M7 — IN_PROGRESS marker.** The line-5 `(Working draft — Status: IN_PROGRESS)` marker deleted; `## Status: COMPLETE` is the single terminal status.

## Nits folded (all one-line spec edits)

- **N1** — "~28-item" pinned to the deterministic counts: 28 items for Kelby, 30 for Jill (`reference-trip-data.js:142-185`; recount confirmed: 18/20 explicit entries + 10-piece staples spread each).
- **N2** — `tst_day_trip_repository.cpp` corrected to `host/tests/` (backwards parenthetical removed — no client copy exists); `tst_shell.qml` → `app/tests/qml/tst_shell.qml` (:63,110); `NavIcon.qml` → `app/qml/components/NavIcon.qml:93,103`.
- **N3** — Fixture range corrected to `reference-trip.js:486-503`.
- **N4** — Results filename pinned to `03-verify.md` (the `02-` prefix is taken by `02-spec-review-r1.md` and this note, `02-spec-fix-r1.md`).
- **N5** — Touch points now name the wrapper's load-bearing deps: dots `ops-common.ps1` and runs `sync-packing-climate.mjs` before seeding.
- **N6** — Non-goals name both Pack honest-empty plates: "No plan on the server." pre-seed vs "No items in this plan." with empty-lines plans (`tst_pack_view_model.cpp:102,246`).
- **N7** — Post-run duplicate check has a named owner: a trip+traveler-grain query on `packing_plans` asserting exactly one plan per traveler; the seed-time `PACKING_PLAN_DUP` refusal (`escape-packing.mjs:194`) does not catch pre-existing duplicates.
- **N8** — The "no PATCH to `items.state`" negative is now evidenced, not assumed: queue unit tests plus a server-side observation (request log / proxy / inspected empty pending queue).
- **N9** — Done-when 2 requires the exact commit/build tested to be recorded (cross-ref the branch-state risk).

## Renumbering note

The new inventory done-when is inserted as done-when 3 (it must run *before* judging Money), so the original done-when 3 (Money, restated per M1) is now done-when 4, results 5, board 6. Done-when 2 (check-off, M3) and done-when 1 (seed, M4/M5) keep their numbers.

## Constraints honored

No merge, no push to master, no `gh pr create`, no migrations applied, no writes to `:8091` or the production `pb` tree, no `git restore`/`clean`/`reset --hard`/`stash`/path checkouts, no GUI launch, no seed run. Only files changed in this branch: `01-spec.md` (amended) and this note.

## Shas

- Spec amendment: `8ffe2e0b` (`8ffe2e0b3fabe4179a2b6091b62bee1fce719598`) on `wave/embark-pack-money-spec-fix`.
- This note: recorded in the job conclusion after push (final push sha).

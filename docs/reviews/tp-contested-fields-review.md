# Review: `tp-contested-fields-spec.md` (reviewer wave ticket)

Predecessor result `docs/reviews/tp-contested-fields-spec.md` exists and was read in full
(264 lines, written 2026-09-25, read-only research spec). This review checks the two
commitments the spec makes under the B-7 write-up: (a) if no written resolution rule exists,
the spec must say blocked and name the missing decision; (b) if a written rule exists, it
must state that rule exactly. The spec takes case (b): it asserts the rule is written in
`docs/product-spec.md` §13.2, `docs/tdd-01-architecture.md` §6.9, and the D-3 closing
records, and states the rule in its §3. The rest of this review verifies each of those
claims against the tree, one source at a time, before the ship line.

## What was checked (measured, tree tip `76868cc8`)

- **Predecessor present.** `tp-contested-fields-spec.md` exists and was read in full. No
  stop-the-line "missing input" fault.
- **B-7 origin row.** `docs/HANDOFF.md:144` carries the exact "unioned and never cleared
  because no resolution path exists" sentence; `CLAUDE.md:142` (wave-19 row) carries the same
  "Open from that review" claim. Both match the spec §1/§2 quotation.
- **Write-ups absent.** `_work/` has no `logs/` directory, so `_work/logs/2026-09-03/B-7.md`
  and `B-7-review.md` are not on disk — the spec §1 "absent from this checkout" claim holds.
  The spec's reconstruction from in-tree docs is therefore the correct fallback, not a guess.
- **Closing record.** `docs/decisions-2026-09-03.md:321-326` strikes the B-7 finding and records
  the D-3 close (proposals, `decideConflictClose` applying 6.9 pass 1, route stamping
  `conflicts.resolution` and subtracting settled fields, delete closing abandoned rows, client
  half still open). Matches the spec §2 item 1 quotation.
- **TDD §6.9.** `docs/tdd-01-architecture.md:587-613`. Envelope keys (`:591`), outcome table
  (`:593-601`), "delete never wins over an unseen edit" + the while-contested invariants
  (`:603`), AFTER_WRITE denormalization (`:607`), the pass-1 clearing rule and pass-2 scope
  (`:609`), and the D-3 closing paragraph (`:611`) all match the spec §3.2 restatement. The
  pass-1 rule is quoted verbatim: "A tap is a proposal, not a resolution. Agreement of all
  participants, or owner override, clears contested."
- **Product policy.** `docs/product-spec.md:1144-1169` §13.2 matches the spec §3.1 bullets line
  for line (LWW rejected, `Conflict` record, nothing discarded, notify contributors only,
  side-by-side, thread, any-participant-proposes / owner-after-set-period, mark-in-conflict,
  recorded-who-and-why, money/bookings never auto-resolve, independent edits merge).
- **No `resolved_value` column.** Migration `002_collections.js` defines `conflicts` with
  `entity_ref, field, versions, participants, thread, resolution` — no `resolved_value`. The
  spec §3.2 note ("§6.9 names the concept but the tree carries no such column; do not add one")
  is correct; a fix job will not find the field.
- **Access contract.** `docs/access-control-contract.md:182-190` (createRule null, updateRule
  repeats read rule, deleteRule null) and `:339` (T6, `participants` denormalized by
  `assertConflictParticipants`) match the spec §3.2 access-rule statements.
- **Server contract (spec §3.3) against `sync_lib.js` / `routes_lib.js`.** Every cited line
  holds: proposed = SEQUENTIAL + CONVERGENT + `__deleted` (`sync_lib.js:86-91,142,159`);
  `decideConflictClose` sole author, route sole caller (`sync_lib.js:254`; `routes_lib.js:449`);
  REPLACE-not-append (`sync_lib.js:238-240,261-267,272`); settled = all standing signed versions
  equal the server value (`sync_lib.js:275-283`); owner override settles outright
  (`sync_lib.js:273`; `routes_lib.js:336-343,463`); unsigned proposal settles nothing
  (`sync_lib.js:268-271`); union-then-subtract (`routes_lib.js:368-380`; `sync_lib.js:215-228`);
  settle-before-save (`routes_lib.js:364-367`); delete closes first
  (`routes_lib.js:345-357,482-490`); proposed field with no open row settled by definition
  (`routes_lib.js:434-436`); `participants` one author (`routes_lib.js:495-497`;
  `after_write_lib.js:614-628`); push result contract
  `{uuid,outcome,applied,contested,proposed,settled}` (`routes_lib.js:386-393`).
- **`conflicts.resolution` route-only writer.** Grepped `host/pb_hooks` + `host/pb_migrations`:
  the only `.set("resolution", …)` writers are `routes_lib.js:466` (settleProposed) and
  `:487` (closeAllConflicts). No client write path, no second server writer. The spec §3.3
  "stamped by the route only" claim holds.
- **Pinned tests (spec §3.4).** `host/tests/access/routes_lib.test.js:462-669` holds the D-3
  block with all seven cited titles verbatim; `host/tests/access/sync_lib.test.js:275` and the
  D-3 describe at `:405`; `host/tests/access/phase1_after_write.test.js:61-70`
  (contested_fields normalization). All present.
- **Client half unbuilt.** Exact-token sweep for `contested_fields` across `client/`, `kit/`,
  `features/`, `app/` returns zero matches; `docs/app-spec.md:1862` lists the conflict sheet as
  "Not built". The spec §2 item 4 and §0 "client half genuinely unbuilt" claims hold for the
  PocketBase column / UI-painting half.
- **D-3 implement diff (`5bf77cb9`).** Ancestor of tip `76868cc8` (measured via
  `git merge-base --is-ancestor`, not copied). The diff (`sync_lib.js`, `routes_lib.js`, plus
  tests) implements exactly the pass-1 rule the spec states — same proposal semantics,
  REPLACE, unanimity/owner-override settle, unsigned-settles-nothing, union-then-subtract,
  settle-before-save, delete-closes-first. The commit message itself names the rule "TDD 6.9
  pass 1, not an invention," matching the spec §0 verdict that nothing was invented.

## Findings

### Blocking
None.

### Non-blocking observations
1. **`sync_lib.js` line range for `resolutionNote` is slightly off.** Spec §3.3 cites
   `sync_lib.js:286-299` for the resolution-note behavior; the function body is `:297-304`
   (`:286-287` is the `RESOLUTION_MAX` constant and its comment, `:289-296` the doc comment).
   The described behavior ("settled by <user> at rev <n>", no second timestamp, empty author
   answers `""`) is accurate; only the trailing line number is short. Cosmetic.
2. **Client sweep is scoped to the exact PocketBase token.** The sweep proves zero matches for
   `contested_fields`, but `client/sync/WriteQueue.{h,cpp}` and the vendored
   `kit/vendor/sync/...` do carry a C++ local contested-mark half (`sync_contested`,
   `WriteQueue::contested`, `contestedFields`). The spec is not wrong — §4.1 item 4 already
   concedes "the vendored `TripPlannerSync` `applyResult` already holds contested marks" — but
   the "client half is unbuilt" framing is precisely about the UI-painting / side-by-side sheet
   / tap-is-a-proposal surface (TDD step 5.3), not the transport's local store. No change
   needed; noted so the fix job reads the sweep as "no UI paints it," which is what step 5.3 owns.
3. **`5bf77cb9` also carries an unrelated fix.** The D-3 commit bundles a gate-summary-parse fix
   (`tools/verify.ps1`, `host/tests/tools/gate_summary_parse.test.js`) for a `PASS`/`FAIL`
   misread. It is outside the contested-fields rule and the spec correctly omits it; noted only
   so a reader diffing the whole commit is not surprised.

## Verdict on the B-7 fidelity question

The B-7 write-up's premise ("no resolution path exists") was true on 2026-09-03 but is stale
for the server half: D-3 (2026-09-04) built the resolution path, and a written clearing rule
exists in the tree. The spec therefore takes the correct branch of the assignment's two cases:
because a written rule **does** exist, it states that rule **exactly** — quoting TDD §6.9 pass 1
verbatim, restating product-spec §13.2 line for line, and pinning the as-built server contract to
named functions and verified line numbers. It does not invent policy, it does not mark the work
blocked, and it correctly names the one genuinely unset number (the pass-2 owner-override timer
duration, "after a set period") as a pass-2 parameter rather than a missing Kelby decision. The
remaining work is the client half (TDD step 5.3), which the spec scopes to exactly what the
written rule requires and deliberately excludes pass 2.

## Ship / do-not-ship

**SHIP.** The spec faithfully reflects the B-7 write-up: a written resolution rule exists and is
stated exactly; the not-blocked verdict is correct; no blocking finding. Non-blocking items 1–3
are cosmetic or scope clarifications and do not gate the fix job.

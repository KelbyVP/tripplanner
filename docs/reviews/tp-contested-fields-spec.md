# `contested_fields` resolution — research spec for the B-7 residual

Written 2026-09-25. Research only; this file changes no code.

Measured tree state at writing: branch `docs/awt-memories-capture-v2-amend-r1`, tip `76868cc8`
(2026-09-23). Defect D-3's commit `5bf77cb9` (2026-09-04, "Defect D-3: a contest can end. The
merge shipped without its resolution.") is an ancestor of that tip — verified with
`git merge-base --is-ancestor`, not copied from a ledger.

## 0. Verdict

**A written resolution rule exists. This is not blocked, and no Kelby decision is missing.**

The rule is written in three places: `docs/product-spec.md` §13.2, `docs/tdd-01-architecture.md`
§6.9, and the D-3 closing records in `docs/decisions-2026-09-03.md` and TDD §6.9. The fix job
implements that written rule. It must not invent a policy.

The assignment's premise — "`contested_fields` is unioned and never cleared because no
resolution path exists" — was true when the B-7 review wrote it (2026-09-03) and is **stale for
the server half**: defect D-3 built exactly that resolution path on 2026-09-04, and it is in
this tree. What remains unbuilt under the written rule is the **client half**, which
TDD §8 step 5.3 owns, plus two doc rows that still carry the stale claim.

## 1. Origin

`docs/HANDOFF.md:144`, row B-7, says:

> Still open there: `contested_fields` is unioned and never cleared because no resolution path
> exists, and the four routes have no live-server test. Write-ups
> `_work/logs/2026-09-03/B-7.md`, `B-7-review.md`.

`CLAUDE.md`'s wave-19 row carries the same "Open from that review" sentence.

The two write-ups it points to are **not on disk in this checkout**: `_work/` holds no `logs/`
directory at all. `host/tests/docs/state_truth.test.js` audits `docs/` paths only, so no gate
catches that. This spec reconstructs the finding from the documents that do exist on disk, and
from the code and tests.

## 2. What the research found

1. `docs/decisions-2026-09-03.md:321-326` **strikes the B-7 finding** and records the closing:
   "Fixed 2026-09-04 (defect D-3): a push reports the fields it wrote with knowledge as
   proposals, `sync_lib.decideConflictClose` applies 6.9 pass 1's rule (agreement of all
   participants, or a scope owner's override), the route stamps `conflicts.resolution` and
   subtracts the settled fields, and a delete closes the conflict rows it would otherwise
   abandon. The client half stays open: nothing paints `contested_fields` yet (TDD step 5.3)."
2. `docs/tdd-01-architecture.md:611` records the same closing under §6.9, ending: "The client
   half is still step 5.3: nothing in `client/` paints `contested_fields` yet, so no screen
   shows or clears the mark."
3. The code on disk carries the D-3 implementation (section 3.3), and its tests pass in the
   tree (`host/tests/access/routes_lib.test.js`, D-3 block).
4. A sweep of `client/`, `kit/`, `features/` and `app/` for `contested_fields` finds **zero**
   matches (measured 2026-09-25). `docs/app-spec.md:1862` still lists the conflict sheet as
   "Not built". The client half is genuinely unbuilt.

So the HANDOFF B-7 row and the CLAUDE.md wave-19 sentence are stale prose, superseded by the
D-3 closing record nine days before this writing. The other B-7 open item — the four sync
routes have no live-server test — is real and untouched by this spec; it keeps B-7 as its
owner row.

## 3. The written rule, spelled out

This is the rule the fix job implements. Nothing here is invented; every line cites its source.

### 3.1 Policy — `docs/product-spec.md` §13.2 (`:1144-1169`)

- Last-write-wins is rejected. Silently discarding a traveler's input is the worst outcome.
- When two or more users edit the same field offline and the edits disagree, the app creates a
  `Conflict` record. It does not choose.
- Nothing is discarded: every version is preserved with its author and timestamp.
- Everyone who contributed is notified, and only them (pass 2; see 3.5).
- The app shows the versions side by side, with who entered what and when.
- A thread attaches to the conflict (pass 2).
- Any participant proposes a resolution. It applies when the participants agree, or when the
  scope owner decides after a set period.
- The field is marked in conflict everywhere it appears until resolution. No screen shows a
  contested value as settled fact.
- The resolution is recorded with who decided and why.
- Money and bookings never auto-resolve. They always go to the participants.
- Genuinely independent edits merge. Two users adding different photos is not a conflict; two
  users setting a different dinner time is.

### 3.2 Mechanism — `docs/tdd-01-architecture.md` §6.9 (`:587-613`)

- `conflicts` is T6. Access rule: current member AND (`participants` OR owner). The membership
  conjunct is load-bearing (I1 after revoke) (`:605`; `docs/access-control-contract.md:339`).
- `conflicts` rows are **never deleted** and **never client-created**:
  `createRule` is null (the server merge route creates the row),
  `deleteRule` is null (`docs/access-control-contract.md:182-190`).
- Detection: `rev` on every synced collection, server-incremented. Push envelope keys:
  `uuid`, `user_id`, `updated_at`, `deleted`, `device_id`, `base_rev`, `changed` — where
  `changed` is `{ field: { base, value } }`, because a client that sends only the new value
  cannot be merged at all. Merge runs only on `POST /api/tp/sync/push`; model hooks have no
  request body (`:591`; `host/pb_hooks/sync_lib.js:73-76`).
- Outcome table (`:593-601`): equal revs → sequential apply; lower rev + equal content →
  independent apply; lower rev + incoming equals server → convergent apply; lower rev + both
  differ → conflict on `f`; delete against an unseen edit, or an edit against a server delete,
  → conflict on `__deleted`.
- **A delete never wins over an unseen edit.** While contested: the server keeps its value; the
  incoming write appends to `versions[]`; `contested_fields` gains `f`; the writer keeps its
  local value marked contested (`:603`).
- Denormalize `contested_fields` via `AFTER_WRITE` (`:607`).
- **The clearing rule (pass 1, step 5.3)** (`:609`): "A tap is a **proposal**, not a resolution.
  Agreement of all participants, or owner override, clears contested."
- Pass 2 (`:609`): thread, timer, notification, `mergeSetFields`, `decision_reason`. Pass 2 is
  **not** this fix job's scope (see 4.2).
- There is **no `resolved_value` column**: §6.9 names the concept ("empty until a person
  decides"), but the tree carries the standing answer in the entity row's own value plus
  `versions[]`, and the decision in `conflicts.resolution`. A fix job looking for a
  `resolved_value` field will not find one, and must not add one.

### 3.3 The server contract as built (D-3) — one line each, with the code

- **What counts as a proposal.** A push reports `proposed` = the fields it wrote with
  KNOWLEDGE: SEQUENTIAL (its `base_rev` is the server rev) and CONVERGENT (both sides already
  hold the value), plus `__deleted` when a writer at the current rev saw the delete contest and
  declined to delete. **INDEPENDENT proposes nothing**: its writer never saw the rev that made
  the row contested (`sync_lib.js:86-91,142,159`; `host/pb_hooks/sync_lib.js` `decideRow`).
- **One author of the close rule.** `sync_lib.decideConflictClose` is the only author of what a
  proposal does to a conflict row (`sync_lib.js:234,254-284`). The route is its only caller
  (`routes_lib.js:449`).
- **REPLACE, not append.** The proposer's earlier version of the field is replaced, because a
  person holds one position at a time (`sync_lib.js:238-240,261-267,272`).
- **Settled means unanimous on the server's value.** A proposal settles when every standing
  signed version of the field equals the value the server now holds (`sync_lib.js:275-283`).
- **Owner override.** A scope owner's proposal settles the field outright
  (`sync_lib.js:273`; the route supplies `ownerOverride` from `callerFacts`,
  `routes_lib.js:336-343,463`).
- **An unsigned proposal settles nothing**, override included, because `conflicts.resolution`
  names the person who ended it (`sync_lib.js:268-271`).
- **The resolution note.** `resolutionNote` answers `"settled by <user> at rev <n>"` and
  nothing else — no second timestamp, because the row carries `updated` already; an empty
  author answers `""` and the caller leaves the row open (`sync_lib.js:286-299`).
- **Union, then subtract.** On every push the route sets
  `contested_fields = contestedWithout(contestedAfter(existing, conflicts), settled)` — the
  union D-3 found missing its inverse (`routes_lib.js:368-380`; `sync_lib.js:209-228`).
- **Settle before save.** The conflict rows are separate records; settling after the entity
  save would be a second server-incremented rev for one push (`routes_lib.js:364-367`).
- **Delete closes first.** Before `app.delete`, the route stamps a resolution on every open
  conflict row of the entity (`routes_lib.js:345-357,482-490`). Otherwise the rows point at
  nothing and no later write can ever answer them.
- **A proposed field with no open conflict row left is settled by definition** — which also
  clears a flag whose rows somebody else already resolved (`routes_lib.js:434-436`).
- **`participants` has one author.** `AFTER_WRITE.conflicts = assertConflictParticipants`
  derives it from `versions[].by` and refuses a row that names no signed author; the push route
  never sets it (`routes_lib.js:495-497`; `after_write_lib.js:614-628`; TDD step 1.9, C42).
- **Push result contract for clients.** `POST /api/tp/sync/push` answers per row:
  `{ uuid, outcome, applied, contested, proposed, settled }` (`routes_lib.js:386-393`).
- **`resolution` is stamped by the route only.** No client write path, and no second server
  writer, sets `conflicts.resolution`. The access contract's `updateRule` sentence ("a
  participant records their choice... a scope owner may decide") describes who the rule would
  admit; the built flow carries every decision through the entity push, and
  `sync_lib.decideConflictClose` stays the rule's one author.

### 3.4 The tests that pin the rule — do not weaken any of them

`host/tests/access/routes_lib.test.js:462-669`, the D-3 block:

- "the contester agreeing with the server value clears the flag" — `contested_fields` loses the
  answered field, keeps the untouched one (`:493-525`).
- "the token signs the proposal, never the claimed user_id" — a spoofed `user_id` in the
  envelope signs nothing (`:527-546`).
- "a non-owner leaves another participant's disagreement standing" — the proposal is recorded
  (2 versions now) but nothing settles (`:548-575`).
- "a scope owner overrides an outstanding disagreement" — flag clears, resolution stamped
  (`:577-595`).
- "keeps the author who settled a contest already over" — an existing resolution is never
  overwritten (`:597-616`).
- "a delete closes the conflicts it leaves behind" (`:618-643`).
- "an uninformed write proposes nothing and settles nothing" — INDEPENDENT, even from an owner
  (`:645-669`).

Supporting: `host/tests/access/sync_lib.test.js:275` (every stored-json shape readable),
`host/tests/access/phase1_after_write.test.js:61-70` (contested_fields normalization in
AFTER_WRITE).

### 3.5 What pass 2 adds, and what it does not change

Pass 2 (TDD §6.9 `:609`): thread, timer, notification, `mergeSetFields`, `decision_reason`.
§13.2 items 2 (notify contributors only), 4 (thread), and the "why" half of item 7 land there.
One §13.2 phrase has no value set anywhere yet: "after a set period" — the owner-override
**timer's duration**. Nothing built depends on it, and nobody has chosen it; that is a pass-2
parameter, not a blocker for this fix job. It is named here so it is not mistaken for the
missing decision the assignment's blocked case asks about.

## 4. What the fix job does

### 4.1 The remaining half of the written rule: the client (TDD §8 step 5.3)

The server half is built and pinned. The client half is unbuilt — no file under `client/`,
`kit/`, `features/` or `app/` mentions `contested_fields`. The fix job implements step 5.3's
client surface against the contract above, and nothing else:

1. Screens that paint a synced row read `contested_fields` and never present a contested value
   as settled fact (§13.2 item 6; §6.9 `:603`).
2. A side-by-side sheet on a contested field shows the versions with author and time
   (§13.2 item 3). The data is the `conflicts` row(s) whose `entity_ref` is
   `<collection>/<record id>` and whose `resolution` is empty (`routes_lib.js:396-423`).
3. A tap in that sheet is a **proposal**, not a resolution: it writes the chosen value to the
   entity through the ordinary sync push — envelope with `base_rev` and
   `changed: { field: { base, value } }` — and the server's proposal machinery does the rest.
   The client consumes the push result's `contested`, `proposed` and `settled`
   (`routes_lib.js:386-393`) to update its marks.
4. The writer keeps its local value marked contested on a conflict outcome; the client never
   drops its own value because the server disagrees (§6.9 `:603`; the vendored
   `TripPlannerSync` `applyResult` already holds contested marks — TDD §8 step 5.3 row,
   `docs/tdd-01-architecture.md:962`).
5. Money and bookings never auto-resolve (§13.2 `:1166`). Any screen the fix job builds over
   money or booking collections shows the contest; it never applies a value on its own.
6. No second resolution writer. The client never writes `conflicts.resolution`, never writes
   `participants`, and never subtracts from `contested_fields` directly — clearing happens when
   the server subtracts on a settling push (3.3).

Scope discipline: step 5.3 owns this surface. Pulling in pass 2 (thread, timer, notification,
`mergeSetFields`, `decision_reason`) is a separate step and a separate PR — the PR contract's
"one step, one pull request" applies.

### 4.2 Adjacent work this spec deliberately does not own

- The four sync routes have no live-server test — the other B-7 open item
  (`docs/decisions-2026-09-03.md:327`). Same owner row, separate work.
- The two stale doc rows: `docs/HANDOFF.md:144` (B-7 row) and `CLAUDE.md`'s wave-19 B-7
  sentence still say "unioned and never cleared because no resolution path exists". A
  documents-only PR should replace those sentences with the D-3 closing and the remaining
  client half, phrased as a closing record (name the commit, not the claim) so
  `host/tests/docs/state_truth.test.js`'s rotting-claims rules stay satisfied. Documents-only
  PRs still paste both existing gate PASS lines.

### 4.3 Gates

The client half is a Client-gate change (HANDOFF gate table: briefs 10–19 and Phase 3/4 rows →
Client). The doc-row correction is documents-only. Both follow the five-part PR contract in
`docs/HANDOFF.md`.

## 5. Blocked-decision check

The assignment's blocked case — "no written resolution rule exists anywhere in the repo docs →
the spec must say blocked and name the missing decision" — does not apply:

- Policy: `docs/product-spec.md` §13.2 (written before the merge shipped).
- Mechanism and clearing rule: `docs/tdd-01-architecture.md` §6.9 pass 1 (`:603`, `:609`).
- The rule as implemented: the D-3 closing records (`docs/decisions-2026-09-03.md:321-326`,
  TDD §6.9 `:611`).

Nothing in the remaining work needs a decision only Kelby can take. The one unset number —
pass 2's "after a set period" override timer — belongs to pass 2 and blocks nothing here.

## 6. Sources

| Fact | Source |
|---|---|
| B-7 row and its premise | `docs/HANDOFF.md:144`; `CLAUDE.md` wave-19 row |
| The B-7 write-ups | `_work/logs/2026-09-03/B-7.md`, `B-7-review.md` — **absent from this checkout** |
| Finding struck as fixed | `docs/decisions-2026-09-03.md:321-326` |
| Server half built, client half open | `docs/tdd-01-architecture.md:611`; step 5.3 row `:962`; phase table `:489` |
| Product policy | `docs/product-spec.md:1144-1169` |
| Mechanism | `docs/tdd-01-architecture.md:587-613` |
| Merge, proposals, close rule, note | `host/pb_hooks/sync_lib.js` (`decideRow`, `contestedAfter`, `contestedWithout`, `decideConflictClose`, `resolutionNote`) |
| Route half | `host/pb_hooks/routes_lib.js` (`pushOne`, `settleProposed`, `closeAllConflicts`, `openConflicts`, `writeConflicts`) |
| `participants` one author | `host/pb_hooks/after_write_lib.js:614-628` |
| Access rules for `conflicts` | `docs/access-control-contract.md:182-190,339`; `host/pb_migrations/002_collections.js:307-314`; `host/pb_migrations/020_phase1_schema.js:276` |
| Pinned tests | `host/tests/access/routes_lib.test.js:462-669`; `host/tests/access/sync_lib.test.js:275,405`; `host/tests/access/phase1_after_write.test.js:61-70` |
| Client half unbuilt | sweep of `client/ kit/ features/ app/` for `contested_fields`: zero matches; `docs/app-spec.md:1862` |
| D-3 commit | `5bf77cb9` 2026-09-04, ancestor of HEAD (measured, not copied) |

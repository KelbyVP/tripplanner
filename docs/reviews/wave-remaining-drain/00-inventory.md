# Wave Remaining-Drain Inventory

## 1. Per-slice state (measured this run, 2026-09-22, Linux aarch64)

`gh` not installed, `origin` unreachable from this box (`Repository not found` on
every fetch with all four `~/.ssh` identities), no `refs/remotes/origin/*` refs.
So "PR state" is verified from local branches + review docs. Reviewed-and-APPROVED
slices are only missing the push/PR and the Windows gate.

| Slice | PR | Branch | Tip commit | Review | State |
|---|---|---|---|---|---|
| TP-1 | #70 | `tp-1-viewmodel-phrases` | `77dc4aea`+`c2c51289` | APPROVED (tp-1-review) | ready; needs push + Windows verify-ui |
| TP-4 | #69 | `tp-4-sync-pull` | `672b22de` | PASS (tp-4-review) | ready; needs push + Windows gate |
| TP-5 | #72 | `tp-5-voyage-stats-vm` (stack on TP-1) | `5ef19a98` | APPROVED (tp-5-review) | ready; needs push + Windows gate |
| TP-8 | #71 | `tp-8-prepare-readiness-cards` (stack on TP-5) | `90a7dfd4` | review ok (tp-land-github) | ready; needs push + Windows gate |
| TP-2 | — | none | — | BLOCKED on TP-1 landing | not started |
| TP-3 | — | none | — | BLOCKED on TP-2 | not started |
| TP-6 | — | none | — | BLOCKED on TP-5 landing | not started |
| TP-7 | — | none | — | BLOCKED on TP-6 | not started |
| TP-10 | — | none | — | BLOCKED on TP-4 landing | not started |
| TP-20 | — | none | — | SPEC JOB NOT RAN (01-spec.md missing) | not started |

Trip-first TP-13/15/18 were **FAIL — gate not run** (branch `cursor/*` absent,
Windows gate), not "done"; TP-18 still fixed real product defects on the
available tree (migration 020/022, `trip_items` 023, contract inventory, packs)
and left them uncommitted. K-8/K-11 (Android physical device) and K-8 close are
Kelby-blocked — human+hardware, not model work.

## 2. Root-cause of prior missing_result / empty-success / BLOCKED-on-origin

- **TP-20 missing_result**: the earlier Door run titled "TP-20 In Town remaining
  PR Plan gap" ended empty — no artifact. Root cause: the model generated a
  response without writing the file first; there was no file to measure. Corrected
  next job shape = the re-run prompt (j_01M363QQMH6ZB5NZSH6N0HNBTV) that mandates
  writing `tp-20/01-spec.md` as the first tool call. That file still does not exist,
  so TP-20 remains open in this inventory.
- **BLOCKED-on-origin reports (TP-2/3/6/7/10)**: NOT missed results — each is a
  legitimate blocked report (docs exist). Root cause is a single environment cause:
  no credential to read origin, and the preconditions (TP-1/TP-5/TP-4 landed) never
  became satisfiable because nothing was ever pushed. Not a code defect. Corrected
  next job shape: push the four ready branches from a credentialed box, then
  re-run each blocked slice with its gate satisfiable.

## 3. Classification (next step per slice)

| Next step | Qwen-ok | Needs stronger |
|---|---|---|
| Push + open PR TP-1/4/5/8 (credentialed) | mechanical, but credential + Windows gate are human | — |
| TP-2 emergency sheet QML (TDD) | clear brief, single area, small — Qwen-ok (CMake shared→solo) | — |
| TP-3 entry points | mechanical binds, small — Qwen-ok (word_budget shared→solo) | — |
| TP-6 voyage stats card QML | clear brief, single area — Qwen-ok (CMake shared→solo) | — |
| TP-7 Memories integration | mechanical, small — Qwen-ok (word_budget shared→solo) | — |
| TP-10 capture serializer | mechanical allow-list, TDD, single area — Qwen-ok | — |
| TP-20 In Town spec | research+write spec from brief 20/in-town-prs.md — Qwen-ok | — |
| K-8/K-11 device verify | — | human/hardware (Kelby) |

None of the remaining Travel drain is "needs stronger model"; all are
mechanical/single-area with a clear brief. The hard parts are the two human/
environment gates: (a) repo credential + Windows `verify-ui.ps1`, (b) K-8/K-11
physical device runs.

## 4. Parallel packs (disjoint files)

**Pack 0 — publish the four done slices (from a credentialed box; serial on push
credential, merge order TP-1→TP-5→TP-8, TP-4 independent):**
- TP-1, TP-4, TP-5, TP-8 — all disjoint branches, all reviewed green. Stack order:
  TP-1 (#70) → TP-5 (#72) → TP-8 (#71); TP-4 (#69) is host-only and independent.
  After each merges, run the Windows `verify-ui.ps1`/`verify.ps1` gate before next.

**Pack 1 — post-landing client implementation (disjoint except `client/CMakeLists.txt`):**
- TP-10 (capture serializer, host/tests/docs + `client/capture/` — fully disjoint,
  no CMakeLists) — can run in parallel with any other slice.
- TP-2 (new `client/qml/emergency/*`, shared `client/CMakeLists.txt`) and
  TP-6 (new `client/qml/VoyageStatsCard.qml`, shared `client/CMakeLists.txt`)
  BOTH edit `client/CMakeLists.txt` → serialize those two (run TP-10 beside either).

**Pack 2 — post-landing integration (disjoint except `word_budget_check.py`):**
- TP-3 and TP-7 BOTH edit `client/tools/word_budget_check.py` → serialize (TP-3
  needs TP-2 landed; TP-7 needs TP-6 landed), run beside TP-10.

**Pack 3 — TP-20 spec** (docs only, `tp-20/01-spec.md`) — disjoint with all; run
anytime, including now (blocked only on nothing).

### File-collision map (shared paths)

| Path | Contenders | Rule |
|---|---|---|
| `client/CMakeLists.txt` | TP-1(done), TP-2, TP-6, TP-5(done), TP-8(done) | solo; only one open edit |
| `client/tools/word_budget_check.py` | TP-3, TP-7 | solo; only one open edit |
| `app/SessionAttach.cpp` | TP-5(done), TP-8(done) | both done; no live contention |

## Ordered next list (for travel-remaining-wave.md)

1. **TP-1 (#70), TP-4 (#69), TP-5 (#72), TP-8 (#71)** — push + open PR from a
   credentialed box (merge TP-1→TP-5→TP-8; TP-4 independent); Windows gate before
   each merge. Ready; code reviewed green.
2. **TP-20** — write `wave-remaining-drain/tp-20/01-spec.md` (In Town remaining
   PR-plan spec from `docs/design-brief-20-in-town.md` + `docs/in-town-prs.md`).
   Spec-only, can start immediately.
3. **TP-10** — capture serializer allow-list (blocked on TP-4 landing).
4. **TP-2** — emergency sheet QML (blocked on TP-1 landing; shares CMakeLists).
5. **TP-6** — voyage stats card QML (blocked on TP-5 landing; shares CMakeLists).
6. **TP-3** — Ports/Today emergency entry (blocked on TP-2; shares word budget).
7. **TP-7** — Memories screen voyage stats (blocked on TP-6; shares word budget).
8. **K-8/K-11** — physical Android device verification (Kelby/hardware-blocked).

## Note on the "done" claim for TP-13–18

The inventory must not repeat the empty-success trap: TP-13/15/18 each returned
**FAIL — gate not run** (branch `cursor/tp-13/15/18-*` absent + Windows gate
unrunnable on this box), NOT "done". They are filed as blocked/verify-owed, not
done, and are listed for re-verify once the branch/credential/Windows gate exist.

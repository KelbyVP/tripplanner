# Wave `wave-capture-serializer` — Spec Adversarial Review, Round 1

Reviewer: opencode (adversarial spec review)
Reviewed artifact: `docs/reviews/wave-capture-serializer/01-spec.md`
Checkout reviewed: house checkout only (`D:\projects\TripPlanner` ≡ `/home/kelby/projects/TripPlanner`), `master @ c77abf5e`, working tree clean.

## Verdict up front

**The spec under review does not exist.** There is nothing to substantiate. Every "Done" the wave would claim for 4.7 / 3.6 is therefore an **unverifiable / false Done** by definition, because the document that would carry that claim is absent and the live tree contradicts it. This is a Major blocker, not a nit.

---

## Measured ground truth (what I actually verified)

I re-measured everything rather than trusting the prompt's embedded facts.

1. **Spec file missing.** `docs/reviews/wave-capture-serializer/01-spec.md` is absent.
   - `ls docs/reviews/` shows no `wave-capture-serializer/` directory (I created the empty output dir only to write this report).
   - `find . -iname "*capture-serializer*"` → only `docs/reviews/tp-10-capture-serializer.md` (an unrelated prior blocked-report) and the new empty dir. No `01-spec.md` anywhere.
   - `git ls-tree -r --name-only <ref>` across every ref: no `wave-capture-serializer` path on any branch/tag/ref.
   - `git status --porcelain docs/reviews/` → clean; the path was never tracked nor untracked.
   - Conclusion: the review target does not exist in this checkout. Per the prompt ("If a fact below is wrong, write what you measured"), the fact "01-spec.md exists and marks 4.7/3.6 Done" is **false as measured**.

2. **No outward `CaptureRecord` serializer exists in the tree.** This is the core of step 4.7.
   - `client/capture/CaptureIndex.cpp` contains only `recordToJson` (lines 116–169), which writes the **on-device** `index.json` and **still emits** `screened` (L159), `screen_state` (L160) and `screen` (L161–162). That is local persistence, not a wire format.
   - `grep -rn "CaptureSerializer\|capture_serializer"` across `*.cpp/*.h/*.py/*.qml` → **zero** matches.
   - There is no outbound/wire serializer that strips `screen`/`screen_state`/`screened` before a row leaves the device. The inbound half does exist: `FileCaptureIndex::ingestRemote` (L943–1027) drops them — `stored.screened=false`, `stored.screenState.clear()`, `stored.screen.reset()` (L974–979). But that is the receive side, not 4.7's allow-list.
   - So the tree **corroborates** `docs/tdd-01-architecture.md` §8 Phase 4 row 4.7, which reads: "**Open.** Nothing serializes a `CaptureRecord` outward yet — Brief 15 K13 keeps every row `backup = local_only` — so the allow-list guards nothing today."

3. **Step 3.6 is not Done.** `docs/tdd-01-architecture.md` §8 row 3.6 explicitly says "**Partly done in the tree**": the synced set, projection, queue, PUSH half, and the PULL ROUTE have landed, but "the pulled rows are held and not applied" (no store takes them back, so 6.9 pass-2 on the device is unexercised) and "device registration is still asked by no client." It also states "Step 4.7's serializer allow-list waits on the pull half."
   - `host/tests/docs/phase4_capture.test.js` still carries `OPEN["4.7"] = { …, blockedBy: "3.6" }` (L67–74).
   - Nuance worth flagging: TP-4's pull **route** IS on master — `git grep "sync/pull" master` → `host/pb_hooks/routes.pb.js:29 routerAdd("GET", "/api/tp/sync/pull", …)`, and TP-4 commit `b26dc2c7` is an ancestor of `master` (`git merge-base --is-ancestor b26dc2c7 master` → yes). So the pull *route* exists on master, but 3.6 as a whole (applying pulled rows / device registration) is not complete. This is the exact seam 4.7 depends on.

4. **Constraints re-confirmed (from the prompt; I did not violate any):**
   - `CHROME_BUDGET = 24` in `client/tools/word_budget_check.py:25` — not raised (no product edits made).
   - `host/tests/docs/phase4_capture.test.js` is listed in `tools/verify.ps1:411` — consistent with the "new host test file must be added to the explicit list" rule; no new host test was added by this review.
   - No `tools/verify.ps1` / `verify-ui.ps1` run; no git mutations (no restore/checkout/clean/reset/stash); no commits/merges/pushes; no PR; no `gh`; no production (`:8091` / `Z:\…\pb`) touched; no adb/phone; no Qt/UI launch.

---

## Findings

### F1 — MAJOR: The review target does not exist (false / unverifiable Done)
`docs/reviews/wave-capture-serializer/01-spec.md` is absent from the house checkout, all refs, and all worktrees. A wave spec that purports to mark 4.7 and/or 3.6 "Done" while the spec that would evidence that is missing is a **false-Done / missed-constraint** by the prompt's own Major definition ("a false Done, or a missed constraint"). I will not fabricate findings against a document I cannot read. **The wave cannot pass review on an absent artifact.**

### F2 — MAJOR: 4.7 cannot be marked Done — no outward serializer in the tree
The only capture serializer present (`recordToJson`) writes the local `index.json` and still carries `screen`/`screen_state`/`screened`. No outbound/wire allow-list serializer exists anywhere. Marking 4.7 Done would be a **false Done** (wrong behavior: device-local screening fields could leak to the wire). The authoritative doc and test guard both still classify 4.7 as Open.

### F3 — MAJOR: 3.6 is not Done; "partly done" must not be reported as Done
Per the architecture doc, pulled rows are held but not applied (6.9 pass-2 unexercised) and no client performs device registration. Reporting 3.6 as Done would be a **false Done** and a **missed constraint**. The nuance (pull *route* present on master via TP-4, but application/registration incomplete) must be stated precisely — collapsing it to "Done" is the defect to attack.

### F4 — NIT/MAJOR boundary: "rebuild sync pull" would be redundant / scope risk
The GET `/api/tp/sync/pull` route already exists on master (`routes.pb.js:29`, TP-4 `b26dc2c7`). A spec that "rebuilds" the pull path duplicates landed work and risks regressing the fail-closed `SyncPullChannel`/`pulledRows` behavior already gated in `host/tests/access/routes_live.test.js`. If a spec proposes rebuilding pull rather than building the 4.7 outbound allow-list, that is out-of-scope regression risk (Major); if it is merely naming the existing route as a dependency, that is acceptable (Nit at most). Cannot confirm which, because the spec is missing.

### F5 — MAJOR (constraint check, not observable in a missing spec): phone / production scope creep and PR-creation must be absent
The prompt's guardrails are binding: no phone work, no theorizing about phones, no production writes (`:8091`, `Z:\…\pb`), no migrations on prod, and no instruction for a "Spark" to open a GitHub PR / `gh pr create`. Because the spec is absent, **none of these can be verified as respected** — which is itself disqualifying for a spec that must satisfy them. If a recovered spec contains any of these, it is a Major (production write / wrong behavior / out-of-scope action).

### F6 — NIT: Naming / path confusion
The name `wave-capture-serializer` collides with two pre-existing, differently-scoped artifacts: `docs/reviews/tp-10-capture-serializer.md` (a BLOCKED report) and the `wave-memories-capture-spec` / `wave-awt-*` capture waves. A new wave dir reusing "capture-serializer" invites cross-walk confusion. Naming/phrasing only → Nit, but worth flagging so the spec is filed under an unambiguous wave name.

---

## What is needed to clear this review

1. **Produce the missing spec** at `docs/reviews/wave-capture-serializer/01-spec.md` (or correct the wave path so it points at a real, on-disk spec).
2. The spec must **not** mark 4.7 Done until an actual outward `CaptureRecord` serializer (allow-list that drops `screen`/`screen_state`/`screened`, fail-closed on unknown fields) lands in `client/capture/` (e.g. `CaptureIndex` outbound path) **with** a new host test added to the `tools/verify.ps1` explicit list.
3. The spec must state 3.6 as **partly done** (pull route on master; application of pulled rows + device registration still open), not Done.
4. Confirm scope is confined to `client/capture/`, `client/tests/`, and review docs; explicitly out: `host/pb_hooks/routes.pb.js` rebuild, `SyncPullChannel`, `client/qml/emergency`, `PortsScreen`, `TodayScreen`, `MemoriesViewModel`, `PrepareScreen`, `InTownScreen`.
5. Confirm no phone work, no production writes/migrations, no PR creation, `CHROME_BUDGET` stays 24, and `verify.ps1` remains ASCII.

## Residual risk
Because the spec is missing, this review can only assert what the **tree** proves (4.7 open, 3.6 partial, no outbound serializer). It cannot clear the wave. Until the spec exists and is checked against F1–F5, the wave is not shippable.

MAJORS_REMAIN

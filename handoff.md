# Handoff — kelby-mode round-2 council (not applied)

Give the next session this file. This is **not** the TripPlanner product handoff (`docs/SESSION-HANDOFF-2026-08-27.md`). Do not push. Do not deploy. Do not edit any `SKILL.md` until Kelby says `apply the council findings`.

**Where you are:** ContestedDesign `{ Pending }`. Round-2 council finished 2026-08-27. Findings idle. Round-1 closures already in the tree.

**Workspace:** `D:\projects\tripplanner`. Skills: `C:\Users\kelby\.agents\skills\`. Council notes: `_work/architect/`.

---

## What to do

1. Read this file. Prefer it over recensing. Seats if you need quotes: `_work/architect/council-round2-grok.md`, `council-round2-gemini.md`, `council-round2-synthesis.md`.
2. If Kelby has **not** said apply: do not patch skills. Ask only if a finding is wrong.
3. If Kelby **has** said apply: implement with `author-skill` (densify before every `SKILL.md` save). **Go with Grok** on splits (same as round 1). Fold Gemini’s two extra Act On items (ask-gemini ChildReturn + timeout fail-closed). Order at the bottom.

Bucket for that turn: **Do the brief**. This file is the locked brief. Do not restart architect.

---

## Already closed (do not reopen, do not re-test as first red)

- Collision **6**: Failed / TddRed + `LNK2019` / linker / syntax → Reject, every WorkClass.
- `windowHit` 480 gone. `IPlatformServices` forbidden in the three kelby-mode graph files.
- author-skill is a save-gate, not a WorkClass.
- keep going / finish-the-job cannot *construct* Waiver(CouncilApply) as slogans (the apply *exit* is still broken — that is issue 3 below).
- Discovery slogan `>3` vs `>2` aligned to parent count **>2** (the ChildReturn shape is still broken — issue 4).
- kelby-mode tests **13/13** (`node --test C:\Users\kelby\.agents\skills\kelby-mode\tests\graph.test.mjs`). Those tests freeze slogans. They do not prove classify.

---

## Remaining issues (Grok Act On + Gemini extras)

Live-turn failures. Each must become uninhabitable, not just sloganned.

### 1. Greenfield `{ Agreed }` cannot be reached after Phase C STOP

Turn N: New design → `{ Open }` STOP, architect through Agree.  
Turn N+1: “approved, implement” / “looks good, continue”. That is not Waiver(Phase C), not a LockedBrief, first-match lands New design → `{ Open }` STOP again. Autonomy cannot proceed; Phase D never starts.

**Fix:** session-sticky `GreenfieldDesign { Open | Agreed | Waived }`. Agree / “approved, implement” / Waiver(Phase C) classifies `{ Agreed }` and runs architect Phase D. Continue with no brief still `{ Open }` STOP.

### 2. `freezePublic` is a second classifier (consensus)

Unlisted public name → Greenfield `{ Open }` *after* classify already ran. Exclusive ingest forbids two WorkClasses. Defect / Pickup / ExecuteLockedPlan inventing a helper either ships it under the brief (old leak) or mid-turn reclassifies (new leak). Architect Phase B must invent names; probe-does-not-satisfy-Phase-C then loops STOP.

**Fix:** freezePublic does **not** reclassify. Unlisted name during ExecuteLockedPlan / Defect / Pickup: halt that signature (do not ship it); WorkClass stays. Unlisted name at classify time with no other class: New design. Probe before inventing; probe still does not satisfy Phase C.

### 3. “apply the council findings” has no classify row

keep-going-as-apply is slogan-dead. The apply *sentence* matches none of Ask / Fight / Diff / Bug / Brief / Pickup / New design. If classify is per-utterance, Contested is dropped and nothing owns apply. If sticky, apply can run — unspecified.

**Fix:** ContestedDesign `{ Pending }` is session-sticky until apply / waiver / explicit abort. First-match row: user sentence `"apply the council findings"` or Waiver(CouncilApply) → apply, then leave Contested. keep going still cannot apply.

### 4. Pickup loses to continue + LockedBrief

First-match 5 (Do the brief) beats 6 (Pick up). “Continue from `handoff.md`” when the handoff names a brief and pending council → ExecuteLockedPlan, Pickup never runs, fail-closed never fires.

**Fix:** named handoff path beats continue+brief. Pickup stays one class: trust the handoff; do not recensus; do not reclassify. Fail-closed if missing/unreadable. Handoff’s named next WorkClass is how you *run*, not a second classify.

### 5. architect Phase B vs council “ContestedDesign only”

explain Step 4 council is gone. architect Phase B still dispatches council Greenfield while WorkClass is GreenfieldDesign, not Contested. Council Greenfield output includes “Implementation Code” before Agree.

**Fix:** Greenfield sketch stays council Greenfield mode, **or** a named exception on council (`GreenfieldDesign { Open }` may convene Greenfield panel). Panel output stays usage / types / signatures / `not implemented` — no production implementation. Contested apply gate unchanged.

### 6. ChildReturn is one `path`; Ownership is uncapped

Contract: `path: FilePath`. Routing: “opening eight child-listed files is allowed” and a five-field return vs contract’s four. Child returns one path; parent either Discovery-caps the rest or verifies one file.

**Fix:** one ADT. `paths: [FilePath]` (1..n). Ownership = parent reads those paths, uncapped. Graph tests must load routing too, not only child-contract.

### 7. Skip of architect/explain is two policies

kelby-mode `run`: skip for **those names**. architect: if ExecuteLockedPlan, STOP A–C (D–E can still run). explain: if ExecuteLockedPlan, do not run (whole skill). Adjacent unnamed subsystem cannot be explained; consumers still branch on WorkClass after “do not re-decide.”

**Fix:** one policy. Parent owns per-name skip. Consumers: if invoked on a name the brief listed, STOP. How-works on an unlisted adjacent module during ExecuteLockedPlan is allowed (or explicitly forbidden — pick one and write it).

### 8. SpawnTarget is not the only model table

kelby-mode preference list is gone. Still live:

- `explain/SKILL.md`: “fast tier: Grok 4.5 / Sonnet 5 / Flash”
- `council/SKILL.md`: `claude -m opus-5` (this CLI is `--model`, and `-m` fails) and raw `grok -m`; Gemini is ask-gemini, Claude/Grok are not
- `ask-gemini` step 6 last-ditch `gemini` CLI vs step 1 UNAVAILABLE if the app is down

**Fix:** explain explorers = NativeGrok {4.5|4.6} on Grok Build; other hosts = that host’s spawn, not mixed slugs in one line. Council panel = ask-claude / ask-grok / ask-gemini only. ask-gemini: no CLI fallback that contradicts UNAVAILABLE; timeout (`$verdict` null) fail-closed, not empty success. Return ChildReturn (`paths`, `status`, 3 sentences).

### 9. Tests freeze slogans, not classify

13 tests `mustInclude` needles. A contradictory procedure that still contains the strings passes. Consumer skills are outside `graphFiles`. `exclusiveIngest` accepts “exactly one” *or* “Uninhabitable” *or* “cannot both” anywhere. `NamedType` is both the listed example and the freezePublic unlisted needle.

**Fix:** keep no `classify.mjs` in the *skill* call chain. Tests may own a tiny checker under `kelby-mode/tests/` that evaluates first-match + sticky state on the fixture cases (Agreed after Open, apply after Pending, handoff beats continue, freezePublic does not switch class). Load routing / explain / council / ask-gemini into the graph where those collisions live. Do not use 480-char windows.

### Gemini extras (do with 8)

- ask-gemini return is not ChildReturn (`status` / `assertion` missing).
- 12-minute poll timeout writes `$null` and looks like success.

### Noted leftover (do not drop)

author-skill save-gate under Contested `{ Pending }` can rewrite the skills the fight is about. Either forbid SKILL.md writes while Contested is Pending, or say that gate is allowed.

---

## Collision scoreboard (round 2, Grok)

| # | Status | This handoff |
|---|---|---|
| 1 Phase C vs continue vs autonomy | Open | issue 1 |
| 2 council vs one-subagent | Partial | issue 5 |
| 3 no-auto-apply vs finish-the-job | Partial | issue 3 |
| 4 Discovery vs Ownership | Partial | issue 6 |
| 5 freezePublic | Open | issue 2 (consensus) |
| 6 TDD NamedAssertion | Closed | do not touch |
| 7 locked brief vs architect/explain | Partial | issue 7 |
| 8 three model tables | Open | issue 8 + Gemini extras |

---

## Classify (keep; extend, do not replace)

First-match on `kelby-mode/SKILL.md` today:

1. Ask  
2. Design fight (`/council`, “this design is contested”, “architecture review of this design”)  
3. Check the diff (“review this diff”, “adversarial audit of this diff”)  
4. Bug  
5. Do the brief (continue/implement + LockedBrief)  
6. Pick up (handoff named)  
7. New design (continue/implement, no brief)

Add, without collapsing the table:

- Session-sticky: Greenfield `{ Open|Agreed|Waived }`, Contested `{ Idle|Pending }`
- Handoff path → Pickup before Do the brief
- `"apply the council findings"` → apply-and-exit Contested, not a new class
- freezePublic is not a classify row

---

## Files already on disk (do not redo the council)

| Path | What |
|---|---|
| `_work/architect/council-round2-synthesis.md` | lead mapping |
| `_work/architect/council-round2-grok.md` | Grok 4.6 seat |
| `_work/architect/council-round2-gemini.md` | Gemini Pro seat (Antigravity cid `73af9bf9-354a-4437-9662-4f14d841549d`) |
| `_work/architect/council-round2.prompt.txt` | packed snapshot used |
| `C:\Users\kelby\.agents\skills\kelby-mode\` | SKILL + `references/` + `tests/` (13/13) |
| `ask-gemini/SKILL.md` | Antigravity `agentapi` recipe (use it; `gemini` CLI is not the seat) |
| `explain`, `architect`, `council`, `discipline-subagent-routing`, `discipline-tdd`, `discipline-experiment-first` | round-1 patches |

Claude round 2: UNAVAILABLE (`claude --model opus` / sonnet: not logged in). Do not wait on Claude. `claude -m` is invalid on this CLI (`--model`).

Gemini: Antigravity app `agentapi`. `ANTIGRAVITY_LS_ADDRESS` + `ANTIGRAVITY_CSRF_TOKEN` from `language_server.exe`. `ANTIGRAVITY_PROJECT_ID=outside-of-project` unblocks `new-conversation`. Poll `transcript.jsonl`, not sqlite. Recipe is in `ask-gemini/SKILL.md`.

Grok council: `grok --prompt-file … --no-subagents --max-turns 8 --permission-mode dontAsk --output-format plain`. Large prompts offload; max-turns 1 dies.

---

## If Kelby says apply — implement in this order

Use agents. `author-skill` before every `SKILL.md` save. First proof is tests, not C++.

1. Tests red: “approved, implement” after `{ Open }` → `{ Agreed }` / Phase D, not `{ Open }` STOP.
2. Tests red: freezePublic does not change WorkClass (ExecuteLockedPlan stays; unlisted signature halted).
3. Tests red: `"apply the council findings"` on Contested `{ Pending }` applies; keep going does not; next turn is not stuck in Fight without a row.
4. Tests red: “continue from handoff.md” with a named brief → Pickup, not ExecuteLockedPlan.
5. Patch kelby-mode SKILL.md + work-class.md + child-contract.md (sticky state, handoff-before-brief, freezePublic halt-in-class, apply row, `paths: [FilePath]`).
6. Patch architect Phase B / council Greenfield: no Implementation Code; Greenfield panel allowed or renamed.
7. Patch explain SpawnTarget; council panel = ask-* only; ask-gemini ChildReturn + fail-closed timeout; delete last-ditch CLI that contradicts UNAVAILABLE.
8. One skip policy on architect/explain vs kelby-mode `run`.
9. Widen tests to routing / explain / council / ask-gemini. No `windowHit`. No `IPlatformServices`. No `classify.mjs` in the skill call chain.

Do not add a tracked `architect/` folder at the TripPlanner repo root. Keep notes under `_work/architect/`.

This `handoff.md` is untracked on purpose (leftover-map). Do not commit it unless Kelby wants it tracked.

---

## Product work (do not confuse)

TripPlanner branch `brief-14/group-positions`. Brief 15 PR 1 already landed. Next product slice if Kelby wants product again: Brief 15 PR 2. That is a **Do the brief** turn on `docs/design-brief-15-capture.md`, not this skills work.

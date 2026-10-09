---
name: wave
description: >-
  Run Kelby's feature-delivery wave end to end via Door: write a spec, adversarially
  review/fix the spec until major issues are gone, draft PRs, adversarially
  review/fix those PRs until major issues are gone, implement, then code-review.
  Use when the operator says "use the wave skill" or "go make this feature" for work
  that should be filed as a depends_on chain with shared result paths. Do not invent
  stages beyond these six. Do not implement Door Go from this skill. One pull request
  is one ticket. depends_on is live. When the wave changes UI, the assigning agent
  verifies it with UI Automation and a screenshot. Do not assign that to a Spark.
---

# Wave

When the operator says **use the wave skill** and names a feature, you run this
pipeline. You do not stop after the spec. You do not invent extra stages.

Source of truth for Door dependency mechanics: `docs/design-job-dependencies.md`.
**`depends_on` is live.** File each ticket with the predecessor ids it must wait on.
One pull request is still one ticket: do not put the rest of the plan in that ticket
to avoid a dependency.

Reach Door the same way as the fleet skill: `POST /v1/jobs` with `Idempotency-Key`.
One request is still one ticket.

## The six stages (exact order)

| # | Stage | Door job (typical kind) | Reads | Writes (`result:`) |
| --- | --- | --- | --- | --- |
| 1 | Spec | research (or coding) | operator feature ask | `01-spec.md` (updated in place by later fix rounds) |
| 2 | Spec adversarial review **loop** | code-review, then optional fix coding | current spec | `02-spec-review-rN.md`; fixes rewrite spec / `02-spec-fix-rN.md` |
| 3 | PR drafts | research, **one ticket per PR** | cleared spec + last clearing spec-review | `03-pr-01.md`, `03-pr-02.md`, … |
| 4 | PR adversarial review **loop** | code-review, then optional fix coding | that PR's draft only | `04-pr-01-review-rN.md`; fixes update that draft / `04-pr-01-fix-rN.md` |
| 5 | Implement | coding, **one ticket per PR** | that PR's reviewed draft + cleared spec | `05-pr-01.md` (and that PR's branch) |
| 6 | Implementation code review | code-review, **one ticket per PR** | diff, cleared draft, test log | `06-pr-01-review.md` |

Use one wave folder under the project the stage actually edits, e.g.
`D:\projects\Diet\docs\reviews\wave-<feature-slug>\`. Every ticket's `result:`
lives in that folder as a new document. Later prompts name those paths explicitly.
Door does not pipe stdout between jobs.

## Tree locks and parallel drafting

`project` is that checkout. In Door:
- `coding` jobs acquire an exclusive project checkout lock (`OccupiesWorkingTree`). Two `coding` jobs on the same checkout cannot run concurrently.
- `research` and `code-review` write only their declared result markdown and **never occupy the working tree**.
- **Stage 1 (Spec)** and **Stage 3 (PR drafts)** write planning documents only and do not touch codebase code. Using `kind: "research"` for Stages 1 and 3 prevents tree lock contention, allowing all PR drafts in a wave to run **in parallel across available Spark slots**.

## One markdown per pull request

The assigner files **one ticket per pull request**. That ticket's `result:` is that PR's own markdown. No other PR is written into that file.

A plan with fifteen PRs is fifteen draft files, fifteen implement files, and fifteen code-review files. It is not one `03-pr-drafts.md` and not one `05-implement.md`.

| PR | Draft | Draft review | Implement | Code review |
| --- | --- | --- | --- | --- |
| 1 | `03-pr-01.md` | `04-pr-01-review-rN.md` | `05-pr-01.md` | `06-pr-01-review.md` |
| 2 | `03-pr-02.md` | `04-pr-02-review-rN.md` | `05-pr-02.md` | `06-pr-02-review.md` |

Number with two digits. A wave that is really one PR still uses the `-01` names. Do not invent a combined file for that case either.

File the next PR's ticket as its own job once its scope is known. Do not tell one coding session to land every PR and summarize them in one document. That session hits the card's generate cap (`finish=length`) and the cop fails it `truncated_output` before the file exists. A dependent overseer then fails `predecessor_failed` without running.

**Stages 2 and 4 are both loops.** Same convention: review → (major issues? fix → re-review) → advance only when a review reports no major issues.

## Multi-PR pipelining (disjoint vs stacked PRs)

Once Stage 2 (Spec review) clears, the architecture is fixed:
- **Independent PRs** do not need each other's text. File their stage 3 drafts and their stage 4 first reviews together. Each draft `depends_on: [id2clear]`. Each first review `depends_on` that draft's job.
- A draft that needs another draft's text waits on that draft. Do not file those two drafts together.
- **Stage 5** implementations on one checkout stay one at a time. Do not file the next coding implement on that checkout until the current one has finished.

## Shared review-loop convention (stages 2 and 4)

Use this for **spec review** and **PR review**. Do not invent a different pattern per stage.

1. File a **review** job that reads the current artifact and writes the review file (N starts at 1). Spec review uses `02-spec-review-rN.md`. A PR review uses that PR's own `04-pr-NN-review-rN.md`, not one file for every PR.
2. **Classify findings as Major vs Nit (open set of examples):**
   - **Examples of Major issues (must fix):** Wrong behavior, missed or violated operator constraints, quiet file-list widening / scope expansion, citing the wrong law or architecture invariant, broken interface contracts, missing acceptance criteria / tests, unaddressed failure modes, unstated file collisions across PRs, or data-loss / concurrency hazards. A draft that builds the wrong behavior or ignores a set constraint stays a major.
   - **Examples of Nits (non-blocking):** Naming preferences, code comment style, phrasing choices, non-critical refactor suggestions, harmless citation drift (e.g. minor line number offsets). Citing the wrong law is not drift and stays a major.
3. **Verdict token:** The review job ends with the exact terminal line:
   `NO_MAJOR_ISSUES`
   or
   `MAJOR_ISSUES`
   Do NOT append `FLEET_DONE` after the sentinel. The sentinel is the terminal line.
4. The between-stage overseer reads only that sentinel line. It does not re-read the spec. On `NO_MAJOR_ISSUES` it files the next stage. On `MAJOR_ISSUES` it files one fix job plus one re-review.
5. If the sentinel is `MAJOR_ISSUES`: the fix job (`depends_on: [reviewId]`) reads the review file, updates the artifact, and writes `{stage}-fix-rN.md`. The re-review depends on that fix (`…-review-rN+1.md`). Repeat until a review ends `NO_MAJOR_ISSUES`.
6. If the sentinel is `NO_MAJOR_ISSUES`: advance to the next pipeline stage. Do not open a fix job. Minor notes stay in the findings file only. The next stage may read them.
7. The next stage's `depends_on` must name the job id of the **last clearing review**, not an earlier round and not a fix job.

**Retry / refile rule (hard):** Door retries mint **new job ids**. `depends_on` is immutable. After a hard fail + retry, the old tail is dead. Refile every dependent against the **new** predecessor ids only when the failed-job rule below is met. Soft review findings must not use job `failed` or you will force this refile path.

**Failed job (hard):** Do not refile a job that failed until you know why it failed and the new ticket is changed so that cause cannot happen again. A new idempotency key, a shorter prompt, or "try again" is not that change. Read the fail reason and the Spark log (`/tmp/fleet-<job id>.log`) first, and name the cause in the new prompt. If the model stopped with no edit (`finish_stop`, `truncated_output`, or a garbled tool call) and nothing about the ticket or the machine was changed to stop that, do not file it again. A cascaded tail is refiled only after its predecessor has been replaced under this rule. The fleet skill states the same rule.

Pre-file at most the **first** review of each loop in the happy-path wave. File fix + re-review rounds as the findings demand.

## How to run it

### A. Happy path (file once, walk away)

When `depends_on` is live (or when using `fleetctl wave apply`):

1. Create the wave folder and a short wave brief (feature name, project path, success criteria).
2. File **stage 1** (`kind: research`, `result:` `01-spec.md`). Capture `id1`.
3. File **stage 2 first review** with `depends_on: [id1]`, prompt reads `01-spec.md`, `result:` `02-spec-review-r1.md`. Capture `id2r1`.
4. Run the **spec review loop** until a review ends `NO_MAJOR_ISSUES`. Capture `id2clear` (last clearing review).
5. File **stage 3** one ticket per PR (`kind: research`) and, for independent PRs, file each **stage 4** first review in the same batch. Each draft `depends_on: [id2clear]`. Each first review `depends_on` its draft.
6. Run the **PR review loop** for each draft until it ends `NO_MAJOR_ISSUES`. Capture `id4prNNclear`. A clean review does not open a fix job.
7. File **stage 5** one implement at a time on one checkout (`kind: coding`). `depends_on: [id4prNNclear]`, `result:` `05-pr-NN.md`. The prompt implements that PR only. Capture `id5prNN`. File the next implement on that checkout only after this one finishes.
8. File **stage 6** one ticket per implementation (`kind: code-review`). `depends_on: [id5prNN]`, `result:` `06-pr-NN-review.md`.
9. Watch status. A review with no major issues does not open a fix job. If that PR changes UI, the assigning agent does [UI screenshot verification](#ui-screenshot-verification) after the code is on a machine that can launch the app. Do not file that check as a Spark job.

Idempotency is **per ticket**. If filing stops mid-wave, re-run with the same keys.

### B. If a `depends_on` POST is rejected

File stage 1, wait until `01-spec.md` exists and the job succeeded, then file the first spec review, then run the loop by hand, then stage 3, and so on. Same prompts and result paths. Same one-ticket-per-PR rule. Do not invent a second pipeline. A live Door accepts `depends_on`; use section A.

## Stage contracts & Door fields

Every ticket filed at `POST /v1/jobs` must satisfy Door validations:
- `expected`: Required Go duration string (e.g. `30m`, `45m`, `1h30m`).
- `expected_basis`: Required string, $\ge 40$ runes, containing a space, naming what you counted.
- `filer`: Required short agent name $\le 40$ runes, no `j_...` IDs.
- Do not send `context` or `time_limit` (Door rejects with 400).
- For short summary reports or overseer updates (<1024 bytes), conclude with `FLEET_DONE` on its own line to satisfy the Done-on-disk floor. Review files end with `NO_MAJOR_ISSUES` or `MAJOR_ISSUES` and do not add `FLEET_DONE` after that line.

### 1. Spec

- Kind: `research` (writes planning document only; does not hold working tree lock).
- Prompt: turn the operator's feature ask into a concrete spec (problem, non-goals, done-when, touch points, risks). Include a command that fails on the current tree and shows the defect. Run that command. If the defect is not there, stop the wave at stage 1 and say so in `01-spec.md`. Do not file stage 2. Conclude with `FLEET_DONE`.
- Ticket: `expected: "45m"`, `expected_basis: "spec outline, done-when criteria, touch points, and risks"`
- Succeeds when `01-spec.md` is written and readable and the failing command showed the defect.
- Fail only on empty ask or tool death. A missing defect is a stop, written in the spec, not a Door failure.
- Later stage-2 **fix** jobs may rewrite `01-spec.md` (default is rewrite `01-spec.md` in place).

### 2. Spec adversarial review loop

- Follow the **shared review-loop convention**.
- Review prompt: attack the current spec. Look for wrong behavior, missed operator constraints, quiet scope expansion, citing the wrong law, missing done-when, hidden scope, unsafe defaults, missing tests, and hand-wavy interfaces. Write findings to `02-spec-review-rN.md`. Classify major vs nit. If clean or only nits remain, end with `NO_MAJOR_ISSUES`. If major issues remain, end with `MAJOR_ISSUES`.
- Ticket: `kind: "code-review"`, `expected: "30m"`, `expected_basis: "adversarial check against architecture, scope, and edge cases"`
- Fix prompt (only if the sentinel is `MAJOR_ISSUES`): read `02-spec-review-rN.md` and the current spec; amend the spec; write `02-spec-fix-rN.md` (short note of what changed). A `NO_MAJOR_ISSUES` review does not open a fix job. Nits stay in the findings file. Stage 3 may read them.
- Advance to stage 3 only when a review ends `NO_MAJOR_ISSUES`.
- Stage 3 `depends_on` = that clearing review's job id.

### 3. PR drafts

- One ticket, one file, one PR. Kind: `research` (enables parallel drafting across Sparks).
- Prompt: read the cleared `01-spec.md` and the last clearing `02-spec-review-rN.md`. Write this PR only: title, stack order, file touch list, test plan, and `UI: yes` / `UI: no` flag to `03-pr-NN.md`. Conclude with `FLEET_DONE`. Open a draft GitHub PR only if the project already uses that workflow.
- Ticket: `expected: "45m"`, `expected_basis: "PR scope, file touch list, stack order, and test plan"`
- Independent drafts (they do not need each other's text) are filed together, each `depends_on: [id2clear]`, and their first stage 4 reviews are filed in that same batch. A draft that needs another draft's text depends on that draft job.
- Succeeds when that PR's draft file exists. A second PR's body in the same file is a failed assign, not a finished stage.

### 4. PR adversarial review loop

- Follow the **shared review-loop convention** (same as stage 2).
- Review prompt: adversarially review **this** draft (`03-pr-NN.md`) only. Attack wrong behavior, missed constraints, unexpected file widening, missing tests, and contract violations. Write findings to `04-pr-NN-review-rN.md`. Classify major vs nit. If clean or only nits remain, end with `NO_MAJOR_ISSUES`. If major issues remain, end with `MAJOR_ISSUES`.
- Ticket: `kind: "code-review"`, `expected: "30m"`, `expected_basis: "adversarial draft review for scope bounds and file collisions"`
- Fix prompt (only if the sentinel is `MAJOR_ISSUES`): update that one draft; write `04-pr-NN-fix-rN.md`. A `NO_MAJOR_ISSUES` review does not open a fix job. Nits stay in the findings file. Stage 5 may read them.
- File the first review of each independent draft together with those drafts.
- Advance that PR to stage 5 only when its own review ends `NO_MAJOR_ISSUES`.
- That PR's stage 5 `depends_on` = that PR's clearing review job id.

### 5. Implement

- One ticket, one PR, one branch. Kind: `coding`.
- Prompt: implement the single reviewed draft `03-pr-NN.md` and the cleared spec. Land that PR's code on its branch. Summarize what shipped in `05-pr-NN.md`. Conclude with `FLEET_DONE`. Do not start the next PR. Do not append it to another PR's file.
- **Headless restriction:** If the PR changes UI, the prompt explicitly states: *"Headless environment: compile and unit/integration test only. Do NOT launch the GUI app or drive UI Automation. UI verification is handled out-of-band by the assigning agent."*
- **No GitHub PR creation:** Sparks have no GitHub credential for the app repo. Prompts must require the pushed branch and the commit sha, and forbid `gh pr create` or requiring PR URLs. The assigning agent opens the pull request.
- Ticket: `expected: "1h30m"`, `expected_basis: "implementation of PR scope and automated test suite"`
- `depends_on` is that PR's clearing review.
- On one checkout, only one stage 5 implement is filed at a time. File the next after this job finishes.
- Succeeds when `05-pr-NN.md` exists and that PR's code is on its branch.

### 6. Implementation code review

- Prompt: check only that the diff matches the cleared draft `03-pr-NN.md` and that the named tests passed. Read the diff, the draft, and the test log. Write `06-pr-NN-review.md`. A design objection the cleared draft already accepted is a nit, not a major. If clean or only nits remain, end with `NO_MAJOR_ISSUES`. If the diff or the tests fail the draft, end with `MAJOR_ISSUES`.
- Ticket: `kind: "code-review"`, `expected: "30m"`, `expected_basis: "code review of implemented diff and test verification"`
- `depends_on` is that PR's implement job.
- Succeeds when that review file exists. A `NO_MAJOR_ISSUES` review does not open a fix job. On `MAJOR_ISSUES`, the overseer files one fix plus one re-review. That pair is a new mini-chain with new ids, not a silent reopen of stage 6.

## Priority scheduling in waves

- Omit `priority` for normal wave tickets (the cop stores 50 for interactive, 20 for overnight).
- Send 70 only when waiting has an explicit cost: the operator is idle, a chain is stuck, or waiting makes a mess.
- Send 90 only for house repairs.
- Do not invent other numbers.
- If a wave sits waiting, hurry the chain by bumping the **predecessor**, not the waiter.

## UI screenshot verification

When a wave changes UI — layout, widgets, color, navigation, or anything a person sees — the assigning agent verifies it. The assigning agent is the session that filed the wave, on a machine that can launch the app. A Spark does not. Sparks have no display for that app and cannot drive Windows UI Automation.

This is not a seventh Door stage. Do not file a Spark ticket to run the app, drive UI Automation, or judge a screenshot. Say that limit in the implement prompt.

After that PR's code is on the assigning agent's machine, and after its code review reports no major blockers:

1. Build and launch the app.
2. Use UI Automation to open the screen that PR changed.
3. Take a screenshot.
4. Look at the screenshot and decide whether the defect is gone. A passing test log or a code read is not this check.
5. If the screenshot still shows the defect, file a new implement fix for that PR. The UI work is not done.

One screenshot per changed screen. Repeat after any later fix that touches those screens.

## Depends_on mechanics (operator essentials)

- Law: a job is not a candidate until every `depends_on` id is `succeeded`.
- Eligibility is checked before priority, tree lock, and packing.
- Blocked jobs stay `queued`; list/get show computed `waiting_on`.
- Predecessor `failed` / `cancelled` -> cascade-fail of queued/paused dependents (transitive).
- Cap 32 ids; written once at file time; never edited.
- Skip-down still runs independent lower-priority work while a dependent waits.
- Hurry a chain by bumping the **predecessor**, not the waiter.

Full rules: `docs/design-job-dependencies.md`.

## Wave document shape

Prefer one YAML (or markdown) wave file the filer can apply:

```yaml
wave: feature-slug
project: D:\projects\fleet
folder: D:\projects\fleet\docs\reviews\wave-feature-slug
filer: Antigravity  # agent display name (no j_... ids)
stages:
  - name: 01-spec
    kind: research
    difficulty: moderate
    prefer: balanced
    expected: "45m"
    expected_basis: "feature spec outline, acceptance criteria, and risks"
    result: 01-spec.md
    prompt: |
      Write the feature spec for: <ask>
      Done-when, non-goals, touch points, risks. Write the file in full to {result}.
      Include a command that fails on the current tree and shows the defect. Run it.
      If the defect is not there, say so in the spec and stop the wave. Do not expect stage 2.
      Conclude with FLEET_DONE on its own line.
  - name: 02-spec-review
    kind: code-review
    depends_on: [01-spec]
    difficulty: moderate
    prefer: balanced
    expected: "30m"
    expected_basis: "adversarial spec review against design and edge cases"
    result: 02-spec-review-r1.md
    prompt: |
      Adversarially review {folder}/01-spec.md. Classify major vs nit.
      Write findings in full to {result}.
      If clean or only nits remain, end with NO_MAJOR_ISSUES.
      If major issues remain, end with MAJOR_ISSUES.
  # Stage 2 fix + re-review: file only when r1 reports major issues.
  #   02-spec-fix-r1 -> 02-spec-review-r2 -> ... until cleared.
  - name: 03-pr-01
    kind: research
    depends_on: [02-spec-review]  # replace with last clearing spec-review id
    difficulty: simple
    prefer: balanced
    expected: "45m"
    expected_basis: "PR 1 touch list, stack order, and test plan"
    result: 03-pr-01.md
    prompt: |
      Read {folder}/01-spec.md and the last clearing spec-review file.
      Write PR 1 only to {result}: title, stack order, file touch list, test plan, UI: yes/no.
      Conclude with FLEET_DONE on its own line. The next PR is a new ticket and a new file.
  - name: 04-pr-01-review
    kind: code-review
    depends_on: [03-pr-01]
    difficulty: simple
    prefer: balanced
    expected: "30m"
    expected_basis: "adversarial draft review for scope and file bounds"
    result: 04-pr-01-review-r1.md
    prompt: |
      Adversarially review {folder}/03-pr-01.md only. Classify major vs nit.
      Write findings in full to {result}.
      If clean or only nits remain, end with NO_MAJOR_ISSUES.
      If major issues remain, end with MAJOR_ISSUES.
  # Stage 4 fix + re-review: file only when this PR's review reports major issues.
  - name: 05-pr-01
    kind: coding
    depends_on: [04-pr-01-review]  # replace with this PR's last clearing review id
    difficulty: moderate
    prefer: balanced
    expected: "1h30m"
    expected_basis: "implementation of PR 1 and unit/integration tests"
    result: 05-pr-01.md
    prompt: |
      Implement 03-pr-01.md only on branch wave-feature-pr01.
      Summarize in {result}. Conclude with FLEET_DONE on its own line. Do not start PR 2.
      Headless environment: compile and test only. Do not launch GUI or drive UI Automation.
      Do not run gh pr create or require a PR URL. Commit and push the branch.
  - name: 06-pr-01-review
    kind: code-review
    depends_on: [05-pr-01]
    difficulty: moderate
    prefer: balanced
    expected: "30m"
    expected_basis: "code review of PR 1 implementation and test pass"
    result: 06-pr-01-review.md
    prompt: |
      Check only that the diff matches the cleared draft 03-pr-01.md and that the named tests passed.
      Read the diff, the draft, and the test log. Write findings to {result}.
      A design objection the cleared draft already accepted is a nit, not a major.
      If clean or only nits remain, end with NO_MAJOR_ISSUES.
      If the diff or the tests fail the draft, end with MAJOR_ISSUES.
```

Intended helper: `fleetctl wave apply waves/<slug>.yaml` (thin client: sequential POSTs, thread ids + result paths, then exit). Until it exists, do the same POSTs by hand.

## What this skill does not do

- No stages beyond the six above. UI screenshot verification is the assigning agent's check, not a Door stage and not a Spark job.
- No auto-injection of predecessor file bodies into prompts — you name paths.
- No branch-on-review inside Door — edges are fixed at file time; both review loops are operator/filer convention.
- No reopen of a failed job under the same id — retry mints new ids. Refile dependents only after the failed-job rule above is met.
- No Door Go implementation from this skill.
- No `POST /v1/waves` and no `on_fail: refile_fix` until those are separately specified.

## Layout

Canonical files in repo `KelbyVP/fleet` on `main`:

- `skills/wave/SKILL.md` (this file)
- `skills/fleet/SKILL.md`
- Symlinks across agent platforms:
  - `.agents/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.cursor/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.grok/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.claude/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`

One body per skill. Do not keep secondary copies in home folders.

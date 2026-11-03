---
name: wave
description: >-
  Run Kelby's feature-delivery wave from the Reviewer per stage table. Grok
  challenges the spec. Sign-off resolves a seat and checks the
  split and the red tests. The artifact stays signoff-opus.md. Grok Build splits, writes failing tests, and files
  Door jobs. Sparks implement through Door. Builds run on Dad2023. PR review is
  a read-only fleet research job. The merge gate is fixed. The
  orchestrator owns every handoff. Ren orchestrates unless Kelby has started
  Gemini Argon. One shared copy for every
  model. Use when the operator says "use the wave skill" or "go make this
  feature". One pull request is one ticket. depends_on is live. Ticket summary
  is plain English Kelby can read. It says what the work is about, and it is
  not a copy of the ticket name. The fleet skill has the rule. UI
  changes are verified by the assigning agent with UI Automation and a
  screenshot, never by a Spark.
---

# Wave

When the operator says **use the wave skill** and names a feature, you run this
pipeline. You do not stop after the spec. You do not invent extra stages.

**Standing rules.** Use only published, proven setups. Do not invent model settings. Fix root causes, not symptoms. Every PR gets a Code Verifier SIGN before it ships. Deploy only from `main`. No force-push and no rebase: bring `main` into a branch with a merge commit.

Source of truth for Door dependency mechanics: `docs/design-job-dependencies.md`.
**Screenshot checks in a wave** (proof, QA, before/after) are `look-picture` tickets at `moderate` or higher, never `simple`. See `docs/vision-routing.md`.

**`depends_on` is live.** File each ticket with the predecessor ids it must wait on.
One pull request is still one ticket: do not put the rest of the plan in that ticket
to avoid a dependency.

Reach Door the same way as the fleet skill: `POST /v1/jobs` with `Idempotency-Key`.
One request is still one ticket.

## Reviewer per stage

This table names the role for each stage. Sign-off and pull-request review ask the Door to resolve a seat. Do not freeze a model id in the ticket. The rows below repeat the role. Where they disagree, this table wins.

| Stage | Who |
| --- | --- |
| Spec challenge | Grok |
| Spec sign-off | The sign-off role, resolved for that pass. The artifact name stays `signoff-opus.md`. That name is historical, and the seated model may differ. The pass checks the task split and the red tests. It is not a subagent. |
| Split, failing tests, and filing to Door | Grok Build |
| Implementation | The Sparks, through the Door. If the Door cannot seat them, Grok Build. |
| PR review | A read-only research job. No edits and no build. The model is a different family from the author. The fleet runs these first, and the reviews for the open PRs run in parallel. |
| Merge gate | Code Verifier |
| Orchestrator | Gemini 4 Argon only when Kelby starts it. Otherwise Ren orchestrates. |
| Builds | Dad2023. Never on the Sparks. |

## Handoffs

The orchestrator owns every stage-to-stage handoff. Kelby never relays an artifact from one stage to the next.

When Kelby starts the wave in Antigravity, Argon is the orchestrator. Argon does the handoffs in that session. Sign-off resolves a seat and runs in its own session. It is never a subagent. The orchestrator reads the artifact it wrote and starts the next stage. Otherwise Ren orchestrates and does not start Argon.

Each stage writes one fixed artifact under `docs/reviews/wave-<slug>/` and then finishes. It does not start the next stage.

When Ren orchestrates, the end of a stage wakes Ren. The wake is a cloud agent completion, a Grok Build completion, or a Door result. Ren reads that stage's artifact and starts the next stage on it.

This table matches **Reviewer per stage**. Owners are the same. `signoff-opus.md` is written after `SPLIT.md` and the red tests exist, because that pass checks them. The Door ticket IDs are written after `signoff-opus.md` ends `SIGNED`. Split and filing are one reviewer-table stage with one owner, Grok Build, and two artifacts.

| Stage | Owner | Artifact | What starts the next stage |
| --- | --- | --- | --- |
| Contract | Argon, in the session Kelby started | `CONTRACT.md` | A committed `CONTRACT.md` starts the spec challenge. |
| Spec challenge | Grok | `challenge-grok.md` | A file that ends `NO_MAJOR_ISSUES` starts the split. The filer rules on disputed majors in the ledger. |
| Split, failing tests, and filing to Door | Grok Build | `SPLIT.md` and the red tests, then the Door ticket IDs in `tickets.md` | `SPLIT.md` and the red tests start sign-off. `SIGNED` starts filing. The IDs in `tickets.md` start implementation. |
| Spec sign-off | The resolved sign-off seat, in its own session, never a subagent | `signoff-opus.md` | `SIGNED` starts filing. This same pass checks `SPLIT.md` and the red tests. The filename is historical. |
| Implementation | The Sparks, through the Door. If the Door cannot seat them, Grok Build. | `implement-<pr>.md` and the pushed branch | The Door job finishing wakes the orchestrator. The orchestrator runs the Dad2023 script checks and starts PR review. |
| PR review | Read-only research jobs, one per assigned lens. A different family from the author. Fleet first. The open PRs run in parallel. | `review-<pr>-rN-<lens>.md`, then the orchestrator's round file `review-<pr>-rN.md` | A round file that ends `NO_MAJOR_ISSUES` starts the merge gate. |
| Merge gate | Code Verifier | the SIGN at the head SHA | The orchestrator reports that the pull request is ready for Kelby's approval to merge. The SIGN stays the gate. |
| Builds | Dad2023 | the build and test log in the wave folder | A green log starts PR review. A failure starts Grok Build triage. |

An architecture or design wave still writes `FACTS.md` before `CONTRACT.md`. That file waking the orchestrator starts the contract. Gemini Flash runs only when Kelby starts it or asks.

### STATUS.md

The orchestrator keeps `docs/reviews/wave-<slug>/STATUS.md` current. Update it at every handoff, before the next stage starts. Record the stage, the owner, the artifact, the state, and the next step.

```markdown
# STATUS

- Feature:
- Slug:
- Orchestrator: Argon or Ren
- Updated:

| Stage | Owner | Artifact | State | Next step |
| --- | --- | --- | --- | --- |
| Contract | Argon | CONTRACT.md | waiting | |
| Spec challenge | Grok | challenge-grok.md | waiting | |
| Split and red tests | Grok Build | SPLIT.md | waiting | |
| Spec sign-off | resolved sign-off seat | signoff-opus.md | waiting | |
| Door tickets | Grok Build | tickets.md | waiting | |
| Implementation | Sparks | implement-<pr>.md | waiting | |
| PR review | fleet research | review-<pr>-rN.md | waiting | |
| Merge gate | Code Verifier | | waiting | |
```

State is `waiting`, `running`, `done`, or `blocked`.

### When Kelby hears about the wave

Tell Kelby only for a phase result, a loop that needed a consolidation rewrite twice in a row, or a decision only he can make. A phase result is the contract committed, the sign-off `SIGNED`, a pull request that is ready for Kelby's approval to merge, or the wave done. A `DESIGN_ALERT` is a decision only he can make. He does not carry a file, start the next model, or paste a result into another chat.

## Who does what (one copy for every model)

This file is the only wave skill. Gemini, Grok Build, Cursor, Claude, and the Spark fleet all read this same file through the symlinks in **Layout**. No model keeps its own version. The **Reviewer per stage** table names the person for each stage. This table says what they write.

| Step | Who | How it is started | Writes (in `docs/reviews/wave-<slug>/`) |
| --- | --- | --- | --- |
| 0. Fact pack | Fleet first (free). If that cannot finish it, Argon calls `invoke_subagent` for `fact-gatherer`. Grok Build if Flash is not started. | Before Argon designs, and only for an architecture or design wave. Gemini Flash only when Kelby starts it or asks. | `FACTS.md` |
| A. Orchestrate the wave | Gemini 4 Argon when Kelby has started it. Otherwise Ren. | Kelby starts Argon by hand. Ren orchestrates the other case and does not start Argon. Never a routine, a schedule, or a Door trigger. | `STATUS.md` |
| B. Write the spec | Gemini 4 Argon | The Argon session Kelby started | `CONTRACT.md` |
| C. Spec challenge | Grok | One Grok run per round. The orchestrator starts it from `CONTRACT.md`. | `challenge-grok.md` |
| D. Invariant pass and lock | Gemini 4 Argon | The Argon session Kelby started | `CONTRACT.md` (committed) |
| E. Spec sign-off | The resolved sign-off seat | Resolve the seat, then run that model in its own session. That same pass checks the task split and the red tests. Never a subagent. | `signoff-opus.md` |
| F. Split, failing tests, and filing to Door | Grok Build | After the spec challenge clears. Implement jobs are filed only after `signoff-opus.md` ends `SIGNED`. | `SPLIT.md`, the red tests, then `tickets.md` |
| G. Implement against the tests | The Sparks, through the Door. If the Door cannot seat them, Grok Build. | Door `coding` jobs. The build stays on Dad2023. | `implement-<pr>.md` and that PR's branch |
| H. Build and compiler triage | Grok Build | Reads the build log from Dad2023 | the build log in the wave folder |
| I. PR review | A different model family from the author. Fleet first. | Door `research` jobs. Read-only. No edits and no build. Open PRs in parallel, after the Dad2023 script checks. | `review-<pr>-rN.md` |
| K. Root-cause pass | Grok Build | Grok Build headless | `NN-rootcause.md` |
| L. Ship | Code Verifier SIGN, then tell Kelby the pull request is ready for his approval to merge. Deploy only from `main` after he approves. | Normal process | PR record |
| M. Mechanical follow-up | `mechanical-editor` through `invoke_subagent` | Renames, template fills, and typo fixes. Argon does not edit them. Gemini Flash only when Kelby starts it or asks. | the named file |

### Rules for each role

- **Gemini (orchestrator and spec).** Argon orchestrates, writes the spec, runs the invariant pass, and commits `CONTRACT.md` only when Kelby has started that session. Ren orchestrates otherwise and does not start Argon. Argon keeps design and acceptance. It lists the facts that must stay true (interfaces, file boundaries, data rules, done-when tests) and removes vague text. Never write the spec or the contract to `/tmp`. The wave waits until `CONTRACT.md` is committed on the wave branch. On an architecture or design wave, Argon designs only after `FACTS.md` exists, from that file plus targeted reads. Argon does not crawl the whole repo and does not research the fact pack itself. If the fleet left `FACTS.md` unfinished and Kelby has started Gemini, Argon calls `invoke_subagent` for `fact-gatherer` (workspace `inherit`) and saves that reply as `FACTS.md` without rewriting it. Renames, template fills, and typo fixes go through `invoke_subagent` for `mechanical-editor`. Argon does not apply them. Gemini, including Gemini Flash, runs only when Kelby starts it or asks for it. When Kelby has started Argon, Argon does the handoffs in that session and keeps `STATUS.md` current. See **Handoffs**.
- **Grok (spec challenge).** Grok writes rounds 1 and 2 into `challenge-grok.md` and then finishes. It finds holes. It does not rewrite the spec. The orchestrator starts the next stage.
- **Sign-off.** Resolve the sign-off role and run that model in its own session. Never call `invoke_subagent` for it. One shot. No tools. Give it the files as text in the prompt. The sign-off pass runs after Grok Build has written `SPLIT.md` and the red tests. That same pass signs the spec and checks the split and the red tests. It writes `signoff-opus.md` and then finishes. The filename is historical. The seated model may differ. It returns `SIGNED` or a list of majors. It does not edit the spec or the code. One call. No Gemini job.

### Sign-off call

This is a separate session. It is not a subagent of Argon, Ren, or Grok Build. Resolve the seat first. Write `signoff-opus.md` for the model that resolve returns. Do not exit just because the model line is not Opus. Do not invent a model line.

1. Call `POST /v1/governance/resolve` for role `wave.spec_signoff`. Use the primary the Door returns. Record that model id in `STATUS.md`. Do not hunt for an Opus slug, and do not swap in another model.
2. Run that model in its own session. One shot. No tools. The files go in the prompt as text. When the seat is interactive only, Kelby starts that session. The Door does not start `agy`. When the seat is a Door model, start it with that host's published flags and the slug resolve returned. Do not pass `--force`. A crash is not exhaustion. Resolve again. Do not walk a stale fallback list.

- **Grok Build (splitter, filer, and triage).** Grok Build splits `CONTRACT.md` into fleet-sized tasks after the spec challenge clears. Each task names its files, its tests, and a ticket estimate (`expected`, `expected_basis`, `context_tokens`). It writes the failing tests first and commits them, so each Spark gets a red test to turn green. It files the Door implement jobs only after `signoff-opus.md` ends `SIGNED` and that pass accepted the split and the red tests. It writes those IDs to `tickets.md` and then finishes. It handles build and compiler errors from the Dad2023 build. It does not build on a Spark. It picks each PR's lenses and decides on a model check (stage 3). It may not change `CONTRACT.md`. After the fleet has tried the fact pack, Grok Build may write `FACTS.md` when Gemini Flash is not started. Argon's mechanical edits go to `mechanical-editor`.
- **Sparks.** They implement against the committed tests. The Door seats them from the active profile. If the Door cannot seat them, Grok Build implements. Mixed is the profile in use now. Full is the profile after the switch. GLM is an optional profile, not a default, and GLM support stays. The media slot is swappable. The cards under `cards/` and the matrix in `docs/fleet-library-matrix.md` name the models. Do not pin a model, and do not copy a model list into the ticket. They may not change `CONTRACT.md` or the tests. They do not build and they do not run the test suite. Dad2023 runs the build and the tests. If a test cannot pass without a contract change, they stop, write a `CONTRACT_CHANGE_NEEDED:` line with the reason in `implement-<pr>.md`, end with `FLEET_DONE`, and the orchestrator escalates. That escalation is a decision only Kelby can make. They do not patch around the test.
- **PR review.** One Door `research` job per assigned lens (see **Perspective lenses** in stage 6). Read-only. No edits and no build. **PR review scope**: Correctness against the tests, plus the lenses assigned for this PR. Design was settled in the contract, so a reviewer may not reopen the architecture. It does check whether the written code follows the rules in `skills/standards/clean-code.md` that its lens owns. Spend review on what the red tests and the Dad2023 run don't already prove. The prompt names the author's model family. The Door seats a different family. Do not pin a model. The fleet runs these first, and the open PRs are reviewed in parallel. This sentence is the one home for the scope; stage 6 and the YAML sample point here.
- **Code Verifier.** Every PR gets a fresh SIGN at its head SHA. That is the merge gate. The orchestrator then tells Kelby the pull request is ready for his approval to merge. Deploy only from `main`.

### Script checks before any review

A PR-review job is filed only after these checks pass. Run them on Dad2023. A Spark does not build and does not run the test suite. They are plain commands, not a model:

1. The PR branch is pushed (`git ls-remote origin <branch>` returns the SHA in `implement-<pr>.md`).
2. Every file the task names is committed on that branch (`git diff --name-only main...<branch>`).
3. The tests the task named are present and run (`go test ./...` or the project's test command; save the log in the wave folder).

If a check fails, send the job back to its writer with the failed command and its output. Do not spend a model review on it.

### No round cap: the loop runs until no majors

Kelby's rule: a review loop keeps going until a review reports no majors. There is no round cap and no round 4 ban. Rounds are controlled by four things instead, all in **Shared review-loop convention**: the **severity bar**, the **findings ledger**, **replace, don't add**, and the **convergence metrics**. When the metrics say the loop is going backwards, the answer is a **consolidation rewrite**, then the loop continues. It is never a stop.

A wave brief may not loosen the severity bar, drop the ledger, or change the gate. A brief that says otherwise is wrong; follow this skill.

Before any consolidation rewrite, check the machine and tool versions on every Spark that ran a job in this loop (OpenCode version, model card, Door build). Lesson: in #532 and #535 an OpenCode version difference between Sparks looked like a model bug. Record what you found in the rewrite file.

### Running Gemini in Antigravity headless (`agy`)

Kelby starts this by hand. Ren does not start Argon. Never put it in a routine, a scheduled task, or a Door job. Google's forum answer says unattended background use of a consumer subscription is not supported: https://discuss.ai.google.dev/t/policy-clarification-private-monitoring-app-using-official-antigravity-cli-and-subscription-quota/190756/2

Command shape, from https://antigravity.google/docs/cli/headless/ (put `--model` before `-p`, and always set `--print-timeout`):

```
agy --model gemini-4-argon-high -p "Read skills/wave/SKILL.md and run the wave for <feature>. Write all files to docs/reviews/wave-<slug>/." --output-format json --print-timeout 30m
```

- Run `agy models` first and use the slug it prints. `gemini-4-argon-high` is an example. **Unverified** until `agy models` shows it.
- Do not use `--dangerously-skip-permissions`.
- In `~/.gemini/antigravity-cli/settings.json`, set `permissions.allow` to the grok, spark, and git commands the wave needs, and nothing more. Set `useG1Credits: false` there.
- In `~/.gemini/config/config.json`, set `useAiCredits: false`, so the run stops at the plan limit instead of buying AI credits.
- This skill only describes those settings. Changing a real config file is a separate, approved task.
- **Unverified:** the exact `permissions.allow` entry syntax, and whether a non-interactive Windows session on Dad2023 can use the saved Google login. Check the Antigravity docs on the machine before relying on them.


## The stages (exact order)

| # | Stage | Door job (typical kind) | Reads | Writes (`result:`) |
| --- | --- | --- | --- | --- |
| 0 | Fact pack (architecture or design only) | fleet research first (free). If that cannot finish it, Argon calls `invoke_subagent` for `fact-gatherer`. Grok Build if Flash is not started. Not Argon's own research. | the modules this feature touches | `FACTS.md` |
| 1 | Spec + contract | not a Door job (Argon, only when Kelby has started it) | `FACTS.md` when stage 0 ran, plus the operator feature ask | committed `CONTRACT.md` |
| 2 | Spec challenge **loop** | not a Door job (Grok, every round, until no majors) | `CONTRACT.md` | `challenge-grok.md` |
| 3 | Task split + failing tests | not a Door job (Grok Build), **one task per PR** | cleared `challenge-grok.md` and committed `CONTRACT.md` | `SPLIT.md` and the failing tests on each PR branch |
| 4 | Spec sign-off, including the split and the red tests | not a Door job (the resolved sign-off seat, in its own session) | `CONTRACT.md`, `SPLIT.md`, and the red tests | `signoff-opus.md` |
| 5 | Implement | coding, **one ticket per PR**. Sparks through the Door. If the Door cannot seat them, Grok Build. | `tickets.md`, `SPLIT.md`, and the red tests | `implement-<pr>.md` (and that PR's branch) |
| 6 | PR review **loop** | research, read-only, no edits and no build, one job per assigned lens; then optional fix coding | diff, that PR's `SPLIT.md` section, **What Kelby wants**, the lens rules, the ledger, Dad2023 test log | `review-<pr>-rN-<lens>.md`, then the round file `review-<pr>-rN.md` |

**Stage 0, fact pack.** Run this only for an architecture or design wave, and finish it before Argon designs.

- The fleet writes `FACTS.md` first. That pass is free. If the fleet cannot finish it and Kelby has started Gemini, Argon calls `invoke_subagent` for `fact-gatherer` (workspace `inherit`) and saves that reply as `FACTS.md`. Argon does not rewrite it. If Flash is not started, Grok Build may finish `FACTS.md`.
- Keep `FACTS.md` short. Cite file paths. Cover the repo map for the modules involved; current configs, profiles, and cards; known failures with links; constraints and rules; and open questions.
- Argon keeps design and acceptance. It designs from `FACTS.md` plus targeted reads only. It does not crawl the whole repo.
- Mechanical follow-ups (renames, template fills, typo fixes) go to `mechanical-editor` through `invoke_subagent`. They do not go to Argon. Gemini Flash runs only when Kelby starts it or asks for it.
- `fact-gatherer` and `mechanical-editor` are global Antigravity agents. They are not files in the repo this wave edits. A wave in any repo uses the same two names. **Install and sync the global agents** puts them on the machine.

All wave artifacts go in one folder: `docs/reviews/wave-<slug>/` in the project the wave edits, e.g.
`D:\projects\Diet\docs\reviews\wave-<slug>\`. Never `/tmp`. Commit the folder on the wave branch. Every ticket's `result:`
lives in that folder as a new document. Stage 0 writes `FACTS.md` in that folder before `CONTRACT.md`. Later prompts name those paths explicitly. The orchestrator keeps `STATUS.md` in that folder.
Door does not pipe stdout between jobs.

## Parallel coding and planning jobs

`project` is that checkout. In Door (since #538):
- Two `coding` jobs on the same project can run at the same time. Each one gets its own folder and its own branch. Door files one merge job that waits until those branches are pushed and joins them. The wave runs the build and the tests on Dad2023. The Spark job does not.
- If Door cannot make the private folder, the coding job goes back to the queue. It does not start in the shared checkout.
- `research` and `code-review` write only their declared result markdown and do not use the checkout.
- Planning steps (spec, contract, task split, sign-off) are not Door jobs. The stage 0 fact pack is the exception: the fleet writes `FACTS.md` first, as a research job. A PR review is also `kind: "research"`, read-only, with no edits and no build. An implementation fix after that review is `kind: "coding"`.

## One markdown per pull request

The assigner files **one ticket per pull request**. That ticket's `result:` is that PR's own markdown. No other PR is written into that file.

A plan with fifteen PRs is one `SPLIT.md` with one section per pull request, fifteen implement files, and fifteen PR-review files. It is not one coding session for every PR. The split check is one sign-off for the wave, `signoff-opus.md`.

| PR | Draft | Split check | Implement | PR review |
| --- | --- | --- | --- | --- |
| 1 | `SPLIT.md` section 01 | `signoff-opus.md` | `implement-01.md` | `review-01-rN.md` |
| 2 | `SPLIT.md` section 02 | `signoff-opus.md` | `implement-02.md` | `review-02-rN.md` |

Number with two digits. A wave that is really one PR still uses the `01` names. `SPLIT.md` stays one file.

`FACTS.md` is one file for the wave, not one file per pull request. It is written only for an architecture or design wave, and it is written before `CONTRACT.md`.

File the next PR's ticket as its own job once its scope is known. Do not tell one coding session to land every PR and summarize them in one document. That session hits the card's generate cap (`finish=length`) and the cop fails it `truncated_output` before the file exists. A dependent overseer then fails `predecessor_failed` without running.

**The spec challenge and the PR review are loops.** Same convention: review → (major issues? fix → re-review) → advance only when a review reports no major issues. There is no round cap. The split check is the sign-off, one file for the wave, after the split and the red tests exist. A `DESIGN_ALERT` stops the loop.

## Multi-PR pipelining (disjoint vs stacked PRs)

Once the spec challenge clears, the architecture is fixed:
- Grok Build writes the splits and the red tests.
- The resolved sign-off seat checks them in the sign-off pass. Implement jobs are filed only after `signoff-opus.md` ends `SIGNED`. The orchestrator starts each of those stages. Kelby does not relay them.
- **Independent PRs** do not need each other's text. Their implement jobs run side by side. Their PR reviews run in parallel, and the fleet runs those reviews first.
- A draft that needs another draft's text waits on that draft. Do not file those two drafts together.
- A PR that needs another PR's code waits on that PR's implement job (see **Parallel coding and planning jobs**).

## Shared review-loop convention (spec challenge and PR review)

Use this for the **spec challenge** and the **PR review**. The split check is the sign-off, not this loop. Do not invent a different pattern per stage.

1. File a **review** that reads the current artifact and writes the review file (N starts at 1). The spec challenge uses `challenge-grok.md` and is Grok, outside Door. A PR review is one Door `research` job per assigned lens, each writing `review-<pr>-rN-<lens>.md`, and the orchestrator's round file `review-<pr>-rN.md` holds the round sentinel. Each job is read-only, with no edits and no build. The prompt names the author's model family and does not pin a model. The fleet runs these first, and the open PRs run in parallel. One round file per PR, not one file for every PR. The stage writes that file and finishes. The orchestrator starts the next stage.
2. **Severity bar (closed definition).** A finding is a **major** only when all three hold:
   - It blocks one of: correctness, safety, data loss or corruption, a principle in **What Kelby wants**, the frozen contract (`CONTRACT.md`, the signed `SPLIT.md`, the committed red tests), or a rule in `skills/standards/clean-code.md`.
   - It quotes the exact lines it is about (file and line, or the quoted sentence).
   - It gives a concrete failing scenario: the inputs or steps, and the wrong result they produce. For a clean-code rule, the scenario is the concrete future change the violation breaks or doubles, and the finding names the rule id (`CC-N`).

   Anything else is a **minor** (written `Nit` or `Minor`). These are always minor: design preference, a different design, an edge case outside the frozen scope, "could be clearer", naming or style that no clean-code rule covers, a clean-code signal on its own (file length, function length, nesting), and a suggestion with no failing scenario. A missing test is a major only when it leaves a contract rule with no test at all. The bar is the same in every wave; a brief cannot change it.

   **Bug claims block only when a run reproduces them.** A correctness major (a bug claim) blocks only when a run reproduces it; a claim no run has reproduced is never an upheld major. Reviewers are read-only and do not build, so the reviewer writes the scenario as a test or a command in its review file, between `REPRO_START` and `REPRO_END`. The reviewer may write a new test that reproduces the bug and shows the failure. "No existing test covers it" is never a reason to drop or downgrade a bug: that is what the new test is for. The orchestrator runs the repro on Dad2023, the same way as **Script checks before any review**, and saves the log as `repro-<pr>-L-NN.log` in the wave folder.
   - It fails as the reviewer said: the major blocks without a ruling. A repro test confirmed on Dad2023 becomes a regression test in that PR. The fix job commits it to the PR branch unchanged, and the fix is done only when that test passes.
   - It passes: the entry closes `rejected: did not reproduce`, citing the log. For a race, timing, or flaky claim, the repro must pass at the stress count, not one run: the reviewer names the count (for Go, `go test -race -count=N`) and the log shows all N runs.
   - It can't be run as written (a race, say): the reviewer must make the claim runnable, as a `-race -count=N` stress command or a stepped-hook test that forces the interleaving (the pattern #614 used). If it still can't be run, the entry closes as a minor, `deferred: needs repro`. It never goes to the filer as a major and is never an upheld major.
   A clean-code finding is not run. It is judged against the quoted rule.

   **Ledger tags.** Every finding carries one tag:
   - `new`: not in the ledger.
   - `repeat`: the same point as a ledger entry. A repeat of a closed entry (fixed, rejected, deferred, or ruled) is not counted as a major, unless it quotes new text from the last fix that breaks it; then tag it `regression-from-fix-N`.
   - `regression-from-fix-N`: broken by fix N. Quote the text fix N added or changed.
   - `out-of-scope`: outside the frozen scope, or a clean-code violation in code the PR did not change and does not add to. Always minor; it goes to the ledger as deferred.
   - `out-of-lens`: a PR-review finding outside the reviewer's assigned lens. Always minor and not counted. L0 is never out of lens for a bug.

   **Findings ledger.** The orchestrator keeps `ledger-<loop>.md` in the wave folder (`<loop>` is `spec` or the PR id). One row per finding: id (`L-NN`), round raised, `lens` (`L0` to `L6`; `spec` in the spec loop), `cc_rule` (the `CC-N` it cites, or `-`), tag, severity, quote, status (`open`, `fixed in fix N`, `rejected: <reason>`, `deferred: <where>`, `disputed: upheld|overruled: <reason>`), and the reviewer's model. Every review prompt carries the full ledger. A reviewer must not re-raise a closed entry unless it quotes new text that breaks it. The fixer updates the status of each entry it touched. A rejection names its reason in one sentence. Two lenses that quote the same lines with the same `cc_rule` are one entry; the second is a `repeat`.

   **Reviewer disagreement.** When two reviewers read the same round and one raises a major the other disputes or did not raise, and the ledger has no ruling, that major does not block on its own. The filer (whoever filed the review and owns the ledger) decides it: upheld (major, to the fixer) or overruled (minor, closed), with a one-sentence reason in that ledger row. No other model is called for the ruling. A bug claim with no failed repro is never upheld as a major; it follows **Bug claims block only when a run reproduces them** instead. A major that both reviewers raise, or that cites a failing test (including a repro that failed on Dad2023), blocks without a ruling.

3. **Verdict record.** Every review file records how many fix-and-re-review rounds already happened before this review:

   `fix_rounds: N`

   The first review of a loop is `fix_rounds: 0` (it passed first time when the sentinel is clear). The review after one fix is `fix_rounds: 1`. N is that count, not the filename's `rN` (filename round 1 is `fix_rounds: 0`).

   The review job ends with the exact terminal line. The token comes first. The counts of major and nit findings **in this review** come next:

   `NO_MAJOR_ISSUES majors: N / nits: N`

   or

   `MAJOR_ISSUES majors: N / nits: N`

   A review that finds that a principle in **What Kelby wants** is flawed does not edit that principle. It writes the flaw under a `## Design Alert` heading and ends with:

   `DESIGN_ALERT majors: N / nits: N`

   Both N values are non-negative integers. A clear first pass with one nit is `fix_rounds: 0` and `NO_MAJOR_ISSUES majors: 0 / nits: 1`. A review that still has majors uses `MAJOR_ISSUES` and the same two counts. A bare token with no counts is an old file; new reviews always write the counts. Do NOT append `FLEET_DONE` after the sentinel. The sentinel is the terminal line.

   Door's finish line is `NO_MAJOR_ISSUES`, `MAJOR_ISSUES`, or `FLEET_DONE`. `DESIGN_ALERT` is for the assigning session. A file that ends on it still succeeds when it is at least 1024 bytes. (`CIRCLE_RESOLVED` and `CIRCLE_NOT_STUCK` belonged to the retired circle check. Do not write them in new files.) Write the explanation in full. Do not put `FLEET_DONE` after the token.

   Example (cleared on the first review):

   ```
   fix_rounds: 0

   ## Findings
   - Nit: rename the helper; behavior is unchanged.

   NO_MAJOR_ISSUES majors: 0 / nits: 1
   ```

   Example (still blocked after one fix):

   ```
   fix_rounds: 1

   ## Findings
   - Major: the draft still drops the operator's offline constraint.
   - Nit: heading wording.

   MAJOR_ISSUES majors: 1 / nits: 1
   ```

4. The between-stage overseer reads the sentinel line and the ledger tags in the review. It branches on the token (`NO_MAJOR_ISSUES`, `MAJOR_ISSUES`, or `DESIGN_ALERT`). On `NO_MAJOR_ISSUES` it files the next stage, after the fast-clear check below. On `MAJOR_ISSUES` it follows step 5. On `DESIGN_ALERT` it tells Kelby, as **How an alert reaches Kelby** describes, and files nothing further in that loop. The overseer report quotes the sentinel line it read, counts included, and records `fix_rounds` from that review. Example line in the overseer file: `sentinel: NO_MAJOR_ISSUES majors: 0 / nits: 1` and `fix_rounds: 0`.

   **Convergence metrics.** After each round the overseer appends one row to `metrics-<loop>.md`: round, new majors, repeat majors, regression majors, repeat-plus-regression share of majors, disputed majors, and how many of those the filer overruled. A PR loop adds a `by lens` breakdown and the share of clean-code majors the filer overruled. A high overruled share means the standard is vague: fix `skills/standards/clean-code.md`, not the bar. The loop is **going backwards** when either holds:
   - new majors did not fall for 2 rounds in a row, or
   - more than 30% of this round's majors are repeats or regressions.

   Going backwards does not stop the loop. The next job is a **consolidation rewrite** of the sections those majors touch: one home per fact (see **One statement**), every superseded sentence deleted, no new rules, and each affected ledger entry re-checked. The rewrite writes `NN-consolidate.md` listing the sections rewritten and the ledger entries it closed. Then the loop continues with the next review. Tell Kelby if two consolidation rewrites in a row are followed by a going-backwards round.

   **Fast-clear check.** A `NO_MAJOR_ISSUES` that follows a round with 3 or more majors, or a review that took under a third of the previous round's time, gets a spot check before the stage advances: a second free-fleet reviewer reads the last fix against the open-then-fixed ledger entries only. If it finds a regression with a quote and a scenario, that is the next round's major.
5. If the sentinel token is `MAJOR_ISSUES`, the fix updates the artifact. A spec fix updates `CONTRACT.md` in the Argon session Kelby started. An implementation fix is a Door `coding` job (`depends_on: [reviewId]`) and updates `implement-<pr>.md`. **Replace, don't add:** the fix changes only text tied to an open ledger entry, deletes every sentence it supersedes, and keeps one home per fact. A fix that leaves the old sentence beside the new one is not done. The fix lists, per ledger entry, the lines it deleted and the lines it wrote. The re-review depends on that fix (`review-<pr>-rN+1.md`, or a new section of `challenge-grok.md`), carries the updated ledger and the fix's diff, and sets `fix_rounds` to one more than the review it follows. Repeat until a review ends with the `NO_MAJOR_ISSUES` token. There is no round cap. Round 1 is `fix_rounds: 0`. Two models reviewing the same artifact in one round are one round, and so are all the lens files of one PR round.
6. If the sentinel token is `NO_MAJOR_ISSUES`: advance to the next pipeline stage. Do not open a fix job. Minor notes stay in the findings file only. The next stage may read them. A clear first review has `fix_rounds: 0`.
7. A later PR-review round's `depends_on` names the preceding fix job. The implement ticket has no Door predecessor. Grok Build files it after `signoff-opus.md` ends `SIGNED` and writes the ID in `tickets.md`. The first PR review `depends_on` names that implement job. The orchestrator files that review when the implement job wakes it.

### Operator principles

`CONTRACT.md` opens with a short section, **What Kelby wants**. That section states the general principles and the structural choices he described when he said what he is after. It is not a copy of every later detail.

The rest of the spec is the proposed way to implement those principles.

The spec writer, every fix, and every reviewer follow that section. The split, the sign-off, the implement jobs, and the PR reviews treat **What Kelby wants** in the locked `CONTRACT.md` as their root anchor. Only the Argon session Kelby started changes `CONTRACT.md`, and only after the root-cause pass. A review looks for major flaws in that implementation: contradictions, missing cases, behavior that drops one of his constraints, data loss, and two sentences that do not say the same thing.

If the writer or a reviewer believes a principle itself is flawed, they stop. They do not edit it. The file contains a **Design alert** under `## Design Alert` and ends with `DESIGN_ALERT majors: N / nits: N`. The assigning session follows **How an alert reaches Kelby**. The wave waits until Kelby approves a change to that principle.

A different design is not a major. A missed principle is a major.

### One statement

Each fact has one home. Every other section names that home. A fix that leaves the old sentence standing beside the new one is not done. This applies to the spec and to each pull-request draft. Reviewers flag a duplicate or competing statement of the same fact as a major.

### How an alert reaches Kelby

The wave folder is the record for the next session. Kelby does not read it. A `DESIGN_ALERT` is a decision only Kelby can make, so the orchestrator tells him in the chat: which principle or stuck condition, why, which wave, and that the wave is waiting. That is an escalation under **Handoffs**. It is not a stage handoff. The orchestrator does not file the next fix or the next review until he decides. A review job does not message him. He does not carry the file to the next stage.

If Door already has `POST /v1/alerts`, the assigning session may also post that same paragraph. The chat and the wave-folder file are the requirement. This skill does not add that route.

### Circle check (retired)

The old circle check at rounds 5, 10, and 15 is replaced by the convergence metrics and the consolidation rewrite in **Shared review-loop convention**. Do not file `*-circle-rN.md` jobs. Do not pin a model seat for it. Retiring that check does not remove GLM. GLM stays an optional profile and is not a default.

**Retry / refile rule (hard):** Door retries mint **new job ids**. `depends_on` is immutable. After a hard fail + retry, the old tail is dead. Refile every dependent against the **new** predecessor ids only when the failed-job rule below is met. Soft review findings must not use job `failed` or you will force this refile path.

**Failed job (hard):** Do not refile a job that failed until you know why it failed and the new ticket is changed so that cause cannot happen again. A new idempotency key, a shorter prompt, or "try again" is not that change. Read the fail reason and the Spark log (`/tmp/fleet-<job id>.log`) first, and name the cause in the new prompt. If the model stopped with no edit (`finish_stop`, `truncated_output`, or a garbled tool call) and nothing about the ticket or the machine was changed to stop that, do not file it again. A cascaded tail is refiled only after its predecessor has been replaced under this rule. The fleet skill states the same rule.

Pre-file at most the **first** PR-review round (its lens jobs) of each loop in the happy-path wave. File fix + re-review rounds as the findings demand. The spec challenge and the sign-off are outside Door.

## How to run it

### A. Happy path

1. Kelby starts Gemini 4 Argon when he wants Argon to orchestrate. That session creates `docs/reviews/wave-<slug>/` and `STATUS.md`. Otherwise Ren creates that folder and `STATUS.md`, orchestrates, and does not start Argon. Kelby does not relay the later stages.
2. The Argon session writes `CONTRACT.md` (including **What Kelby wants**), runs the failing command that shows the defect, runs the invariant pass, and commits `CONTRACT.md`. It updates `STATUS.md` and finishes. The orchestrator then starts the spec challenge.
3. Grok writes `challenge-grok.md` and finishes. The Argon session, or Ren when a completion wakes Ren, fixes `CONTRACT.md` on majors and starts Grok again, with the ledger. The filer rules on disputed majors in the ledger.
4. A clear `challenge-grok.md` wakes the orchestrator. Grok Build writes `SPLIT.md` (one section per PR: files, tests, ticket estimate, `UI: yes/no`, `lenses:`, `model-check:`) and commits the failing tests on each PR branch, then finishes.
5. That artifact wakes the orchestrator. The resolved sign-off seat, in its own session, writes `signoff-opus.md` and finishes. The file ends `SIGNED` only when that pass accepts the spec, the split, and the red tests.
6. `SIGNED` wakes the orchestrator. Grok Build writes the Door ticket IDs to `tickets.md` and files **implement** per PR (`kind: coding`). No Door `depends_on`. `result:` `implement-<pr>.md`. The Sparks do the work. If the Door cannot seat them, Grok Build does. Independent PRs run side by side. Dad2023 runs the build. Build failures go to Grok Build for triage.
7. Each implement job finishing wakes the orchestrator. Run the **script checks** on Dad2023. Then file the **PR review** per implementation (`kind: research`): one job per lens in that PR's `lenses:` line, read-only, no edits, no build, scoped by **PR review scope**. Name the author's model family in the prompt and do not pin a model. The fleet runs these first, and the open PRs run in parallel. `depends_on` names that implement job. `result:` `review-<pr>-r1-<lens>.md`; the orchestrator writes `review-<pr>-r1.md`. Later rounds carry the ledger; there is no round cap.
8. A clear PR review wakes the orchestrator. The orchestrator opens the PR and gets a Code Verifier SIGN at the head SHA. The orchestrator then tells Kelby the pull request is ready for his approval to merge. Deploy only from `main` after that approval. If the PR changes UI, do [UI screenshot verification](#ui-screenshot-verification) first. That build runs on Dad2023. Readiness for approval is a phase result.
9. Before the wave is called done, the orchestrator runs the spec's done-when check end to end, records the result in `STATUS.md`, and tells Kelby. That is a phase result.

Idempotency is **per ticket**. If filing stops mid-wave, re-run with the same keys.

### B. If a `depends_on` POST is rejected

File each Door job after its predecessor has succeeded and its result file exists, then file the next. Same prompts and result paths. Same one-ticket-per-PR rule. Do not invent a second pipeline. A live Door accepts `depends_on`; use section A.

## Stage contracts & Door fields

Every ticket filed at `POST /v1/jobs` must satisfy Door validations:
- `app`: Required. It names the application the work belongs to, so every job tile can show the app icon. One example value is `fleet`. The ten allowed values are the list in contract.md section 2. Do not copy that list into this skill.
- `summary`: Follow the fleet skill. The summary says what the job will do and what the work is about. It is not the job name.
- `expected`: Required Go duration string (e.g. `30m`, `45m`, `1h30m`).
- `expected_basis`: Required string, $\ge 40$ runes, containing a space, naming what you counted.
- `filer`: Required short agent name $\le 40$ runes, no `j_...` IDs.
- Do not send `time_limit`. Do not send `context` (unknown field, 400). `context_basis` is optional and at most 32 characters. `context_tokens` is required for `coding`, `research`, `code-review`, and `look-picture`. Do not send it on `make-picture`, `make-video`, or `hear-speech`. The sample numbers below are examples the filer replaces: research 60000, code-review 90000–131072, coding implement 120000. **Context floor for reviews** (a context size, not a time limit): Never file a `code-review`, `research` review, or multi-file review under 64000/90000 tokens when the underlying model supports $\ge 128$k (DeepSeek V4.1, GLM 5.3). A small context (e.g. 32000) leaves negligible input headroom below the card's 32768 generate cap, which triggers OpenCode's compaction summarizer on every turn and traps the model in an infinite summary loop.
- For short summary reports or overseer updates (<1024 bytes), conclude with `FLEET_DONE` on its own line to satisfy the Done-on-disk floor. Review files end with `NO_MAJOR_ISSUES majors: N / nits: N` or `MAJOR_ISSUES majors: N / nits: N` and do not add `FLEET_DONE` after that line. Door treats that sentinel, with or without the counts, as the review finish contract when the file has a body. `DESIGN_ALERT` is defined in the shared convention. The review also records `fix_rounds: N` above the sentinel.

### 1. Spec and contract (Argon, not a Door job)

- The Argon session Kelby started turns the operator's ask into `CONTRACT.md`: **What Kelby wants**, problem, non-goals, done-when, touch points, risks. If a principle looks flawed, end with `DESIGN_ALERT majors: N / nits: N` and stop. Ren does not start that session and does not write the spec. The orchestrator tells Kelby, because that is a decision only he can make.
- Include a command that fails on the current tree and shows the defect. Run it. If the defect is not there, stop the wave and say so in `CONTRACT.md`.
- Invariant pass: list what must stay true (interfaces, file boundaries, data rules, done-when tests). Remove vague text. Commit `CONTRACT.md`. Update `STATUS.md`. Then finish. The orchestrator starts the spec challenge.

### 2. Spec challenge (Grok, until no majors)

- Contradiction pass: before this challenge is started, a short pass reads the spec and lists only sentences that cannot both be true. That pass does not score majors and does not file a review. Remove those clashes. Then read the spec again and fill any hole the repair opened. Start the challenge on that text. A challenge already running is a review of the text it was given. It does not clear the repaired text.
- Follow the **shared review-loop convention**. Grok writes every round, with the ledger in the prompt. There is no round cap.
- Review prompt: attack the spec and contract against the frozen scope. Use the **severity bar**: a major blocks correctness, safety, data loss, a principle in **What Kelby wants**, or the frozen contract, quotes the exact lines, and gives a concrete failing scenario. Everything else is minor; a different design and an out-of-scope edge case are minor. Tag every finding `new`, `repeat`, `regression-from-fix-N`, or `out-of-scope`. Do not re-raise a closed ledger entry unless you quote new text that breaks it. Write `challenge-grok.md` with `fix_rounds: N` and the sentinel, then finish.
- The Argon session Kelby started makes the fixes in `CONTRACT.md`. It follows **One statement**. The orchestrator starts the next Grok round.
- A clear spec challenge is `NO_MAJOR_ISSUES`. The orchestrator then starts the split. Sign-off waits until `SPLIT.md` and the red tests exist.

### 3. Task split and failing tests (Grok Build, not a Door job)

- After the spec challenge clears, the orchestrator starts Grok Build. Grok Build reads `CONTRACT.md` and writes `SPLIT.md`: one section per PR, with title, order, file touch list, the tests, `UI: yes` / `UI: no`, the ticket estimate (`expected`, `expected_basis`, `context_tokens`, `difficulty`, `prefer`), `lenses:`, and `model-check:`.
- **`lenses:`** Pick the PR's review lenses from what the PR touches, not from its size. Write `lenses: L0, L2, L4 - <one-sentence reason each>`, then one line per unpicked lens with the reason it was skipped, so a gap is a visible decision. L0 is on every PR. Pick a lens when the diff creates the risk it checks and the red tests don't already pin that risk. A two-line PR that adds a second retry path gets L4. A 600-line PR of generated fixtures may get only L0. Where a judgment-heavy lens (most often L1 or L4) benefits from two families, write it twice (`L4x2`). The lenses are in **Perspective lenses** (stage 6). The sign-off reads this line as part of the split; that is the same split check as before, and no finding goes to Opus.
- **`model-check:`** Write `model-check: yes|no - <reason>`. The assigner may add a model check for a PR whose correctness depends on the order of events (queueing, retries, leases, dependency cascades) and which tests can't drive into every interleaving. The check is a small TLA+ model with its invariants, written as a Door research job and run with TLC on Dad2023. It counts only after it has been shown to fail on a deliberately broken variant; a model the checker never failed proves nothing. It is optional, and there is no list of where it applies. TLC needs Java on Dad2023.
- Review effort goes where **PR review scope** says.
- **Choosing `difficulty` and effort per PR (`high` vs. `extra-high`):** Do not treat effort as a fixed constant across every implementation PR; set `difficulty` and `prefer` to match what the task demands:
  - Use `difficulty: "complex", prefer: "quality"` (`high` effort) when `CONTRACT.md`, `SPLIT.md`, and the failing red tests already lock down the exact signatures, branches, and edge cases.
  - Use `difficulty: "very-difficult", prefer: "quality"` (`extra-high` effort) when an implementation PR requires tricky cross-package state transitions, subtle concurrency/locking reasoning, or root-cause synthesis that is not purely mechanical from the red tests.
  - Use `difficulty: "moderate", prefer: "balanced"` only for small, mechanical single-package changes.
- It writes the failing tests and commits them on the PR branch. The tests must fail for the right reason. Save the red log in the wave folder.
- One coding session still implements one PR. `SPLIT.md` is the one split file.
- Grok Build then finishes. It does not file the implement jobs in this step. Filing waits for `signoff-opus.md`.

### 4. Spec sign-off (resolved seat, not a Door job)

- Resolve `wave.spec_signoff` and run that model in its own session. Never call `invoke_subagent`. One shot. No tools. The files go in the prompt as text. The filename stays `signoff-opus.md`.
- That same pass checks the spec, `SPLIT.md`, and the red tests. It writes `signoff-opus.md` and finishes.
- The file ends `SIGNED` only when the spec, the split, and the red tests are accepted. Otherwise it lists majors and does not end `SIGNED`.
- There is no Door draft-review job and no `04-pr-NN-review` file. This pass is the split check.
- On majors in the split or the tests, the orchestrator starts Grok Build to fix `SPLIT.md` and the red tests, then resolves the sign-off seat again and starts that model in a new session. On majors in the spec, the Argon session Kelby started fixes `CONTRACT.md`. The loop continues until `SIGNED`; the ledger and the convergence metrics apply to it as well.
- `SIGNED` wakes the orchestrator. Grok Build then writes the Door ticket IDs to `tickets.md` and files the implement jobs.

### 5. Implement

- One ticket, one PR, one branch. Kind: `coding`. The Sparks do the work through the Door. If the Door cannot seat them, Grok Build implements.
- Prompt: implement that PR's section of `SPLIT.md` against its committed failing tests. Do not change `CONTRACT.md` or the tests. Do not build and do not run the test suite. Dad2023 runs the build and the tests. If a test cannot pass without a contract change, stop, write a `CONTRACT_CHANGE_NEEDED:` line with the reason in `implement-<pr>.md`, and end with `FLEET_DONE`. Land that PR's code on its branch. Summarize what shipped in `implement-<pr>.md`. Conclude with `FLEET_DONE`. Do not start the next PR.
- **Headless restriction:** If the PR changes UI, the prompt explicitly states: *"Do not build, do not run tests, and do not launch the GUI app or drive UI Automation. Dad2023 runs the build and the tests. UI verification is handled out-of-band by the assigning agent."*
- **No GitHub PR creation:** Sparks have no GitHub credential for the app repo. Prompts must require the pushed branch and the commit sha, and forbid `gh pr create` or requiring PR URLs. The orchestrator opens the pull request.
- Ticket: `expected: "1h30m"`, `expected_basis: "implementation of PR scope against the committed failing tests"`, `context_basis: "128k"`, plus the task's `difficulty` and `prefer` from `SPLIT.md` (`difficulty: "complex", prefer: "quality"` for `high` effort on well-specified splits, or `difficulty: "very-difficult", prefer: "quality"` for `extra-high` effort when the PR involves knotty cross-package state or concurrency reasoning).
- No Door `depends_on`. The predecessor is the sign-off file on disk.
- Succeeds when `implement-<pr>.md` exists and that PR's code is on its branch. That completion wakes the orchestrator.

### 6. PR review

- Follow the **shared review-loop convention** (severity bar, ledger, convergence metrics, no round cap). File only after the **script checks** pass on Dad2023.
- Prompt: read-only. No edits and no build. Scope: **PR review scope** under **Rules for each role**, for this job's one lens. Check that the named tests passed and that `CONTRACT.md` and the tests were not changed. Read the diff and the Dad2023 test log. Embed, between `SPEC_START` and `SPEC_END`, the **What Kelby wants** section of `CONTRACT.md`, that PR's `SPLIT.md` section, and the assigned lens with its clean-code rules quoted in full from `skills/standards/clean-code.md`. Do not include `implement-<pr>.md`: intent comes from the spec, never from the author's account. Name the author's model family. Do not pin a model. The Door seats a different family. The fleet runs these first, and the reviews for the open PRs run in parallel. Write `review-<pr>-rN-<lens>.md` and finish. Follow **Operator principles**. Carry `ledger-<pr>.md` in the prompt. Use the **severity bar**: each major quotes the diff lines and gives a failing scenario, a bug claim carries its repro between `REPRO_START` and `REPRO_END`, and a clean-code major names its `CC-N`; otherwise it is minor. Tag each finding with its lens; a finding outside the lens is `out-of-lens`. Tag each finding `new`, `repeat`, `regression-from-fix-N`, or `out-of-scope`, and do not re-raise a closed entry without quoting new text that breaks it. A design objection the signed split already accepted is a nit, not a major. An objection to **What Kelby wants** ends with `DESIGN_ALERT majors: N / nits: N`. Do not change the diff. Record `fix_rounds: N` (0 when this is the first PR review of that PR). If clean or only nits remain, end with `NO_MAJOR_ISSUES majors: N / nits: N`. If the diff or the tests fail the draft, end with `MAJOR_ISSUES majors: N / nits: N`. The orchestrator starts the next round or the merge gate.
#### Perspective lenses

Each PR-review job takes one lens. The clean-code ids are defined in `skills/standards/clean-code.md`; this table does not restate them.

| Lens | Question | Rules | Seat guidance |
| --- | --- | --- | --- |
| L0 Baseline (always) | Does the diff do what this PR's `SPLIT.md` section and tests say, without breaking anything the tests don't cover? Report what no lens below covers. | the correctness bar | a different family from the author |
| L1 Structure | Boundaries and dependency direction | CC-1, CC-2, CC-9 | often judgment-heavy; suggested `complex` + `quality`, the assigner decides |
| L2 One home | Duplicated logic, inside the diff and against the existing repo (the `api-review` method plus Nemotron Embed search) | CC-3 | code search matters more than reasoning depth |
| L3 Responsibility and names | Units that change for two reasons; names that contradict behavior | CC-4, CC-5 | |
| L4 State and failure | State transitions, concurrency, retries, error paths, valves | CC-6, CC-7 | often judgment-heavy (effort is the assigner's call). The assigner may add a `model-check` here. |
| L5 Test quality | Do the tests pin the behavior? Revert check: a test that passes without the change verified nothing. | CC-8 | it proposes the revert run; Dad2023 runs it |
| L6 Safety and data | Secrets, auth, destructive operations, data migration | the correctness bar | |

- **Seats.** Each lens is its own Door `research` job with `result: review-<pr>-rN-<lens>.md`. A lens written twice in `lenses:` is filed twice; the second ticket adds the first seat's family to `exclude_families`. Seats come from the active Door profile, never this skill. QFN never sits as a review seat: its card has `review_eligible = false`, and the Door seats no such card on `research` or `code-review`. A review may still hand bounded reads to QFN under `QFNDelegationDirective`; delegation is not a review seat.
- **Round file.** When every lens job of a round has finished, the orchestrator writes `review-<pr>-rN.md`: each lens file's sentinel line, the repro results, and the round sentinel. The round is `MAJOR_ISSUES` if any lens file has an unruled or upheld major (a bug claim counts only with a failed repro log), and `NO_MAJOR_ISSUES` otherwise, with the summed counts. That round file is what the overseer reads.
- **Re-review.** After a fix, only L0 and the lenses that own open ledger entries run again. A clean lens runs again only when the fix diff touches files in its scope.
- **Old code.** A lens finding in code the PR did not change is `out-of-scope` (deferred) unless the diff adds to it.

- **Door automated prompt directives:** For all language jobs (OpenCode and Pi runners across DeepSeek, Qwen-Flash-Next, and GLM), the Door automatically appends standard directives whenever a result file is declared:
  1. *Incremental Write Guardrail:* "Write the result file incrementally using the Write or Edit tool. Do not draft or compose the report inside internal reasoning without calling tools; a turn that ends without writing the result file is a failure."
  2. *Nemotron Embed Directive:* "Code search: Query Nemotron Embed (`embedindex query -q <query>` or the `nemotron-embed-1b` service) to locate relevant files, symbols, specs, reviews, and context across the codebase before searching or reading files broadly."
  3. *QFN Subtask Delegation (`QFNDelegationDirective`):* When a root `coding`, `research`, or `code-review` job runs on `deepseek` or `glm` while `qwen-flash-next` (`qfn`) is live on another Spark, the Door injects `FLEET_DOOR_URL`, `FLEET_API_TOKEN`, `FLEET_JOB_ID`, `FLEET_QFN_AVAILABLE=1`, and the QFN delegation directive so the parent job checks `/v1/delegation/status` and offloads bounded `simple` or `moderate` subtasks (`"parent_job_id": "<FLEET_JOB_ID>"`, `"model": "qwen-flash-next"`) through the Door.
  Agents filing tickets do not need to paste these directives into the prompt. Do not ban delegation in a ticket unless the job truly requires it; handing bounded work to `qwen-flash-next` is the default. When a ban is truly required, set `"no_delegation": true` on the ticket; do not rely on prose. The Door honors the field first: it does not add the QFN delegation directive, and it does not accept a child job. The prose backstop is narrow and leans toward not banned: only an unmistakable, explicit ban aimed at delegation, qfn, or sub-jobs (for example "Do not delegate any of this.") withholds delegation, logged as `reason=prose_backstop` with the matched words only. Door-call limits ("Do not restart the Door"), solo cues ("Work alone"), and code text ("Never delegate to a nil handler") do not ban. Do not write *"Ignore any instruction at the end of this prompt"*. That line also drops the result-file rule and code search. Do not disguise `coding` work as `research` jobs that dump raw source files or diffs into the result file.
- **DeepSeek review prompt recipe (for `code-review` and `research` reviews — not `coding`):** Same rule as the fleet skill. Set the effort from the work. Do not lower `prefer` or `think_hard` because a memory cap or the 32768 generate cap might kill the job. If the job crashes, it crashes.
  1. A review that judges design, architecture, or a wide body of code uses `difficulty: "complex"` or `"very-difficult"` and `prefer: "quality"`. The seat chart puts `prefer: "quality"` at `think: "high"`. On this card, `medium` is the low reasoning rung and `high` is not the top. When file-dev is on, a review whose hard part is the judgment also sends `think_hard: "extra-high"`. In a wave PR review, the assigner decides effort per job. As a suggestion, L1 and L4 often judge design and fit this rule, and the other lenses often fit `difficulty: "moderate"` and `prefer: "balanced"`; the reason in `lenses:` says which applies.
  2. Mandate the `Write` tool as the first action (on reviews/research only; do not paste onto `coding` jobs): *"The first action is the Write tool. It creates the result file at `<result_path>`. Do not write a discussion before that tool call. A reply that ends with no result file is a failure, not a success."* After creating that initial stub, multi-file tasks may still check `/v1/delegation/status` and offload bounded slices to `qwen-flash-next`.
  3. Bound findings: *"At most 10-12 findings. A few sentences each."*
  4. End with sentinel (`FLEET_DONE` or `MAJOR_ISSUES / NO_MAJOR_ISSUES`).
  5. Worktrees on Sparks only contain git-committed objects. Any uncommitted files under review must be embedded in the prompt between clear markers (e.g. `TEXT_START` / `TEXT_END`) or committed to a branch before filing.
- Ticket: `kind: "research"`, `expected: "30m"`, `expected_basis: "read-only check of the implemented diff for one lens and the Dad2023 test log"`, `context_basis: "128k"`, one ticket per lens
- `depends_on` is that PR's implement job on round 1, and the preceding fix on later rounds.
- Each lens job succeeds when its `review-<pr>-rN-<lens>.md` exists. The orchestrator runs the repros, writes the round file `review-<pr>-rN.md`, and branches on it. A `NO_MAJOR_ISSUES` round does not open a fix job (after the fast-clear check). On `MAJOR_ISSUES`, the orchestrator updates the ledger and files one fix plus one re-review. That pair is a new mini-chain with new ids, not a silent reopen of this stage. The fix updates `implement-<pr>.md`. The filer rules on disputed majors in the ledger first.

## Image and icon jobs

A `make-picture` ticket asks for a quality preset by name. The stills card is the only place steps, guidance, sampler, and resolution are written. Do not put those numbers on the ticket.

Icon jobs and other image jobs send `"quality": "highest-quality"` unless the operator names a different preset. `default` is the card's ordinary recipe. An unknown preset name is a rejected ticket.

Do not refile the fleet icon contact sheet. Kelby already picked icon 11. Do not hand-finish icons.

## Priority scheduling in waves

- Do not send a priority unless Kelby names the number in the request you are doing. Omit the field. The cop stores 50.
- Do not send 70 because he is waiting, because a chain is stuck, or because waiting might make a mess. He is often waiting. That is not a reason to pick a number.
- Do not send 90 or 20 on your own.
- The same number applies to every job unless he names another one.
- Do not bump a filed job to change its place.

## UI screenshot verification

When a wave changes UI — layout, widgets, color, navigation, or anything a person sees — the assigning agent verifies it. The assigning agent is the session that filed the wave, on a machine that can launch the app. A Spark does not. Sparks have no display for that app and cannot drive Windows UI Automation.

This is not a seventh Door stage. Do not file a Spark ticket to run the app, drive UI Automation, or judge a screenshot. Say that limit in the implement prompt.

After that PR's code is on Dad2023, and after its PR review reports no major blockers:

1. On Dad2023, build and launch the app.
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
- Do not bump a filed job to change its place.

Full rules: `docs/design-job-dependencies.md`.

## Wave document shape

Prefer one YAML (or markdown) wave file the filer can apply. Write each summary the way the fleet skill says. In the samples, the first sentence is the subject. Write that sentence for this feature.

```yaml
wave: feature-slug
project: D:\projects\fleet
folder: D:\projects\fleet\docs\reviews\wave-feature-slug
filer: Ren  # agent display name (no j_... ids). Argon only when Kelby started that session.
stages:
  # Spec, contract, spec challenge, split, red tests, and sign-off are outside Door.
  # File implement jobs only after signoff-opus.md ends SIGNED.
  # Write the Door ids to tickets.md. Sign-off is its own session. Never a subagent.
  # The orchestrator starts the next stage. Kelby does not relay.
  - name: implement-01
    summary: Diet rejects a correct password once the session cookie expires. Implement only that login fix on its branch and write what actually shipped.
    kind: coding
    app: diet   # required; the ten allowed values live in contract.md section 2
    context_tokens: 120000
    difficulty: complex   # complex (high effort) for test-locked PRs; very-difficult (extra-high) for knotty state/concurrency PRs; moderate for small mechanical edits
    prefer: quality
    expected: "1h30m"
    expected_basis: "implementation of PR 1 against the committed failing tests"
    context_basis: "128k"
    result: implement-01.md
    prompt: |
      Implement the 01 section of SPLIT.md only on branch wave-feature-pr01, against its committed failing tests.
      Do not change CONTRACT.md or the tests. If a test cannot pass without that, stop and write a CONTRACT_CHANGE_NEEDED: line with the reason.
      Do not build and do not run the test suite. Dad2023 runs the build and the tests.
      Summarize in {result}. Conclude with FLEET_DONE on its own line. Do not start PR 2.
      Do not launch the GUI or drive UI Automation.
      Do not run gh pr create or require a PR URL. Commit and push the branch.
  - name: review-01-L0
    summary: Diet rejects a correct password once the session cookie expires. Read that login fix and say whether it does what the split and the tests say, and what the tests miss.
    kind: research
    app: diet   # required; the ten allowed values live in contract.md section 2
    context_tokens: 60000
    depends_on: [implement-01]
    difficulty: moderate   # L0 default; L1 and L4 use complex + quality, and extra-high when file-dev is on
    prefer: balanced
    expected: "30m"
    expected_basis: "read-only check of PR 1 for one lens and the Dad2023 test log"
    context_basis: "128k"
    result: review-01-r1-L0.md   # one ticket per lens in SPLIT.md lenses:; the orchestrator writes review-01-r1.md
    prompt: |
      Read-only research. No edits and no build.
      The author is <family>. Seat a different family. Do not pin a model.
      Your lens is L0 Baseline. Scope: see PR review scope in skills/wave/SKILL.md. Check that the named tests passed on Dad2023 and that CONTRACT.md and the tests are unchanged.
      Report what no other assigned lens covers.
      What Kelby wants, the PR 01 section of SPLIT.md, and the lens rules are between SPEC_START and SPEC_END below. You do not get the author's implement file.
      Read the diff and the test log. Write findings to {result}.
      Use review-01-rN-L0.md for later rounds. There is no round cap.
      The findings ledger is between LEDGER_START and LEDGER_END below. Do not re-raise a closed entry unless you quote new text that breaks it.
      A major blocks correctness, safety, data loss, a principle in What Kelby wants, the frozen contract, or a rule in skills/standards/clean-code.md.
      Each major quotes the exact lines and gives a concrete failing scenario. A clean-code major names its CC id and the future change it breaks. Anything else is a nit.
      A bug claim blocks only when a run reproduces it. Write the repro as a test or a command between REPRO_START and REPRO_END; you may write a new test that shows the failure. Dad2023 runs it. Never drop a bug because no existing test covers it.
      Design preference and edge cases outside the frozen scope are nits.
      Tag every finding with its lens and one of new, repeat, regression-from-fix-N, out-of-scope, or out-of-lens. A repeat of a closed entry is not a major.
      A design objection the signed split already accepted is a nit, not a major.
      An objection to What Kelby wants ends with DESIGN_ALERT majors: N / nits: N.
      Record fix_rounds: 0 on this first PR review.
      Count majors and nits in this file.
      If clean or only nits remain, end with NO_MAJOR_ISSUES majors: N / nits: N.
      If the diff or the tests fail the draft, end with MAJOR_ISSUES majors: N / nits: N.
```

Intended helper: `fleetctl wave apply waves/<slug>.yaml` (thin client: sequential POSTs, thread ids + result paths, then exit). Until it exists, do the same POSTs by hand.

## What this skill does not do

- No stages beyond the list above. No round cap: loops run until no majors, steered by the severity bar, the ledger, and the consolidation rewrite.
- No ad hoc reviewer. The **Reviewer per stage** table is the assignment.
- No handoff by Kelby. The orchestrator starts the next stage from the artifact on disk.
- No second status file. `STATUS.md` is the wave status.
- No `invoke_subagent` for sign-off. Sign-off is its own session. The seated model may differ. The artifact stays `signoff-opus.md`.
- No build and no test run on a Spark. Dad2023 runs the build and the tests.
- No Door draft-review job. The sign-off checks the split and the red tests.
- Ren does not start Argon. Argon runs only when Kelby starts it.
- No routine, schedule, or Door trigger starts the Gemini orchestrator.
- No real config changes. The `agy` settings above are described, not applied, by this skill.
- UI screenshot verification is the assigning agent's check, not a Door stage and not a Spark job.
- No auto-injection of predecessor file bodies into prompts — you name paths.
- No branch-on-review inside Door — edges are fixed at file time; the review loops are operator/filer convention.
- No reopen of a failed job under the same id — retry mints new ids. Refile dependents only after the failed-job rule above is met.
- No Door Go implementation from this skill. No `/v1/alerts` route. A chat from the assigning session is how Kelby hears a design alert.
- No `POST /v1/waves` and no `on_fail: refile_fix` until those are separately specified.

## Install and sync the global agents

Antigravity discovers global agents in `~/.gemini/config/agents/` (`<name>.md` or `<name>/agent.md`). That is the machine-wide folder, for every project. Source: https://www.antigravity.google/docs/subagents/

The versioned text lives next to the shared skills, in the fleet repo only:

- `skills/agents/fact-gatherer.md`
- `skills/agents/mechanical-editor.md`

Do not put a copy in a project's `.agents/agents/`. Antigravity projects share the global agent folder. A project does not get its own copy. The Projects list in Antigravity should show these two names from `~/.gemini/config/agents/`, not from a project-local agents folder. The wave invokes the agents by name after they are installed globally, so the same names work in every repo.

On every machine that runs Antigravity or `agy`, install only after this change is on `main`:

1. Link `~/.gemini/config/agents/fact-gatherer.md` to the fleet checkout's `skills/agents/fact-gatherer.md`.
2. Link `~/.gemini/config/agents/mechanical-editor.md` to `skills/agents/mechanical-editor.md`.
3. Where a link does not work, copy the file instead.

A skill sync that updates the fleet checkout refreshes those two global files from `skills/agents/`. A link already follows the checkout. A copy is replaced from `skills/agents/` so it does not drift. Do not edit the home-folder file on its own.

## Layout

Canonical files in repo `KelbyVP/fleet` on `main`:

- `skills/wave/SKILL.md` (this file)
- `skills/fleet/SKILL.md`
- `skills/agents/fact-gatherer.md` and `skills/agents/mechanical-editor.md` (global agents; install as above)
- `skills/standards/clean-code.md` (the clean-code standard; one home, read by repo path, never copied into a skill)
- Symlinks across agent platforms:
  - `.agents/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.cursor/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.grok/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`
  - `.claude/skills/{wave,fleet}` -> `../../skills/{wave,fleet}`

One body per skill. Every model reads this copy. Do not keep a second edited copy of a skill in a home folder. The global agent files are the install above, not a second skill.



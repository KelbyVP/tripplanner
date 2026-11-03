---
name: fleet
description: File Spark work at the Door (POST /v1/jobs). Use when the operator wants fleet, Sparks, or house-path work. Ticket summary is plain English Kelby can read. It says what the work is about, and it is not a copy of the name. Do not spark assign. Do not SSH a Spark to enqueue.
---

# Fleet

Work for the Sparks goes through the Door. The cop assigns the machine and the card. A running OpenCode on a Spark is a **job**.

## Reach the Door (not a Spark)

The Door is `fleet.exe` on **Dad2023**, port **7701**.

| Where this session is | Door base |
| --- | --- |
| Dad2023 | `http://127.0.0.1:7701` |
| Laptop, phone, another PC | `http://dad2023:7701` or `http://100.124.92.80:7701` (Tailscale) |
| Cursor Cloud Agent | `$FLEET_DOOR` through `ALL_PROXY=socks5h://127.0.0.1:1055` |

Tailscale to `spark-c076` / Spark A / Spark B is **not** the Door. Do not SSH those hosts to file work.

```
GET {base}/v1/health
GET {base}/v1/status
POST {base}/v1/jobs
```

Health fails: cop on Dad2023 is down. Do not SSH a Spark as a backup enqueue.

## Cursor Cloud Agent

Linux VM, not Dad2023. Secret `TAILSCALE_AUTH_KEY`. Start is `.cursor/cloud-start.sh` in the cloned repo. Door HTTP uses SOCKS `127.0.0.1:1055`, not the HTTP proxy on 1054. Read `.cursor/house.json` for `project` and `result_dir`. Do not SSH a Spark.

## File

`POST {base}/v1/jobs` with `Idempotency-Key`. Name the problem, not the seat. `project` must be a house path under `D:\projects\...`. Do not file a laptop-only path. `project` is the checkout whose existing code or documents the job edits.

### Tree locks and concurrency
- `coding` jobs on the same project run side by side (since #538). Each one gets its own folder and branch, and Door files one merge job that joins the branches and runs the tests. If the private folder cannot be made, the job goes back to the queue.
- A `code-review` only creates a new findings file and does not occupy the checkout. Reviews run beside a writer and beside each other.
- A research job writes its result at the ticket path. It investigates in a private worktree, so it does not take the checkout lock. Several research jobs can run on one Spark.
- Put the result doc in that project's own `docs` folder. Do not park another body's result in the fleet tree just to have a place to write it.

```json
{
  "name": "Diet login bug",
  "summary": "Diet rejects a correct password once the session cookie expires. Fix the login handler and the test that fails before the fix.",
  "app": "diet",
  "project": "D:\\projects\\Diet",
  "prompt": "the work",
  "result": "D:\\projects\\Diet\\docs\\reviews\\that-job.md",
  "filer": "<this agent's display name, e.g. Ren — never just Grok or Cursor cloud>",
  "kind": "coding",
  "difficulty": "simple",
  "prefer": "balanced",
  "working_set": "ordinary",
  "class": "interactive",
  "expected": "1h",
  "expected_basis": "one login handler and the test that fails before the fix",
  "context_tokens": 60000
}
```

### Summary (required)

`name` is the short label on the tile and the title of the job dialog. `summary` is the sentence under that title. Kelby reads the summary to understand the job without opening the prompt. Send it on every ticket. Stay under 400 characters.

The summary tells Kelby two things. What this job will do. What that work is about.

He already sees the title. The summary still has to stand on its own. A private name in the title is not an explanation. When the work fixes a bug, say what goes wrong, in one short sentence. When the work adds something new, say what a person can do that they cannot do now. When the work reviews or revises a spec, say what that spec changes, then say what this job will decide.

Write it in your own words. Two or three short sentences is enough. Use short sentences, active voice, and ordinary words.

A summary that only restates the title is still not allowed. The same words as the name, the name plus a period, or the name turned into "Fix …" / "Write …" is still a repeat. A word from the title may appear when the next sentence says what that word means.

| `name` | `summary` | |
| --- | --- | --- |
| `Diet login bug` | `Diet login bug` | not allowed |
| `Diet login bug` | `Fix the Diet login bug.` | not allowed |
| `Diet login bug` | `Diet rejects a correct password once the session cookie expires. Fix the login handler and the test that fails before the fix.` | allowed |
| `Review fuel confirm spec` | `Read the fuel-confirm spec and write the major problems an implementer would hit.` | not allowed. The task is clear. The subject is not. |
| `Jill manual report capture` | `Let Jill add a lab report or a DEXA scan from Manual log without showing her the stored numbers.` | allowed |

### Ticket fields & validations
- `app`: Required. Names the application the work belongs to, so every job tile can show the app icon. Send one of the ten canonical values: `rmr` | `lux-astrum` | `diet` | `christmas` | `fleet` | `trip-planner` | `stocks` | `school` | `tickets` | `none`. The Door rejects a ticket that omits it (`app: required`) or sends a name that is not on the list (`app: must be one of: ...`). Use `none` when no app fits. The canonical list lives in contract.md section 2.
- `summary`: Required. Follow **Summary** above. It says what the job will do and what the work is about. It must not be the job name. Stay under 400 characters. Short sentences, active voice, ordinary words.
- `kind`: `coding` | `research` | `code-review` | `look-picture`.
- `look-picture` (screenshot or image questions, with `image_file` or `image_files`): the `difficulty` picks the vision card in the swappable media slot. `simple` is the fast tier: read text or a value, is X on screen, describe the image, document lookup, or an answer needed within seconds. `moderate` or higher is the slower tier: find UI defects, review a design, compare before and after, judge correctness, several screenshots, or anything where a miss is costly. When unsure, or when a simple answer is wrong or hedged, file `moderate`. Which card is in the slot is not listed here. See `docs/vision-routing.md` and the cards under `cards/`.
- `difficulty`: `simple` | `moderate` | `complex` | `very-difficult`.
- `expected`: Required Go duration string such as `45m`, `1h`, or `2h`.
- `expected_basis`: Required string, at least 40 characters, containing a space, naming what you counted to reach the estimate.
- `context_basis`: Required peak-token estimate, a short number such as `128k`. At most 32 characters. The Door rejects a ticket that omits it (`context_basis: required`).
- The cop stores that estimate and sets a soft check-in point at twice it ($2 \times \text{expected}$). Passing it flags the job for a look; it never stops, fails, or cancels it. There are no hard time limits.
- Do not send `time_limit`. Do not send `context` (unknown field, 400). `context_basis` is optional. `context_tokens` is required for `coding`, `research`, `code-review`, and `look-picture`. Do not send it on `make-picture`, `make-video`, or `hear-speech`. The sample above is a small coding ticket this author counted. The filer replaces 60000.
- `model`, `think_hard`, and a `capability.mode` of `required` or `minimum` are accepted only while file-dev is on. `think_hard` and `capability.level` are `low`, `medium`, `high`, or `extra-high`. On `qwen-flash-next`, Door `extra-high` is OpenCode `xhigh`.
- Do not pin a Spark.

### Model profiles

The cop seats a job from the active profile. Do not hard-code one model set in a ticket or in this skill.

- **Mixed** is the profile in use now.
- **Full** is the profile after the switch.
- Optional profiles stay available. **GLM** is one of them. It is not a default, and GLM support stays.
- The media slot is swappable. It is not a fixed card.

What each profile contains is the model cards under `cards/` and the matrix in `docs/fleet-library-matrix.md` (generated from `internal/picker/language-seats.toml`). Do not copy those lists into this skill.

## Result file & prompt guardrails

- **Terminal marker (`FLEET_DONE`):** Door enforces a 1024-byte floor on result files unless the file ends with the wave marker `FLEET_DONE` with preceding content. For short summary reports or overseer updates that may be under 1024 bytes, the job prompt should instruct: *"Conclude the report with FLEET_DONE on its own line."* (Note: `finish_stop` occurs when a model stops without an acceptable result file on disk; `FLEET_DONE` is the completion contract for short reports, not a cure for an aborted or missing generation).
- **Headless execution:** Sparks run headless Linux without X11/Wayland/RDP and cannot run GUI applications. Prompts for app repositories must state: *"Headless environment: compile and unit/integration test only. Do NOT launch the GUI app or drive UI Automation."* UI verification is handled out-of-band by the assigning agent.
- **No GitHub PR creation:** Sparks do not have write credentials for application repos. Prompts must require pushing the branch and commit SHA, not running `gh pr create` or outputting PR URLs. A prompt requiring a PR URL causes `FLEET_NOT_DONE` and job failure. The assigning agent opens the pull request.
- **Door automated prompt directives:** For all language jobs (OpenCode and Pi runners across DeepSeek, Qwen-Flash-Next, and GLM), the Door automatically appends standard directives whenever a result file is declared:
  1. *Incremental Write Guardrail:* "Write the result file incrementally using the Write or Edit tool. Do not draft or compose the report inside internal reasoning without calling tools; a turn that ends without writing the result file is a failure."
  2. *Nemotron Embed Directive:* "Code search: Query Nemotron Embed (`embedindex query -q <query>` or the `nemotron-embed-1b` service) to locate relevant files, symbols, specs, reviews, and context across the codebase before searching or reading files broadly."
  3. *QFN Subtask Delegation (`QFNDelegationDirective`):* When a root `coding`, `research`, or `code-review` job runs on `deepseek` or `glm` while `qwen-flash-next` (`qfn`) is live on another Spark, the Door injects `FLEET_DOOR_URL`, `FLEET_API_TOKEN`, `FLEET_JOB_ID`, `FLEET_QFN_AVAILABLE=1`, and the QFN delegation directive ahead of the filer's prompt. The directive makes the parent the supervisor: work splits by level, not speed. The parent keeps design, hard reasoning, integration, tricky logic, and final review, and by default hands tests, boilerplate, mechanical per-file edits, docs, and lookups to qfn whenever `/v1/delegation/status` shows open capacity, as bounded `simple` or `moderate` subtasks (`"parent_job_id": "<FLEET_JOB_ID>"`, `"model": "qwen-flash-next"`) through the Door.
  Agents filing tickets do not need to paste these directives into the prompt.
- **Delegation bans stay in force. Do not disguise `coding` jobs as `research`:**
  1. Do not ban delegation in a ticket unless the job truly requires it. Handing bounded work to `qwen-flash-next` is the default, and a ban strips the QFN rule from the worker. **To ban delegation, set `"no_delegation": true` on the ticket.** In the web file form, tick "No delegation". That field is the way to ban delegation. The Door reads it first: the job gets no QFN offer and no QFN delegation directive, the Door answers 409 to any child job, and each refusal is logged with `reason=ticket_field`. Do not rely on prose in the prompt to ban delegation. The prompt check is only a narrow backstop that leans toward not banned: it bans a refusal directly before a delegation verb, or "no delegation" (for example "Do not delegate this." or "No delegation, please."), when what follows is nothing or a work noun ("this", "the tests", "any of the work"), or when a "to" directly after the verb or its object names a model or worker as its head noun ("to qfn", "to a sub-agent", "to the helper model", "to someone else"). Any other object or target is code and does not ban ("the lock", "auth", "the task to a goroutine", "to the helper function", "to the user agent"). It also bans and a refusal to file child jobs or use qfn, and logs `reason=prose_backstop` with the matched words only, never the prompt. Door-call limits ("Do not restart the Door"), solo or fuzzy cues ("Work alone", "Keep this in-house"), and code text ("Never delegate to a nil handler") do not ban. If you need a ban, use the field. Do not write *"Ignore any instruction at the end of this prompt"*. That line also drops the result-file rule and code search. It is not how you ban delegation.
  2. Never file code implementation as `kind: "research"` with *"Do not modify any git repository; write the file or unified diff into the result file"*. Since `#538`, `coding` jobs run side by side in isolated git worktrees and do not lock the shared project checkout. File code changes as `kind: "coding"` so the job gets a git worktree where it can edit files, apply delegated `qwen-flash-next` patches (`git apply <result_exec>.patch`), and push its branch.
- **DeepSeek review prompt recipe (`deepseek-v4.1-flash-1017-mia-eaq`, for `code-review` and `research` jobs — not `coding`):** Set the effort from the work. Do not lower `prefer` or `think_hard` because a memory cap or the 32768 generate cap might kill the job. If the job crashes, it crashes.
  1. A review that judges design, architecture, or a wide body of code uses `difficulty: "complex"` or `"very-difficult"` and `prefer: "quality"`. The seat chart puts `prefer: "quality"` at `think: "high"`. On this card, `medium` is the low reasoning rung and `high` is not the top. When file-dev is on, a review whose hard part is the judgment also sends `think_hard: "extra-high"`.
  2. A small, mechanical check of one diff uses `difficulty: "moderate"` and `prefer: "balanced"`. A wave PR review sets this per lens; see the wave skill, stage 6.
  3. Mandate the `Write` tool as the first action (for `code-review` / `research` only; do not paste this onto `coding` jobs): *"The first action is the Write tool. It creates the result file at `<result_path>`. Do not write a discussion before that tool call. A reply that ends with no result file is a failure, not a success."* After creating that initial stub, multi-file tasks may still check `/v1/delegation/status` and offload bounded slices to `qwen-flash-next`.
  4. Bound findings: *"At most 10-12 findings. A few sentences each."*
  5. End with the sentinel (`FLEET_DONE` or `MAJOR_ISSUES / NO_MAJOR_ISSUES`).
  6. Worktrees on Sparks only contain git-committed objects from the repo. Any newly drafted document or uncommitted specification must be embedded directly in the prompt (e.g. between `SPEC_START` and `SPEC_END` markers) or committed to a branch before filing.

## Priority

A higher number runs first. At the same number, the older ticket runs first.

Do not send a priority unless Kelby names the number in the request you are doing. Omit the field. The cop stores 50. Do not send 70 because he is waiting, because a chain is stuck, or because waiting might make a mess. He is often waiting. That is not a reason to pick a number. Do not send 90 or 20 on your own. The same number applies to every job unless he names another one.

The first sentence of the prompt says who is waiting, or that nobody is waiting. Do not bump a filed job to change its place.

## Depends on

`depends_on` is optional. It is a list of predecessor job ids. Omit the field, or send `null` or `[]`, when the job does not wait. Otherwise send 1 to 32 ids, each a real job id, with no duplicates and no empty strings:

```json
"depends_on": ["<id the Door returned for the predecessor>"]
```

File the predecessor first, read its id, then file the dependent in the same pass. The dependent is stored at once with status `queued`. It is not eligible to start until every id in `depends_on` has status `succeeded`. While any predecessor is still queued, running, paused, or stuck, the dependent stays queued even if a box is idle. `GET /v1/jobs/{id}` shows `waiting_on`: the same ids, in file order, that are not `succeeded` yet. When the last predecessor succeeds, `waiting_on` is omitted and the cop may start the dependent.

A dependency that fails does not let the dependent run.

- Filing against a predecessor that is already `failed` or `cancelled` is a 400: `depends_on: <id> is failed` or `depends_on: <id> is cancelled`. No job is created. The same field rejects an empty id (`depends_on: empty id`), a duplicate (`duplicate id`), more than 32 ids (`too many`), and an id with no row (`unknown job id`).
- If a predecessor fails or is cancelled after the dependent was filed, every queued or paused dependent fails in that same step and does not start. `fail_reason` is `predecessor_failed` or `predecessor_cancelled`, and `fail_detail` is the immediate predecessor id. A later job that depends on that dependent fails the same way.

`depends_on` is fixed at file time. Pause, bump, and unpause leave the list as filed.

## Filer (required identity)

`filer` is **this agent's display name** (sidebar / Cloud Agent title), not the model and not a bare product string. Must be $\le 40$ characters and must **never** contain a `j_...` job ID.

| Wrong | Right |
| --- | --- |
| `Grok` | `Ren` |
| `Cursor cloud` | `Travel` |
| `Grok on the desktop` | `Cody` or `Cody (Grok desktop)` |
| `Antigravity` | `Antigravity` |

Many conversations and agents may share one model. The Door list is only useful if `filer` names the agent, not the model.

## Forbidden

- `spark assign`, `spark.cmd`, `spark_run`, `%USERPROFILE%\.cursor\spark-agents\server.py` as enqueue
- `ssh spark` / `spark-b` / `spark-c076` to run OpenCode or write the queue
- Pinning a Spark on the ticket, writing `running` into `fleet.db`

## One markdown per pull request

A wave, or any other chain that cuts more than one pull request, files **one ticket per PR**. That ticket's `result:` is that PR's own markdown. Do not put every PR in one document, and do not tell one coding session to land the whole plan.

The wave skill names the files: `03-pr-01.md`, `04-pr-01-review-r1.md`, `05-pr-01.md`, `06-pr-01-review-r1.md`, then `03-pr-02.md`, and so on. One session that writes every PR into one file hits the card generate cap (`finish=length`). The cop fails that job `truncated_output`, and any overseer waiting on it fails `predecessor_failed` without running.

## After file

Watch `GET /v1/status`. A job with an empty `depends_on` that sits queued while a box is idle is a cop bug. A job whose `waiting_on` is still filled is held until those predecessors succeed. Result file on disk is success. Talk about jobs by name, not Door ids.

File every job in a chain in one go. Put each earlier id in the next ticket's `depends_on`. Do not send a priority unless Kelby names the number in the request you are doing. Omit the field. The cop stores 50. Do not wait to file.

## Deploy

Deploy the Door from `main` only. On Dad2023 run `deploy/windows/bounce-cop.ps1` with `-Ref main` (the default). The script builds a detached worktree at `D:\Projects\_bounce\bounce-src-<ref>`, outside `D:\Projects\fleet`, and refuses a dirty stamp. It records `D:\Projects\fleet\_work\last-deployed.txt` and refuses a commit that is not a descendant of that sha.

`cursor/reconcile-probe-occupant-b3a1` is retired. Do not bounce that branch. Do not delete the remote branch unless Kelby says so. To keep work from that branch, merge `main` into it with a merge commit. Do not rebase.

## Canonical layout

Canonical file in repo `KelbyVP/fleet` on `main`:

- `skills/fleet/SKILL.md` (this file)
- `.agents/skills/fleet` -> `../../skills/fleet`
- `.cursor/skills/fleet` -> `../../skills/fleet`
- `.grok/skills/fleet` -> `../../skills/fleet`
- `.claude/skills/fleet` -> `../../skills/fleet`



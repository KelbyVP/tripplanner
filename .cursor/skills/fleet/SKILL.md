---
name: fleet
description: File Spark work at the Door (POST /v1/jobs). Use when the operator wants fleet, Sparks, or house-path work. Do not spark assign. Do not SSH a Spark to enqueue.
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
- Two `coding` jobs on the same checkout exclude each other (`OccupiesWorkingTree`).
- A `code-review` only creates a new findings file and does not occupy the checkout, so a review runs beside a coding job.
- `research` writes only its result file and never blocks or waits on the working tree. Use `research` for spec writing, audits, investigations, and PR drafts to maximize concurrent execution across Spark slots.
- Put the result doc in that project's own `docs` folder. Do not park another body's result in the fleet tree just to have a place to write it.

```json
{
  "name": "short name you will recognize",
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
  "expected_basis": "one login handler and the test that fails before the fix"
}
```

### Ticket fields & validations
- `kind`: `coding` | `research` | `code-review`.
- `difficulty`: `simple` | `moderate` | `complex` | `very-difficult`.
- `expected`: Required Go duration string such as `45m`, `1h`, or `2h`.
- `expected_basis`: Required string, at least 40 characters, containing a space, naming what you counted to reach the estimate.
- The cop stores that estimate and sets a wall of twice it ($2 \times \text{expected}$).
- Do not send `time_limit`. Do not send `context` or `context_basis`. The Door rejects them (`json: unknown field "context"`) and creates no job.
- `model`, `think_hard`, and a `capability.mode` of `required` or `minimum` are accepted only while file-dev is on. `think_hard` and `capability.level` are `low`, `medium`, `high`, or `extra-high`. On `qwen-flash-next`, Door `extra-high` is OpenCode `xhigh`.
- Do not pin a Spark.

## Result file & prompt guardrails

- **Terminal marker (`FLEET_DONE`):** Door enforces a 1024-byte floor on result files unless the file ends with the wave marker `FLEET_DONE` with preceding content. For short summary reports or overseer updates that may be under 1024 bytes, the job prompt should instruct: *"Conclude the report with FLEET_DONE on its own line."* (Note: `finish_stop` occurs when a model stops without an acceptable result file on disk; `FLEET_DONE` is the completion contract for short reports, not a cure for an aborted or missing generation).
- **Headless execution:** Sparks run headless Linux without X11/Wayland/RDP and cannot run GUI applications. Prompts for app repositories must state: *"Headless environment: compile and unit/integration test only. Do NOT launch the GUI app or drive UI Automation."* UI verification is handled out-of-band by the assigning agent.
- **No GitHub PR creation:** Sparks do not have write credentials for application repos. Prompts must require pushing the branch and commit SHA, not running `gh pr create` or outputting PR URLs. A prompt requiring a PR URL causes `FLEET_NOT_DONE` and job failure. The assigning agent opens the pull request.

## Priority

A higher number runs first. At the same number, the older ticket runs first. A higher number takes a turn that already belongs to another ticket.

Omit priority for a normal ticket. The cop stores 50 for interactive and 20 for overnight. Send a number only when waiting has a cost the other tickets do not have.

Three costs justify 70. A person is idle: Kelby cannot do the next real thing until this result exists. A chain is stuck: other filed tickets cannot start until this one finishes, and those later tickets are what he is waiting on. Waiting makes a mess: a wrong setting will be hit again and will take the language model down, a failing job will be tried again and will keep a slot, or a decision he must make tonight is useless in the morning. 70 passes ordinary work. It does not pass a house repair.

The house is not taking work, and this ticket is the repair. The cop is down, the queue is frozen, or the language model is not serving. Send 90.

Nobody is waiting, and waiting will not make the work worse. Send 20. Set `class` to `overnight` when the work can wait until the house is idle. A Monday batch, a cleanup, and a proposal he is not reading today are this kind of work.

These are not costs: The project name. Wanting your own jobs to go first. A hard ticket. The word important. Do not send 100 unless he named 100. Do not send any other number unless he named it.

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

The wave skill names the files: `03-pr-01.md`, `04-pr-01-review-r1.md`, `05-pr-01.md`, `06-pr-01-review.md`, then `03-pr-02.md`, and so on. One session that writes every PR into one file hits the card generate cap (`finish=length`). The cop fails that job `truncated_output`, and any overseer waiting on it fails `predecessor_failed` without running.

## After file

Watch `GET /v1/status`. A job with an empty `depends_on` that sits queued while a box is idle is a cop bug. A job whose `waiting_on` is still filled is held until those predecessors succeed. Result file on disk is success. Talk about jobs by name, not Door ids.

File every job in a chain in one go. Put each earlier id in the next ticket's `depends_on`. Omit priority for normal work (cop defaults to 50 for interactive, 20 for overnight); send 70 only when an operator is blocked or waiting. Do not invent other numbers. Do not wait to file.

## Canonical layout

Canonical file in repo `KelbyVP/fleet` on `main`:

- `skills/fleet/SKILL.md` (this file)
- `.agents/skills/fleet` -> `../../skills/fleet`
- `.cursor/skills/fleet` -> `../../skills/fleet`
- `.grok/skills/fleet` -> `../../skills/fleet`
- `.claude/skills/fleet` -> `../../skills/fleet`

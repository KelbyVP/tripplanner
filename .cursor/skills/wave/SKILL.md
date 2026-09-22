---
name: wave
description: File a Door dependency wave (depends_on chain + shared result paths) so the cop runs the pipeline unsupervised. Use when filing two or more jobs that must run in success order, or when writing a fleetctl wave apply document. Do not implement Door Go from this skill. Do not send depends_on until the job-deps PR has landed.
---

# Wave

A **wave** is a batch of Door jobs with a declared `depends_on` graph. File the whole chain, then step away. The cop runs it. Grok does not sit between steps.

Source of truth for the mechanics: `docs/design-job-dependencies.md` (Draft rev 2, 2026-09-21). This skill is the operator workflow. It is not the Go change. **`depends_on` is not in Door yet.** Until that PR lands, do not POST `depends_on` (unknown field is a 400, or it is silently dropped). Use this skill to write the wave document and the prompts now; file the chain the day the field exists.

Reach the Door the same way as the fleet skill: `POST /v1/jobs` with `Idempotency-Key`. One request is still one ticket.

## Linear success chain

Each later ticket names predecessor job ids:

```json
"depends_on": ["j_01…A", "j_01…B"]
```

Law: a dependent is not a candidate until every named id is `succeeded`.

- Eligibility is checked **before** priority, the tree lock, and packing. Priority only orders jobs that are already eligible.
- A blocked dependent stays `queued`. List/get/status show a computed `waiting_on` of the ids that are not yet `succeeded`. There is no `blocked` status.
- If a predecessor ends `failed` or `cancelled`, every queued or paused dependent of that predecessor **cascade-fails** with a reason that names the predecessor id. The cascade is transitive.
- A predecessor that is `queued`, `paused`, `running`, or `stuck` only blocks. It does not fail the tail.
- Cap is 32 ids. Duplicates, empty strings, unknown ids, and ids already `failed`/`cancelled` are a 400 at file time. `depends_on` is written once and never mutated.
- Skip-down still works: an independent lower-priority job may run while a dependent waits.
- Pause never waives a dependency. Bump changes priority only. Hurry a chain by bumping the **predecessor**.
- Retry of a failed predecessor creates **new** ids. Dead ids are dropped from a copied `depends_on`. The old tail stays failed. Refile the tail against the new ids.

## Artifact-path convention

Door does not pipe stdout or inject predecessor bodies into the next prompt. Artifacts move by **result paths** you name on each ticket.

- Every ticket sets `result:` to a stable house path under the project.
- The next ticket's prompt says it **reads that file** as input (and writes its own `result:`).
- Thread the same directory through the wave (`docs/reviews/…` or a wave folder). Do not invent a second copy of the artifact.

Example:

1. Spec job `result:` `D:\projects\fleet\docs\reviews\wave-foo\01-spec.md`
2. Review job prompt: read `01-spec.md`; write findings to `02-review.md`
3. Fix job prompt: read `01-spec.md` and `02-review.md`; write `03-spec.md`
4. Later jobs name `03-spec.md` (or the last good file) as input

Review tickets must **succeed** when the reviewer finished and wrote the findings file, including "no issues." Use `failed` only for a stop-the-line fault (unreadable input, tool death, policy). Soft nits belong in the findings file so the pre-filed fix job can run.

## Wave filer

Do not babysit with pause/unpause or "file the next one when this one finishes."

Intended helper: `fleetctl wave apply waves/foo.yaml` (name flexible). It is a thin client, not a Door route.

1. Read one markdown or YAML wave document (tickets in order: name, kind, project, prompt or prompt file, `result`, optional priority).
2. `POST` job 1; capture `id`.
3. `POST` job 2 with `depends_on: [id1]` and a prompt that names job 1's result path; capture `id`.
4. Continue until the graph is filed.
5. Exit. Door runs the chain.

Idempotency stays **per ticket**. If filing stops mid-wave, re-run with the same keys so finished POSTs replay and only the remainder inserts.

Until `fleetctl wave apply` exists, do the same sequence by hand: sequential `POST /v1/jobs`, thread ids and result paths yourself. That is still a wave. Manual pause of the tail is the old workaround; stop using it once `depends_on` is live.

## What dependencies do not do

- No auto-feed of review markdown into the next prompt. You name the path.
- No branch-on-review-failure. Edges are immutable at file time.
- No reopen of a failed row under the same id. Retry mints new ids.
- The review → fix → re-review loop after a **hard** cascade is a **manual refile** of the tail against the new predecessor ids. Door does not auto-follow `retry_of`.

Pre-file the happy-path fix job so ordinary findings do not need a refile.

## Not in scope yet

Leave these out of v1 tickets and out of the filer:

- Batch HTTP / `POST /v1/waves` (one graph, one request)
- `on_fail: refile_fix` or any Door-spawned follow-up job

Mark them optional later. Do not invent them while implementing `depends_on`.

## Spec status

| Item | State |
| --- | --- |
| `docs/design-job-dependencies.md` | Draft rev 2, 2026-09-21 (rev 1 mechanics + wave concept) |
| Door Go (`depends_on`, `waiting_on`, cascade) | **Not implemented** |
| `fleetctl wave apply` | **Not implemented** |
| This skill | Workflow only — file once the PR lands |

Done-when for the spec: two does not run until one has succeeded; one fails, two never runs.

## Layout

Single source of truth is the GitHub repo `KelbyVP/fleet` on `main` — not a Dad2023-only folder, not an SSH hop.

- Canonical file: `skills/wave/SKILL.md`
- Shared discovery root: `.agents/skills/wave/` (relative link to `../../skills/wave`)
- Also linked: `.cursor/skills/wave`, `.grok/skills/wave`, `.claude/skills/wave`

Raw on the server: https://github.com/KelbyVP/fleet/blob/main/skills/wave/SKILL.md

Any laptop, phone, teammate, or Cloud Agent that can open this private repo reaches that file over HTTPS. It stays up when Dad2023 is off. After clone or pull, tools read the committed links. Do not keep a second body in a home folder.

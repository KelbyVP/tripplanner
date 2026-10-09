# Spec Review R1 — Wave: Emergency Voyage

| Field | Value |
|---|---|
| **Reviewed document** | `docs/reviews/wave-emergency-voyage/01-spec.md` |
| **Review type** | Adversarial spec review (round 1) |
| **House checkout** | `D:\projects\TripPlanner` (this host: `/home/kelby/projects/TripPlanner`, `master` @ `c77abf5e`) |
| **Review date** | 2026-10-08 |
| **Status** | **BLOCKED — review target absent** |
| **Verdict** | `MAJORS_REMAIN` |

---

## M1 (Major) — The spec under review does not exist in the house checkout

The prompt instructs: *"Adversarially review `D:\projects\TripPlanner\docs\reviews\wave-emergency-voyage\01-spec.md`."*
That file is not present anywhere in the house checkout, so there is no spec to review.

Every avenue of the house checkout was measured and comes up empty:

| Check | Command (house checkout) | Result |
|---|---|---|
| Working tree | `ls docs/reviews/wave-emergency-voyage/` | `No such file or directory` — directory does not exist |
| `git` index | `git ls-files | grep -i "emergency-voyage"` | nothing tracked |
| Untracked / status | `git status --porcelain \| grep -i emergency` | no untracked `emergency-voyage` entry |
| HEAD tree | `git cat-file -e HEAD:docs/reviews/wave-emergency-voyage/01-spec.md` | `fatal: path '…/01-spec.md' does not exist in 'HEAD'` |
| Any commit (all refs) | `git log --all --oneline -- 'docs/reviews/wave-emergency-voyage/*'` | empty — no commit ever added it |
| Any branch tree | loop over every branch, `git ls-tree -r --name-only <b> \| grep wave-emergency-voyage` | no match on any of the 22 local/remote branches |
| Stash | `git stash list` | empty |
| Whole-project filename sweep | `find . -name "01-spec.md"` + `find . -iname "*emergency*voyage*"` | only build artifacts named `tst_port_emergency_vm*`; no `wave-emergency-voyage/01-spec.md` anywhere |
| Whole-project content sweep | `grep -rl "wave-emergency-voyage"` (docs + worktrees) | no document references that wave name |

**Consequence.** None of the six attack vectors the reviewer was asked to hunt for can be confirmed or ruled out, because the text that is supposed to carry them is not here:

- **Restyles Memories** — unverifiable; no spec text to inspect.
- **Raises CHROME_BUDGET** — unverifiable (the gate itself was re-measured, see G1, but the spec's intent is unknown).
- **Four pull requests in one coding session** — unverifiable; no PR breakdown present.
- **Missed shared `CMakeLists.txt` / word-budget collision** — unverifiable; no file-collision table present.
- **Tells a Spark to launch the GUI or run `gh pr create`** — unverifiable; no Spark step present.
- **Skips a failing test** — unverifiable; no test/verification section present.

Because the deliverable to be judged is absent, this review cannot certify that the wave is safe to proceed. A coding session handed this wave name would have no house-checkout spec to plan against. That is a blocking defect, classified **Major**.

**Expected fix.** The spec author (or the sync step that should have landed it) must place the actual `01-spec.md` into the house checkout at `docs/reviews/wave-emergency-voyage/01-spec.md` and have it tracked/committed so the next review round can read it. Until then this wave cannot clear spec review.

---

## Re-measured grounding facts (per instruction: "if a fact below is wrong, write what you measured")

The prompt's own standing facts were re-measured against the house checkout; these held true and are recorded so the report is grounded in what was actually observed:

- **G1 — `CHROME_BUDGET`.** Measured `client/tools/word_budget_check.py:25` → `CHROME_BUDGET = 24`. Consistent with the prompt's stated 24. (Note: several older design docs still say 23 — e.g. `docs/design-brief-18-memories.md`, `docs/design-brief-23-port-emergency-phrasebook.md`, `docs/design-brief-21-money.md` — but the live gate is 24. The "do not raise it" constraint therefore means do not move it above 24.)
- **G2 — `tools/verify.ps1` is ASCII-only.** `grep -P '[^\x00-\x7F]' tools/verify.ps1` returned zero matches. Confirmed ASCII-only.
- **G3 — `tools/verify.ps1` uses an explicit test list.** `tools/verify.ps1:234` comment: "Explicit test file list only - do not glob tests/**", and the list begins at `$testFiles = @(` (line 268). A new host test file must be appended there; it will not be picked up by a glob.

None of G1–G3 are defects in themselves; they are recorded so that, when `01-spec.md` appears, its claims about the word-budget gate and host-test registration can be checked against these measured baselines.

---

## Findings summary

| ID | Severity | Finding |
|---|---|---|
| M1 | **Major** | Review target `docs/reviews/wave-emergency-voyage/01-spec.md` is absent from the entire house checkout (working tree, HEAD, all branches, all commits, stash, and worktrees). The spec cannot be adversarially reviewed; the wave cannot proceed without it. |

No other findings are possible while the spec is missing; the constraint checks named in the brief (Memories restyle, CHROME_BUDGET, single-session 4-PR split, shared `CMakeLists.txt` / word-budget collision, Spark GUI / `gh pr create`, skipped failing test) are all deferred to a later round once the file exists.

---

## Constraints honored by this review job

- Did not edit `01-spec.md` (file not present; nothing to edit).
- Did not edit product code; no commit, merge, push, publish, or PR.
- Did not touch production (`http://100.102.12.105:8091`) or `Z:\Dad\Coding\TripPlanner\pb`; no migrations.
- Did not run `tools/verify.ps1` and `tools/verify-ui.ps1` in the same step (neither was run).
- No `git restore` / `checkout` / `clean` / `reset --hard` / `stash`.
- No `adb`, no Qt app launch, no UI Automation (headless).

MAJORS_REMAIN

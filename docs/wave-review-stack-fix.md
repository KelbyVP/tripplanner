# Wave review-stack fix

| Field | Value |
|---|---|
| **When** | 2026-09-23 ~08:21Z |
| **Filer** | Travel, Cursor Cloud |
| **Priority** | Door default **80** only (no elevate) |
| **Skills read** | House `D:\projects\fleet\skills\wave\SKILL.md`; workspace `.cursor/skills/wave/SKILL.md` |

## What Door showed

Travel / TripPlanner **05-implement** jobs and whether a stage-6 **code-review** already depended on them (`depends_on`).

### Running / queued implements

| Implement | Status | Review already stacked? |
|---|---|---|
| `j_01M363QS6NQ2WSNZC9CW1XER7A` TP-3 Ports and Today emergency entry | queued | **Yes** — `j_01M363QSB7KNC5DJ4VCZV0T1EA` Travel review TP-3 implement (queued, `depends_on` TP-3) |

No other Travel **05-implement** jobs were running or queued. Healthy implements were not cancelled. No pause-for-order.

### Succeeded / failed implements (full Travel scan)

| Implement | Status | Review |
|---|---|---|
| TP-2 `j_01M363QRXGAHTKDQM6FWE2MAXW` | succeeded | **Had** — `j_01M363QS23ZMP33943EZSBBM8N` running |
| TP-3 `j_01M363QS6NQ2WSNZC9CW1XER7A` | queued | **Had** — review queued |
| **TP-5** `j_01M363QSZMX4TJGJP0PMNT6TK8` | **succeeded** | **Missing** — no `06-code-review` and no review `depends_on` this id |
| TP-6 `j_01M363QTKZ0AA5D6M5NN98QNQD` | failed | Had review (failed cascade) — not refiled |
| TP-7 `j_01M363QTX5HHMD700PVN2JM3A8` | failed | Had review (failed cascade) — not refiled |
| TP-8 `j_01M363QV6AAZSCASN0SY025QC4` | succeeded | **Had** — review running |
| TP-10 `j_01M363QVZ7CW9T3KHAH14ZM28T` | succeeded | **Had** — review running |
| TP-20 `j_01M363QWCYCGGF16PNKCZXQ502` | succeeded | **Had** — review running |
| TP-21 Memories implement (×2) | cancelled | Had reviews (failed after cancel) — not refiled |

## Review added

| Review id | Name | `depends_on` | Result path | Priority |
|---|---|---|---|---|
| `j_01M36NPE0PA0CYD7K41JG98WF9` | Travel review TP-5 implement | `j_01M363QSZMX4TJGJP0PMNT6TK8` | `D:\projects\TripPlanner\docs\reviews\wave-remaining-drain\tp-5\06-code-review.md` | **80** (default) |

Idempotency-Key: `travel-review-tp5-implement-j_01M363QSZMX4TJGJP0PMNT6TK8`.

Wave shape: stage-6 code-review only (happy path). Fix → re-review after majors is a **new** mini-chain when findings demand it — not pre-filed (matches house wave skill stage 6; stages 2/4 keep the mandatory loop).

## Not touched

- Running reviews TP-2 / TP-8 / TP-10 / TP-20
- Queued TP-3 implement + its review
- Failed TP-6 / TP-7 cascades
- Cancelled TP-21 Door implement chain (Cursor owns that ship)
- Admit-gap fleet fix/review (already has r2 `depends_on`)

## Re-scan after file

Every Travel TripPlanner `05-implement.md` job now has at least one code-review row with `depends_on` pointing at it. **Zero** active (running/queued) implements lack an active review successor.

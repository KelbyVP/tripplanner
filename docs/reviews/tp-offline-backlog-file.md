# tp-offline-backlog-file — filing report

Filer: Grok 2026-09-25 offline fill. Door: `http://dad2023:7701` (health ok, phase ready). Filed 2026-09-25.

All 18 tickets across six waves were filed in one go with `POST /v1/jobs` (`Idempotency-Key` = name + `-2026-09-25`), `project D:\projects\TripPlanner`, filer `Grok 2026-09-25 offline fill`, class `interactive`, prefer `balanced`, working_set `ordinary`, difficulty `moderate`. `depends_on` is live: dependents sit queued with `waiting_on` until every predecessor succeeds. Verified on `GET /v1/status` after filing — every edge points at the intended predecessor id.

Waves (implement → review → fix, stepping down by 2; wave 3 implement also gated behind `tp-viewport-sp-fix`, wave 6 implement behind `tp-sync-pull-fix`):

| job name | id | priority | depends_on | result path | HTTP |
| --- | --- | --- | --- | --- | --- |
| tp-sync-pull-implement | j_01M3DBMHC2JSZQV250JKR7JMFV | 70 | — | D:\projects\TripPlanner\docs\reviews\tp-sync-pull-implement.md | 201 |
| tp-sync-pull-review | j_01M3DBMHD1P72WXD3FJCWMD08T | 68 | tp-sync-pull-implement | D:\projects\TripPlanner\docs\reviews\tp-sync-pull-review.md | 201 |
| tp-sync-pull-fix | j_01M3DBMHD7JTVT67EBZEC84MQ2 | 66 | tp-sync-pull-review | D:\projects\TripPlanner\docs\reviews\tp-sync-pull-fix.md | 201 |
| tp-viewport-sp-implement | j_01M3DBMHE435TDV20QMKY21V6P | 64 | — | D:\projects\TripPlanner\docs\reviews\tp-viewport-sp-implement.md | 201 |
| tp-viewport-sp-review | j_01M3DBMHEB30MG21BKSGKD5105 | 62 | tp-viewport-sp-implement | D:\projects\TripPlanner\docs\reviews\tp-viewport-sp-review.md | 201 |
| tp-viewport-sp-fix | j_01M3DBMHF8WW2G8834Z8XYVBEK | 60 | tp-viewport-sp-review | D:\projects\TripPlanner\docs\reviews\tp-viewport-sp-fix.md | 201 |
| tp-qml-colour-ternary-implement | j_01M3DBMHFED86SDV6V578FRVQ7 | 58 | tp-viewport-sp-fix | D:\projects\TripPlanner\docs\reviews\tp-qml-colour-ternary-implement.md | 201 |
| tp-qml-colour-ternary-review | j_01M3DBMHGA97P6F0B6JVHXXNE8 | 56 | tp-qml-colour-ternary-implement | D:\projects\TripPlanner\docs\reviews\tp-qml-colour-ternary-review.md | 201 |
| tp-qml-colour-ternary-fix | j_01M3DBMHGGZV551FZK085KAJ5R | 54 | tp-qml-colour-ternary-review | D:\projects\TripPlanner\docs\reviews\tp-qml-colour-ternary-fix.md | 201 |
| tp-artwork-c40-implement | j_01M3DBMHHFEFEHSPE7HA4WW4GX | 52 | — | D:\projects\TripPlanner\docs\reviews\tp-artwork-c40-implement.md | 201 |
| tp-artwork-c40-review | j_01M3DBMHHQV9CDHRW06K5Q7D2T | 50 | tp-artwork-c40-implement | D:\projects\TripPlanner\docs\reviews\tp-artwork-c40-review.md | 201 |
| tp-artwork-c40-fix | j_01M3DBMHJMNZRWPWDK9CKDSAXQ | 48 | tp-artwork-c40-review | D:\projects\TripPlanner\docs\reviews\tp-artwork-c40-fix.md | 201 |
| tp-contested-fields-spec | j_01M3DBMHJV72B3WHBN0VA2PF2S | 46 | — | D:\projects\TripPlanner\docs\reviews\tp-contested-fields-spec.md | 201 |
| tp-contested-fields-review | j_01M3DBMHKQCR1W7MX1GRGEMTTW | 44 | tp-contested-fields-spec | D:\projects\TripPlanner\docs\reviews\tp-contested-fields-review.md | 201 |
| tp-contested-fields-fix | j_01M3DBMHKXBTSK4JT9ZSP43JAE | 42 | tp-contested-fields-review | D:\projects\TripPlanner\docs\reviews\tp-contested-fields-fix.md | 201 |
| tp-sync-route-tests-implement | j_01M3DBMHMVB3NXTTQG0F6JWNNW | 40 | tp-sync-pull-fix | D:\projects\TripPlanner\docs\reviews\tp-sync-route-tests-implement.md | 201 |
| tp-sync-route-tests-review | j_01M3DBMHN1WQ70FE6S7PYYFMX8 | 38 | tp-sync-route-tests-implement | D:\projects\TripPlanner\docs\reviews\tp-sync-route-tests-review.md | 201 |
| tp-sync-route-tests-fix | j_01M3DBMHNZ6GEZWMCC9FRNX3BM | 36 | tp-sync-route-tests-review | D:\projects\TripPlanner\docs\reviews\tp-sync-route-tests-fix.md | 201 |

Notes:

- Kind split: implement/fix = `coding`, reviews = `code-review`, spec = `research` (wave 5 first ticket).
- Every prompt carries the guardrails: own branch off current origin/master, no edits to camera or memories files (CameraView.qml, CaptureSession, CaptureController, AppFrame.qml tray behavior, MemoriesScreen.qml, MemoryDetail.qml, MemoriesViewModel), captureStill keeps encoding videoSink and never calls imageCapture->capture(), failing test before new behavior, no reverting other agents' dirty work, separate worktree if memories-camera-finish holds the checkout, no publish / push master / merge / release job.
- Review tickets succeed when the findings file is written (including no issues); fail only for stop-the-line faults. Fix tickets apply blocking findings, or succeed with no code change when the review says ship. Later tickets read the predecessor result path and stop with their own result if it is missing.
- Not filed (per instructions): scope-chip, Money, Plan, Prepare, inbox, K-8, K-11. memories-camera-* chain untouched (finish succeeded; review running; review-fix and release queued). No publish, no push, no merge.
- First POST attempt returned 400 (`unknown field "wall"`); removed `wall` and re-filed — nothing was created by the failed attempt, all keys replayed cleanly as first inserts.
- Not watching the jobs. Done.

# TP-10 Implementation: Capture serializer allow-list

Status: IN_PROGRESS

## What this slice is

TP-10 adds the outbound serializer allow-list to `client/capture/CaptureIndex`:
a `CaptureRecord` serialized onto the wire carries only the fields an explicit
allow-list names, `screen` and `screen_state` stay off the wire, and an unknown
field fails closed instead of being silently passed through. The precondition
TP-4 (`GET /api/tp/sync/pull`) is not on `origin/master` and the remote is
unreachable from this box, so — exactly as the inventory and the prior blocked
report direct — this job bases on the local TP-4 branch (`tp-4-sync-pull`, tip
`672b22de`, review PASSed in `docs/reviews/tp-4-review.md`) instead of blocking.

## Why it exists

`docs/tdd-01-architecture.md` §8 row 4.7 is still open in
`host/tests/docs/phase4_capture.test.js` OPEN["4.7"]: "nothing serializes a
CaptureRecord outward yet - Brief 15 K13 keeps every row backup = local_only - so
the allow-list has nothing to guard. The inbound half already holds:
FileCaptureIndex::ingestRemote drops screen and screen_state". The inbound half
(`ingestRemote`) is present in `CaptureIndex.cpp:792`. The outbound half is the
missing piece TP-10 supplies. Host routes are explicitly out of scope per the
brief; only `client/capture/`, `client/tests/`, and `docs/reviews/...` are touched.

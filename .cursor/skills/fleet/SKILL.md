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

`POST {base}/v1/jobs` with `Idempotency-Key`. Name the problem, not the seat. `project` must be a house path under `D:\projects\...`. Do not file a laptop-only path.

```json
{
  "name": "short name you will recognize",
  "project": "D:\\projects\\Diet",
  "prompt": "the work",
  "result": "D:\\projects\\Diet\\docs\\reviews\\that-job.md",
  "filer": "Cursor desktop",
  "kind": "coding",
  "difficulty": "simple",
  "prefer": "balanced",
  "working_set": "ordinary",
  "class": "interactive"
}
```

`kind`: `coding` | `research` | `code-review`. `difficulty`: `simple` | `moderate` | `complex` | `very-difficult`. Omit `think_hard` and `model` unless this is a bakeoff pin.

## Forbidden

- `spark assign`, `spark.cmd`, `spark_run`, `%USERPROFILE%\.cursor\spark-agents\server.py` as enqueue
- `ssh spark` / `spark-b` / `spark-c076` to run OpenCode or write the queue
- Pinning a Spark on the ticket, writing `running` into `fleet.db`

## After file

Watch `GET /v1/status`. If a job sits queued while a box is idle, that is a cop bug. Result file on disk is success. Talk about jobs by name, not Door ids.

File every job in a chain in one go. Later jobs get lower `priority`. A later job may check that an earlier result file exists; if missing, it writes that and stops. Do not wait to file.

---
name: fleet
description: File Spark work at the Door (POST /v1/jobs). Use when the operator wants fleet, Sparks, Door, or house-path work from a Cloud Agent.
---

# Fleet

Read `.cursor/house.json` for `project` and `result_dir`. File `POST $FLEET_DOOR/v1/jobs`. Watch `GET /v1/status`. Success is the result file on disk.

Door HTTP from a Cloud Agent uses `ALL_PROXY=socks5h://127.0.0.1:1055`. Do not SSH spark / spark-b. Do not pin a Spark on the ticket.

```json
{
  "name": "short name",
  "project": "<house.json project>",
  "prompt": "<operator words>",
  "result": "<house.json result_dir>/<name>.md",
  "filer": "Cursor cloud",
  "kind": "coding",
  "difficulty": "moderate",
  "prefer": "balanced",
  "working_set": "ordinary",
  "class": "interactive"
}
```

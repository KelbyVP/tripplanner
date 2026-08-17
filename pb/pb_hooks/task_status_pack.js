/**
 * Task status pack twin.
 * Keep in sync with data/task_status/packs/2026.08.1.json via tools/sync-task-status.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-17",
  "disclaimer": "Curated task statuses. Engine state maps onto this list.",
  "values": [
    "open",
    "done",
    "skipped"
  ],
  "from_state": {
    "confirmed": "done",
    "dismissed": "skipped"
  },
  "default": "open"
}

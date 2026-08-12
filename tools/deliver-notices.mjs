/**
 * Real delivery worker: due tasks -> FCM -> notice_log -> last_sent_at.
 * Run daily after evaluation (e.g. 06:30 UTC).
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD,
 *      FCM_SERVICE_ACCOUNT_PATH (optional; dry_run without it)
 *
 * Never puts document names or expiry dates in notification text.
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { sendFcm } from "./fcm-send.mjs"

const require = createRequire(import.meta.url)
const util = require(
  join(dirname(fileURLToPath(import.meta.url)), "../pb/pb_hooks/reminders_util.js")
)

const URL = process.env.TP_URL || "http://127.0.0.1:18091"
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const SA = process.env.FCM_SERVICE_ACCOUNT_PATH || ""

if (!EMAIL || !PASS) {
  console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
  process.exit(2)
}

const pb = new PocketBase(URL)
pb.autoCancellation(false)
await pb.collection("_superusers").authWithPassword(EMAIL, PASS)

const today = util.todayUTC()
const tasks = await pb.collection("tasks").getFullList({
  filter: `state = "due" || state = "sent"`,
})

let sent = 0
let skipped = 0
let failed = 0

for (const task of tasks) {
  const fire = task.fire_date ? String(task.fire_date).slice(0, 10) : ""
  if (fire && fire > today) {
    skipped++
    continue
  }
  if (!util.shouldResend(task, today)) {
    skipped++
    continue
  }

  const scopeId = util.asId(task.scope)
  // Tokens for this scope only (T4 rows are per-user; scope is personal or shared).
  let tokens = []
  try {
    tokens = await pb.collection("push_tokens").getFullList({
      filter: `enabled = true && scope = "${scopeId}"`,
    })
  } catch {
    tokens = []
  }

  if (!tokens.length) {
    // Still log a skip so ops can see missing registration.
    try {
      await pb.collection("notice_log").create({
        scope: scopeId,
        created_by: util.asId(task.created_by),
        task: task.id,
        outcome: "skipped",
        detail: "no enabled push_tokens for scope",
        attempted_on: today,
      })
    } catch {}
    skipped++
    continue
  }

  let anyOk = false
  for (const tok of tokens) {
    const result = await sendFcm({
      serviceAccountPath: SA,
      deviceToken: tok.token,
      title: "TripPlanner",
      body: "A document needs attention",
    })
    try {
      await pb.collection("notice_log").create({
        scope: scopeId,
        created_by: util.asId(task.created_by) || util.asId(tok.created_by),
        task: task.id,
        push_token: tok.id,
        outcome: result.outcome || "failed",
        detail: result.detail || "",
        attempted_on: today,
      })
    } catch (err) {
      console.error("notice_log", err.message)
    }
    if (result.outcome === "sent" || result.outcome === "dry_run") anyOk = true
    if (result.outcome === "failed") failed++
    else if (result.outcome === "sent") sent++
  }

  if (anyOk) {
    await pb.collection("tasks").update(task.id, {
      state: "sent",
      status: util.statusFromState("sent"),
      last_sent_at: today,
    })
  }
}

console.log(JSON.stringify({ today, sent, skipped, failed, tasks: tasks.length }))

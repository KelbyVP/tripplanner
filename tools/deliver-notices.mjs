/**
 * Real delivery worker: due tasks -> users -> FCM tokens -> notice_log -> last_sent_at.
 * Run daily after evaluation (e.g. 06:30 UTC).
 *
 * Recipients: members of task.scope (plus traveler.user when set).
 * push_tokens.scope is T4 ownership only — not the fan-out key.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD,
 *      FCM_SERVICE_ACCOUNT_PATH (optional; dry_run without it — does not advance state)
 *
 * Never puts document names or expiry dates in notification text.
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname, resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { sendFcm, FCM_GENERIC_COPY } from "./fcm-send.mjs"

const require = createRequire(import.meta.url)
const hooksDir = join(dirname(fileURLToPath(import.meta.url)), "../pb/pb_hooks")
const util = require(join(hooksDir, "reminders_util.js"))
const lastRun = require(join(hooksDir, "reminders_last_run_lib.js"))

async function loadEvalLastRun(pb) {
  const rows = await pb.collection("notice_log").getFullList()
  let best = null
  for (const row of rows) {
    const parsed = lastRun.lastRunFromNotice(row)
    if (!parsed) continue
    if (!best || parsed.attempted_on > best.attempted_on) best = parsed
  }
  return best
}

async function connectFromEnv(env) {
  const url = env.TP_URL
  const email = env.TP_ADMIN_EMAIL
  const pass = env.TP_ADMIN_PASSWORD
  if (!url) {
    console.error("Set TP_URL")
    throw new Error("Set TP_URL")
  }
  if (!email || !pass) {
    console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
    process.exit(2)
  }
  const pb = new PocketBase(url)
  pb.autoCancellation(false)
  await pb.collection("_superusers").authWithPassword(email, pass)
  return pb
}

export async function run(opts) {
  const options = opts || {}
  const env = options.env || process.env
  const pb = options.pb || (await connectFromEnv(env))
  const today = options.today || util.todayUTC()
  const send = options.sendFcm || sendFcm
  const sa = env.FCM_SERVICE_ACCOUNT_PATH || ""

  const evalRecord = await loadEvalLastRun(pb)
  const verdict = lastRun.judgeLastRun(evalRecord, today)
  if (!verdict.ok) {
    throw new Error(verdict.reason)
  }

  const tasks = await pb.collection("tasks").getFullList({
    filter: `state = "due" || state = "sent"`,
  })

  /** @type {Map<string, string[]>} */
  const scopeMembersCache = new Map()

  async function memberIdsForScope(scopeId) {
    if (!scopeId) return []
    if (scopeMembersCache.has(scopeId)) return scopeMembersCache.get(scopeId)
    // A throw must leave the cache alone. An empty list here hid every later task in this scope.
    const scope = await pb.collection("scopes").getOne(scopeId)
    const ids = util.asIdList(scope.members)
    scopeMembersCache.set(scopeId, ids)
    return ids
  }

  async function recipientUserIds(task) {
    const scopeId = util.asId(task.scope)
    const users = new Set(await memberIdsForScope(scopeId))
    // Traveler's linked user when present
    const travId = util.asId(task.traveler)
    if (travId) {
      const tr = await pb.collection("travelers").getOne(travId)
      const uid = util.asId(tr.user)
      if (uid) users.add(uid)
    }
    const author = util.asId(task.created_by)
    if (author) users.add(author)
    return [...users]
  }

  async function tokensForUsers(userIds) {
    if (!userIds.length) return []
    // Batch: load enabled tokens and filter in process (PB filter OR lists get long).
    const all = await pb.collection("push_tokens").getFullList({
      filter: `enabled = true`,
    })
    const want = new Set(userIds)
    return all.filter((t) => want.has(util.asId(t.user)))
  }

  let sent = 0
  let skipped = 0
  let failed = 0

  for (const task of tasks) {
    if (String(task.concern_key || "") === lastRun.EVAL_LAST_RUN_CONCERN) {
      skipped++
      continue
    }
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
    const recipients = await recipientUserIds(task)
    const tokens = await tokensForUsers(recipients)

    if (!tokens.length) {
      await pb.collection("notice_log").create({
        scope: scopeId,
        created_by: util.asId(task.created_by),
        task: task.id,
        outcome: "skipped",
        detail: "no enabled push_tokens for task recipients",
        attempted_on: today,
      })
      skipped++
      continue
    }

    let anySent = false
    for (const tok of tokens) {
      const result = await send({
        serviceAccountPath: sa,
        deviceToken: tok.token,
        // title===body locked (generic non-PII).
        title: FCM_GENERIC_COPY,
        body: FCM_GENERIC_COPY,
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
      if (result.outcome === "sent") {
        anySent = true
        sent++
      } else if (result.outcome === "failed") {
        failed++
      }
      // dry_run / skipped: log only; do not advance task state
    }

    if (anySent) {
      // status derived by tasks hook from state
      await pb.collection("tasks").update(task.id, {
        state: "sent",
        last_sent_at: today,
      })
    }
  }

  const summary = { today, sent, skipped, failed, tasks: tasks.length }
  console.log(JSON.stringify(summary))
  if (failed > 0) {
    throw new Error("delivery failed: " + failed)
  }
  return summary
}

function isMainModule(argv) {
  const entry = argv && argv[1]
  if (!entry) return false
  return resolve(entry) === fileURLToPath(import.meta.url)
}

if (isMainModule(process.argv)) {
  run().catch((err) => {
    console.error(err)
    process.exit(1)
  })
}

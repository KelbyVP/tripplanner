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
import { pickAdmissibleAuthor } from "./lib/scope-author.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const util = require(
  join(repoRoot(), "host/pb_hooks/reminders_util.js")
)

export async function run(opts = {}) {
  const env = opts.env || process.env
  const EMAIL = env.TP_ADMIN_EMAIL
  const PASS = env.TP_ADMIN_PASSWORD
  const SA = env.FCM_SERVICE_ACCOUNT_PATH || ""
  const deliverPush = opts.sendFcm || sendFcm

  let pb = opts.pb
  if (!pb) {
    if (!env.TP_URL) {
      throw new Error("TP_URL required")
    }
    if (!EMAIL || !PASS) {
      console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
      process.exit(2)
    }
    pb = new PocketBase(env.TP_URL)
    pb.autoCancellation(false)
    await pb.collection("_superusers").authWithPassword(EMAIL, PASS)
  }

  const today = util.todayUTC(opts.today)
  const tasks = await pb.collection("tasks").getFullList({
    filter: `state = "due" || state = "sent"`,
  })

  /** @type {Map<string, string[]>} */
  const scopeMembersCache = new Map()

  async function memberIdsForScope(scopeId) {
    if (!scopeId) return []
    if (scopeMembersCache.has(scopeId)) return scopeMembersCache.get(scopeId)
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

  // The audit row's author is admitted against the TASK's scope, not copied off
  // the task. Production holds tasks authored by Kelby in scopes that exclude
  // him - legal under the old presence-only create rule - and
  // scope_lib.assertCreateAuthor refuses an audit row that inherits such an
  // author. On the no-tokens path that create is deliberately unguarded (C15:
  // an unwritable audit row aborts the run rather than delivering unlogged), so
  // the inherited author would take the whole run down and leave every later
  // task undelivered.
  async function auditAuthor(task, extra) {
    const members = await memberIdsForScope(util.asId(task.scope))
    return pickAdmissibleAuthor([util.asId(task.created_by), extra], members)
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
        created_by: await auditAuthor(task),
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
      const result = await deliverPush({
        serviceAccountPath: SA,
        deviceToken: tok.token,
        // title===body locked (generic non-PII).
        title: FCM_GENERIC_COPY,
        body: FCM_GENERIC_COPY,
      })
      try {
        await pb.collection("notice_log").create({
          scope: scopeId,
          created_by: await auditAuthor(task, util.asId(tok.created_by)),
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
  return { ...summary, exitCode: failed > 0 ? 1 : 0 }
}

export function isMainModule(argv = process.argv, metaUrl = import.meta.url) {
  return Boolean(argv[1]) && resolve(argv[1]) === fileURLToPath(metaUrl)
}

export function runCli(argv = process.argv, runFn = run) {
  if (!isMainModule(argv)) return
  runFn()
    .then((summary) => {
      process.exit(summary.exitCode)
    })
    .catch((err) => {
      console.error(err)
      process.exit(1)
    })
}

if (isMainModule()) {
  runCli()
}

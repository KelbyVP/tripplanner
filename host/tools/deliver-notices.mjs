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
import { createRequire } from "node:module"
import { join, dirname, resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { sendFcm, FCM_GENERIC_COPY } from "./fcm-send.mjs"
import { pickAdmissibleAuthor } from "./lib/scope-author.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import { connectAdmin } from "./lib/pb-connect.mjs"

const require = createRequire(import.meta.url)
const util = require(join(repoRoot(), "host/pb_hooks/reminders_util.js"))
const planLib = require(join(repoRoot(), "host/pb_hooks/deliver_plan.js"))

export const planDeliveries = planLib.planDeliveries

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
      throw new Error("TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required")
    }
    pb = await connectAdmin(env)
  }

  const today = util.todayUTC(opts.today)
  const tasks = await pb.collection("tasks").getFullList({
    filter: `state = "due" || state = "sent"`,
  })
  // One token read for the run. A per-task filter OR-list is what used to
  // hit PocketBase once per task.
  const tokens = await pb.collection("push_tokens").getFullList({
    filter: `enabled = true`,
  })

  const membersByScope = {}
  const travelersById = {}
  for (const task of tasks) {
    const scopeId = util.asId(task.scope)
    if (scopeId && !Object.prototype.hasOwnProperty.call(membersByScope, scopeId)) {
      const scope = await pb.collection("scopes").getOne(scopeId)
      membersByScope[scopeId] = util.asIdList(scope.members)
    }
    const travId = util.asId(task.traveler)
    if (travId && !Object.prototype.hasOwnProperty.call(travelersById, travId)) {
      const tr = await pb.collection("travelers").getOne(travId)
      travelersById[travId] = util.asId(tr.user)
    }
  }

  const planned = planDeliveries({
    tasks,
    today,
    membersByScope,
    travelersById,
    tokens,
    resendAfterDays: planLib.RESEND_AFTER_DAYS,
  })

  // The audit row's author is admitted against the TASK's scope, not copied off
  // the task. Production holds tasks authored by Kelby in scopes that exclude
  // him - legal under the old presence-only create rule - and
  // scope_lib.assertCreateAuthor refuses an audit row that inherits such an
  // author. On the no-tokens path that create is deliberately unguarded (C15:
  // an unwritable audit row aborts the run rather than delivering unlogged), so
  // the inherited author would take the whole run down and leave every later
  // task undelivered.
  function auditAuthor(task, extra) {
    const members = membersByScope[util.asId(task.scope)] || []
    return pickAdmissibleAuthor([util.asId(task.created_by), extra], members)
  }

  let sent = 0
  let skipped = 0
  let failed = 0

  for (const action of planned.actions) {
    if (action.kind === "skip") {
      skipped++
      continue
    }
    const task = action.task
    const scopeId = util.asId(task.scope)
    const taskTokens = action.tokens

    if (!taskTokens.length) {
      await pb.collection("notice_log").create({
        scope: scopeId,
        created_by: auditAuthor(task),
        task: task.id,
        outcome: "skipped",
        detail: "no enabled push_tokens for task recipients",
        attempted_on: today,
      })
      skipped++
      continue
    }

    let anySent = false
    for (const tok of taskTokens) {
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
          created_by: auditAuthor(task, util.asId(tok.created_by)),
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

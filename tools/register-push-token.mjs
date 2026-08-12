/**
 * Register an FCM device token into push_tokens (T4).
 * Ops bootstrap only — the phone app will own registration later.
 *
 * Tokens are personal (user + author scope). Delivery fans out by user
 * membership on the task scope, not by matching push_tokens.scope to task.scope.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Args: --token=... --user=email --scope=id (optional personal scope)
 *        --platform=android|other
 */
import PocketBase from "pocketbase"

const URL = process.env.TP_URL || "http://100.102.12.105:8091"
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
if (!EMAIL || !PASS) {
  console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
  process.exit(2)
}

const args = Object.fromEntries(
  process.argv.slice(2).map((a) => {
    const m = /^--([^=]+)=(.*)$/.exec(a)
    return m ? [m[1], m[2]] : [a.replace(/^--/, ""), true]
  })
)
const token = args.token || process.env.FCM_DEVICE_TOKEN
if (!token || token === true) {
  console.error("Pass --token=FCM_REGISTRATION_TOKEN")
  process.exit(2)
}

const pb = new PocketBase(URL)
pb.autoCancellation(false)
await pb.collection("_superusers").authWithPassword(EMAIL, PASS)

let userId = args.userId
if (!userId && args.user) {
  const users = await pb.collection("users").getFullList({
    filter: `email = "${args.user}"`,
  })
  if (!users.length) {
    console.error("user not found:", args.user)
    process.exit(1)
  }
  userId = users[0].id
}
if (!userId) {
  const users = await pb.collection("users").getFullList()
  const kelby =
    users.find((u) => /kelby/i.test(u.email || "")) || users[0]
  if (!kelby) {
    console.error("no users in database")
    process.exit(1)
  }
  userId = kelby.id
  console.log("using user", kelby.email, userId)
}

// T4 personal scope: prefer an explicit scope, else a personal scope for user, else any membership.
let scopeId = args.scope
if (!scopeId) {
  const scopes = await pb.collection("scopes").getFullList()
  const personal = scopes.find((s) => {
    const members = Array.isArray(s.members) ? s.members : []
    const ids = members.map((m) => (typeof m === "string" ? m : m?.id))
    return (
      ids.includes(userId) &&
      ids.length === 1 &&
      /kelby|^me$|personal/i.test(s.label || "")
    )
  })
  const any = scopes.find((s) => {
    const members = Array.isArray(s.members) ? s.members : []
    const ids = members.map((m) => (typeof m === "string" ? m : m?.id))
    return ids.includes(userId)
  })
  scopeId = personal?.id || any?.id
}
if (!scopeId) {
  console.error("no scope for user; pass --scope=")
  process.exit(1)
}

const platform = args.platform === "other" ? "other" : "android"
const existing = await pb.collection("push_tokens").getList(1, 1, {
  filter: `token = "${token.replace(/"/g, '\\"')}"`,
})

const body = {
  scope: scopeId,
  created_by: userId,
  user: userId,
  token,
  platform,
  enabled: true,
  label: args.label || "device",
}

let row
if (existing.items.length) {
  row = await pb.collection("push_tokens").update(existing.items[0].id, body)
  console.log(JSON.stringify({ ok: true, updated: row.id, user: userId, scope: scopeId }))
} else {
  row = await pb.collection("push_tokens").create(body)
  console.log(JSON.stringify({ ok: true, created: row.id, user: userId, scope: scopeId }))
}

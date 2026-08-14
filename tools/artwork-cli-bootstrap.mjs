/**
 * Shared PocketBase login for artwork CLIs (Brief 08).
 * TP_ADMIN is the seed login. Request/review/export/reproduce post as
 * --as <users id> when given. Superuser is break-glass, not a second
 * access model. Worker uses connectWorker (users auth).
 */
import { fileURLToPath } from "node:url"
import path from "node:path"

export function isCliMain(metaUrl) {
  return (
    Boolean(process.argv[1]) &&
    path.resolve(process.argv[1]) === fileURLToPath(metaUrl)
  )
}

export function adminEnv(env = process.env) {
  if (!env.TP_URL) {
    return { ok: false, error: "TP_URL required" }
  }
  if (!env.TP_ADMIN_EMAIL || !env.TP_ADMIN_PASSWORD) {
    return { ok: false, error: "TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required" }
  }
  return {
    ok: true,
    url: env.TP_URL,
    email: env.TP_ADMIN_EMAIL,
    password: env.TP_ADMIN_PASSWORD,
  }
}

async function loadPocketBase(PocketBaseCtor) {
  if (PocketBaseCtor) return PocketBaseCtor
  const mod = await import("pocketbase")
  return mod.default
}

export async function connectAdmin(env = process.env, PocketBaseCtor) {
  const cfg = adminEnv(env)
  if (!cfg.ok) {
    const err = new Error(cfg.error)
    err.code = "TP_ENV"
    throw err
  }
  const PocketBase = await loadPocketBase(PocketBaseCtor)
  const pb = new PocketBase(cfg.url)
  pb.autoCancellation(false)
  await pb
    .collection("_superusers")
    .authWithPassword(cfg.email, cfg.password)
  return pb
}

export async function connectWorker(env = process.env, PocketBaseCtor) {
  if (!env.TP_URL) {
    const err = new Error("TP_URL required")
    err.code = "TP_ENV"
    throw err
  }
  if (!env.TP_WORKER_EMAIL || !env.TP_WORKER_PASSWORD) {
    const err = new Error("TP_WORKER_EMAIL and TP_WORKER_PASSWORD required")
    err.code = "TP_ENV"
    throw err
  }
  const PocketBase = await loadPocketBase(PocketBaseCtor)
  const pb = new PocketBase(env.TP_URL)
  pb.autoCancellation(false)
  await pb.collection("users").authWithPassword(
    env.TP_WORKER_EMAIL,
    env.TP_WORKER_PASSWORD
  )
  return pb
}

export function runCli(metaUrl, main) {
  if (!isCliMain(metaUrl)) return
  main().catch((err) => {
    console.error(err)
    process.exit(1)
  })
}

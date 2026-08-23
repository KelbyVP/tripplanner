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

/** One log line per queue result. Both workers print the same five columns. */
export function logQueueResult(result, providerId, log = console.log) {
  for (const line of (result && result.log) || []) {
    log(
      [line.id, line.subject_key || "", providerId, line.seconds || 0, line.result].join(
        " "
      )
    )
  }
}

/**
 * One worker main for every asset type.
 *
 * Both workers resolve a provider, fail closed when it is unknown, connect as
 * the worker user, then run passes until shouldContinueLoop says stop. Only the
 * flag parser, the provider registry, the FAIL label and the pass body differ.
 * Held twice, this drifted behind a rename - parseWorkerFlags against
 * parseCaptionWorkerFlags - which export-name parity cannot see, because a
 * renamed copy never enters the name intersection.
 *
 *   label       the FAIL prefix, e.g. "artwork-worker"
 *   parseFlags  argv -> {providerId, intervalSeconds, ...}
 *   getProvider (id) -> {ok, id, generate} | {ok:false, error}
 *   runPass     (flags, provider, pb) -> void, one queue pass
 *
 * connect, sleep, exit and error are seams for tests only; production passes
 * none of them and gets the real PocketBase login, timer and process exit.
 */
export async function runWorkerMain({
  argv,
  label,
  parseFlags,
  getProvider,
  shouldContinueLoop,
  runPass,
  connect,
  sleep,
  exit,
  error,
}) {
  const fail = error || console.error
  const quit = exit || process.exit
  const flags = parseFlags(argv)
  const got = getProvider(flags.providerId)
  if (!got.ok) {
    fail("FAIL " + label + ": " + got.error)
    quit(1)
    return
  }
  const pb = await (connect || connectWorker)()
  const wait =
    sleep || ((n) => new Promise((resolve) => setTimeout(resolve, n * 1000)))
  let passIndex = 0
  const stop = false
  for (;;) {
    await runPass(flags, got, pb)
    if (
      !shouldContinueLoop({
        intervalSeconds: flags.intervalSeconds,
        passIndex,
        stop,
      })
    ) {
      break
    }
    await wait(flags.intervalSeconds)
    passIndex += 1
  }
}

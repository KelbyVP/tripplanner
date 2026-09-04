/**
 * The one PocketBase bootstrap for every host tool (TDD step 2.5, gap S5).
 *
 * Two jobs, and no third:
 *
 *   1. read the connection out of the environment, FAIL CLOSED when it is not
 *      there, and never choose a host on the caller's behalf;
 *   2. hold the only `new PocketBase(...)` and the only `authWithPassword(...)`
 *      in `host/tools/`.
 *
 * Job 1 is why the module exists. Six tools used to open with
 * `process.env.TP_URL || "http://100.102.12.105:8091"`, so running any of them
 * with the variable unset silently targeted production. All six write - five
 * seeds and a token registration - so the default turned "I forgot to set
 * TP_URL" into a production write with no prompt and no error. There is no
 * default here, deliberately: `TP_URL required` is the whole behaviour.
 *
 * Job 2 is the twinning lesson. Held six times, the block already disagreed
 * with itself (`deliver-notices.mjs` required TP_URL; the other five defaulted
 * it), which is the same silent drift that let `captions` miss the autodate
 * fields `artworks` got. `host/tests/tools/pb_bootstrap.test.js` fails the gate
 * on a second copy.
 *
 * `PocketBaseCtor` is a seam for tests only. Production passes nothing and gets
 * the real client, imported lazily so a tool that only parses flags does not
 * pay for the SDK.
 */

/**
 * The production host, as a bare literal, exported so the guard test and this
 * module cannot disagree about what it is looking for. Nothing here ever
 * connects to it - it is named so a sweep can find it named anywhere else.
 */
export const PRODUCTION_URL_MARKER = "100.102.12.105"

function missingUrl() {
  return { ok: false, error: "TP_URL required" }
}

/**
 * The superuser connection, from the environment. Superuser is break-glass for
 * seed and ops, not a second access model (see `docs/access-control-contract.md`).
 */
export function adminEnv(env = process.env) {
  if (!env.TP_URL) return missingUrl()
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

/** The worker connection: a real `users` row, never the superuser. */
export function workerEnv(env = process.env) {
  if (!env.TP_URL) return missingUrl()
  if (!env.TP_WORKER_EMAIL || !env.TP_WORKER_PASSWORD) {
    return { ok: false, error: "TP_WORKER_EMAIL and TP_WORKER_PASSWORD required" }
  }
  return {
    ok: true,
    url: env.TP_URL,
    email: env.TP_WORKER_EMAIL,
    password: env.TP_WORKER_PASSWORD,
  }
}

async function loadPocketBase(PocketBaseCtor) {
  if (PocketBaseCtor) return PocketBaseCtor
  const mod = await import("pocketbase")
  return mod.default
}

function envError(message) {
  const err = new Error(message)
  err.code = "TP_ENV"
  return err
}

async function connect(cfg, collection, PocketBaseCtor) {
  if (!cfg.ok) throw envError(cfg.error)
  const PocketBase = await loadPocketBase(PocketBaseCtor)
  const pb = new PocketBase(cfg.url)
  pb.autoCancellation(false)
  await pb.collection(collection).authWithPassword(cfg.email, cfg.password)
  return pb
}

/** Connect as the superuser. Throws `TP_ENV` before opening a socket. */
export async function connectAdmin(env = process.env, PocketBaseCtor) {
  return connect(adminEnv(env), "_superusers", PocketBaseCtor)
}

/** Connect as the asset worker user. Throws `TP_ENV` before opening a socket. */
export async function connectWorker(env = process.env, PocketBaseCtor) {
  return connect(workerEnv(env), "users", PocketBaseCtor)
}

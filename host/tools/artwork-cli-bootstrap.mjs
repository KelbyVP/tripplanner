/**
 * Shared CLI bootstrap for artwork commands (Brief 08).
 *
 * The connection half moved to `host/tools/lib/pb-connect.mjs` in TDD step 2.5:
 * five seed tools and a token registrar each held their own copy of it, and
 * each of those copies defaulted TP_URL to production. The re-exports below
 * keep every existing importer working while there is exactly one connect body
 * in the tree. What stays here is CLI shape - argv, worker main loop, logging.
 *
 * TP_ADMIN is the seed login. Request/review/export/reproduce post as
 * --as <users id> when given. Superuser is break-glass, not a second
 * access model. Worker uses connectWorker (users auth).
 */
import { fileURLToPath } from "node:url"
import path from "node:path"
import {
  adminEnv,
  connectAdmin,
  connectAdminOrWorker,
  connectWorker,
} from "./lib/pb-connect.mjs"

export { adminEnv, connectAdmin, connectAdminOrWorker, connectWorker }

export function isCliMain(metaUrl) {
  return (
    Boolean(process.argv[1]) &&
    path.resolve(process.argv[1]) === fileURLToPath(metaUrl)
  )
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

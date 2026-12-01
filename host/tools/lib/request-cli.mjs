/**
 * One request CLI. Artwork, caption, and walk differ in the parser, the
 * request function, and how a skip is labelled. The actor check, the
 * connection, and the OK / SKIP lines are the same.
 */
import { resolveCreatedBy as defaultResolveCreatedBy } from "../artwork-request-lib.mjs"

export async function runAssetRequest(opts) {
  const options = opts || {}
  const exit = options.exit || ((code) => process.exit(code))
  const log = options.log || ((line) => console.log(line))
  const error = options.error || ((line) => console.error(line))
  const argv = options.argv || process.argv.slice(2)
  const env = options.env || process.env
  const resolve = options.resolveCreatedBy || defaultResolveCreatedBy
  const flags = options.parseFlags(argv)
  const actor = resolve(flags, env)
  if (!actor.ok) {
    error("FAIL " + options.label + ": " + actor.error)
    exit(1)
    return
  }
  const connect = options.connect
  const pb = await connect()
  const result = await options.request(pb, flags, actor.createdBy)
  if (!result.ok) {
    error("FAIL " + options.label + ": " + result.error)
    exit(1)
    return
  }
  const rows = result.rows || (result.row ? [result.row] : [])
  for (const row of rows) {
    log("OK " + options.label + " " + row.id + " " + row.subject_key)
  }
  const markOf =
    options.skipMark || ((skip) => skip.id || skip.subject_key || "row")
  const suffix = options.skipSuffix || ""
  for (const skip of result.skipped || []) {
    log("SKIP " + options.label + " " + markOf(skip) + suffix)
  }
}

/**
 * Dated Phase A content manifest. Depth is a flag, not a constant: a
 * re-baseline mints the next depth, and --depth carries it into both the
 * heading and the docs/phase-a-depth<N>-<date>.md path.
 *
 *   node host/tools/content-manifest.mjs
 *   node host/tools/content-manifest.mjs --write --date 2026-08-25 \
 *     --depth 4 --operator claude-code
 *
 * --write requires --operator. The fallback operator is "unattributed",
 * so no manifest ever claims an operator who did not run it.
 * Read-only. Requires TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD.
 * Refuses the health-tracker port. Does not write to PocketBase.
 */
import { runCli } from "./artwork-cli-bootstrap.mjs"
import { runManifest } from "./content-manifest-lib.mjs"

export async function main(opts = {}) {
  return runManifest(opts)
}

export function defaultStdout(text) {
  process.stdout.write(text)
}

export function defaultStderr(text) {
  process.stderr.write(text + "\n")
}

export async function cliMain(opts = {}) {
  const result = await main(opts)
  const stdout = opts.stdout || defaultStdout
  stdout(result.markdown)
  if (result.wrote) {
    const stderr = opts.stderr || defaultStderr
    stderr("wrote " + result.path)
  }
  return result
}

runCli(import.meta.url, cliMain)

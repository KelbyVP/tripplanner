/**
 * Dated Phase A depth 2 content manifest.
 *
 *   node tools/content-manifest.mjs
 *   node tools/content-manifest.mjs --write --date 2026-08-21
 *
 * Read-only. Requires TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD.
 * Refuses :8090. Does not write to PocketBase.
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

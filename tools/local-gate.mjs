/**
 * Fast structural checks plus cross-platform server verification on non-Windows hosts.
 */
import { spawnSync } from "node:child_process"
import { existsSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath, pathToFileURL } from "node:url"

export const structuralTests = [
  "host/tests/schema/source_encoding.test.js",
  "host/tests/schema/hook_entry_shape.test.js",
  "host/tests/reminders/pr3_wire.test.js",
  "host/tests/reminders/fcm_copy.test.js",
  "host/tests/schema/date_home.test.js",
]

const root = join(dirname(fileURLToPath(import.meta.url)), "..")

export function main(argv = process.argv) {
  const runServer = argv.includes("--server") || (argv.includes("--with-skips") && process.platform !== "win32")
  const missing = structuralTests.filter((rel) => !existsSync(join(root, rel)))
  if (missing.length) {
    console.error("FAIL  structural test missing: " + missing.join(", "))
    process.exit(1)
  }
  const run = spawnSync(process.execPath, ["--test", ...structuralTests], {
    cwd: root,
    stdio: "inherit",
  })
  if (run.status !== 0) process.exit(run.status == null ? 1 : run.status)
  if (runServer) {
    const srv = spawnSync(process.execPath, ["host/tools/verify-server.mjs"], {
      cwd: root,
      stdio: "inherit",
    })
    if (srv.status !== 0) process.exit(srv.status == null ? 1 : srv.status)
  }
  process.exit(0)
}

function invokedDirectly() {
  const arg = process.argv[1]
  if (!arg) return false
  return import.meta.url === pathToFileURL(arg).href
}

if (invokedDirectly()) main()

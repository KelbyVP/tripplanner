/**
 * Structural checks that do not need PocketBase, MSVC, or Qt.
 * tools/local-gate.ps1 runs this, then the full suites on Windows.
 */
import { spawnSync } from "node:child_process"
import { existsSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath, pathToFileURL } from "node:url"

export const structuralTests = [
  "host/tests/docs/state_truth.test.js",
  "host/tests/docs/phase4_capture.test.js",
  "host/tests/schema/source_encoding.test.js",
  "host/tests/schema/hook_entry_shape.test.js",
  "host/tests/tools/test_list.test.js",
  "host/tests/reminders/pr3_wire.test.js",
  "host/tests/reminders/fcm_copy.test.js",
  "host/tests/schema/date_home.test.js",
  "host/tests/tools/local_gate.test.js",
  "host/tests/schema/cmake_targets.test.js",
]

const root = join(dirname(fileURLToPath(import.meta.url)), "..")

export function main(argv = process.argv) {
  const withSkips = argv.includes("--with-skips")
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
  if (withSkips) {
    console.log(
      "SKIP tools/verify.ps1: this host is not running the Windows gate. The server suite starts pocketbase.exe 0.39.5 under Windows PowerShell 5.1 via tools/verify.ps1."
    )
    console.log(
      "SKIP tools/verify-ui.ps1: this host has no MSVC and Qt kit. The client suite is tools/verify-ui.ps1 on the house PC."
    )
  }
  process.exit(0)
}

function invokedDirectly() {
  const arg = process.argv[1]
  if (!arg) return false
  return import.meta.url === pathToFileURL(arg).href
}

if (invokedDirectly()) main()

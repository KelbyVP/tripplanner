/**
 * One command, Windows and Linux: node tools/enable-githooks.mjs
 * Sets core.hooksPath to .githooks. Does not look up bash on PATH.
 */
import { execFileSync } from "node:child_process"
import { chmodSync } from "node:fs"
import { join } from "node:path"

const root = execFileSync("git", ["rev-parse", "--show-toplevel"], {
  encoding: "utf8",
}).trim()
execFileSync("git", ["config", "core.hooksPath", ".githooks"], { cwd: root })
chmodSync(join(root, ".githooks", "pre-push"), 0o755)
console.log("core.hooksPath=.githooks")

/**
 * Node's realpathSync keeps an 8.3 segment when that is the path it was
 * given (RUNNER~1 on the GitHub runner) and returns the long name when
 * PowerShell already expanded it. GetFullPath expands both to one path.
 */
import { spawnSync } from "node:child_process"

export function winFullPath(p) {
  const lit = "'" + String(p).replace(/'/g, "''") + "'"
  const r = spawnSync(
    "powershell.exe",
    ["-NoProfile", "-NonInteractive", "-Command", "[System.IO.Path]::GetFullPath(" + lit + ")"],
    { encoding: "utf8" }
  )
  if (r.status !== 0) {
    throw new Error("GetFullPath failed: " + ((r.stderr || "") + (r.stdout || "")).trim())
  }
  return (r.stdout || "").trim()
}

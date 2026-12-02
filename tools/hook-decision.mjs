import { readFileSync } from "node:fs"

export function allow() {
  process.stdout.write("{}")
  process.exit(0)
}

export function deny(reason) {
  process.stdout.write(
    JSON.stringify({
      hookSpecificOutput: {
        hookEventName: "PreToolUse",
        permissionDecision: "deny",
        permissionDecisionReason: reason,
      },
    })
  )
  process.exit(0)
}

export function readPayload() {
  let raw = ""
  try {
    raw = readFileSync(0, "utf8")
  } catch {
    allow()
  }
  try {
    return JSON.parse(raw)
  } catch {
    allow()
  }
}

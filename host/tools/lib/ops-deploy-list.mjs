/**
 * Parsers behind the production hook deploy guard.
 *
 * The ops script's copy list is hand-written PowerShell; the hook graph is
 * JavaScript on disk. This module reads both as text so
 * tests/tools/ops_file_list.test.js can hold one to the other. It lives under
 * host/tools/ rather than inside the test so its own parsing is measured by the
 * coverage floor, and so a regression fixture can drive it against a directory
 * that is not host/pb_hooks.
 *
 * Read-only. Nothing here touches production.
 */
import { existsSync, readFileSync } from "node:fs"
import { join } from "node:path"

/**
 * Drop PowerShell line comments.
 *
 * `# "reminders_util.js",` is how someone disables one copy during an ops
 * debug. PowerShell skips the line, so the file never arrives; a parser that
 * reads the quoted name anyway calls the file shipped and stays green while
 * the destination loses a load-time dependency. Hook filenames carry no `#`,
 * so stripping to end of line cannot eat a name.
 */
export function stripPsComments(text) {
  return text.replace(/#.*$/gm, "")
}

/** Body of `$name = @( ... )`, counting nested parentheses. */
export function arrayBlock(text, name) {
  const re = new RegExp("\\$" + name + "\\s*=\\s*@\\(")
  const m = re.exec(text)
  if (!m) return ""
  const open = m.index + m[0].length - 1
  let depth = 0
  for (let i = open; i < text.length; i++) {
    if (text[i] === "(") depth++
    else if (text[i] === ")") {
      depth--
      if (depth === 0) return text.slice(open + 1, i)
    }
  }
  return ""
}

/** Double-quoted names in a block. */
export function quotedNames(block) {
  return [...block.matchAll(/"([^"]+)"/g)].map((m) => m[1])
}

/** Strip block and line comments so a commented-out require is not walked. */
export function stripJsComments(body) {
  return body.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*/g, "")
}

/** Balanced-parenthesis argument text of every `name(...)` call in `body`. */
export function callArgs(body, name) {
  const out = []
  const re = new RegExp("\\b" + name + "\\s*\\(", "g")
  let m
  while ((m = re.exec(body))) {
    const open = m.index + m[0].length - 1
    let depth = 0
    for (let i = open; i < body.length; i++) {
      if (body[i] === "(") depth++
      else if (body[i] === ")") {
        depth--
        if (depth === 0) {
          out.push(body.slice(open + 1, i))
          break
        }
      }
    }
  }
  return out
}

/** Quoted `.js` literals in a stretch of source. */
const JS_LITERAL = /[`"']([^`"']*\.js)[`"']/g

/**
 * Module paths a body names, split by how strongly it names them.
 *
 * `required` are literals inside a `require(...)` call - a name that must
 * resolve, or PocketBase refuses to boot. `mentioned` is every other quoted
 * `.js` literal in the body, whatever syntax carries it.
 *
 * The walk deliberately does not key on recognized callee names. Hooks reach
 * their libraries through a local shim, and only some shims are
 * `function NAME(` declarations: `const hookRequire = (name) => ...`,
 * `var hookRequire = function (name)` and `module.exports.load = function`
 * all miss that regex, so a wired half that pulls in five libraries read as a
 * leaf and its libraries were never demanded of the deploy list. Scanning the
 * whole body over-approximates instead, which is the fail-safe direction: a
 * spurious match can only demand an extra file in the copy list, never hide
 * one. A mentioned name that resolves to no file on disk is dropped rather
 * than reported missing.
 */
export function moduleRefs(body) {
  const required = []
  for (const arg of callArgs(body, "require")) {
    for (const q of arg.matchAll(JS_LITERAL)) required.push(q[1])
  }
  const mentioned = []
  for (const q of body.matchAll(JS_LITERAL)) {
    if (!required.includes(q[1])) mentioned.push(q[1])
  }
  return { required, mentioned }
}

/** Normalize a require target to a path under the hooks directory. */
export function resolveRef(ref, dir, hooksDir) {
  let rel = ref
  if (rel.startsWith("${__hooks}/")) rel = rel.slice("${__hooks}/".length)
  else if (rel.startsWith("/")) rel = rel.slice(1) // `__hooks + "/name.js"`
  else rel = dir ? dir + "/" + rel : rel
  const out = []
  for (const part of rel.split("/")) {
    if (part === "." || part === "") continue
    if (part === "..") out.pop()
    else out.push(part)
  }
  const path = out.join("/")
  // A bare name inside a subdirectory resolves at the hooks root when the
  // sibling does not exist - the same fallback the JSVM makes via __hooks.
  if (dir && !existsSync(join(hooksDir, path))) {
    const bare = ref.replace(/^\.\//, "")
    if (!bare.includes("/") && existsSync(join(hooksDir, bare))) return bare
  }
  return path
}

/**
 * Every hook file reachable from a set of seed modules, transitively.
 *
 * `missing` collects only refs seen inside a literal `require(...)` call - a
 * name that must resolve or the destination refuses to boot.
 */
export function requireClosure(seeds, hooksDir) {
  const seen = new Set()
  const queue = seeds.map((n) => ({ name: n, hard: true }))
  const missing = []
  while (queue.length) {
    const { name, hard } = queue.shift()
    if (seen.has(name)) continue
    const file = join(hooksDir, name)
    if (!existsSync(file)) {
      if (hard) {
        seen.add(name)
        missing.push(name)
      }
      continue
    }
    seen.add(name)
    const dir = name.includes("/") ? name.slice(0, name.lastIndexOf("/")) : ""
    const body = stripJsComments(readFileSync(file, "utf8"))
    const refs = moduleRefs(body)
    for (const ref of refs.required) {
      queue.push({ name: resolveRef(ref, dir, hooksDir), hard: true })
    }
    for (const ref of refs.mentioned) {
      queue.push({ name: resolveRef(ref, dir, hooksDir), hard: false })
    }
  }
  return { reached: [...seen].sort(), missing }
}

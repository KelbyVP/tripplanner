/**
 * Static census of every comparator in pb_hooks/ and tools/.
 *
 * Support module for tests/schema/comparator_fields.test.js. Not a test file.
 *
 * WHAT THIS IS FOR
 * ----------------
 * `tools/export-caption-bundle-lib.mjs` sorts caption rows on `updated` and
 * `created`. The `captions` collection had neither field, because `define()`
 * added no autodate and only the stray `1786677406_updated_artworks.js`
 * migration (now retired by `012_autodate.js`) ever added one. Every comparison
 * tied, the stale row won, and the regenerated caption was marked superseded.
 * No test caught it, because every fixture fabricated the two fields.
 *
 * A comparator that reads a field its collection does not have is the general
 * shape of that defect. This module finds every comparator mechanically so the
 * test can check the fields each one touches against the real schema.
 *
 * HOW IT PARSES
 * -------------
 * There is no JS parser in this repo's dependency tree (only `pocketbase`), and
 * this gate is not worth a new dependency. So this is a hand-rolled lexical
 * scan, deliberately built to fail loudly rather than silently under-report:
 *
 *   - `blankNonCode` replaces comment and string-literal bodies with spaces so
 *     offsets and line numbers stay exact while `.sort(` inside a comment or a
 *     string cannot produce a hit.
 *   - `matchDelimited` walks brackets over the blanked text. If a comparator's
 *     argument list or body does not close, the scan THROWS. It never guesses.
 *   - Every `.sort(` site is reported, including `.sort()` and `.sort(ident)`.
 *     The test requires each one to be classified, so an unparsed shape cannot
 *     slip through as "no fields found".
 *
 * Known limits are stated in the test file's header, not papered over here.
 */

import { readFileSync, readdirSync, statSync } from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"

const HERE = path.dirname(fileURLToPath(import.meta.url))
export const REPO_ROOT = path.resolve(HERE, "..", "..")

/** Trees whose comparators must be classified. */
export function comparatorSourceRoots() {
  return [
    path.join(REPO_ROOT, "host", "pb_hooks"),
    path.join(REPO_ROOT, "tools"),
  ]
}

const SOURCE_EXT = new Set([".js", ".mjs", ".cjs"])

function listSourceFiles(root) {
  const out = []
  const walk = (dir) => {
    let entries
    try {
      entries = readdirSync(dir)
    } catch (err) {
      return
    }
    entries.sort()
    for (const entry of entries) {
      const full = path.join(dir, entry)
      const st = statSync(full)
      if (st.isDirectory()) {
        // pb_data is PocketBase's own runtime tree, never our source.
        if (entry === "pb_data" || entry === "node_modules") continue
        walk(full)
        continue
      }
      if (SOURCE_EXT.has(path.extname(entry))) out.push(full)
    }
  }
  walk(root)
  return out
}

const REGEX_PRECEDERS = new Set([
  "(", ",", "=", ":", "[", "!", "&", "|", "?", "{", "}", ";", "+", "-", "*",
  "%", "~", "^", "<", ">",
])
const REGEX_KEYWORDS = [
  "return", "typeof", "instanceof", "in", "of", "new", "delete", "void", "do",
  "else", "case", "yield", "await",
]

/**
 * Decide whether the `/` at `at` opens a regex literal rather than a division.
 * `tools/artwork-request-lib.mjs:62` is why this exists: `.replace(/"/g, ...)`
 * puts a lone double quote inside a regex, and a blanker that treats it as a
 * string start swallows the rest of the function.
 */
function startsRegex(src, at) {
  let i = at - 1
  while (i >= 0 && /\s/.test(src[i])) i--
  if (i < 0) return true
  const c = src[i]
  if (REGEX_PRECEDERS.has(c)) return true
  if (/[A-Za-z0-9_$]/.test(c)) {
    let j = i
    while (j >= 0 && /[A-Za-z0-9_$]/.test(src[j])) j--
    const word = src.slice(j + 1, i + 1)
    return REGEX_KEYWORDS.includes(word)
  }
  return false
}

/**
 * Replace the interior of comments, string/template literals and regex
 * literals with spaces. Length and every newline are preserved, so byte
 * offsets and line numbers computed on the result are valid for the original
 * text.
 */
export function blankNonCode(src) {
  const out = Array.from(src)
  const blank = (from, to) => {
    for (let i = from; i < to && i < out.length; i++) {
      if (out[i] !== "\n") out[i] = " "
    }
  }
  let i = 0
  const n = src.length
  while (i < n) {
    const c = src[i]
    const next = src[i + 1]
    if (c === "/" && next === "/") {
      let j = i + 2
      while (j < n && src[j] !== "\n") j++
      blank(i, j)
      i = j
      continue
    }
    if (c === "/" && next === "*") {
      let j = i + 2
      while (j < n && !(src[j] === "*" && src[j + 1] === "/")) j++
      j = Math.min(n, j + 2)
      blank(i, j)
      i = j
      continue
    }
    if (c === "/" && startsRegex(src, i)) {
      let j = i + 1
      let inClass = false
      while (j < n) {
        if (src[j] === "\\") {
          j += 2
          continue
        }
        if (src[j] === "\n") break // not a regex after all; bail at EOL
        if (src[j] === "[") inClass = true
        else if (src[j] === "]") inClass = false
        else if (src[j] === "/" && !inClass) break
        j++
      }
      blank(i + 1, j)
      i = Math.min(n, j + 1)
      continue
    }
    if (c === '"' || c === "'" || c === "`") {
      const quote = c
      let j = i + 1
      while (j < n) {
        if (src[j] === "\\") {
          j += 2
          continue
        }
        if (src[j] === quote) break
        if (quote !== "`" && src[j] === "\n") break // unterminated; stop at EOL
        j++
      }
      blank(i + 1, j)
      i = Math.min(n, j + 1)
      continue
    }
    i++
  }
  return out.join("")
}

const OPEN = { "(": ")", "{": "}", "[": "]" }
const CLOSE = { ")": "(", "}": "{", "]": "[" }

/**
 * Given `code` and the index of an opening bracket, return the index of its
 * match. Throws when the bracket never closes -- the scan refuses to guess.
 */
export function matchDelimited(code, openIndex, where) {
  const stack = [code[openIndex]]
  for (let i = openIndex + 1; i < code.length; i++) {
    const c = code[i]
    if (OPEN[c]) {
      stack.push(c)
      continue
    }
    if (CLOSE[c]) {
      if (stack[stack.length - 1] !== CLOSE[c]) {
        throw new Error(
          "comparator_scan: unbalanced '" + c + "' at " + where + " offset " + i
        )
      }
      stack.pop()
      if (stack.length === 0) return i
    }
  }
  throw new Error("comparator_scan: unterminated bracket at " + where)
}

function lineOf(src, offset) {
  let line = 1
  for (let i = 0; i < offset && i < src.length; i++) {
    if (src[i] === "\n") line++
  }
  return line
}

const IDENT = "[A-Za-z_$][A-Za-z0-9_$]*"

/**
 * Split a blanked argument list on top-level commas.
 */
function splitTopLevel(code) {
  const parts = []
  let depth = 0
  let start = 0
  for (let i = 0; i < code.length; i++) {
    const c = code[i]
    if (OPEN[c]) depth++
    else if (CLOSE[c]) depth--
    else if (c === "," && depth === 0) {
      parts.push([start, i])
      start = i + 1
    }
  }
  parts.push([start, code.length])
  return parts
}

/**
 * Parse the first argument of a `.sort(...)` call.
 * Returns { kind, params, bodyStart, bodyEnd }.
 *   kind "function"  -- function (a, b) { ... }
 *   kind "arrow"     -- (a, b) => ... | a => ...
 *   kind "reference" -- an identifier or member expression (e.g. `.sort(cmp)`)
 *   kind "default"   -- `.sort()`, the built-in string ordering
 */
function parseComparatorArg(code, argsStart, argsEnd, where) {
  const inner = code.slice(argsStart + 1, argsEnd)
  if (inner.trim() === "") return { kind: "default", params: [], body: "" }
  const firstSpan = splitTopLevel(inner)[0]
  const absStart = argsStart + 1 + firstSpan[0]
  const absEnd = argsStart + 1 + firstSpan[1]
  const text = code.slice(absStart, absEnd)

  const fnMatch = text.match(new RegExp("^\\s*function\\s*(?:" + IDENT + ")?\\s*\\("))
  if (fnMatch) {
    const parenAt = absStart + fnMatch[0].length - 1
    const parenEnd = matchDelimited(code, parenAt, where)
    const params = paramNames(code.slice(parenAt + 1, parenEnd))
    let braceAt = parenEnd + 1
    while (braceAt < absEnd && code[braceAt] !== "{") braceAt++
    if (code[braceAt] !== "{") {
      throw new Error("comparator_scan: function comparator without a body at " + where)
    }
    const braceEnd = matchDelimited(code, braceAt, where)
    return { kind: "function", params, body: code.slice(braceAt + 1, braceEnd) }
  }

  // Arrow with a parenthesised parameter list.
  const arrowParen = text.match(/^\s*\(/)
  if (arrowParen) {
    const parenAt = absStart + arrowParen[0].length - 1
    const parenEnd = matchDelimited(code, parenAt, where)
    const after = code.slice(parenEnd + 1, absEnd)
    if (/^\s*=>/.test(after)) {
      const params = paramNames(code.slice(parenAt + 1, parenEnd))
      const bodyStart = parenEnd + 1 + after.indexOf("=>") + 2
      return { kind: "arrow", params, body: code.slice(bodyStart, absEnd) }
    }
  }

  // Arrow with a single bare parameter.
  const bare = text.match(new RegExp("^\\s*(" + IDENT + ")\\s*=>"))
  if (bare) {
    const bodyStart = absStart + bare[0].length
    return { kind: "arrow", params: [bare[1]], body: code.slice(bodyStart, absEnd) }
  }

  return { kind: "reference", params: [], body: "", reference: text.trim() }
}

function paramNames(text) {
  return text
    .split(",")
    .map((p) => p.trim())
    .filter((p) => p.length > 0)
    .map((p) => {
      const m = p.match(new RegExp("^(" + IDENT + ")"))
      return m ? m[1] : p
    })
}

/**
 * Every property name read off any comparator parameter, e.g. `a.created`,
 * `b && b.date`, `(a || {}).start`. Optional chaining and bracket access with a
 * string literal are handled; bracket access with a computed key is reported so
 * the test can refuse to classify it silently.
 */
export function propertyReads(body, params) {
  const props = new Set()
  let computed = false
  for (const p of params) {
    const dot = new RegExp("\\b" + p + "\\s*(?:\\?)?\\.\\s*(" + IDENT + ")", "g")
    let m
    while ((m = dot.exec(body)) !== null) props.add(m[1])
    const bracket = new RegExp("\\b" + p + "\\s*(?:\\?\\.)?\\[", "g")
    while (bracket.exec(body) !== null) computed = true
  }
  return { props: [...props].sort(), computed }
}

/**
 * Every named two-parameter function declaration under the given roots, keyed
 * by name, with the property names it reads off each parameter.
 *
 * Two uses. A `.sort(cmpItem)` site is resolved through this automatically.
 * And a comparator that only ever reaches `.sort()` indirectly -- passed into a
 * helper, as `lib.cmpItem` is passed into `packing_stages.pickBest` -- can be
 * named in the test's INDIRECT_COMPARATORS list, so that its field reads are
 * still extracted mechanically rather than transcribed by hand.
 */
export function scanNamedFunctions(roots) {
  const byName = new Map()
  for (const root of roots) {
    for (const full of listSourceFiles(root)) {
      const src = readFileSync(full, "utf8")
      const code = blankNonCode(src)
      const rel = path.relative(REPO_ROOT, full).split(path.sep).join("/")
      const re = new RegExp("\\bfunction\\s+(" + IDENT + ")\\s*\\(", "g")
      let m
      while ((m = re.exec(code)) !== null) {
        const parenAt = m.index + m[0].length - 1
        const where = rel + " function " + m[1]
        const parenEnd = matchDelimited(code, parenAt, where)
        const params = paramNames(code.slice(parenAt + 1, parenEnd))
        let braceAt = parenEnd + 1
        while (braceAt < code.length && /\s/.test(code[braceAt])) braceAt++
        if (code[braceAt] !== "{") continue
        const braceEnd = matchDelimited(code, braceAt, where)
        const body = code.slice(braceAt + 1, braceEnd)
        const reads = propertyReads(body, params)
        const entry = {
          name: m[1],
          file: rel,
          line: lineOf(src, m.index),
          params,
          fields: reads.props,
          computed: reads.computed,
        }
        if (!byName.has(m[1])) byName.set(m[1], [])
        byName.get(m[1]).push(entry)
        re.lastIndex = braceEnd
      }
    }
  }
  return byName
}

/**
 * Census of every `.sort(` call site under the given roots.
 * Each entry:
 *   { file, index, line, kind, params, fields, computed, reference }
 * `index` is the ordinal of the site within its file and is the stable key the
 * test binds against; `line` is for the failure message only.
 */
export function scanComparators(roots) {
  const named = scanNamedFunctions(roots)
  const sites = []
  for (const root of roots) {
    for (const full of listSourceFiles(root)) {
      const src = readFileSync(full, "utf8")
      const code = blankNonCode(src)
      const rel = path.relative(REPO_ROOT, full).split(path.sep).join("/")
      const re = /\.sort\s*\(/g
      let m
      let index = 0
      while ((m = re.exec(code)) !== null) {
        const argsStart = m.index + m[0].length - 1
        const where = rel + " offset " + m.index
        const argsEnd = matchDelimited(code, argsStart, where)
        const parsed = parseComparatorArg(code, argsStart, argsEnd, where)
        let reads = propertyReads(parsed.body, parsed.params)
        let params = parsed.params
        let resolvedFrom = ""

        // `.sort(cmpItem)` / `.sort(lib.cmpItem)`: follow the name to its
        // declaration so the field reads are still extracted, not lost.
        if (parsed.kind === "reference") {
          const tail = (parsed.reference || "").split(".").pop().trim()
          const candidates = (named.get(tail) || []).filter((c) => c.params.length === 2)
          const distinct = new Set(candidates.map((c) => c.fields.join(",")))
          if (candidates.length > 0 && distinct.size > 1) {
            throw new Error(
              "comparator_scan: '" + tail + "' at " + where +
                " resolves to several declarations that read different fields; " +
                "disambiguate before this gate can check it"
            )
          }
          if (candidates.length > 0) {
            reads = { props: candidates[0].fields, computed: candidates[0].computed }
            params = candidates[0].params
            resolvedFrom = candidates[0].file + ":" + candidates[0].line
          }
        }

        sites.push({
          file: rel,
          index,
          line: lineOf(src, m.index),
          kind: parsed.kind,
          params,
          fields: reads.props,
          computed: reads.computed,
          reference: parsed.reference || "",
          resolvedFrom,
        })
        index++
        re.lastIndex = argsEnd
      }
    }
  }
  return sites
}

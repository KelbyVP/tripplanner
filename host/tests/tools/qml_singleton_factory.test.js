/**
 * A QML singleton that has a static create() must not also be default
 * constructible.
 *
 * WHY THIS EXISTS
 * ---------------
 * Qt's singletonConstructionMode() checks is_default_constructible before it
 * looks for a factory, so a class with `explicit X(QObject *parent = nullptr)`
 * and a static create() is built by the engine with `new X`, and create() -
 * the one qmlSingleton() caches and the C++ side reaches - is never called.
 * Prepare and LuggageCalc then held two calculators, the screen showed 3.5 kg
 * while the weigh-in held 33.5 kg, and SessionInstall never fired for the QML
 * copy. Dropping the default argument makes the engine call create().
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const skip = new Set(["_work", "node_modules", ".git", "build", "docs", "vendor"])

function headers(dir, out = []) {
  for (const name of readdirSync(dir)) {
    if (skip.has(name)) continue
    const full = join(dir, name)
    const info = statSync(full)
    if (info.isDirectory()) headers(full, out)
    else if (name.endsWith(".h")) out.push(full)
  }
  return out
}

function cppFiles(dir, out = []) {
  for (const name of readdirSync(dir)) {
    if (skip.has(name)) continue
    const full = join(dir, name)
    if (statSync(full).isDirectory()) cppFiles(full, out)
    else if (name.endsWith(".cpp")) out.push(full)
  }
  return out
}

function splitParams(list) {
  const parts = []
  let depth = 0
  let cur = ""
  for (const ch of list) {
    if ("(<{[".includes(ch)) depth++
    if (")>}]".includes(ch)) depth--
    if (ch === "," && depth === 0) {
      parts.push(cur)
      cur = ""
    } else cur += ch
  }
  if (cur.trim()) parts.push(cur)
  return parts
}

function singletonsWithFactory() {
  const found = []
  for (const file of ["client", "features", "host", "app", "kit"].flatMap((d) => headers(join(root, d)))) {
    const text = readFileSync(file, "utf8")
    let at = text.indexOf("QML_SINGLETON")
    while (at >= 0) {
      const before = text.slice(0, at)
      const decl = [...before.matchAll(/class\s+(?:\w+\s+)?(\w+)\s*(?:final\s*)?:\s*public\s+\w+/g)].pop()
      if (decl && /static\s+[\w:<>\s*]*\*\s*create\s*\(\s*QQmlEngine/.test(text.slice(at))) {
        found.push({ file, name: decl[1], text })
      }
      at = text.indexOf("QML_SINGLETON", at + 1)
    }
  }
  return found
}

describe("QML singletons with a factory", () => {
  const singletons = singletonsWithFactory()

  it("finds the singletons it is meant to police", () => {
    assert.ok(singletons.length >= 20, `only ${singletons.length} found`)
    const names = singletons.map((s) => s.name)
    for (const name of ["PrepareViewModel", "LuggageBalanceCalculator", "MoneyViewModel", "UpdateViewModel"])
      assert.ok(names.includes(name), `${name} is not seen as a singleton`)
  })

  it("never parents the cached instance to the engine", () => {
    // qmlSingleton caches one instance for every engine. A child of the first
    // engine is deleted with it, and the next engine gets a dangling pointer.
    const bad = []
    const sources = ["client", "features", "host", "app", "kit"].flatMap((d) => cppFiles(join(root, d)))
    for (const file of sources) {
      const text = readFileSync(file, "utf8")
      for (const m of text.matchAll(/qmlSingleton<[^>]+>\(\s*engine\s*,[\s\S]{0,400}?new\s+\w+\(\s*engine\b/g))
        bad.push(`${file.replace(root, "")}: ${m[0].split("\n").pop().trim()}`)
    }
    assert.deepEqual(bad, [], `singletons parented to the engine:\n${bad.join("\n")}`)
  })
  it("has no constructor the engine could call instead of create()", () => {
    const bad = []
    for (const { file, name, text } of singletons) {
      const ctor = new RegExp(`(?:explicit\\s+)?(?<![\\w~])${name}\\s*\\(([^;{]*?)\\)\\s*(?:;|:|\\{)`, "g")
      for (const m of text.matchAll(ctor)) {
        const params = splitParams(m[1])
        if (params.length && /^\s*(const\s+)?\w+\s*&&?\s*\w*\s*$/.test(params[0]) && params.length === 1 && m[1].includes(name))
          continue // copy or move constructor
        const callableEmpty = params.every((p) => p.includes("="))
        if (callableEmpty) bad.push(`${file.replace(root, "")}: ${name}(${m[1].trim()})`)
      }
    }
    assert.deepEqual(bad, [], `default-constructible QML singletons:\n${bad.join("\n")}`)
  })
})

/**
 * Coverage discovery and threshold enforcement shared by verify-server.mjs
 * and unit tests without importing verify-server.mjs's live CLI bootstrap.
 */
import fs from "node:fs"
import path from "node:path"

export const DEFAULT_MIN_LINE_COV = 99
export const DEFAULT_MIN_BRANCH_COV = 94
export const COVERAGE_EXCLUDES = [
  "host/tests/**",
  "node_modules/**",
  "host/tools/artwork-providers/comfy-http.mjs",
  "host/tools/comfy-lifecycle.mjs",
  "host/tools/provider-ollama-http.mjs",
]
export const STRICT_PER_FILE = [
  "packing_lib.js",
  "packing_helpers.js",
  "packing_stages.js",
  "packing_attributes.js",
  "packing_climate.js",
  "packing_ncl_stub.js",
  "packing_validate.js",
  "collection_rules.js",
  "after_write_lib.js",
]

export function orderStrings(items) {
  const arr = Array.from(items, (x) => String(x))
  for (let i = 1; i < arr.length; i++) {
    const cur = arr[i]
    let j = i - 1
    while (j >= 0 && arr[j] > cur) {
      arr[j + 1] = arr[j]
      j--
    }
    arr[j + 1] = cur
  }
  return arr
}

export function discoverCoverageIncludes(repoDir) {
  const exactExcludes = new Set(COVERAGE_EXCLUDES.filter((e) => !e.includes("*")))
  const found = []
  function walk(absDir, exts) {
    for (const entry of fs.readdirSync(absDir, { withFileTypes: true })) {
      const full = path.join(absDir, entry.name)
      if (entry.isDirectory()) walk(full, exts)
      else if (exts.some((ext) => entry.name.endsWith(ext))) {
        const rel = path.relative(repoDir, full).split(path.sep).join("/")
        if (!exactExcludes.has(rel)) found.push(rel)
      }
    }
  }
  walk(path.join(repoDir, "host", "pb_hooks"), [".js"])
  walk(path.join(repoDir, "host", "tools"), [".mjs", ".cjs"])
  return orderStrings(new Set(found))
}

export function evaluateCoverageReport(
  combinedTap,
  branchReport,
  minLine = DEFAULT_MIN_LINE_COV,
  minBranch = DEFAULT_MIN_BRANCH_COV
) {
  const allMatch = /^#\s*all files\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|/m.exec(combinedTap)
  if (!allMatch) {
    throw new Error("could not parse coverage 'all files' row (fail closed)")
  }
  const lineCov = Number(allMatch[1])
  if (!branchReport || typeof branchReport.branch !== "number" || !Array.isArray(branchReport.files)) {
    throw new Error("could not measure deterministic branch coverage (fail closed)")
  }
  const branchCov = branchReport.branch
  const byFile = new Map(branchReport.files.map((f) => [f.path, f]))

  if (lineCov < minLine || branchCov < minBranch) {
    const offenders = []
    for (const line of String(combinedTap).split(/\r?\n/)) {
      const m = /^#\s*(\S+\.(?:js|mjs|cjs))\s*\|\s*([0-9.]+)\s*\|/.exec(line)
      if (m && Number(m[2]) < minLine) offenders.push(`${m[1]} line ${m[2]}`)
    }
    for (const [p, f] of byFile.entries()) {
      if (f.branch < minBranch) offenders.push(`${p} branch ${f.display}`)
    }
    throw new Error(
      `coverage below floor: line ${lineCov}/${minLine} branch ${branchReport.display}/${minBranch} (${offenders.join(", ")})`
    )
  }

  for (const leaf of STRICT_PER_FILE) {
    const escaped = leaf.replace(/\./g, "\\.")
    const re = new RegExp(`^#\\s*(\\S*${escaped})\\s*\\|\\s*([0-9.]+)\\s*\\|`, "m")
    const m = re.exec(combinedTap)
    const fBranch = [...byFile.values()].find(
      (f) => f.path === leaf || f.path.endsWith("/" + leaf)
    )
    if (!m || !fBranch) {
      throw new Error(`could not parse ${leaf} coverage row (fail closed)`)
    }
    if (Number(m[2]) < minLine || fBranch.branch < minBranch) {
      throw new Error(
        `${leaf} coverage below floor: line ${m[2]}/${minLine} branch ${fBranch.display}/${minBranch}`
      )
    }
  }
  return { lineCov, branchCov, branchDisplay: branchReport.display }
}

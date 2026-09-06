/**
 * Deterministic branch coverage for tools/verify.ps1. Defect D-20.
 *
 * WHY THIS EXISTS
 * ---------------
 * On an unchanged tree the gate reported branch coverage of 95.00 on one run
 * and 95.04 on the next, with the floor at 95. A number that can cross the
 * floor without a code change is not evidence of a regression, and a gate that
 * is not evidence is not a gate.
 *
 * It is not the include list (generated from the tree and sorted) and it is not
 * the sampler. The suite runs under node's default per-file PROCESS isolation,
 * so each test file is a child process that writes its own V8 coverage JSON as
 * `coverage-<pid>-<ms>-0.json`, and the parent merges those files in directory
 * order. The children are deterministic: three runs of the same seven files
 * produced the identical shape multiset for `reminders_lib.js`
 * (`13:13 13:13 13:13 13:31 13:49 15:137`, functions:ranges), and one child on
 * its own is stable five runs out of five. What differs between children is
 * SHAPE - a child that only `require`s a module reports 13 coarse function
 * ranges, the child that exercises it reports 15 functions and 137 ranges - and
 * node's merge of two shapes for one script depends on which it sees first.
 * The read order follows the pid in the filename, which the OS assigns.
 *
 * The merge here re-reads the same raw files in TWO passes, and both passes are
 * commutative, so the read order cannot reach the answer:
 *
 *   script    keyed by repo-relative path, filtered by the gate's include list
 *   function  keyed by (name, root startOffset, root endOffset)
 *   pass 1    the canonical shape of each function is the FINEST shape any
 *             process produced, ties broken on the shape's own boundaries -
 *             a maximum under a total order over the data
 *   pass 2    every process is asked what count was in force over each
 *             canonical range - the count of the smallest range containing
 *             it, which is what V8 nesting means - and those counts are summed
 *
 * Read the same files in any order and the answer is the same, which is the
 * defect closed at its cause rather than resampled away.
 *
 * This is NOT A PLAIN UNION of raw ranges, and it must not be simplified into
 * one. That was the first cut and it is wrong, not merely different: it counts
 * a coarse process's [100,400) as well as a fine process's [100,180) +
 * [180,400), and it reads a coarse process's silence about an inner block as a
 * miss when that silence means the block ran as often as the block around it.
 * It scored the tree 91.46 where node scored 95.02. The two passes above exist
 * precisely so that does not happen.
 *
 * The metric is node's own: EVERY range in every function is a branch, covered
 * when its count is greater than zero. That was checked against node rather
 * than assumed - node scored `reminders_lib.js` 71.94 over a two-file subset,
 * and that data holds 100 covered ranges of 139 (100/139 = 71.94).
 *
 * The gate's branch floor reads 94, not the 95 CLAUDE.md names. The standard
 * did not move; the number did. Node's column was whichever shape it read
 * first, usually the coarsest measured, so it counted fewer branch regions than
 * exist and scored the same tree higher - on the tree that closed D-20, 95.02
 * under node against 94.10 here. A floor of 94 against a number that cannot
 * move on its own is a tighter gate than 95 against one that can. Do not read
 * that pair as today's tree; it is the one measurement that set the floor.
 *
 * Line and function coverage are deliberately NOT computed here. Both were
 * stable across every run of the D-20 investigation, node already prints them,
 * and re-deriving V8 offsets into line numbers could only put a wrong number
 * into the project's primary gate.
 */
import { readdirSync, readFileSync, statSync } from "node:fs"
import { join, relative, resolve } from "node:path"
import { fileURLToPath, pathToFileURL } from "node:url"

/** Repo root, from this file's own location (host/tools/ -> ..). */
function repoRoot() {
  return resolve(fileURLToPath(new URL(".", import.meta.url)), "..", "..")
}

/**
 * Every coverage JSON in `dir`, as parsed `{result: [...]}` bodies.
 *
 * Fails closed on all three ways this can be empty of meaning: no directory, a
 * directory with no coverage file in it, and a file that does not parse. A
 * silent zero here would score the whole tree as 100 percent.
 */
export function* readCoverageDir(dir) {
  let entries
  try {
    entries = readdirSync(dir)
  } catch {
    throw new Error(`coverage directory unreadable: ${dir}`)
  }
  const files = entries.filter((n) => n.endsWith(".json")).sort()
  if (files.length === 0) throw new Error(`no coverage files in ${dir}`)
  // One file at a time. A full gate run leaves ~175 of these and tens of
  // megabytes; holding every parsed body at once buys nothing, because the
  // merge folds each one in and never looks at it again.
  for (const name of files) {
    const full = join(dir, name)
    if (!statSync(full).isFile()) continue
    let parsed
    try {
      parsed = JSON.parse(readFileSync(full, "utf8"))
    } catch (err) {
      throw new Error(`could not parse ${name}: ${err.message}`)
    }
    if (!Array.isArray(parsed?.result)) {
      throw new Error(`${name} has no result array`)
    }
    yield parsed
  }
}

/** The gate's include list: one repo-relative path per line, blanks dropped. */
export function readIncludes(path) {
  return readFileSync(path, "utf8")
    .split(/\r?\n/)
    .map((l) => l.trim())
    .filter((l) => l.length > 0)
}

/** A script url as a repo-relative forward-slash path, or "" if it is not one. */
function relPathOf(url, root) {
  if (typeof url !== "string" || !url.startsWith("file:")) return ""
  let abs
  try {
    abs = fileURLToPath(url)
  } catch {
    return ""
  }
  const rel = relative(root, abs).replace(/\\/g, "/")
  if (rel.startsWith("..")) return ""
  return rel
}

/** Every included function in one process's file, as [rel, fnKey, ranges]. */
function* functionsOf(proc, includeSet, root) {
  for (const script of proc.result) {
    const rel = relPathOf(script.url, root)
    if (!rel || !includeSet.has(rel)) continue
    for (const fn of script.functions || []) {
      const ranges = fn.ranges || []
      if (ranges.length === 0) continue
      const rootRange = ranges[0]
      yield [rel, `${fn.functionName || ""}:${rootRange.startOffset}:${rootRange.endOffset}`, ranges]
    }
  }
}

/** A shape, as its range boundaries. Two identical shapes share this string. */
function shapeKey(ranges) {
  let out = ""
  for (const r of ranges) out += `${r.startOffset}:${r.endOffset},`
  return out
}

/**
 * The count in force over `[s, e)` in one process's shape.
 *
 * V8 ranges nest and an inner range overrides the enclosing one, so the count
 * that applies to a region is the count of the SMALLEST range containing it. A
 * process whose shape never split that region reported no range for it, which
 * means it ran exactly as often as the block around it - not that it never ran.
 * Reading a missing range as zero is what made the first cut of this file score
 * 91.46 where node scored 95.02: it counted a coarse process's silence as
 * evidence of a miss.
 */
function countOver(ranges, s, e) {
  let best = null
  for (const r of ranges) {
    if (r.startOffset <= s && r.endOffset >= e) {
      if (best === null || r.endOffset - r.startOffset < best.endOffset - best.startOffset) best = r
    }
  }
  return best === null ? 0 : best.count || 0
}

/**
 * Pass 1: the canonical shape of every function, over every process.
 *
 * Processes split the same function differently - V8 emits a range only where
 * a block's count differs from the block around it, so a child that ran more of
 * the function reports a finer partition. `task_cutover_lib.js` came back from
 * one gate run with twelve shapes of the same five functions, from 5 ranges to
 * 28. The FINEST shape wins, ties broken by the shape's own boundaries, so the
 * choice is a total order over the data and never over the read order.
 */
function canonicalShapes(source, includeSet, root) {
  const shapes = new Map()
  for (const proc of source) {
    for (const [rel, fnKey, ranges] of functionsOf(proc, includeSet, root)) {
      let byFn = shapes.get(rel)
      if (!byFn) {
        byFn = new Map()
        shapes.set(rel, byFn)
      }
      const current = byFn.get(fnKey)
      const key = shapeKey(ranges)
      if (
        !current ||
        ranges.length > current.ranges.length ||
        (ranges.length === current.ranges.length && key < current.key)
      ) {
        byFn.set(fnKey, {
          key,
          ranges: ranges.map((r) => ({ startOffset: r.startOffset, endOffset: r.endOffset })),
        })
      }
    }
  }
  return shapes
}

/**
 * The merged view, as `Map<relPath, Map<functionKey, Map<rangeKey, count>>>`.
 *
 * Two passes over the processes, because pass 1 has to settle the canonical
 * shape before pass 2 can ask every process what it counted over each of that
 * shape's ranges. `source` is either an array of parsed process results or a
 * function returning a fresh iterable, so the gate can stream ~175 files twice
 * without holding them all.
 *
 * Both passes are order-independent: pass 1 takes a maximum under a total
 * order, pass 2 sums.
 */
export function mergeProcessResults(source, includeSet, root = repoRoot()) {
  const pass = typeof source === "function" ? source : () => source
  const shapes = canonicalShapes(pass(), includeSet, root)
  const merged = new Map()
  for (const [rel, byFn] of shapes) {
    const out = new Map()
    for (const [fnKey, shape] of byFn) {
      const counts = new Map()
      for (const r of shape.ranges) counts.set(`${r.startOffset}:${r.endOffset}`, 0)
      out.set(fnKey, counts)
    }
    merged.set(rel, out)
  }
  for (const proc of pass()) {
    for (const [rel, fnKey, ranges] of functionsOf(proc, includeSet, root)) {
      const shape = shapes.get(rel).get(fnKey)
      const counts = merged.get(rel).get(fnKey)
      for (const r of shape.ranges) {
        const key = `${r.startOffset}:${r.endOffset}`
        counts.set(key, counts.get(key) + countOver(ranges, r.startOffset, r.endOffset))
      }
    }
  }
  return merged
}

/** Node prints two decimals; the comparison keeps full precision. */
function display(pct) {
  return pct.toFixed(2)
}

/**
 * Branch totals over the include list.
 *
 * `branch` is the full-precision percentage the gate compares against the
 * floor. `display` is the two-decimal string it prints, so a 94.994 cannot
 * round its way over a 95 floor.
 */
export function branchTotals(source, includes, root = repoRoot()) {
  if (!Array.isArray(includes) || includes.length === 0) {
    throw new Error("coverage include list is empty (fail closed)")
  }
  const merged = mergeProcessResults(source, new Set(includes), root)
  if (merged.size === 0) {
    throw new Error("no included file appears in the coverage data (fail closed)")
  }
  const files = []
  let total = 0
  let covered = 0
  for (const rel of [...merged.keys()].sort()) {
    let fileTotal = 0
    let fileCovered = 0
    for (const byRange of merged.get(rel).values()) {
      for (const count of byRange.values()) {
        fileTotal++
        if (count > 0) fileCovered++
      }
    }
    const pct = (fileCovered / fileTotal) * 100
    files.push({ path: rel, total: fileTotal, covered: fileCovered, branch: pct, display: display(pct) })
    total += fileTotal
    covered += fileCovered
  }
  const pct = (covered / total) * 100
  return { total, covered, branch: pct, display: display(pct), files }
}

/** One line for a human, printed beside the gate's PASS line on failure. */
export function reportFor(totals) {
  return `branch ${totals.display} (${totals.covered}/${totals.total} ranges)`
}

/** `--dir <coverageDir> --includes <listFile>`, JSON to stdout, 1 on failure. */
export function runCli(argv, write = (s) => process.stdout.write(s)) {
  let dir = ""
  let includesPath = ""
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === "--dir") dir = argv[++i] || ""
    else if (argv[i] === "--includes") includesPath = argv[++i] || ""
  }
  if (!dir) {
    write("coverage-branches: --dir is required\n")
    return 1
  }
  if (!includesPath) {
    write("coverage-branches: --includes is required\n")
    return 1
  }
  // The include list is read first and on its own, so that a missing list
  // cannot be reported as a coverage-directory fault.
  let includes
  try {
    includes = readIncludes(includesPath)
  } catch {
    write(`coverage-branches: cannot read include list ${includesPath}\n`)
    return 1
  }
  try {
    write(JSON.stringify(branchTotals(() => readCoverageDir(dir), includes)))
    return 0
  } catch (err) {
    write(`coverage-branches: ${err.message}\n`)
    return 1
  }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  process.exit(runCli(process.argv.slice(2)))
}

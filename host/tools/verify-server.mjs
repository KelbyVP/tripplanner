/**
 * Cross-platform pure-Node server verification gate for TripPlanner.
 *
 * Works identically on Linux, macOS, and Windows with zero PowerShell required:
 *   1. Downloads & SHA-256 verifies PocketBase 0.39.5 into an executable workspace
 *      cache (_work/pb-cache by default, avoiding /tmp noexec mounts), upserts a
 *      temp superuser, boots on a free 127.0.0.1 port against host/pb_migrations and
 *      host/pb_hooks, waits for /api/health, and fails closed on any JSVM hook error.
 *   2. Runs host/tools/seed-escape-deadlines.mjs --dry-run.
 *   3. Runs all host/tools/sync-*.mjs pack-twin and vendor checks.
 *   4. Runs jscpd zero-duplication check on host/pb_hooks and host/tools.
 *   5. Dynamically discovers all host/tests/<area>/*.test.js + kit/tests/comfy_client.test.js,
 *      runs them sequentially against the live PocketBase instance, and verifies
 *      every non-T5 collection carries non-empty API rules on /api/collections.
 */
import { spawn } from "node:child_process"
import crypto from "node:crypto"
import fs from "node:fs"
import { createRequire } from "node:module"
import net from "node:net"
import path from "node:path"
import { fileURLToPath, pathToFileURL } from "node:url"
import zlib from "node:zlib"
import { branchTotals, readCoverageDir } from "./coverage-branches.mjs"
import {
  COVERAGE_EXCLUDES,
  DEFAULT_MIN_BRANCH_COV,
  DEFAULT_MIN_LINE_COV,
  discoverCoverageIncludes,
  evaluateCoverageReport,
  orderStrings,
} from "./lib/verify-coverage-lib.mjs"

export {
  COVERAGE_EXCLUDES,
  DEFAULT_MIN_BRANCH_COV,
  DEFAULT_MIN_LINE_COV,
  discoverCoverageIncludes,
  evaluateCoverageReport,
}

export const PB_VERSION = "0.39.5"
export const USER_AGENT =
  "Mozilla/5.0 (compatible; Google-Agent; +https://developers.google.com/crawling/docs/crawlers-fetchers/google-agent)"

export const PB_RELEASES = {
  linux_amd64: {
    zip: "pocketbase_0.39.5_linux_amd64.zip",
    exe: "pocketbase",
    sha256: "be407d824bcc41468b99051f356fbba9af7f0efd9b46c168482ae25296e799c7",
  },
  linux_arm64: {
    zip: "pocketbase_0.39.5_linux_arm64.zip",
    exe: "pocketbase",
    sha256: "83b79cae15452673c83269d1676eb41f90cf42854c00b0ea53d33c5e3290d10d",
  },
  darwin_arm64: {
    zip: "pocketbase_0.39.5_darwin_arm64.zip",
    exe: "pocketbase",
    sha256: "c28f6a59dc51c1073688f2ec14e386f9e00a62c5c203c37c20376cc0eaff3a10",
  },
  darwin_amd64: {
    zip: "pocketbase_0.39.5_darwin_amd64.zip",
    exe: "pocketbase",
    sha256: "a0a3115ec1ca95b92019b9ba6dd801d1a5b00139cb1a9c2766e8084fda08d0b8",
  },
  windows_amd64: {
    zip: "pocketbase_0.39.5_windows_amd64.zip",
    exe: "pocketbase.exe",
    sha256: "2da1b17debb29c969765cf60cbd466b32f4d425d551396354da6bf3997de2a02",
  },
  windows_arm64: {
    zip: "pocketbase_0.39.5_windows_arm64.zip",
    exe: "pocketbase.exe",
    sha256: "e96e84dc4040e1b95fb426b8de10707f22d737da43de5cfddcd832ae92b80e49",
  },
}

const here = path.dirname(fileURLToPath(import.meta.url))
const root = path.resolve(here, "..", "..")
const require = createRequire(import.meta.url)

export function resolvePlatformKey(platform = process.platform, arch = process.arch) {
  const osPart =
    platform === "win32" ? "windows" : platform === "darwin" ? "darwin" : platform === "linux" ? "linux" : ""
  const archPart = arch === "x64" ? "amd64" : arch === "arm64" ? "arm64" : ""
  const key = osPart && archPart ? `${osPart}_${archPart}` : ""
  if (!key || !PB_RELEASES[key]) {
    throw new Error(`unsupported platform/arch for PocketBase ${PB_VERSION}: ${platform}/${arch}`)
  }
  return key
}

export function extractZipEntry(zipBuf, wantedLeaf) {
  const minEocd = 22
  if (zipBuf.length < minEocd) throw new Error("invalid zip: shorter than EOCD")
  const floor = Math.max(0, zipBuf.length - 65557)
  let eocd = -1
  for (let i = zipBuf.length - minEocd; i >= floor; i--) {
    if (zipBuf.readUInt32LE(i) === 0x06054b50) {
      eocd = i
      break
    }
  }
  if (eocd < 0) throw new Error("invalid zip: EOCD not found")
  const total = zipBuf.readUInt16LE(eocd + 10)
  let pos = zipBuf.readUInt32LE(eocd + 16)
  for (let idx = 0; idx < total; idx++) {
    if (pos + 46 > zipBuf.length || zipBuf.readUInt32LE(pos) !== 0x02014b50) {
      throw new Error("invalid zip: corrupt Central Directory entry")
    }
    const method = zipBuf.readUInt16LE(pos + 10)
    const compSize = zipBuf.readUInt32LE(pos + 20)
    const uncompSize = zipBuf.readUInt32LE(pos + 24)
    const nameLen = zipBuf.readUInt16LE(pos + 28)
    const extraLen = zipBuf.readUInt16LE(pos + 30)
    const commentLen = zipBuf.readUInt16LE(pos + 32)
    const lfhOffset = zipBuf.readUInt32LE(pos + 42)
    const rawName = zipBuf.subarray(pos + 46, pos + 46 + nameLen).toString("utf8")
    pos += 46 + nameLen + extraLen + commentLen
    if (path.posix.basename(rawName.replace(/\\/g, "/")) !== wantedLeaf) continue
    const lfhNameLen = zipBuf.readUInt16LE(lfhOffset + 26)
    const lfhExtraLen = zipBuf.readUInt16LE(lfhOffset + 28)
    const dataStart = lfhOffset + 30 + lfhNameLen + lfhExtraLen
    const compSlice = zipBuf.subarray(dataStart, dataStart + compSize)
    const out = method === 0 ? Buffer.from(compSlice) : zlib.inflateRawSync(compSlice)
    if (out.length !== uncompSize) {
      throw new Error(`zip size mismatch for ${rawName}: expected ${uncompSize}, got ${out.length}`)
    }
    return out
  }
  throw new Error(`${wantedLeaf} missing from PocketBase ${PB_VERSION} archive`)
}

export async function ensurePocketBaseBinary() {
  const key = resolvePlatformKey()
  const rel = PB_RELEASES[key]
  const cacheRoot = process.env.TP_PB_CACHE_DIR || path.join(root, "_work", "pb-cache")
  const targetDir = path.join(cacheRoot, PB_VERSION, key)
  const exePath = path.join(targetDir, rel.exe)
  if (fs.existsSync(exePath) && fs.statSync(exePath).size > 0) {
    if (process.platform !== "win32") fs.chmodSync(exePath, 0o755)
    return exePath
  }
  fs.mkdirSync(targetDir, { recursive: true })
  const url = `https://github.com/pocketbase/pocketbase/releases/download/v${PB_VERSION}/${rel.zip}`
  console.log(`Downloading PocketBase ${PB_VERSION} (${key})...`)
  const resp = await fetch(url, { headers: { "User-Agent": USER_AGENT }, redirect: "follow" })
  if (!resp.ok) throw new Error(`PocketBase download failed: HTTP ${resp.status}`)
  const zipBuf = Buffer.from(await resp.arrayBuffer())
  const gotSha = crypto.createHash("sha256").update(zipBuf).digest("hex")
  if (gotSha !== rel.sha256) {
    throw new Error(`PocketBase sha256 mismatch: want ${rel.sha256}, got ${gotSha}`)
  }
  const exeBytes = extractZipEntry(zipBuf, rel.exe)
  const partPath = `${exePath}.part-${process.pid}`
  fs.writeFileSync(partPath, exeBytes)
  if (process.platform !== "win32") fs.chmodSync(partPath, 0o755)
  fs.renameSync(partPath, exePath)
  return exePath
}

export function scanHookLoadErrors(...streams) {
  const hits = []
  for (const text of streams) {
    if (!text) continue
    const lines = String(text).split(/\r?\n/)
    for (let i = 0; i < lines.length; i++) {
      if (!/failed to execute\s+\S+/i.test(lines[i])) continue
      let msg = lines[i].trim()
      let j = i + 1
      while (j < lines.length && /^\s*-\s/.test(lines[j])) {
        msg += " " + lines[j].trim()
        j++
      }
      hits.push(msg)
      i = j - 1
    }
  }
  return hits
}

function runCommand(cmd, args, opts = {}) {
  return new Promise((resolve, reject) => {
    const child = spawn(cmd, args, {
      cwd: opts.cwd || root,
      env: opts.env || process.env,
      stdio: ["ignore", "pipe", "pipe"],
      windowsHide: true,
    })
    const out = []
    const err = []
    child.stdout.on("data", (c) => {
      out.push(c)
      if (opts.stream) process.stdout.write(c)
    })
    child.stderr.on("data", (c) => {
      err.push(c)
      if (opts.stream) process.stderr.write(c)
    })
    child.on("error", reject)
    child.on("close", (code) =>
      resolve({
        code: code == null ? 1 : code,
        stdout: Buffer.concat(out).toString("utf8"),
        stderr: Buffer.concat(err).toString("utf8"),
      })
    )
  })
}

export function discoverSyncScripts(repoDir = root) {
  const toolsDir = path.join(repoDir, "host", "tools")
  const names = fs
    .readdirSync(toolsDir)
    .filter((n) => n.startsWith("sync-") && n.endsWith(".mjs") && n !== "sync-pack-twin.mjs")
  return orderStrings(names).map((n) => `host/tools/${n}`)
}

export function discoverTestFiles(repoDir = root) {
  const found = []
  function walk(absDir) {
    for (const entry of fs.readdirSync(absDir, { withFileTypes: true })) {
      const full = path.join(absDir, entry.name)
      if (entry.isDirectory()) walk(full)
      else if (entry.isFile() && entry.name.endsWith(".test.js")) {
        found.push(path.relative(repoDir, full).split(path.sep).join("/"))
      }
    }
  }
  walk(path.join(repoDir, "host", "tests"))
  const kitTest = "kit/tests/comfy_client.test.js"
  if (fs.existsSync(path.join(repoDir, kitTest))) found.push(kitTest)
  return orderStrings(new Set(found))
}

async function stopPocketBase(pbProc) {
  if (!pbProc || pbProc.exitCode !== null || pbProc.signalCode !== null) return
  await new Promise((resolve) => {
    let done = false
    const finish = () => {
      if (!done) {
        done = true
        resolve()
      }
    }
    pbProc.once("close", finish)
    try {
      pbProc.kill("SIGTERM")
    } catch {
      finish()
      return
    }
    setTimeout(() => {
      if (!done) {
        try {
          pbProc.kill("SIGKILL")
        } catch {}
      }
      setTimeout(finish, 250)
    }, 3000)
  })
}

async function auditCollectionRules(baseUrl, adminEmail, adminPassword) {
  const rulesMod = require(path.join(root, "host", "pb_hooks", "collection_rules.js"))
  const authResp = await fetch(`${baseUrl}/api/collections/_superusers/auth-with-password`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ identity: adminEmail, password: adminPassword }),
  })
  if (!authResp.ok) throw new Error(`superuser auth failed: HTTP ${authResp.status}`)
  const { token } = await authResp.json()
  const colResp = await fetch(`${baseUrl}/api/collections?perPage=200`, {
    headers: { Authorization: token },
  })
  if (!colResp.ok) throw new Error(`collections list failed: HTTP ${colResp.status}`)
  const { items } = await colResp.json()
  const appCols = items.filter((c) => !String(c.name).startsWith("_") && c.type !== "view")
  const openHits = []
  for (const col of appCols) {
    for (const k of ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]) {
      if (col[k] === "") openHits.push(`${col.name}.${k}`)
    }
    if (col.name === "users") continue
    const tmpl = rulesMod.TEMPLATE_OF[col.name]
    if (!tmpl) throw new Error(`collection ${col.name} has no TEMPLATE_OF entry`)
    if (tmpl === "T5") continue
    const hasRule = [col.listRule, col.viewRule, col.createRule, col.updateRule, col.deleteRule].some(
      (r) => r !== null && String(r).trim().length > 0
    )
    if (!hasRule) throw new Error(`non-T5 collection ${col.name} (${tmpl}) has all-null API rules`)
  }
  if (openHits.length > 0) {
    throw new Error(`collections with public empty-string rules: ${openHits.join(", ")}`)
  }
  return appCols.length
}

/**
 * A free loopback TCP port: bind 127.0.0.1:0, read the assigned port, release
 * it. Same approach as Get-FreeLoopbackPort in host/tools/pb-local.ps1.
 */
export function getFreeLoopbackPort() {
  return new Promise((resolve, reject) => {
    const srv = net.createServer()
    srv.unref()
    srv.on("error", reject)
    srv.listen(0, "127.0.0.1", () => {
      const { port } = srv.address()
      srv.close(() => resolve(port))
    })
  })
}

export async function runVerifyServer() {
  // No fixed default port. A fixed 18091 collided with the PowerShell gate's
  // old fixed port, and that gate used to stop whatever held it. Each run
  // takes a free loopback port instead. TP_VERIFY_PORT still pins one.
  const port = process.env.TP_VERIFY_PORT
    ? Number(process.env.TP_VERIFY_PORT)
    : await getFreeLoopbackPort()
  const adminEmail = "admin@tripplanner.test"
  const adminPassword = "AdminPass-TripPlanner-01!"
  const baseUrl = `http://127.0.0.1:${port}`
  const pbExe = await ensurePocketBaseBinary()

  const tmpRoot = path.join(root, "_verify")
  fs.mkdirSync(tmpRoot, { recursive: true })
  const dataDir = fs.mkdtempSync(path.join(tmpRoot, "pb_data_"))
  let pbProc = null

  try {
    const up = await runCommand(pbExe, [
      "superuser",
      "upsert",
      adminEmail,
      adminPassword,
      "--dir",
      dataDir,
    ])
    if (up.code !== 0) {
      throw new Error(`PocketBase superuser upsert failed:\n${up.stdout}\n${up.stderr}`)
    }

    const pbLogs = []
    pbProc = spawn(
      pbExe,
      [
        "serve",
        "--dir",
        dataDir,
        "--hooksDir",
        path.join(root, "host", "pb_hooks"),
        "--migrationsDir",
        path.join(root, "host", "pb_migrations"),
        "--http",
        `127.0.0.1:${port}`,
      ],
      { cwd: root, stdio: ["ignore", "pipe", "pipe"], windowsHide: true }
    )
    pbProc.stdout.on("data", (c) => pbLogs.push(c.toString("utf8")))
    pbProc.stderr.on("data", (c) => pbLogs.push(c.toString("utf8")))

    let healthy = false
    for (let i = 0; i < 60; i++) {
      await new Promise((r) => setTimeout(r, 250))
      if (pbProc.exitCode !== null) {
        throw new Error(`PocketBase exited early (${pbProc.exitCode}):\n${pbLogs.join("")}`)
      }
      try {
        const h = await fetch(`${baseUrl}/api/health`)
        if (h.status === 200) {
          healthy = true
          break
        }
      } catch {}
    }
    if (!healthy) throw new Error(`PocketBase did not become healthy on ${baseUrl}`)

    const hookErrors = scanHookLoadErrors(pbLogs.join(""))
    if (hookErrors.length > 0) {
      throw new Error(`JSVM hook load failure: ${hookErrors.join(" | ")}`)
    }

    const dry = await runCommand(process.execPath, [
      "host/tools/seed-escape-deadlines.mjs",
      "--dry-run",
    ])
    if (dry.code !== 0) throw new Error(`seed-escape-deadlines --dry-run failed:\n${dry.stderr}`)
    console.log("PASS  seed-escape-deadlines --dry-run")

    const twins = discoverSyncScripts(root)
    for (const script of twins) {
      const r = await runCommand(process.execPath, [script])
      if (r.code !== 0) throw new Error(`pack twin failed (${script}):\n${r.stdout}\n${r.stderr}`)
    }
    console.log(`PASS  pack-twin checks (${twins.length}/${twins.length})`)

    const jscpdCli = path.join(root, "node_modules", "jscpd", "run-jscpd.js")
    const dup = await runCommand(process.execPath, [
      jscpdCli,
      "--min-lines",
      "20",
      "--threshold",
      "0",
      "--silent",
      "--ignore",
      "**/pb_hooks/*_pack.js",
      "host/pb_hooks",
      "host/tools",
    ])
    if (dup.code !== 0) throw new Error(`jscpd duplication gate failed:\n${dup.stdout}\n${dup.stderr}`)
    console.log("PASS  jscpd duplication gate (0 clones)")

    const testFiles = discoverTestFiles(root)
    const covIncludes = discoverCoverageIncludes(root)
    const covRaw = path.join(dataDir, "v8-coverage")
    fs.mkdirSync(covRaw, { recursive: true })
    const testEnv = {
      ...process.env,
      TP_URL: baseUrl,
      TP_ADMIN_EMAIL: adminEmail,
      TP_ADMIN_PASSWORD: adminPassword,
      NODE_V8_COVERAGE: covRaw,
    }
    const covArgs = [
      "--experimental-test-coverage",
      ...covIncludes.map((inc) => `--test-coverage-include=${inc}`),
      ...COVERAGE_EXCLUDES.map((exc) => `--test-coverage-exclude=${exc}`),
    ]
    const tr = await runCommand(
      process.execPath,
      ["--test", "--test-reporter=tap", "--test-concurrency=1", ...covArgs, ...testFiles],
      { env: testEnv }
    )
    const combined = `${tr.stdout}\n${tr.stderr}`
    const passM = /^#\s*pass\s+(\d+)\s*$/m.exec(combined)
    const failM = /^#\s*fail\s+(\d+)\s*$/m.exec(combined)
    const skipM = /^#\s*skipped\s+(\d+)\s*$/m.exec(combined)
    const testsM = /^#\s*tests\s+(\d+)\s*$/m.exec(combined)
    if (!passM || !failM || !testsM) {
      console.error(combined)
      throw new Error("could not parse node:test TAP summary")
    }
    const passCount = Number(passM[1])
    const failCount = Number(failM[1])
    const skipCount = skipM ? Number(skipM[1]) : 0
    const totalCount = Number(testsM[1])
    if (tr.code !== 0 || failCount !== 0 || passCount + skipCount !== totalCount) {
      const firstNotOk = /^not ok \d+ - ([^\r\n]+)/m.exec(combined)
      console.error(firstNotOk ? firstNotOk[0] : combined.slice(-4000))
      throw new Error(
        `node:test failed (pass=${passCount} skip=${skipCount} fail=${failCount} total=${totalCount} exit=${tr.code})`
      )
    }

    const branchReport = branchTotals(() => readCoverageDir(covRaw), covIncludes, root)
    const covSummary = evaluateCoverageReport(combined, branchReport)
    const ruledCols = await auditCollectionRules(baseUrl, adminEmail, adminPassword)
    const migCount = fs
      .readdirSync(path.join(root, "host", "pb_migrations"))
      .filter((f) => f.endsWith(".js")).length
    console.log(
      `PASS  verify-server  migrations ${migCount}/${migCount}  collections ${ruledCols}/${ruledCols} ruled  files ${testFiles.length}  tests ${passCount} passed (${skipCount} skipped, 0 failed)  coverage line ${covSummary.lineCov} branch ${covSummary.branchDisplay}  clones 0`
    )
  } finally {
    await stopPocketBase(pbProc)
    fs.rmSync(dataDir, { recursive: true, force: true })
  }
}

const isMain = process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href
if (isMain) {
  runVerifyServer().catch((err) => {
    console.error("FAIL  " + (err && err.message ? err.message : String(err)))
    process.exit(1)
  })
}

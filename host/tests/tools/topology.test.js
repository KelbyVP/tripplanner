/**
 * House deployment topology has one home: host/tools/topology.json.
 * Ops scripts and the PocketBase bootstrap read it. Nothing connects to
 * production just because the file names the host.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  adminEnv,
  healthTrackerUrl,
  loadTopology,
  PRODUCTION_URL_MARKER,
  productionPbData,
  productionUrl,
} from "../../tools/lib/pb-connect.mjs"

const root = repoRoot()
const tools = join(root, "host/tools")

function filesUnder(dir) {
  const out = []
  for (const name of readdirSync(dir)) {
    const abs = join(dir, name)
    if (statSync(abs).isDirectory()) out.push(...filesUnder(abs))
    else out.push(abs)
  }
  return out
}

describe("house topology", () => {
  it("names the production host, ports, and data directory (expected)", () => {
    const t = loadTopology()
    assert.equal(t.host_name, "SERVER-2019")
    assert.equal(t.tailscale_ip, "100.102.12.105")
    assert.equal(t.tripplanner_port, 8091)
    assert.equal(t.health_tracker_port, 8090)
    assert.equal(t.repo_root, "Z:\\Dad\\Coding\\TripPlanner")
    assert.equal(t.pb_dir, "pb")
    assert.equal(t.loopback, "127.0.0.1")
    assert.equal(productionUrl(t), "http://100.102.12.105:8091")
    assert.equal(healthTrackerUrl(t), "http://127.0.0.1:8090")
    assert.equal(productionPbData(t), "Z:\\Dad\\Coding\\TripPlanner\\pb\\pb_data")
    assert.equal(PRODUCTION_URL_MARKER, t.tailscale_ip)
  })

  it("does not connect when TP_URL is unset (error)", () => {
    const got = adminEnv({})
    assert.equal(got.ok, false)
    assert.equal(got.error, "TP_URL required")
  })

  it("keeps the address out of every other tool file (boundary)", () => {
    const banned = [
      /100\.102\.12\.105/,
      /SERVER-2019/,
      /Dad[/\\]+Coding[/\\]+TripPlanner/,
      /\b8090\b/,
      /\b8091\b/,
    ]
    const offenders = []
    for (const abs of filesUnder(tools)) {
      if (abs.endsWith("topology.json")) continue
      const text = readFileSync(abs, "utf8")
      for (const re of banned) {
        if (re.test(text)) offenders.push(abs.slice(root.length + 1) + " " + re)
      }
    }
    assert.deepEqual(offenders, [])
  })

  it("the deliver script names the firebase path it tests (expected)", () => {
    const src = readFileSync(join(tools, "register-deliver-task.ps1"), "utf8")
    assert.match(src, /\$firebase = Join-Path \$root "host\\firebase-service-account\.json"/)
    assert.match(src, /Test-Path -LiteralPath \$firebase/)
    assert.match(src, /missing firebase-service-account\.json at \$firebase/)
    assert.doesNotMatch(src, /under \$root\\pb/)
    assert.match(src, /Register-TripPlannerTask/)
    assert.doesNotMatch(src, /Register-ScheduledTask/)
  })

  it("the worker registrar is three files behind one entry script (expected)", () => {
    const entry = readFileSync(join(tools, "register-asset-worker.ps1"), "utf8")
    for (const name of ["worker-provision.ps1", "worker-files.ps1", "worker-task.ps1"]) {
      assert.match(entry, new RegExp(name.replace(".", "\\.")))
      const body = readFileSync(join(tools, name), "utf8")
      assert.equal(/[^\x00-\x7F]/.test(body), false, name + " is not ASCII")
    }
    assert.match(entry, /Register-TripPlannerTask/)
    assert.doesNotMatch(entry, /Register-ScheduledTask/)
    const ops = readFileSync(join(tools, "ops-common.ps1"), "utf8")
    assert.match(ops, /function Protect-TripPlannerBytes/)
    assert.match(ops, /function Protect-TripPlannerText/)
    assert.match(ops, /\$pbRoot "tools"/)
    assert.match(ops, /function Register-TripPlannerTask/)
    assert.match(ops, /function Get-TripPlannerFieldNames/)
    assert.match(ops, /function Get-TripPlannerPushTokenAudit/)
    assert.match(ops, /function Show-TripPlannerHealth/)
    const connect = ops.slice(
      ops.indexOf("function Connect-TripPlannerOps"),
      ops.indexOf("function Get-TripPlannerFieldNames")
    )
    assert.doesNotMatch(connect, /Write-Host/)
    assert.equal(/[^\x00-\x7F]/.test(ops), false, "ops-common.ps1 is not ASCII")
  })
})

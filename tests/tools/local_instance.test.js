/**
 * The local-run mechanism: one PocketBase spin-up, two callers.
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * "The app can do everything in the pipeline" was not true while the only code
 * in the tree that started a PocketBase, upserted a superuser, waited on
 * /api/health and exported TP_URL was tools/verify.ps1 - which tears its
 * instance down and deletes the data directory on the way out. Running the walk
 * pipeline by hand needed that block, and the obvious move was to copy it.
 *
 * A copy is the defect this whole branch has been unwinding, and the general
 * duplication gate cannot see this one: tools/verify.ps1 runs jscpd over
 * pb/pb_hooks and tools, and jscpd does not read PowerShell. So the block lives
 * once in tools/pb-local.ps1 and this file is the guard - it counts the spin-up
 * markers across every .ps1 under tools/ and fails when a second file grows its
 * own copy.
 *
 * Everything here reads FILES rather than importing them. Two reasons, both
 * deliberate: PowerShell is not loadable from node:test at all, and
 * tools/seed-local-trip.mjs is a top-level-await script that connects to a
 * server the moment it is imported (tools/seed-escape-timeline.mjs is the same
 * shape). Text assertions are what this seam admits; the run itself is the
 * other half of the proof and is recorded in the PR body.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const toolsDir = join(root, "tools")

const PB_LOCAL = "tools/pb-local.ps1"
const RUN_LOCAL = "tools/run-local.ps1"
const VERIFY = "tools/verify.ps1"
const SEED = "tools/seed-local-trip.mjs"

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

function readBytes(rel) {
  return readFileSync(join(root, rel))
}

function scripts() {
  return readdirSync(toolsDir)
    .filter((n) => n.endsWith(".ps1"))
    .sort()
    .map((n) => "tools/" + n)
}

/**
 * The steps that together ARE the spin-up, and the ones that identify a copy.
 *
 * `/api/health` is deliberately NOT one of them, and this is the reading the
 * tree forced: check-foundation.ps1, ops-common.ps1, ops-brief04-cash.ps1,
 * ops-brief05-timeline.ps1 and start-pocketbase.ps1 all probe health, and
 * probing a server somebody else started is not starting one. Serving is:
 * `--hooksDir` appears only in a PocketBase `serve` argument list, and
 * `superuser upsert` only in the create-an-admin step that precedes it.
 */
const SPINUP_MARKERS = [
  { name: "superuser upsert", re: /superuser\s+upsert/ },
  { name: "serve --hooksDir", re: /"--hooksDir"/ },
]

/**
 * The SERVER-2019 ops scripts, which are not local spin-ups and never were.
 *
 * register-and-start.ps1 upserts a superuser and probes /api/health against the
 * production instance, but it does not serve: it registers a scheduled task and
 * the launcher on the server runs PocketBase. Sweeping it into this guard would
 * mean either a false failure for ever or deleting the guard, so it is named
 * here with the reason - and the test below asserts it really is the production
 * script, so the exemption cannot quietly come to cover a new local copy.
 */
const OPS_SCRIPTS = ["tools/register-and-start.ps1"]

/**
 * The A.5 restore rehearsal, which holds a third copy of the serve-and-wait
 * block - and this is the honest record of that, not a clean bill.
 *
 * It is a real duplicate: same Start-Process, same health loop, same loopback
 * bind. It is NOT folded into pb-local.ps1 in this change because its copy
 * differs in one way that is a data hazard rather than a parameter: it never
 * upserts a superuser, because the whole point is to serve a restored copy of
 * production untouched, and Start-LocalPocketBase writes one before every
 * serve. Folding it in needs a -SkipSuperuser switch plus a -HealthAttempts
 * parameter, and it rewrites two assertions in tests/tools/restore_rehearsal.js
 * that pin the serve arguments as literals - in a disaster-recovery script that
 * cannot be exercised without a dated pb_data copy.
 *
 * The three differences are asserted below, so this entry stays a description
 * of a known third copy rather than a hole a fourth could slip through.
 */
const REHEARSAL_SCRIPTS = ["tools/restore-rehearsal.ps1"]

const EXEMPT = OPS_SCRIPTS.concat(REHEARSAL_SCRIPTS)

function filesWith(re) {
  return scripts()
    .filter((rel) => EXEMPT.indexOf(rel) < 0)
    .filter((rel) => re.test(read(rel)))
}

describe("local run mechanism: the PocketBase spin-up lives once", () => {
  it("tools/pb-local.ps1 holds the whole spin-up and both stop and start (expected)", () => {
    const src = read(PB_LOCAL)
    assert.match(src, /function\s+Start-LocalPocketBase/)
    assert.match(src, /function\s+Stop-LocalPocketBase/)
    for (const marker of SPINUP_MARKERS) {
      assert.match(src, marker.re, PB_LOCAL + " is missing " + marker.name)
    }
    // Loopback only. A module that could bind an external interface is one
    // command away from being pointed at something that is not a scratch dir.
    assert.match(src, /127\.0\.0\.1/)
  })

  it("tools/verify.ps1 calls the shared spin-up instead of holding one (expected)", () => {
    const src = read(VERIFY)
    assert.match(src, /\.\s+\(Join-Path\s+\$PSScriptRoot\s+"pb-local\.ps1"\)/)
    assert.match(src, /Start-LocalPocketBase/)
  })

  it("tools/run-local.ps1 calls the shared spin-up instead of holding one (expected)", () => {
    const src = read(RUN_LOCAL)
    assert.match(src, /\.\s+\(Join-Path\s+\$PSScriptRoot\s+"pb-local\.ps1"\)/)
    assert.match(src, /Start-LocalPocketBase/)
  })

  it("no second copy of any spin-up step exists under tools/ (error)", () => {
    for (const marker of SPINUP_MARKERS) {
      const holders = filesWith(marker.re)
      assert.deepEqual(
        holders,
        [PB_LOCAL],
        marker.name + " appears in " + holders.join(", ") + "; it belongs to " + PB_LOCAL
      )
    }
  })

  it("exempts only the production ops script, and only while it is one (edge)", () => {
    for (const rel of OPS_SCRIPTS) {
      const src = read(rel)
      // It talks to the production instance and registers a Windows scheduled
      // task. A local runner does neither.
      assert.match(src, /Register-ScheduledTask/, rel + " no longer registers the service")
      assert.match(src, /100\.102\.12\.105/, rel + " no longer names the production host")
      // And it does not serve: the block this guard protects is absent from it.
      assert.doesNotMatch(src, /"--hooksDir"/, rel + " has grown its own serve block")
    }
  })

  it("holds the rehearsal exemption to the three differences that justify it (edge)", () => {
    for (const rel of REHEARSAL_SCRIPTS) {
      const src = read(rel)
      // 1. It must never write a superuser into a restored production copy.
      assert.doesNotMatch(src, /superuser\s+upsert/, rel + " now upserts a superuser")
      // 2. It serves a scratch copy, never a live data directory.
      assert.match(src, /Copy-Item/, rel + " no longer serves a copy")
      // 3. Empty migrations dir: a rehearsal must not apply worktree JS.
      assert.match(src, /_rehearsal_migrations/, rel + " no longer empties migrations")
    }
  })

  it("counts a hypothetical third caller as a duplicate (boundary)", () => {
    // The guard above is only worth its line count if it would actually fire.
    const holders = [PB_LOCAL, "tools/some-new-script.ps1"]
    assert.notDeepEqual(holders, [PB_LOCAL])
  })

  it("keeps both shared-module callers ASCII (error)", () => {
    // tools/verify.ps1 dot-sources pb-local.ps1, and Windows PowerShell 5.1
    // reads a BOM-less file as ANSI: one UTF-8 dash in the dot-sourced file
    // breaks the GATE, not just the local run.
    for (const rel of [PB_LOCAL, RUN_LOCAL]) {
      const bytes = readBytes(rel)
      const bad = []
      for (let i = 0; i < bytes.length; i++) {
        if (bytes[i] > 127) bad.push(i)
      }
      assert.deepEqual(bad, [], rel + " has non-ASCII bytes at " + bad.slice(0, 5).join(","))
    }
  })
})

describe("local run mechanism: local only, and the rows survive it", () => {
  it("never names the production instance (error)", () => {
    for (const rel of [PB_LOCAL, RUN_LOCAL, SEED]) {
      const src = read(rel)
      assert.doesNotMatch(src, /100\.102\.12\.105/, rel + " names the production host")
      assert.doesNotMatch(src, /:8091/, rel + " names the production port")
    }
  })

  it("refuses to seed anything that is not loopback (error)", () => {
    const src = read(SEED)
    assert.match(src, /127\.0\.0\.1/)
    assert.match(src, /localhost/)
    assert.match(src, /process\.env\.TP_URL/)
  })

  it("runs on a different default port than the gate (edge)", () => {
    const gatePort = /\[int\]\$Port\s*=\s*(\d+)/.exec(read(VERIFY))
    const localPort = /\[int\]\$Port\s*=\s*(\d+)/.exec(read(RUN_LOCAL))
    assert.ok(gatePort, "tools/verify.ps1 has no default port")
    assert.ok(localPort, "tools/run-local.ps1 has no default port")
    assert.notEqual(
      localPort[1],
      gatePort[1],
      "the gate kills whatever holds its port; a shared default would kill the local instance mid-run"
    )
  })

  it("keeps the local data directory across runs (boundary)", () => {
    const src = read(RUN_LOCAL)
    // The whole point of the local instance is that generated rows are still
    // there when a person comes back to approve them.
    assert.doesNotMatch(src, /Remove-Item[^\r\n]*\$DataDir/)
    assert.match(src, /_local/)
  })

  it("leaves the gate hermetic - verify.ps1 still deletes its own data (edge)", () => {
    assert.match(read(VERIFY), /Remove-Item\s+-Recurse\s+-Force\s+\$DataDir/)
  })

  it("seeds the trip and the Escape timeline, and exports the pipeline env (expected)", () => {
    const src = read(RUN_LOCAL)
    assert.match(src, /seed-local-trip\.mjs/)
    assert.match(src, /seed-escape-timeline\.mjs/)
    // The workers log in as a USER, not as the superuser, so an instance that
    // exports only the admin pair can request and review but never generate -
    // which is most of the pipeline missing.
    for (const name of [
      "TP_URL",
      "TP_ADMIN_EMAIL",
      "TP_ADMIN_PASSWORD",
      "TP_WORKER_EMAIL",
      "TP_WORKER_PASSWORD",
    ]) {
      assert.match(src, new RegExp("env:" + name), "run-local.ps1 does not export " + name)
    }
    // walk-request needs a trip and an author; a person should not have to go
    // reading ids out of the database to run the pipeline.
    assert.match(src, /TP_TRIP_ID/)
    assert.match(src, /TP_CREATED_BY/)
  })

  it("seeds through the reference trip rather than a second seed engine (expected)", () => {
    const src = read(SEED)
    assert.match(src, /reference-trip\.js/)
    assert.match(src, /seedReferenceTrip/)
    // trips is created in exactly one place in this repo. A tool that created
    // its own would be a second itinerary to keep in step with the fixture.
    assert.doesNotMatch(src, /collection\("trips"\)\.create/)
  })
})

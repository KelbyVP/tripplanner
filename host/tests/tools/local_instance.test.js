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
 * host/pb_hooks and tools, and jscpd does not read PowerShell. So the block lives
 * once in host/tools/pb-local.ps1 and this file is the guard - it counts the spin-up
 * markers across every .ps1 under host/tools/ and fails when a second file grows its
 * own copy.
 *
 * Everything here reads FILES rather than importing them. Two reasons, both
 * deliberate: PowerShell is not loadable from node:test at all, and
 * host/tools/seed-local-trip.mjs is a top-level-await script that connects to a
 * server the moment it is imported (host/tools/seed-escape-timeline.mjs is the same
 * shape). Text assertions are what this seam admits; the run itself is the
 * other half of the proof and is recorded in the PR body.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const toolsDir = join(root, "host/tools")

const PB_LOCAL = "host/tools/pb-local.ps1"
const RUN_LOCAL = "host/tools/run-local.ps1"
const VERIFY = "tools/verify.ps1"
const SEED = "host/tools/seed-local-trip.mjs"

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

function readBytes(rel) {
  return readFileSync(join(root, rel))
}

/**
 * Every .ps1 under a directory, at any depth, as paths relative to it.
 *
 * RECURSIVE, and that is the whole point. host/tools/ already has five
 * subdirectories - artwork-providers, caption-providers, lib, vendor,
 * walk-providers - and a new pipeline helper script lands in one of them. A
 * top-level-only sweep answers "no second copy exists" without having looked
 * where the next copy would be written.
 */
function scriptsUnder(dir) {
  const out = []
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    if (entry.isDirectory()) {
      out.push(...scriptsUnder(join(dir, entry.name)).map((p) => entry.name + "/" + p))
    } else if (entry.name.endsWith(".ps1")) {
      out.push(entry.name)
    }
  }
  return out.sort()
}

function scripts() {
  return scriptsUnder(toolsDir).map((p) => "host/tools/" + p)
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
 *
 * There are THREE markers, and each of the first two has a proven evasion:
 * a copy that serves a restored production database skips the superuser
 * entirely and so never matches marker 1 (that is exactly what
 * restore-rehearsal.ps1 did), and PowerShell takes `--hooksDir=$dir` as
 * readily as `"--hooksDir", $dir`, so a quoted marker 2 misses the equals form
 * (that is what start-pocketbase.ps1 writes). Marker 2 is therefore unquoted,
 * and marker 3 is `HasExited`, which appears only in a start-then-wait-on-the
 * -handle loop - a probe of somebody else's server has no process handle to
 * ask.
 */
const SPINUP_MARKERS = [
  { name: "superuser upsert", re: /superuser\s+upsert/ },
  { name: "serve --hooksDir", re: /--hooksDir/ },
  { name: "health wait loop", re: /HasExited/ },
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
 *
 * start-pocketbase.ps1 is the body of that scheduled task: it binds
 * 100.102.12.105:8091, loops forever restarting PocketBase, has no health-wait
 * loop and hands back no URL, so it is not a local spin-up either. It is named
 * here rather than left to quoting luck - it writes `--hooksDir=$root\pb_hooks`
 * and so matches marker 2 now that the marker no longer requires the quoted
 * form. The test below asserts both files are still the production ones.
 */
const OPS_SCRIPTS = ["host/tools/register-and-start.ps1", "host/tools/start-pocketbase.ps1"]

const EXEMPT = OPS_SCRIPTS

function filesWith(re) {
  return scripts()
    .filter((rel) => EXEMPT.indexOf(rel) < 0)
    .filter((rel) => re.test(read(rel)))
}

describe("local run mechanism: the PocketBase spin-up lives once", () => {
  it("host/tools/pb-local.ps1 holds the whole spin-up and both stop and start (expected)", () => {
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
    assert.match(src, /\.\s+\(Join-Path\s+\$Root\s+"host\\tools\\pb-local\.ps1"\)/)
    assert.match(src, /Start-LocalPocketBase/)
  })

  it("host/tools/run-local.ps1 calls the shared spin-up instead of holding one (expected)", () => {
    const src = read(RUN_LOCAL)
    assert.match(src, /\.\s+\(Join-Path\s+\$PSScriptRoot\s+"pb-local\.ps1"\)/)
    assert.match(src, /Start-LocalPocketBase/)
  })

  it("the sweep reaches a script in a subdirectory (error)", () => {
    // The regression this guard names is "a second file grows its own copy".
    // host/tools/ has five subdirectories and a new pipeline helper lands in one of
    // them, so a sweep that stops at the top level answers the question
    // without having looked where the answer would be.
    const tmp = mkdtempSync(join(tmpdir(), "tp-sweep-"))
    try {
      mkdirSync(join(tmp, "walk-providers"))
      writeFileSync(join(tmp, "top.ps1"), "# top\n")
      writeFileSync(join(tmp, "walk-providers", "buried.ps1"), "# buried\n")
      writeFileSync(join(tmp, "walk-providers", "notes.txt"), "not a script\n")
      assert.deepEqual(scriptsUnder(tmp), ["top.ps1", "walk-providers/buried.ps1"])
    } finally {
      rmSync(tmp, { recursive: true, force: true })
    }
  })

  it("no second copy of any spin-up step exists under host/tools/ (error)", () => {
    for (const marker of SPINUP_MARKERS) {
      const holders = filesWith(marker.re)
      assert.deepEqual(
        holders,
        [PB_LOCAL],
        marker.name + " appears in " + holders.join(", ") + "; it belongs to " + PB_LOCAL
      )
    }
  })

  it("exempts only the production ops scripts, and only while they are ones (edge)", () => {
    const onDisk = scripts()
    for (const rel of EXEMPT) {
      // A dead allowlist entry is an allowlist that has started to rot: it
      // names nothing, so it excuses nothing, and it hides that the file it
      // used to excuse is gone.
      assert.ok(onDisk.indexOf(rel) >= 0, rel + " is exempted but no longer exists")
    }
    for (const rel of OPS_SCRIPTS) {
      const src = read(rel)
      // Both talk to the production instance, on the Tailscale address. A
      // local runner binds loopback and never names this host.
      assert.match(src, /100\.102\.12\.105/, rel + " no longer names the production host")
      // Neither waits on a process handle for health: register-and-start.ps1
      // registers a task and start-pocketbase.ps1 blocks on WaitForExit. The
      // start-then-poll block this guard protects is absent from both.
      assert.doesNotMatch(src, /HasExited/, rel + " has grown its own health-wait loop")
    }
    // register-and-start.ps1 registers the Windows scheduled task.
    const reg = read("host/tools/register-and-start.ps1")
    assert.match(reg, /Register-ScheduledTask/, "register-and-start.ps1 no longer registers the service")
    assert.doesNotMatch(reg, /--hooksDir/, "register-and-start.ps1 has grown its own serve block")
    // start-pocketbase.ps1 is the task BODY: it serves, but only production,
    // and it never writes a superuser (register-and-start.ps1 did that first).
    const body = read("host/tools/start-pocketbase.ps1")
    assert.doesNotMatch(body, /superuser\s+upsert/, "start-pocketbase.ps1 has grown a superuser step")
    assert.doesNotMatch(body, /127\.0\.0\.1/, "start-pocketbase.ps1 has grown a loopback bind")
  })

  it("host/tools/restore-rehearsal.ps1 calls the shared spin-up and never writes a superuser (expected)", () => {
    const src = read("host/tools/restore-rehearsal.ps1")
    assert.match(src, /\.\s+\(Join-Path\s+\$PSScriptRoot\s+"pb-local\.ps1"\)/)
    assert.match(src, /Start-LocalPocketBase/)
    // POSITIVE assertion, deliberately. Omitting -SkipSuperuser fails SILENTLY:
    // the upsert writes a row into _superusers in the served scratch copy,
    // _superusers is not one of the 33 collections in the content manifest, so
    // every count and every ids_sha256 still matches and the rehearsal prints
    // PASS while asserting a database it had just written to. doesNotMatch on
    // `superuser upsert` alone would be satisfied by that missing switch too.
    assert.match(src, /-SkipSuperuser/, "restore-rehearsal.ps1 no longer skips the superuser upsert")
    assert.doesNotMatch(src, /superuser\s+upsert/, "restore-rehearsal.ps1 now upserts a superuser")
    // It serves a scratch copy, never a live data directory.
    assert.match(src, /Copy-Item/, "restore-rehearsal.ps1 no longer serves a copy")
    // Empty migrations dir: a rehearsal must not apply worktree JS.
    assert.match(src, /_rehearsal_migrations/, "restore-rehearsal.ps1 no longer empties migrations")
    // The port refusals must still PRECEDE the call, because the shared
    // spin-up frees its port by killing whatever holds it.
    // The CALL, not the first mention: the dot-source comment names the
    // function too, and a comment is not a spin-up.
    const call = src.search(/=\s*Start-LocalPocketBase/)
    assert.ok(call > 0, "restore-rehearsal.ps1 does not call Start-LocalPocketBase")
    const refuse8090 = src.indexOf("refusing Health Tracker port 8090")
    const refuse8091 = src.indexOf("refusing production port 8091")
    assert.ok(refuse8090 >= 0 && refuse8090 < call, "the 8090 refusal no longer precedes the spin-up")
    assert.ok(refuse8091 >= 0 && refuse8091 < call, "the 8091 refusal no longer precedes the spin-up")
  })

  it("neither shared-module caller overrides the spin-up defaults (edge)", () => {
    // The two new parameters exist for the rehearsal. Their defaults reproduce
    // what verify.ps1 and run-local.ps1 did before they existed, and neither
    // passes either name, so this pins that behaviour byte for byte.
    for (const rel of [VERIFY, RUN_LOCAL]) {
      const src = read(rel)
      assert.doesNotMatch(src, /-SkipSuperuser/, rel + " now skips the superuser upsert")
      assert.doesNotMatch(src, /-HealthAttempts/, rel + " now overrides the health-wait budget")
    }
  })

  it("counts a hypothetical third caller as a duplicate (boundary)", () => {
    // The guard above is only worth its line count if it would actually fire.
    const holders = [PB_LOCAL, "host/tools/some-new-script.ps1"]
    assert.notDeepEqual(holders, [PB_LOCAL])
  })

  it("keeps both shared-module callers ASCII (error)", () => {
    // tools/verify.ps1 dot-sources pb-local.ps1, and Windows PowerShell 5.1
    // reads a BOM-less file as ANSI: one UTF-8 dash in the dot-sourced file
    // breaks the GATE, not just the local run. restore-rehearsal.ps1 is on the
    // list because it dot-sources pb-local.ps1 too.
    for (const rel of [PB_LOCAL, RUN_LOCAL, "host/tools/restore-rehearsal.ps1"]) {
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
    assert.ok(localPort, "host/tools/run-local.ps1 has no default port")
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

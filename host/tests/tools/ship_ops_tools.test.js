/**
 * Tests for ship/complete-v1 workers, provisioners, Cloudflare tunnel config,
 * content manifest capture, ops DPAPI helpers, and CI/gate fixes.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import { connectAdminOrWorker, loadTopology } from "../../tools/lib/pb-connect.mjs"
import {
  eligibleOptionRows,
  hydrateOptionTravelerTags,
  parseIntownWorkerFlags,
} from "../../tools/intown-worker-lib.mjs"
import { runPass as runIntownPass } from "../../tools/intown-worker.mjs"
import {
  defaultTravelersSpec,
  drawUniqueCode,
  parseProvisionArgs,
  provisionTravelers,
  runProvisionCli,
} from "../../tools/provision-travelers.mjs"
import {
  captureProdManifest,
  parseCaptureArgs,
  runCaptureCli,
} from "../../tools/capture-prod-manifest.mjs"
import {
  STRICT_PER_FILE,
  discoverCoverageIncludes,
  evaluateCoverageReport,
} from "../../tools/lib/verify-coverage-lib.mjs"
import { exportAfterQueue, scopeForPass } from "../../tools/artwork-auto-export.mjs"

const root = repoRoot()

describe("topology public endpoint & connectAdminOrWorker", () => {
  it("exposes public_hostname and public_url in topology.json", () => {
    const topo = loadTopology()
    assert.equal(topo.public_hostname, "tripplanner-pb.rock-my-retirement.com")
    assert.equal(topo.public_url, "https://tripplanner-pb.rock-my-retirement.com")
  })

  it("prefers superuser auth when TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD are set, else worker auth", async () => {
    const calls = []
    class FakePb {
      constructor(url) {
        this.url = url
      }
      autoCancellation() {}
      collection(name) {
        return {
          authWithPassword: async (email) => {
            calls.push({ name, email })
          },
        }
      }
    }
    await connectAdminOrWorker(
      {
        TP_URL: "http://127.0.0.1:18091",
        TP_ADMIN_EMAIL: "admin@test",
        TP_ADMIN_PASSWORD: "pw",
        TP_WORKER_EMAIL: "worker@test",
        TP_WORKER_PASSWORD: "pw2",
      },
      FakePb
    )
    await connectAdminOrWorker(
      {
        TP_URL: "http://127.0.0.1:18091",
        TP_WORKER_EMAIL: "worker@test",
        TP_WORKER_PASSWORD: "pw2",
      },
      FakePb
    )
    assert.deepEqual(calls, [
      { name: "_superusers", email: "admin@test" },
      { name: "users", email: "worker@test" },
    ])
  })
})

describe("intown-worker reason skip & intown_interests hydration", () => {
  it("skips options with an existing reason unless --force and loads intown_interests tags", async () => {
    assert.equal(parseIntownWorkerFlags(["--force"]).force, true)
    assert.equal(parseIntownWorkerFlags([]).force, false)

    const rows = [
      { id: "o1", window: "w1", scope: "s1", title: "Already has reason", reason: "Existing reason." },
      { id: "o2", window: "w1", scope: "s1", title: "Needs reason", reason: "   " },
    ]
    assert.deepEqual(
      eligibleOptionRows(rows, false).map((r) => r.id),
      ["o2"]
    )
    assert.deepEqual(
      eligibleOptionRows(rows, true).map((r) => r.id),
      ["o1", "o2"]
    )

    const hydrated = hydrateOptionTravelerTags(
      eligibleOptionRows(rows, false),
      [
        { window: "w1", scope: "s1", interest_tags: ["history", "seafood"] },
        { scope: "s1", interest_tags: ["seafood", "views"] },
      ]
    )
    assert.deepEqual(hydrated[0].traveler_tags, ["history", "seafood", "views"])

    const seenTags = []
    const updates = []
    await runIntownPass(
      { maxOptions: 5, hold: false, force: false },
      {
        id: "fake",
        generate: async (input) => {
          seenTags.push(input.traveler_tags)
          return { reason: "Fresh reason.", word_count: 2, hold: false }
        },
      },
      {
        collection(name) {
          if (name === "intown_options") {
            return {
              getFullList: async () => rows,
              update: async (id, patch) => updates.push({ id, patch }),
            }
          }
          if (name === "intown_interests") {
            return {
              getFullList: async () => [{ window: "w1", interest_tags: ["maritime"] }],
            }
          }
          throw new Error("unexpected " + name)
        },
      },
      { rule: { maxWords: 15, prompt: "Prompt" } }
    )
    assert.equal(updates.length, 1)
    assert.equal(updates[0].id, "o2")
    assert.deepEqual(seenTags, [["maritime"]])
  })
})

describe("provision-travelers.mjs & capture-prod-manifest.mjs", () => {
  it("idempotently provisions users, Scope A, personal home scopes, travelers, and 4-word invites", async () => {
    const flags = parseProvisionArgs(["--scope-label", "Escape Scope A", "--dry-run"])
    assert.equal(flags.scopeLabel, "Escape Scope A")
    assert.equal(flags.dryRun, true)

    const state = { users: [], scopes: [], travelers: [], invites: [] }
    let seq = 1
    const fakePb = {
      collection(name) {
        return {
          getFullList: async () => state[name].slice(),
          create: async (body) => {
            const rec = { id: `${name}_${seq++}`, ...body }
            state[name].push(rec)
            return rec
          },
          update: async (id, patch) => {
            const hit = state[name].find((r) => r.id === id)
            Object.assign(hit, patch)
            return hit
          },
        }
      },
    }

    const spec = [
      { email: "kelby@test", nationality: "", owner: false, editor: false },
      { email: "jill@test", display_name: "Jill", nationality: "US", editor: true },
    ]
    const first = await provisionTravelers({ pb: fakePb, travelersSpec: spec, scopeLabel: "" })
    assert.equal(first.ok, true)
    assert.equal(state.users.length, 2)
    assert.equal(state.travelers.length, 2)
    assert.equal(state.invites.length, 2)
    assert.equal(state.invites[0].code.split("-").length, 4)

    // Second run via specPath & connect seam is 100% idempotent
    const specDir = mkdtempSync(join(tmpdir(), "tp-prov-spec-"))
    const specFile = join(specDir, "travelers.json")
    writeFileSync(specFile, JSON.stringify(spec))
    try {
      const second = await provisionTravelers({
        connect: async () => fakePb,
        specPath: specFile,
        scopeLabel: "Scope A",
      })
      assert.equal(second.ok, true)
      assert.equal(state.users.length, 2)
      assert.equal(state.travelers.length, 2)
      assert.equal(state.invites.length, 2)
      assert.equal(parseProvisionArgs(["--spec", specFile]).specPath, specFile)
    } finally {
      rmSync(specDir, { recursive: true, force: true })
    }

    assert.ok(defaultTravelersSpec().length >= 2)
    assert.throws(
      () => drawUniqueCode(new Set(["acorn-acorn-acorn-acorn"]), () => 0),
      /unique 4-word invite/
    )
    await assert.rejects(
      () => provisionTravelers({ env: { TP_URL: "http://127.0.0.1:8090" } }),
      /Health Tracker/
    )
    const cliOut = []
    const dryRes = await runProvisionCli(["--dry-run", "--scope-label", "Dry Scope"], {
      env: {},
      output: (s) => cliOut.push(s),
    })
    assert.equal(dryRes.dryRun, true)
    assert.match(cliOut.join(""), /Dry Scope/)

    const origWrite = process.stdout.write
    process.stdout.write = () => true
    const origArgv = process.argv
    process.argv = ["node", "provision-travelers.mjs", "--dry-run"]
    try {
      const defCli = await runProvisionCli()
      assert.equal(defCli.dryRun, true)
    } finally {
      process.stdout.write = origWrite
      process.argv = origArgv
    }
  })

  it("captures a 51-collection Phase A content manifest markdown via snapshotLive", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-manifest-"))
    const outFile = join(dir, "manifest.md")
    try {
      const parsed = parseCaptureArgs([
        "--depth",
        "6",
        "--date",
        "2026-12-23",
        "--operator",
        "kelby",
        "--host",
        "HOUSE-PB",
        "--out",
        outFile,
        "--write",
        "--allow-partial",
      ])
      assert.equal(parsed.depth, 6)
      assert.equal(parsed.write, true)
      assert.equal(parsed.allowPartial, true)
      assert.equal(parsed.host, "HOUSE-PB")

      await assert.rejects(() => captureProdManifest({ env: {} }), /TP_URL required/)
      await assert.rejects(
        () => captureProdManifest({ url: "http://127.0.0.1:8090" }),
        /Health Tracker/
      )
      await assert.rejects(
        () => captureProdManifest({ url: "http://127.0.0.1:18091", write: true }),
        /--operator/
      )

      const fakeCols = Array.from({ length: 51 }, (_, idx) => ({
        name: idx === 0 ? "notice_log" : `col_${String(idx).padStart(2, "0")}`,
        type: "base",
      }))
      const fakePb = {
        collections: { getFullList: async () => fakeCols },
        collection: () => ({ getFullList: async () => [{ id: "row1" }] }),
      }
      await assert.rejects(
        () =>
          captureProdManifest({
            pb: {
              collections: { getFullList: async () => fakeCols.slice(0, 3) },
              collection: () => ({ getFullList: async () => [] }),
            },
            url: "http://127.0.0.1:18091",
          }),
        /expected 51 collections/
      )

      const cliOut = []
      const res = await runCaptureCli(
        ["--depth", "6", "--date", "2026-12-23", "--operator", "kelby", "--out", outFile, "--write"],
        {
          connect: async () => fakePb,
          env: { TP_URL: "http://127.0.0.1:18091" },
          output: (s) => cliOut.push(s),
        }
      )
      assert.equal(res.ok, true)
      assert.equal(res.collectionCount, 51)
      assert.match(cliOut.join(""), /WROTE/)

      const origWrite = process.stdout.write
      process.stdout.write = () => true
      try {
        const dryCli = await runCaptureCli(["--allow-partial", "--depth", "0"], {
          pb: fakePb,
          url: "http://127.0.0.1:18091",
          host: "",
        })
        assert.equal(dryCli.wrote, false)
      } finally {
        process.stdout.write = origWrite
      }
      const written = readFileSync(outFile, "utf8")
      assert.match(written, /# Phase A depth 6/)
      assert.match(written, /\| notice_log \| 1 \| `[0-9a-f]{64}` \| append-only \|/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("PowerShell ops & CI gates", () => {
  it("idempotently configures Cloudflare Tunnel ingress with ^/_/ 403 block without touching other hosts", { skip: process.platform !== "win32" }, () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cf-tunnel-"))
    const cfgPath = join(dir, "config.yml")
    const initial = [
      "tunnel: 11111111-2222-3333-4444-555555555555",
      "credentials-file: C:\\ProgramData\\cloudflared\\creds.json",
      "ingress:",
      "  - hostname: other.rock-my-retirement.com",
      "    service: http://127.0.0.1:9000",
      "  - service: http_status:404",
      "",
    ].join("\n")
    writeFileSync(cfgPath, initial, "ascii")

    const script = join(root, "host/tools/configure-cloudflare-tunnel.ps1")
    try {
      const r1 = spawnSync(
        "powershell.exe",
        ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script, "-ConfigPath", cfgPath],
        { encoding: "utf8" }
      )
      assert.equal(r1.status, 0, (r1.stdout || "") + (r1.stderr || ""))
      const after1 = readFileSync(cfgPath, "utf8")
      assert.match(after1, /other\.rock-my-retirement\.com/)
      assert.match(after1, /hostname: tripplanner-pb\.rock-my-retirement\.com\r?\n\s+path: \^\/_\//)
      assert.match(after1, /service: http_status:403/)
      assert.match(after1, /service: http:\/\/100\.102\.12\.105:8091/)
      assert.ok(
        after1.indexOf("http_status:403") < after1.indexOf("http://100.102.12.105:8091"),
        "/ _ / block must precede backend service rule"
      )
      assert.ok(
        after1.indexOf("http://100.102.12.105:8091") < after1.indexOf("http_status:404"),
        "catch-all 404 must stay last"
      )

      // Second run is idempotent
      const r2 = spawnSync(
        "powershell.exe",
        ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script, "-ConfigPath", cfgPath],
        { encoding: "utf8" }
      )
      assert.equal(r2.status, 0)
      assert.match(r2.stdout, /UNCHANGED/)
      assert.equal(readFileSync(cfgPath, "utf8"), after1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("supports LocalMachine DPAPI round-trip in ops-common.ps1", { skip: process.platform !== "win32" }, () => {
    const ops = join(root, "host/tools/ops-common.ps1").replace(/'/g, "''")
    const cmd = `. '${ops}'; $enc = Protect-TripPlannerText -Plain 'machine-secret' -LocalMachine; Unprotect-TripPlannerText $enc`
    const r = spawnSync("powershell.exe", ["-NoProfile", "-Command", cmd], { encoding: "utf8" })
    assert.equal(r.status, 0, r.stderr)
    assert.equal(r.stdout.trim(), "machine-secret")
  })

  it("enforces Linux compatibility in verify.ps1, keel-check in local-gate.ps1, coverage in verify-server.mjs, and aqtversion in ci.yml", async () => {
    const verifyPs1 = readFileSync(join(root, "tools/verify.ps1"), "utf8")
    assert.doesNotMatch(verifyPs1, /Join-Path\s+\$\w+\s+"[^"]*\\/)
    assert.doesNotMatch(verifyPs1, /\.TrimStart\('\\'\)/)
    assert.match(verifyPs1, /jscpd\.cmd/)
    assert.match(verifyPs1, /"jscpd"/)

    const localGate = readFileSync(join(root, "tools/local-gate.ps1"), "utf8")
    assert.match(localGate, /keel-check\.ps1/)

    const ciYml = readFileSync(join(root, ".github/workflows/ci.yml"), "utf8")
    assert.match(ciYml, /aqtversion:/)

    const verifyServerSrc = readFileSync(join(root, "host/tools/verify-server.mjs"), "utf8")
    assert.match(verifyServerSrc, /--experimental-test-coverage/)
    assert.match(verifyServerSrc, /evaluateCoverageReport\(/)

    const includes = discoverCoverageIncludes(root)
    assert.ok(includes.includes("host/pb_hooks/routes/ask_lib.js"))
    assert.ok(includes.includes("host/tools/text-fallback.mjs"))

    const tapOk = [
      "# all files | 99.50 | 95.20 | 100.00 |",
      ...STRICT_PER_FILE.map((n) => `# ${n} | 99.80 | 96.00 | 100.00 |`),
    ].join("\n")
    const branchOk = {
      branch: 96.4,
      display: "96.40",
      files: [
        ...STRICT_PER_FILE.slice(0, -1).map((n) => ({
          path: "host/pb_hooks/" + n,
          branch: 96.5,
          display: "96.50",
        })),
        { path: STRICT_PER_FILE[STRICT_PER_FILE.length - 1], branch: 96.5, display: "96.50" },
      ],
    }
    assert.equal(evaluateCoverageReport(tapOk, branchOk).lineCov, 99.5)
    assert.throws(() => evaluateCoverageReport("no summary", branchOk), /all files/)
    assert.throws(() => evaluateCoverageReport(tapOk, null), /deterministic branch/)
    assert.throws(() => evaluateCoverageReport(tapOk, { branch: 96.4 }), /deterministic branch/)
    assert.throws(
      () =>
        evaluateCoverageReport("# all files | 97.00 | 95.00 |\n# a.js | 90.00 |\n# b.js | 99.50 |", {
          branch: 90,
          display: "90.00",
          files: [
            { path: "a.js", branch: 90, display: "90.00" },
            { path: "b.js", branch: 98, display: "98.00" },
          ],
        }),
      /coverage below floor/
    )
    assert.throws(
      () =>
        evaluateCoverageReport(tapOk, {
          branch: 90,
          display: "90.00",
          files: [{ path: "a.js", branch: 90, display: "90.00" }],
        }),
      /coverage below floor/
    )
    assert.throws(
      () => evaluateCoverageReport("# all files | 99.50 | 95.00 |", branchOk),
      /could not parse packing_lib\.js/
    )
    assert.throws(
      () => evaluateCoverageReport(tapOk, { branch: 96.4, display: "96.40", files: [] }),
      /could not parse packing_lib\.js/
    )
    const lowFileLine = [
      "# all files | 99.50 | 95.20 | 100.00 |",
      ...STRICT_PER_FILE.map((n) =>
        `# ${n} | ${n === "packing_lib.js" ? "95.00" : "99.80"} | 96.00 | 100.00 |`
      ),
    ].join("\n")
    assert.throws(
      () => evaluateCoverageReport(lowFileLine, branchOk),
      /packing_lib\.js coverage below floor/
    )
    const lowFileBranch = {
      branch: 96.4,
      display: "96.40",
      files: STRICT_PER_FILE.map((n) => ({
        path: "host/pb_hooks/" + n,
        branch: n === "collection_rules.js" ? 80 : 96.5,
        display: n === "collection_rules.js" ? "80.00" : "96.50",
      })),
    }
    assert.throws(
      () => evaluateCoverageReport(tapOk, lowFileBranch),
      /collection_rules\.js coverage below floor/
    )

    // Watcher multi-scope export derivation when --dry-run is absent
    const watcherScoped = scopeForPass(["--max-images", "20"], 2, {
      watcherRows: [{ scope: "s1" }, { scope: "s2" }, { scope: "s1" }],
    })
    assert.deepEqual(watcherScoped, {
      ok: true,
      scope: "s1",
      scopes: ["s1", "s2"],
      dryRun: false,
    })
    const exportedScopes = []
    const multiOk = await exportAfterQueue({
      processed: 2,
      dryRun: false,
      scopes: ["s1", "s2"],
      pb: {
        collection: () => ({ getFullList: async () => [] }),
      },
      runExport: async ({ scope }) => {
        exportedScopes.push(scope)
        return { ok: true }
      },
      writeStampedFixture: () => ({ ok: true }),
    })
    assert.equal(multiOk.ok, true)
    assert.deepEqual(exportedScopes, ["s1", "s2"])

    const multiFail = await exportAfterQueue({
      processed: 2,
      dryRun: false,
      scopes: ["s1", "s2"],
      pb: { collection: () => ({ getFullList: async () => [] }) },
      runExport: async ({ scope }) =>
        scope === "s2" ? { ok: false, issues: ["disk full"] } : { ok: true },
      writeStampedFixture: () => ({ ok: true }),
    })
    assert.equal(multiFail.ok, false)
  })
})

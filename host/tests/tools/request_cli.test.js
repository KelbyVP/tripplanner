/**
 * Request CLIs share one runner. The offline caption batch does not name the
 * client bundle path; the caption exporter does.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { runAssetRequest } from "../../tools/lib/request-cli.mjs"
import { captionManifestPath, publishCaptionPlan } from "../../tools/export-caption-bundle-lib.mjs"
import { withTerminal } from "../../tools/asset-lease-lib.mjs"

const root = repoRoot()

function source(name) {
  return readFileSync(join(root, "host/tools", name), "utf8")
}

describe("one request CLI", () => {
  it("the three request tools call the shared runner (expected)", () => {
    for (const name of ["artwork-request.mjs", "caption-request.mjs", "walk-request.mjs"]) {
      assert.match(source(name), /runAssetRequest\(/)
    }
  })

  it("a refused actor exits 1 and writes no row (error)", async () => {
    const lines = []
    const exits = []
    await runAssetRequest({
      label: "caption-request",
      argv: [],
      parseFlags: () => ({}),
      resolveCreatedBy: () => ({ ok: false, error: "missing --as" }),
      request: async () => {
        throw new Error("request ran")
      },
      connect: async () => {
        throw new Error("connect ran")
      },
      log: (line) => lines.push(line),
      error: (line) => lines.push(line),
      exit: (code) => {
        exits.push(code)
      },
      skipMark: (skip) => skip.id,
    })
    assert.deepEqual(exits, [1])
    assert.match(lines.join("\n"), /FAIL caption-request: missing --as/)
  })

  it("a created row and a skip print the shared lines (expected)", async () => {
    const lines = []
    await runAssetRequest({
      label: "walk-request",
      argv: [],
      parseFlags: () => ({}),
      resolveCreatedBy: () => ({ ok: true, createdBy: "u1" }),
      connect: async () => ({ name: "pb" }),
      request: async (pb, flags, createdBy) => {
        assert.equal(pb.name, "pb")
        assert.equal(createdBy, "u1")
        assert.deepEqual(flags, {})
        return {
          ok: true,
          rows: [{ id: "w1", subject_key: "days:halifax" }],
          skipped: [{ id: "w0" }],
        }
      },
      log: (line) => lines.push(line),
      error: (line) => lines.push(line),
      exit: () => {
        throw new Error("exit")
      },
      skipMark: (skip) => skip.id,
      skipSuffix: " live",
    })
    assert.deepEqual(lines, [
      "OK walk-request w1 days:halifax",
      "SKIP walk-request w0 live",
    ])
  })

  it("uses the default actor, logs, and skip label (expected)", async () => {
    await assert.rejects(() => runAssetRequest(null), TypeError)
    const exits = []
    const origExit = process.exit
    const origErr = console.error
    const origLog = console.log
    const lines = []
    process.exit = (code) => {
      exits.push(code)
    }
    console.error = (line) => lines.push(line)
    console.log = (line) => lines.push(line)
    try {
      await runAssetRequest({
        label: "artwork-request",
        parseFlags: () => ({}),
        env: {},
        request: async () => {
          throw new Error("request ran")
        },
        connect: async () => {
          throw new Error("connect ran")
        },
      })
      await runAssetRequest({
        label: "artwork-request",
        parseFlags: () => ({}),
        resolveCreatedBy: () => ({ ok: false, error: "stub actor" }),
        request: async () => {
          throw new Error("request ran")
        },
        connect: async () => {
          throw new Error("connect ran")
        },
      })
      await runAssetRequest({
        label: "caption-request",
        argv: [],
        parseFlags: () => ({}),
        resolveCreatedBy: () => ({ ok: true, createdBy: "u" }),
        connect: async () => ({ name: "pb" }),
        request: async () => ({
          ok: false,
          error: "duplicate",
        }),
      })
      await runAssetRequest({
        label: "caption-request",
        argv: [],
        parseFlags: () => ({}),
        resolveCreatedBy: () => ({ ok: true, createdBy: "u" }),
        connect: async () => ({ name: "pb" }),
        request: async () => ({
          ok: true,
          row: { id: "c1", subject_key: "days:1" },
          skipped: [{ subject_key: "days:2" }, {}],
        }),
      })
      await runAssetRequest({
        label: "walk-request",
        argv: [],
        parseFlags: () => ({}),
        resolveCreatedBy: () => ({ ok: true, createdBy: "u" }),
        connect: async () => ({}),
        request: async () => ({ ok: true }),
        log: () => {},
        error: () => {},
        exit: () => {},
      })
    } finally {
      process.exit = origExit
      console.error = origErr
      console.log = origLog
    }
    assert.deepEqual(exits, [1, 1, 1])
    assert.match(lines.join("\n"), /created_by required/)
    assert.match(lines.join("\n"), /stub actor/)
    assert.match(lines.join("\n"), /FAIL caption-request: duplicate/)
    assert.match(lines.join("\n"), /OK caption-request c1 days:1/)
    assert.match(lines.join("\n"), /SKIP caption-request days:2/)
    assert.match(lines.join("\n"), /SKIP caption-request row/)
  })

  it("extends the shared terminal set (expected)", () => {
    const bare = withTerminal()
    assert.equal(bare.rejected, true)
    assert.equal(bare.approved, undefined)
    const approved = withTerminal({ approved: true })
    assert.equal(approved.approved, true)
    assert.equal(approved.published, true)
  })
})

describe("caption bundle path", () => {
  it("the offline batch does not name the client caption path (expected)", () => {
    const src = source("generate-escape-captions.mjs")
    assert.doesNotMatch(src, /client", "assets", "captions"/)
    assert.match(src, /captionManifestPath/)
    assert.match(src, /publishCaptionPlan/)
  })

  it("the exporter owns the manifest path (expected)", () => {
    assert.equal(
      captionManifestPath("/repo"),
      join("/repo", "client", "assets", "captions", "captions_manifest.json")
    )
    assert.match(captionManifestPath(), /captions_manifest\.json$/)
  })

  it("a dry run does not write (boundary)", () => {
    let wrote = false
    const out = publishCaptionPlan({
      destPath: "/tmp/nope.json",
      plan: { bundle_version: "1", entries: {} },
      dryRun: true,
      writeManifest: () => {
        wrote = true
      },
    })
    assert.equal(out.wrote, false)
    assert.equal(wrote, false)
  })

  it("a real publish calls the writer (expected)", () => {
    let seen = null
    const out = publishCaptionPlan({
      destPath: "/tmp/captions.json",
      plan: { bundle_version: "2", entries: { a: 1 } },
      writeManifest: (dest, plan) => {
        seen = { dest, plan }
      },
    })
    assert.equal(out.wrote, true)
    assert.equal(seen.dest, "/tmp/captions.json")
    assert.equal(seen.plan.bundle_version, "2")
  })
})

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
})

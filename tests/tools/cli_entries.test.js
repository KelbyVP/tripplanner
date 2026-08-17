/**
 * CLI entries and seed helpers that the suite did not load.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { upsertByKey, indexByKey } from "../../tools/pb-upsert.mjs"
import { resolveEscapeBankScope } from "../../tools/seed-escape-cash.mjs"
import { probe, readQueue, runEnsure, runStopWhenIdle } from "../../tools/comfy-lifecycle.mjs"
import { main as seedArtworkClientMain } from "../../tools/seed-artwork-client.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

function spawnCli(rel, extraArgs, extraEnv) {
  const env = { ...process.env, ...(extraEnv || {}) }
  delete env.TP_URL
  delete env.TP_ADMIN_EMAIL
  delete env.TP_ADMIN_PASSWORD
  delete env.TP_WORKER_EMAIL
  delete env.TP_WORKER_PASSWORD
  return spawnSync(process.execPath, [join(root, rel), ...(extraArgs || [])], {
    encoding: "utf8",
    timeout: 8000,
    env,
  })
}

describe("pb-upsert", () => {
  it("indexes rows and updates an existing key (expected)", async () => {
    const index = indexByKey([{ id: "r1", name: "a" }], (r) => r.name)
    assert.equal(index.a.id, "r1")
    const pb = {
      collection() {
        return {
          update: async (id, body) => ({ id, ...body }),
          create: async (body) => ({ id: "n1", ...body }),
        }
      },
    }
    const updated = await upsertByKey(pb, "days", index, "a", { name: "a" })
    assert.equal(updated.created, false)
    const created = await upsertByKey(pb, "days", {}, "b", { name: "b" })
    assert.equal(created.created, true)
  })
})

describe("seed-escape-cash resolveEscapeBankScope", () => {
  it("prefers env, then label, then the couple scope (expected)", () => {
    const trip = { id: "t1", scope: "s-primary" }
    assert.equal(
      resolveEscapeBankScope([], trip, { ESCAPE_BANK_SCOPE_ID: "s-env" }),
      "s-env"
    )
    assert.equal(
      resolveEscapeBankScope(
        [{ id: "s-bank", trip: "t1", label: "Kelby & Jill", members: ["a", "b"] }],
        trip,
        {}
      ),
      "s-bank"
    )
    assert.equal(
      resolveEscapeBankScope(
        [
          { id: "s-primary", trip: "t1", members: ["a"] },
          { id: "s-couple", trip: "t1", members: ["a", "b"] },
        ],
        trip,
        {}
      ),
      "s-couple"
    )
    assert.equal(resolveEscapeBankScope([], trip, {}), "")
  })
})

describe("comfy-lifecycle I/O", () => {
  it("probe and queue fail closed when fetch is down (error)", async () => {
    const prev = globalThis.fetch
    globalThis.fetch = async () => {
      throw new Error("down")
    }
    try {
      assert.equal(await probe("http://127.0.0.1:9"), false)
      assert.equal(await readQueue("http://127.0.0.1:9"), null)
      const skip = await runEnsure({ hasWork: false, baseUrl: "http://127.0.0.1:9" })
      assert.equal(skip.action, "skip")
      const idle = await runStopWhenIdle({ baseUrl: "http://127.0.0.1:9" })
      assert.equal(idle.action, "noop")
    } finally {
      globalThis.fetch = prev
    }
  })
})

describe("seed-artwork-client main fail-closed", () => {
  it("exits 2 when TP_URL is missing (error)", async () => {
    const prev = process.exit
    const codes = []
    process.exit = (c) => {
      codes.push(c)
      throw new Error("exit " + c)
    }
    try {
      await seedArtworkClientMain({
        env: { TP_ADMIN_EMAIL: "a", TP_ADMIN_PASSWORD: "b" },
      })
    } catch (err) {
      assert.match(String(err), /exit 2/)
    } finally {
      process.exit = prev
    }
    assert.ok(codes.includes(2))
  })
})

describe("CLI fail-closed spawns", () => {
  const clis = [
    "tools/artwork-request.mjs",
    "tools/artwork-review.mjs",
    "tools/artwork-reproduce.mjs",
    "tools/artwork-worker.mjs",
    "tools/caption-request.mjs",
    "tools/caption-review.mjs",
    "tools/caption-reproduce.mjs",
    "tools/caption-worker.mjs",
    "tools/export-artwork-bundle.mjs",
    "tools/export-caption-bundle.mjs",
    "tools/register-push-token.mjs",
  ]

  for (const rel of clis) {
    it(rel + " exits nonzero without admin env (error)", () => {
      const r = spawnCli(rel)
      assert.notEqual(r.status, 0, rel + " stdout=" + r.stdout + " stderr=" + r.stderr)
    })
  }
})

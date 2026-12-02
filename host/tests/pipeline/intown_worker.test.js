/**
 * In-town reason worker. Pure: no live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { generate as fakeGenerate } from "../../tools/intown-providers/fake.mjs"
import {
  DEFAULT_MAX_WORDS,
  DEFAULT_PROMPT,
  parseIntownWorkerFlags,
  readReasonRule,
  reasonPatch,
  reasonRuleFromPack,
  shouldContinueLoop,
  shouldPatchReason,
  processQueue,
} from "../../tools/intown-worker-lib.mjs"
import { runIntownCli, runPass, startIntownWorker } from "../../tools/intown-worker.mjs"

const SHORT = {
  reason: "Historic pier matched to your walk.",
  word_count: 6,
  hold: false,
  model_id: "fake",
}

function row(id, extra = {}) {
  return {
    id,
    option_id: "opt-" + id,
    title: "Pier " + id,
    kind: "activity",
    tags: ["sit"],
    ...extra,
  }
}

describe("in-town reason rule", () => {
  it("reads the 15-word rule and the prompt from the pack", () => {
    const rule = readReasonRule()
    assert.equal(rule.maxWords, 15)
    assert.match(rule.prompt, /Pack 2026.08.1/)
    assert.match(rule.prompt, /15 words/)
  })

  it("falls back when the pack file is missing or unreadable", () => {
    const missing = readReasonRule(join(tmpdir(), "no-such-intown-pack.json"))
    assert.equal(missing.maxWords, DEFAULT_MAX_WORDS)
    assert.equal(missing.prompt, DEFAULT_PROMPT)
    const dir = mkdtempSync(join(tmpdir(), "tp-intown-pack-"))
    const bad = join(dir, "bad.json")
    writeFileSync(bad, "{not json")
    try {
      const broken = readReasonRule(bad)
      assert.equal(broken.maxWords, DEFAULT_MAX_WORDS)
      assert.equal(broken.prompt, DEFAULT_PROMPT)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("reads max_words and prompt from a pack object", () => {
    const rule = reasonRuleFromPack({
      reason_line: { max_words: "12", prompt: "  Stay under twelve words.  " },
    })
    assert.equal(rule.maxWords, 12)
    assert.equal(rule.prompt, "Stay under twelve words.")
    const blank = reasonRuleFromPack({ reason_line: { max_words: 0, prompt: "   " } })
    assert.equal(blank.maxWords, DEFAULT_MAX_WORDS)
    assert.equal(blank.prompt, DEFAULT_PROMPT)
    const absent = reasonRuleFromPack({})
    assert.equal(absent.maxWords, DEFAULT_MAX_WORDS)
    assert.equal(absent.prompt, DEFAULT_PROMPT)
    assert.equal(reasonRuleFromPack(null).maxWords, DEFAULT_MAX_WORDS)
    assert.equal(reasonRuleFromPack("pack").prompt, DEFAULT_PROMPT)
    const numeric = reasonRuleFromPack({ reason_line: { max_words: -4, prompt: 9 } })
    assert.equal(numeric.maxWords, DEFAULT_MAX_WORDS)
    assert.equal(numeric.prompt, DEFAULT_PROMPT)
  })
})

describe("in-town reason patch", () => {
  it("patches only when the answer is not held and the word count fits", () => {
    assert.equal(shouldPatchReason(null, 15, false), false)
    assert.equal(shouldPatchReason(SHORT, 15, true), false)
    assert.equal(shouldPatchReason({ ...SHORT, hold: true }, 15, false), false)
    assert.equal(shouldPatchReason({ ...SHORT, word_count: 16 }, 15, false), false)
    assert.equal(shouldPatchReason({ ...SHORT, word_count: 15 }, 15, false), true)
    assert.equal(shouldPatchReason({ reason: "one two" }, 15, false), true)
    assert.equal(shouldPatchReason({ reason: 4, word_count: 1 }, 15, false), false)
    assert.equal(shouldPatchReason(SHORT, 0, false), true)
    assert.equal(shouldPatchReason({ ...SHORT, word_count: 16 }, 0, false), false)
    assert.equal(shouldPatchReason({ reason: "one two three", word_count: "nope" }, 2, false), false)
    assert.equal(shouldPatchReason(SHORT, undefined, false), true)
    assert.deepEqual(reasonPatch(SHORT, 15, false), { reason: SHORT.reason })
    assert.equal(reasonPatch({ ...SHORT, hold: true }, 15, false), null)
    assert.deepEqual(reasonPatch({ reason: "", word_count: 0, hold: false }, 15, false), {
      reason: "",
    })
  })
})

describe("in-town worker flags", () => {
  it("defaults to spacexai and accepts the worker flags", () => {
    const prev = process.env.TP_INTOWN_PROVIDER
    delete process.env.TP_INTOWN_PROVIDER
    try {
      const flags = parseIntownWorkerFlags([])
      assert.equal(flags.providerId, "spacexai")
      assert.equal(flags.maxOptions, 1)
      assert.equal(flags.hold, false)
      assert.equal(shouldContinueLoop({ intervalSeconds: 0 }), false)
    } finally {
      if (prev === undefined) delete process.env.TP_INTOWN_PROVIDER
      else process.env.TP_INTOWN_PROVIDER = prev
    }
    process.env.TP_INTOWN_PROVIDER = "fake"
    try {
      assert.equal(parseIntownWorkerFlags([]).providerId, "fake")
      const over = parseIntownWorkerFlags([
        "--provider", "spacexai",
        "--max-options", "4",
        "--hold",
        "--lease-minutes", "9",
        "--interval-seconds", "3",
      ])
      assert.equal(over.providerId, "spacexai")
      assert.equal(over.maxOptions, 4)
      assert.equal(over.hold, true)
      assert.equal(over.leaseMinutes, 9)
      assert.equal(over.intervalSeconds, 3)
      assert.equal(parseIntownWorkerFlags(["--max-options", "0"]).maxOptions, 1)
      assert.equal(parseIntownWorkerFlags(["--lease-minutes", "nope"]).leaseMinutes, 20)
    } finally {
      if (prev === undefined) delete process.env.TP_INTOWN_PROVIDER
      else process.env.TP_INTOWN_PROVIDER = prev
    }
  })
})

describe("in-town worker queue", () => {
  it("writes reason only for a short unheld answer", async () => {
    const updates = []
    const seen = []
    const result = await processQueue({
      rows: [null, row("a"), row("b")],
      provider: {
        id: "fake",
        generate: async (input) => {
          seen.push(input)
          if (input.option.title === "Pier b") {
            return { reason: "too many words ".repeat(8).trim(), word_count: 16, hold: false }
          }
          return { ...SHORT }
        },
      },
      maxOptions: 5,
      hold: false,
      rule: { maxWords: 15, prompt: "Pack prompt" },
      updateRow: async (id, patch) => updates.push({ id, patch }),
    })
    assert.equal(updates.length, 1)
    assert.deepEqual(updates[0], { id: "a", patch: { reason: SHORT.reason } })
    assert.equal(seen[0].prompt, "Pack prompt")
    assert.equal(seen[0].option.title, "Pier a")
    assert.equal(result.processed, 2)
    assert.equal(result.log.some((line) => line.result === "skipped"), true)
    assert.equal(result.log.some((line) => line.result === "hold"), true)
    assert.equal(result.log.some((line) => line.result === "reason"), true)
  })

  it("does not patch when the pass is held or the provider throws", async () => {
    const updates = []
    const held = await processQueue({
      rows: [row("a")],
      provider: { id: "fake", generate: async () => SHORT },
      maxOptions: 1,
      hold: true,
      rule: null,
      updateRow: async (id, patch) => updates.push({ id, patch }),
    })
    assert.deepEqual(updates, [])
    assert.equal(held.log[0].result, "hold")
    const thrown = await processQueue({
      rows: [row("a"), { id: "" }],
      provider: { id: "fake", generate: async () => { throw new Error("offline") } },
      maxOptions: 2,
      hold: false,
      rule: { maxWords: 15, prompt: "p" },
      updateRow: async () => { throw new Error("should not write") },
    })
    assert.equal(thrown.log[0].result, "error")
    assert.match(thrown.log[0].error, /offline/)
    assert.equal(thrown.processed, 1)
    const empty = await processQueue({
      rows: null,
      provider: { id: "fake", generate: fakeGenerate },
      maxOptions: "nope",
      hold: false,
      updateRow: async () => {},
    })
    assert.equal(empty.processed, 0)
    const stringThrow = await processQueue({
      rows: [row("a")],
      provider: { id: "fake", generate: async () => { throw "offline" } },
      maxOptions: 1,
      hold: false,
      rule: { maxWords: 15 },
      updateRow: async () => { throw new Error("should not write") },
    })
    assert.equal(stringThrow.log[0].result, "error")
    assert.match(stringThrow.log[0].error, /offline/)
    assert.deepEqual(empty.log, [])
  })

  it("stops at maxOptions", async () => {
    let calls = 0
    const result = await processQueue({
      rows: [row("a"), row("b")],
      provider: { id: "fake", generate: async () => { calls += 1; return SHORT } },
      maxOptions: 1,
      hold: false,
      rule: { maxWords: 15 },
      updateRow: async () => {},
    })
    assert.equal(calls, 1)
    assert.equal(result.processed, 1)
  })

  it("logs an empty subject key when the row has no option id", async () => {
    const bare = { id: "bare" }
    const reason = await processQueue({
      rows: [bare],
      provider: { id: "fake", generate: async () => SHORT },
      maxOptions: 1,
      hold: false,
      rule: { maxWords: 15, prompt: "p" },
      updateRow: async () => {},
    })
    assert.equal(reason.log[0].subject_key, "")
    assert.equal(reason.log[0].result, "reason")
    const held = await processQueue({
      rows: [bare],
      provider: { id: "fake", generate: async () => SHORT },
      maxOptions: 1,
      hold: true,
      rule: { maxWords: 15, prompt: "p" },
      updateRow: async () => {},
    })
    assert.equal(held.log[0].subject_key, "")
    assert.equal(held.log[0].result, "hold")
    const failed = await processQueue({
      rows: [bare],
      provider: { id: "fake", generate: async () => { throw new Error("down") } },
      maxOptions: 1,
      hold: false,
      rule: { maxWords: 15, prompt: "p" },
      updateRow: async () => {},
    })
    assert.equal(failed.log[0].subject_key, "")
    assert.equal(failed.log[0].result, "error")
  })
})

describe("in-town worker pass", () => {
  it("queries intown_options and patches a short reason", async () => {
    const updates = []
    const pb = {
      collection(name) {
        assert.equal(name, "intown_options")
        return {
          getFullList: async () => [row("a")],
          update: async (id, patch) => updates.push({ id, patch }),
        }
      },
    }
    const result = await runPass(
      { maxOptions: 1, hold: false },
      { id: "fake", generate: fakeGenerate },
      pb,
      { rule: { maxWords: 15, prompt: "from the test" } }
    )
    assert.equal(updates.length, 1)
    assert.equal(typeof updates[0].patch.reason, "string")
    assert.ok(updates[0].patch.reason.length > 0)
    assert.equal(result.processed, 1)
  })

  it("reads a pack path when no rule object is passed", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-intown-rule-"))
    const file = join(dir, "pack.json")
    writeFileSync(file, JSON.stringify({
      reason_line: { max_words: 15, prompt: "File prompt" },
    }))
    const seen = []
    try {
      await runPass(
        { maxOptions: 1, hold: false },
        { id: "fake", generate: async (input) => { seen.push(input.prompt); return SHORT } },
        {
          collection() {
            return {
              getFullList: async () => [row("a")],
              update: async () => {},
            }
          },
        },
        { packPath: file }
      )
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
    assert.deepEqual(seen, ["File prompt"])
  })

  it("fails closed on an unknown provider and runs one fake pass", async () => {
    let code = 0
    let message = ""
    let connected = false
    await startIntownWorker(["--provider", "missing-provider"], {
      connect: async () => { connected = true; return {} },
      exit: (c) => { code = c },
      error: (line) => { message = String(line) },
    })
    assert.equal(connected, false)
    assert.equal(code, 1)
    assert.match(message, /FAIL intown-worker: unknown provider/)

    const updates = []
    await startIntownWorker(["--provider", "fake", "--max-options", "1"], {
      connect: async () => ({
        collection(name) {
          assert.equal(name, "intown_options")
          return {
            getFullList: async () => [row("live")],
            update: async (id, patch) => updates.push({ id, patch }),
          }
        },
      }),
      exit: () => { throw new Error("exit") },
      error: (line) => { throw new Error(String(line)) },
      sleep: async () => { throw new Error("sleep") },
    })
    assert.equal(updates.length, 1)
    assert.equal(Object.keys(updates[0].patch).join(","), "reason")

    const saved = {
      TP_URL: process.env.TP_URL,
      TP_WORKER_EMAIL: process.env.TP_WORKER_EMAIL,
      TP_WORKER_PASSWORD: process.env.TP_WORKER_PASSWORD,
    }
    delete process.env.TP_URL
    delete process.env.TP_WORKER_EMAIL
    delete process.env.TP_WORKER_PASSWORD
    try {
      const argv = process.argv
      process.argv = ["node", "intown-worker.mjs", "--provider", "fake"]
      try {
        await assert.rejects(() => runIntownCli(), /TP_URL|TP_WORKER/)
      } finally {
        process.argv = argv
      }
    } finally {
      for (const key of Object.keys(saved)) {
        if (saved[key] === undefined) delete process.env[key]
        else process.env[key] = saved[key]
      }
    }
  })
})

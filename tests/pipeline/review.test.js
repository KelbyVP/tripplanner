/**
 * Shared review helpers. Artwork and caption use one parser and payload.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  parseReviewFlags,
  summarize,
  formatSummary,
  rejectPayload,
} from "../../tools/pipeline/review.mjs"
import { openPath, reviewCommand } from "../../tools/artwork-review-lib.mjs"
import {
  canApprove as captionCanApprove,
  reproduceCheck,
  rebuildPrompt,
  reviewCommand as captionReviewCommand,
} from "../../tools/caption-review-lib.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

describe("parseReviewFlags", () => {
  it("reads summary list approve reject note and id (expected)", () => {
    assert.deepEqual(parseReviewFlags(null), {})
    const flags = parseReviewFlags([
      "--summary",
      "--list",
      "--approve",
      "a1",
      "--reject",
      "r1",
      "--note",
      "no",
      "--id",
      "c1",
    ])
    assert.equal(flags.summary, true)
    assert.equal(flags.list, true)
    assert.equal(flags.approve, "a1")
    assert.equal(flags.reject, "r1")
    assert.equal(flags.note, "no")
    assert.equal(flags.id, "c1")
  })

  it("ignores unknown flags (edge)", () => {
    assert.deepEqual(parseReviewFlags(["--unknown"]), {})
    const reviewFlags = parseReviewFlags(["--list", "--approve", "a1"])
    assert.equal(reviewFlags.list, true)
    assert.equal(reviewFlags.approve, "a1")
  })
})

describe("summarize and formatSummary", () => {
  it("counts per status (expected)", () => {
    const counts = summarize([
      { status: "approved" },
      { status: "approved" },
      { status: "review" },
      {},
    ])
    assert.equal(counts.approved, 2)
    assert.equal(counts.review, 1)
    assert.equal(counts.unknown, 1)
    assert.match(formatSummary(counts), /approved 2/)
    assert.equal(formatSummary({}), "none 0")
    assert.deepEqual(summarize(null), {})
    assert.equal(formatSummary(null), "none 0")
  })

  it("treats a missing status as unknown (edge)", () => {
    const counts = summarize(null)
    assert.deepEqual(counts, {})
    const unknown = summarize([{}])
    assert.equal(unknown.unknown, 1)
  })
})

describe("rejectPayload", () => {
  it("requires a note (error)", () => {
    assert.equal(rejectPayload("").ok, false)
    assert.equal(rejectPayload("  ").ok, false)
    assert.equal(rejectPayload(null).ok, false)
    const ok = rejectPayload("too close")
    assert.equal(ok.ok, true)
    assert.equal(ok.status, "rejected")
    assert.equal(ok.review_note, "too close")
  })
})

describe("artwork review leftovers", () => {
  it("openPath uses the injected opener (expected)", () => {
    let seen
    openPath("dot.png", (p) => {
      seen = p
    })
    assert.equal(seen, "dot.png")
  })

  it("openPath starts the platform opener (edge)", () => {
    const calls = []
    const fakeSpawn = (cmd, args) => {
      calls.push([cmd, args[0]])
    }
    const orig = Object.getOwnPropertyDescriptor(process, "platform")
    try {
      Object.defineProperty(process, "platform", { value: "win32", configurable: true })
      openPath("dot.png", null, fakeSpawn)
      Object.defineProperty(process, "platform", { value: "darwin", configurable: true })
      openPath("dot.png", null, fakeSpawn)
      Object.defineProperty(process, "platform", { value: "linux", configurable: true })
      openPath("dot.png", null, fakeSpawn)
    } finally {
      if (orig) Object.defineProperty(process, "platform", orig)
    }
    assert.deepEqual(calls, [
      ["cmd", "/c"],
      ["open", "dot.png"],
      ["xdg-open", "dot.png"],
    ])
  })

  it("list writes a .bin dest when the image has no extension (edge)", async () => {
    const rows = [{ id: "r1", status: "review", image: "noext" }]
    const pb = {
      collection() {
        return {
          getFullList: async () => rows,
        }
      },
    }
    const listed = await reviewCommand(
      pb,
      { list: true },
      {
        download: async () => Buffer.from("img"),
        open: () => {},
      }
    )
    assert.equal(listed.ok, true)
    assert.match(listed.listed[0].path, /tp-art-review-r1\.bin$/)
  })
})

describe("caption review leftovers", () => {
  it("rebuildPrompt and reproduceCheck cover missing args (edge)", () => {
    assert.equal(rebuildPrompt().length > 10, true)
    assert.equal(rebuildPrompt({}, { place: "Halifax" }, {}, []).length > 0, true)
    const miss = reproduceCheck({ prompt_hash: "x" })
    assert.equal(miss.ok, false)
    const missingRow = reproduceCheck(null, "p")
    assert.equal(missingRow.ok, false)
  })

  it("canApprove and reviewCommand accept a live review row (expected)", async () => {
    const row = {
      id: "r1",
      status: "review",
      text: "We sat on the rail.",
      prompt: "Write one handwritten journal sentence.",
      prompt_hash: "a".repeat(64),
      prompt_version: 1,
      voice_version: "2026.08.1",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
    }
    assert.equal(captionCanApprove(row).ok, true)
    assert.equal(captionCanApprove({ status: "review", text: null }).ok, false)
    const pb = {
      collection() {
        return {
          getFullList: async () => [row],
          getOne: async () => row,
          update: async (id, patch) => ({ ...row, ...patch, id }),
        }
      },
    }
    const none = await captionReviewCommand(pb, null)
    assert.equal(none.ok, false)
    const listed = await captionReviewCommand(pb, { list: true })
    assert.equal(listed.rows.length, 1)
    const approved = await captionReviewCommand(pb, { approve: "r1" })
    assert.equal(approved.ok, true)
  })
})

describe("domain review libs call the shared helpers", () => {
  it("artwork and caption review libs import pipeline/review.mjs (expected)", () => {
    const art = readFileSync(join(root, "tools/artwork-review-lib.mjs"), "utf8")
    const cap = readFileSync(join(root, "tools/caption-review-lib.mjs"), "utf8")
    assert.match(art, /pipeline\/review\.mjs/)
    assert.match(cap, /pipeline\/review\.mjs/)
    assert.doesNotMatch(art, /function parseReviewFlags/)
    assert.doesNotMatch(cap, /function parseReviewFlags/)
    assert.doesNotMatch(art, /function rejectPayload/)
    assert.doesNotMatch(cap, /function rejectPayload/)
  })
})

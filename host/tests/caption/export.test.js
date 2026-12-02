/**
 * Caption review, export, and reproduce (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { mkdtempSync, writeFileSync, readFileSync, rmSync } from "node:fs"
import { join } from "node:path"
import { tmpdir } from "node:os"
import { repoRoot } from "../support/repo-root.js"
import {
  nextBundleVersion,
  pickPublishSet,
  planCaptionExport,
  runExport,
  readExistingManifest,
  writeManifest,
  dateKey,
  wordCount,
  sha256Text,
  rowsFromEscapeItinerary,
} from "../../tools/export-caption-bundle-lib.mjs"
import {
  parseReviewFlags,
  summarize,
  formatSummary,
  canApprove,
  rejectPayload,
  reproduceCheck,
  rebuildPrompt,
  reviewCommand,
} from "../../tools/caption-review-lib.mjs"


/** Every export is scoped since TDD step 2.6 (gap C17a, invariant I6). */
const EXPORT_SCOPE = "scopeA"

const require = createRequire(import.meta.url)
const captionLib = require(join(repoRoot(), "host/pb_hooks/assets/caption_lib.js"))

function provenance(extras = {}) {
  return {
    prompt: "Write one handwritten journal sentence.",
    prompt_hash: "a".repeat(64),
    prompt_version: 1,
    voice_version: "2026.08.1",
    provider_id: "fake",
    model_id: "fake",
    seed: 1,
    params_json: "{}",
    ...extras,
  }
}

function liveRow(id, extras = {}) {
  return {
    id,
    subject_key: "days:2026-09-28",
    role: "hero",
    status: "approved",
    text: "We sat on the rail.",
    text_hash: sha256Text("We sat on the rail."),
    created: "2026-08-14 10:00:00",
    updated: "2026-08-14 11:00:00",
    ...provenance(),
    ...extras,
  }
}

function fakePb(rows) {
  const list = rows.slice()
  return {
    collection() {
      return {
        async getFullList({ filter } = {}) {
          if (!filter) return list.slice()
          if (/status = "review"/.test(filter)) {
            return list.filter((r) => r.status === "review")
          }
          if (/status = "published"/.test(filter)) {
            return list.filter((r) => r.status === "published")
          }
          if (/status = "approved"/.test(filter)) {
            return list.filter((r) => r.status === "approved")
          }
          return list.slice()
        },
        async getOne(id) {
          const hit = list.find((r) => r.id === id)
          if (!hit) throw new Error("missing " + id)
          return hit
        },
        async update(id, patch) {
          const hit = list.find((r) => r.id === id)
          if (!hit) throw new Error("missing " + id)
          Object.assign(hit, patch)
          return hit
        },
      }
    },
  }
}

describe("nextBundleVersion", () => {
  it("starts at .1 and raises n on the same date (expected)", () => {
    assert.equal(nextBundleVersion(null, "2026-08-14"), "2026.08.14.1")
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.14.1" }, "2026-08-14"),
      "2026.08.14.2"
    )
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.13.9" }, "2026-08-14"),
      "2026.08.14.1"
    )
    assert.equal(nextBundleVersion({}, "2026-08-14"), "2026.08.14.1")
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.14.nope" }, "2026-08-14"),
      "2026.08.14.1"
    )
  })
})

describe("pickPublishSet", () => {
  it("keeps the newest live row and supersedes the older (expected)", () => {
    // `created` decides, not `updated` (defect C46). `updated` is inverted so
    // this test would fail again if the comparator went back to reading it.
    const { publish, supersede } = pickPublishSet([
      liveRow("old", {
        created: "2026-08-14 10:00:00",
        updated: "2026-08-14 13:00:00",
        status: "published",
      }),
      liveRow("new", {
        created: "2026-08-14 12:00:00",
        updated: "2026-08-14 12:00:00",
        status: "approved",
      }),
    ])
    assert.equal(publish.length, 1)
    assert.equal(publish[0].id, "new")
    assert.equal(supersede[0].id, "old")
  })

  it("empty list is empty (edge)", () => {
    const { publish, supersede } = pickPublishSet([])
    assert.equal(publish.length, 0)
    assert.equal(supersede.length, 0)
    assert.equal(pickPublishSet(null).publish.length, 0)
    const noRole = pickPublishSet([liveRow("x", { role: "", updated: "", created: "2026-08-14 10:00:00" })])
    assert.equal(noRole.publish.length, 1)
  })
})

describe("planCaptionExport", () => {
  it("builds a date-keyed entry (expected)", () => {
    const plan = planCaptionExport({
      approved: [liveRow("a1", { text_hash: "" })],
      published: [],
      todayUtc: "2026-08-14",
    })
    assert.equal(plan.ok, true, (plan.issues || []).join("; "))
    assert.equal(plan.entries["2026-09-28"].text, "We sat on the rail.")
    assert.equal(plan.entries["2026-09-28"].words, 5)
    assert.equal(plan.entries["2026-09-28"].chars, 19)
    assert.equal(plan.entries["2026-09-28"].subject_key, "days:2026-09-28")
    assert.equal(plan.bundle_version, "2026.08.14.1")
  })

  it("empty approved and published is a legal empty entries object (edge)", () => {
    const plan = planCaptionExport({
      approved: [],
      published: [],
      todayUtc: "2026-08-14",
    })
    assert.equal(plan.ok, true)
    assert.deepEqual(plan.entries, {})
    const none = planCaptionExport({})
    assert.equal(none.ok, true)
  })

  it("refuses missing text, over-long, and bad word count (error)", () => {
    const missing = planCaptionExport({
      approved: [liveRow("a1", { text: "" })],
      published: [],
    })
    assert.equal(missing.ok, false)
    const long = planCaptionExport({
      approved: [liveRow("a2", { text: "This sentence is far too long to fit." })],
      published: [],
    })
    assert.equal(long.ok, false)
    const short = planCaptionExport({
      approved: [liveRow("a3", { text: "Too few." })],
      published: [],
    })
    assert.equal(short.ok, false)
    const chars = planCaptionExport({
      approved: [liveRow("a4", { text: "We sat on the longest railing." })],
      published: [],
    })
    assert.equal(chars.ok, false)
  })

  it("dateKey strips days: and wordCount ignores a terminal period (edge)", () => {
    assert.equal(dateKey({ subject_key: "days:2026-09-28" }), "2026-09-28")
    assert.equal(dateKey({ subject_key: "plain" }), "plain")
    assert.equal(dateKey(null), "")
    assert.equal(wordCount(""), 0)
    assert.equal(wordCount("We sat on the rail."), 5)
    assert.match(nextBundleVersion(null), /^\d{4}\.\d{2}\.\d{2}\.1$/)
    assert.equal(sha256Text().length, 64)
    assert.equal(sha256Text(""), sha256Text())
  })

  it("missing subject_key is an issue (error)", () => {
    const plan = planCaptionExport({
      approved: [liveRow("a1", { subject_key: "" })],
      published: [],
    })
    assert.equal(plan.ok, false)
  })

  it("refuses a duplicate of an earlier export row (error)", () => {
    const plan = planCaptionExport({
      approved: [
        liveRow("a1", { subject_key: "days:2026-09-27" }),
        liveRow("a2", { subject_key: "days:2026-09-28" }),
      ],
      published: [],
    })
    assert.equal(plan.ok, false)
  })

  it("refuses a banned prefix stem (error)", () => {
    const plan = planCaptionExport({
      approved: [liveRow("dump", { text: "A day at sea." })],
      published: [],
    })
    assert.equal(plan.ok, false)
    assert.ok(
      (plan.issues || []).some((x) => /prefix/.test(x)),
      (plan.issues || []).join("; ")
    )
  })
})

describe("rowsFromEscapeItinerary", () => {
  it("refuses itinerary assemble as a writer (error)", () => {
    const built = rowsFromEscapeItinerary()
    assert.equal(built.ok, false)
    assert.match(String(built.error), /not a writer/)
    assert.equal(built.rows.length, 0)
  })

  it("missing fixture file fails (error)", () => {
    const built = rowsFromEscapeItinerary({
      fixturePath: join(tmpdir(), "no-such-escape-fixture.json"),
    })
    assert.equal(built.ok, false)
    assert.equal(built.rows.length, 0)
  })
})

describe("runExport", () => {
  it("writes the manifest and marks approved published (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-export-"))
    const dest = join(dir, "captions_manifest.json")
    try {
      const pb = fakePb([liveRow("a1")])
    const result = await runExport({ scope: EXPORT_SCOPE, pb, destPath: dest, dryRun: false })
      assert.equal(result.ok, true, (result.issues || []).join("; "))
      const written = JSON.parse(readFileSync(dest, "utf8"))
      assert.equal(written.entries["2026-09-28"].caption_id, "a1")
      assert.equal((await pb.collection().getOne("a1")).status, "published")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("dry-run does not write or mutate (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-dry-"))
    const dest = join(dir, "captions_manifest.json")
    try {
      const pb = fakePb([liveRow("a1")])
      const result = await runExport({ scope: EXPORT_SCOPE,
        pb,
        destPath: dest,
        dryRun: true,
        todayUtc: "2026-08-14",
      })
      assert.equal(result.ok, true)
      assert.equal(result.dryRun, true)
      let missing = false
      try {
        readFileSync(dest, "utf8")
      } catch (err) {
        missing = true
      }
      assert.equal(missing, true)
      assert.equal((await pb.collection().getOne("a1")).status, "approved")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("omitted destPath is the client captions file on dry-run (edge)", async () => {
    const pb = fakePb([])
    const result = await runExport({ scope: EXPORT_SCOPE, pb, dryRun: true, todayUtc: "2026-08-14" })
    assert.equal(result.ok, true)
    assert.equal(result.dryRun, true)
  })

  it("supersedes the older published row (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-sup-"))
    const dest = join(dir, "captions_manifest.json")
    try {
      const pb = fakePb([
        // `created` decides, not `updated` (defect C46): this exporter's own
        // status writes bump `updated`, so the stale published row is the one
        // with the LATER `updated`. Inverted here on purpose.
        liveRow("old", {
          status: "published",
          created: "2026-08-14 09:00:00",
          updated: "2026-08-14 13:00:00",
          text: "The morning we went ashore.",
        }),
        liveRow("new", {
          created: "2026-08-14 12:00:00",
          updated: "2026-08-14 12:00:00",
        }),
      ])
      const result = await runExport({ scope: EXPORT_SCOPE,
        pb,
        destPath: dest,
        todayUtc: "2026-08-14",
      })
      assert.equal(result.ok, true, (result.issues || []).join("; "))
      assert.equal((await pb.collection().getOne("old")).status, "superseded")
      assert.equal((await pb.collection().getOne("new")).status, "published")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("readExistingManifest returns empty entries on junk (error)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-man-"))
    try {
      const dest = join(dir, "nope.json")
      assert.deepEqual(readExistingManifest(dest).entries, {})
      writeFileSync(dest, "not-json")
      assert.deepEqual(readExistingManifest(dest).entries, {})
      writeFileSync(dest, "[]")
      assert.deepEqual(readExistingManifest(dest).entries, {})
      const plan = {
        bundle_version: "2026.08.14.1",
        voice_version: "2026.08.1",
        entries: {},
      }
      writeManifest(join(dir, "ok.json"), plan)
      writeManifest(join(dir, "empty.json"), {
        bundle_version: "2026.08.14.1",
        voice_version: "2026.08.1",
      })
      assert.equal(
        JSON.parse(readFileSync(join(dir, "ok.json"), "utf8")).bundle_version,
        "2026.08.14.1"
      )
      assert.deepEqual(
        JSON.parse(readFileSync(join(dir, "empty.json"), "utf8")).entries,
        {}
      )
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses a live row that fails the length gate (error)", async () => {
    const pb = fakePb([liveRow("a1", { text: "Too few." })])
    const result = await runExport({ scope: EXPORT_SCOPE,
      pb,
      destPath: join(tmpdir(), "nope-captions.json"),
      todayUtc: "2026-08-14",
    })
    assert.equal(result.ok, false)
  })

  it("already published rows write without a status rewrite (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-pub-"))
    const dest = join(dir, "captions_manifest.json")
    try {
      const pb = fakePb([
        liveRow("p1", { status: "published", updated: "" }),
      ])
      const result = await runExport({ scope: EXPORT_SCOPE, pb, destPath: dest, todayUtc: "2026-08-14" })
      assert.equal(result.ok, true, (result.issues || []).join("; "))
      assert.equal((await pb.collection().getOne("p1")).status, "published")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("review", () => {
  it("canApprove refuses incomplete provenance and empty text (error)", () => {
    assert.equal(canApprove({ status: "review" }).ok, false)
    assert.equal(
      canApprove(provenance({ status: "approved", text: "We sat on the rail." })).ok,
      false
    )
    assert.equal(canApprove(provenance({ status: "review", text: "" })).ok, false)
    assert.equal(canApprove().ok, false)
    assert.equal(
      canApprove(provenance({ status: "review", text: "We sat on the rail." })).ok,
      true
    )
  })

  it("rejectPayload requires a note (error)", () => {
    assert.equal(rejectPayload("").ok, false)
    assert.equal(rejectPayload("  ").ok, false)
    assert.equal(rejectPayload(null).ok, false)
    assert.equal(rejectPayload("too close").ok, true)
  })

  it("summarize and formatSummary (expected)", () => {
    const counts = summarize([
      { status: "approved" },
      { status: "approved" },
      { status: "review" },
      {},
    ])
    assert.equal(counts.approved, 2)
    assert.equal(counts.unknown, 1)
    assert.match(formatSummary(counts), /approved 2/)
    assert.equal(formatSummary({}), "none 0")
    assert.deepEqual(summarize(null), {})
  })

  it("parseReviewFlags (edge)", () => {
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
    assert.equal(flags.approve, "a1")
    assert.equal(flags.reject, "r1")
    assert.equal(flags.note, "no")
    assert.equal(flags.id, "c1")
  })

  it("reviewCommand summary list approve reject (expected)", async () => {
    const rows = [
      provenance({
        id: "r1",
        status: "review",
        text: "We sat on the rail.",
        subject_key: "days:2026-09-28",
      }),
      liveRow("a1"),
    ]
    const pb = fakePb(rows)
    const sum = await reviewCommand(pb, { summary: true })
    assert.equal(sum.ok, true)
    assert.match(sum.text, /review 1/)
    const listed = await reviewCommand(pb, { list: true })
    assert.equal(listed.rows.length, 1)
    const approved = await reviewCommand(pb, { approve: "r1" })
    assert.equal(approved.row.status, "approved")
    const rejected = await reviewCommand(fakePb([liveRow("x1")]), {
      reject: "x1",
      note: "no",
    })
    assert.equal(rejected.row.status, "rejected")
    const missingNote = await reviewCommand(pb, { reject: "a1" })
    assert.equal(missingNote.ok, false)
    const none = await reviewCommand(pb, {})
    assert.equal(none.ok, false)
    const noFlags = await reviewCommand(pb)
    assert.equal(noFlags.ok, false)
    const bad = await reviewCommand(pb, { approve: "a1" })
    assert.equal(bad.ok, false)
    assert.equal(rebuildPrompt().length > 10, true)
    assert.deepEqual(parseReviewFlags(["--unknown"]), {})
    assert.equal(formatSummary(null), "none 0")
    assert.equal(
      canApprove(provenance({ status: "review", text: "   " })).ok,
      false
    )
  })
})

describe("reproduce", () => {
  it("matches when the rebuilt prompt hashes the stored prompt_hash (expected)", () => {
    const prompt = rebuildPrompt(
      {},
      {
        slot: "port",
        kind: "port",
        date: "2026-09-28",
        day_index: 3,
        climate: [],
        distinctive: "",
        occasions: [],
        place_tokens: [],
      }
    )
    const row = { prompt_hash: captionLib.sha256Hex(prompt) }
    const result = reproduceCheck(row, prompt)
    assert.equal(result.ok, true)
  })

  it("fails on a hash miss and a missing row (error)", () => {
    assert.equal(reproduceCheck({ prompt_hash: "nope" }, "prompt").ok, false)
    assert.equal(reproduceCheck(null, "prompt").ok, false)
  })
})

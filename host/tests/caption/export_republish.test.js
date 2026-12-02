/**
 * Caption republish, against the REAL captions row shape (Brief 09 K25).
 *
 * `captions` is born through define() (host/pb_hooks/collection_rules.js). That
 * factory appended no autodate pair and 011_captions.js added none either, so a
 * caption row had NO `created` and NO `updated` while
 * host/tools/export-caption-bundle-lib.mjs sorted on exactly those two fields. Every
 * comparison returned 0, V8's stable sort preserved [].concat(published,
 * approved), and the stale published row took the subject_key|role slot.
 *
 * define() now appends the pair and 012_autodate.js brings an existing data dir
 * into line, so a caption row carries both. The fixtures below still fabricate
 * nothing: assertRowShape holds every key to the field set derived by replaying
 * host/pb_migrations, so a field can only appear here because a migration writes
 * it.
 *
 * The old row carries the 012 backfill sentinel, because it was written before
 * that migration ran - the hardest honest case, and the one production has.
 *
 * Scenario: a day's facts_hash moves, pipeline/coalesce.js `decide` under
 * restamp-and-supersede returns { action: "create", supersedes: last.id },
 * the worker renders a fresh
 * sentence and approves it. The old sentence is still `published`. The export
 * must publish the NEW one and supersede the OLD one.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { mkdtempSync, readFileSync, rmSync } from "node:fs"
import { join } from "node:path"
import { tmpdir } from "node:os"
import { repoRoot } from "../support/repo-root.js"
import {
  pickPublishSet,
  planCaptionExport,
  runExport,
} from "../../tools/export-caption-bundle-lib.mjs"
import { assertRowShape, schemaFields } from "../schema/row_shape.js"


/** Every export is scoped since TDD step 2.6 (gap C17a, invariant I6). */
const EXPORT_SCOPE = "scopeA"

const require = createRequire(import.meta.url)
const captionLib = require(join(repoRoot(), "host/pb_hooks/assets/caption_lib.js"))

const SUBJECT_KEY = "days:2026-09-30"
const OLD_ID = "cap0000000000old"
const NEW_ID = "cap0000000000new"
const OLD_TEXT = "Rain crossed the harbour."
const NEW_TEXT = "We sat on the rail."

/** 012_autodate.js gives a row written before the migration this created. */
const SENTINEL = "1970-01-01 00:00:00.000Z"

/**
 * A captions row exactly as PocketBase hands it back. Every key is checked
 * against the field set the migrations build, so nothing here is invented.
 */
function captionRow(id, status, text, extras = {}) {
  return assertRowShape("captions", {
    id,
    collectionName: "captions",
    trip: "trip000000000001",
    subject_collection: "days",
    subject_id: "day00000000006",
    subject_key: SUBJECT_KEY,
    role: "hero",
    status,
    text,
    text_raw: text,
    text_hash: captionLib.sha256Hex(text),
    facts_hash: "f".repeat(64),
    prompt: "Write one handwritten journal sentence.",
    prompt_source: "derived",
    prompt_hash: "a".repeat(64),
    prompt_version: 1,
    voice_version: "2026.08.1",
    provider_id: "ollama-llama32",
    model_id: "llama3.2:3b",
    seed: 7,
    params_json: "{}",
    attempt: 1,
    supersedes: "",
    created: SENTINEL,
    updated: SENTINEL,
    ...extras,
  })
}

/** Old sentence, already on the traveler's screen. Predates 012, so sentinel. */
function oldPublished() {
  return captionRow(OLD_ID, "published", OLD_TEXT, {
    facts_hash: "1".repeat(64),
  })
}

/** The regeneration. It names the row it replaces (coalesce.decide). */
function newApproved() {
  return captionRow(NEW_ID, "approved", NEW_TEXT, {
    facts_hash: "2".repeat(64),
    supersedes: OLD_ID,
    attempt: 2,
    created: "2026-08-22 09:15:00.000Z",
    updated: "2026-08-22 09:15:00.000Z",
  })
}

function fakePb(rows) {
  const list = rows.slice()
  return {
    collection() {
      return {
        async getFullList({ filter } = {}) {
          if (/status = "published"/.test(filter || "")) {
            return list.filter((r) => r.status === "published")
          }
          if (/status = "approved"/.test(filter || "")) {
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

describe("caption republish with the real row shape", () => {
  it("the fixture matches the collection, field for field (boundary)", () => {
    const fields = schemaFields("captions")
    // The comparator this file exercises reads these two. If the migrations
    // stop declaring them the fixture is fiction again, so say so here.
    assert.ok(
      fields.includes("created"),
      "captions must declare created; export-caption-bundle-lib sorts on it"
    )
    assert.ok(
      fields.includes("updated"),
      "captions must declare updated; export-caption-bundle-lib sorts on it"
    )
    for (const row of [oldPublished(), newApproved()]) {
      // assertRowShape already threw if a key were invented; this states the
      // contract at the point a reader looks for it.
      for (const key of Object.keys(row)) {
        assert.ok(
          fields.includes(key) || key === "collectionName",
          "fixture key '" + key + "' is not a captions field"
        )
      }
    }
  })

  it("picks the regenerated caption over the stale published one (expected)", () => {
    const { publish, supersede } = pickPublishSet([
      oldPublished(),
      newApproved(),
    ])
    assert.equal(publish.length, 1)
    assert.equal(
      publish[0].id,
      NEW_ID,
      "the regenerated caption must win the subject_key|role slot"
    )
    assert.equal(supersede.length, 1)
    assert.equal(supersede[0].id, OLD_ID)
  })

  it("plans the new sentence into the bundle, not the stale one (expected)", () => {
    const plan = planCaptionExport({
      published: [oldPublished()],
      approved: [newApproved()],
      todayUtc: "2026-08-22",
    })
    assert.equal(plan.ok, true, (plan.issues || []).join("; "))
    assert.equal(plan.entries["2026-09-30"].caption_id, NEW_ID)
    assert.equal(plan.entries["2026-09-30"].text, NEW_TEXT)
  })

  it("runExport republishes the new row and supersedes the old (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-republish-"))
    const dest = join(dir, "captions_manifest.json")
    try {
      const pb = fakePb([oldPublished(), newApproved()])
      const result = await runExport({ scope: EXPORT_SCOPE,
        pb,
        destPath: dest,
        todayUtc: "2026-08-22",
      })
      assert.equal(result.ok, true, (result.issues || []).join("; "))

      const written = JSON.parse(readFileSync(dest, "utf8"))
      assert.equal(written.entries["2026-09-30"].caption_id, NEW_ID)
      assert.equal(written.entries["2026-09-30"].text, NEW_TEXT)

      assert.equal(
        (await pb.collection().getOne(NEW_ID)).status,
        "published",
        "the regenerated caption must reach published"
      )
      assert.equal(
        (await pb.collection().getOne(OLD_ID)).status,
        "superseded",
        "the stale caption must be superseded, not the new one"
      )
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("row order out of PocketBase does not decide the winner (edge)", () => {
    const forward = pickPublishSet([oldPublished(), newApproved()])
    const reversed = pickPublishSet([newApproved(), oldPublished()])
    assert.equal(forward.publish[0].id, NEW_ID)
    assert.equal(
      reversed.publish[0].id,
      NEW_ID,
      "the winner must not depend on the order getFullList happened to return"
    )
  })
})

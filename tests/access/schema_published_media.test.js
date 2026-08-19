/**
 * Live schema: published_media is T1. A promoted copy is readable
 * by the target scope's members. memories stays T4.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { seedReferenceTrip } from "../fixtures/reference-trip.js"
import { PASSWORD, TINY_PNG } from "../fixtures/reference-trip-data.js"
import {
  URL as HARNESS_URL,
  ADMIN_EMAIL as HARNESS_EMAIL,
  ADMIN_PASSWORD as HARNESS_PASSWORD,
  hasPb,
  authAdmin,
  authUser,
  client as makeClient,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

const FORBIDDEN_INGEST = ["day", "device", "coords", "segment_time", "captured_at"]

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function sameRule(live, expected) {
  const closed = (v) => v == null || v === ""
  if (closed(expected)) return closed(live)
  return live === expected
}

function migrationTemplates() {
  const dir = join(root, "pb/pb_migrations")
  const rows = new Map()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re =
      /^\s*(?:const \w+ = )?define\(app, users, scopes, "([a-z_]+)", "(T\d)"/gm
    let m
    while ((m = re.exec(text))) rows.set(m[1], m[2])
  }
  return rows
}

function statusOf(err) {
  return err?.status || err?.response?.status || 0
}

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

function fileNameOf(row, field) {
  const raw = row[field]
  if (Array.isArray(raw)) return raw[0] || ""
  return raw || ""
}

async function tryLoadReference(admin) {
  let kelby
  try {
    kelby = await admin
      .collection("users")
      .getFirstListItem('email="kelby@tripplanner.test"')
  } catch {
    return null
  }
  const jill = await admin
    .collection("users")
    .getFirstListItem('email="jill@tripplanner.test"')
  const clint = await admin
    .collection("users")
    .getFirstListItem('email="clint@tripplanner.test"')
  const scopes = await admin.collection("scopes").getFullList()
  const scopeB = scopes.find((s) => s.label === "Kelby & Jill")
  const scopeD = scopes.find((s) => s.label === "Kelby")
  if (!scopeB || !scopeD) return null
  const memories = await admin.collection("memories").getFullList()
  const kelbyPrivate = memories.find((m) => m.caption === "Kelby Gibraltar rock")
  if (!kelbyPrivate) return null
  return {
    password: PASSWORD,
    users: {
      kelby: { id: kelby.id, email: kelby.email },
      jill: { id: jill.id, email: jill.email },
      clint: { id: clint.id, email: clint.email },
    },
    scopes: { B: scopeB.id, D: scopeD.id },
    memories: { kelbyPrivate: kelbyPrivate.id },
  }
}

async function ensureReferenceFixture(admin) {
  const existing = await tryLoadReference(admin)
  if (existing) return existing
  try {
    await seedReferenceTrip(HARNESS_URL, {
      email: HARNESS_EMAIL,
      password: HARNESS_PASSWORD,
    })
  } catch {
    // Isolation may have won the seed race on the shared verify instance.
  }
  const loaded = await tryLoadReference(admin)
  if (!loaded) throw new Error("reference fixture missing")
  return loaded
}

describe("published_media migration inventory", () => {
  it("define() ships published_media as T1 and keeps memories at T4", () => {
    const templates = migrationTemplates()
    assert.equal(templates.get("published_media"), "T1")
    assert.equal(templates.get("memories"), "T4")
  })

  it("is absent from PARENT_OF, ARTWORK_OF, and CAPTION_OF", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "published_media"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "published_media"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.CAPTION_OF, "published_media"),
      false
    )
  })
})

describe("published_media live schema", { skip: !hasPb }, () => {
  let live
  let published
  let memories

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    live = cols.filter((c) => c.type !== "view" && !c.name.startsWith("_"))
    published = live.find((c) => c.name === "published_media")
    memories = live.find((c) => c.name === "memories")
  })

  it("exists and its list/view/create/update/delete rules match RULES.T1", () => {
    assert.ok(published, "published_media collection missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(published[key], RULES.T1[key]),
        true,
        key +
          " live " +
          JSON.stringify(published[key]) +
          " != " +
          JSON.stringify(RULES.T1[key])
      )
    }
  })

  it("memories is still T4", () => {
    assert.ok(memories, "memories collection missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(memories[key], RULES.T4[key]),
        true,
        "memories." +
          key +
          " live " +
          JSON.stringify(memories[key]) +
          " != " +
          JSON.stringify(RULES.T4[key])
      )
    }
    assert.equal(migrationTemplates().get("memories"), "T4")
  })

  it("carries source_memory, protected media, kind, and optional caption", () => {
    assert.ok(published, "published_media collection missing")
    const source = fieldByName(published, "source_memory")
    assert.ok(source, "source_memory missing")
    assert.equal(source.type, "relation")
    assert.equal(!!source.required, false)
    assert.equal(!!source.cascadeDelete, false)

    const media = fieldByName(published, "media")
    const memMedia = fieldByName(memories, "media")
    assert.ok(media, "media missing")
    assert.ok(memMedia, "memories.media missing")
    assert.equal(media.type, "file")
    assert.equal(!!media.protected, true)
    assert.equal(media.maxSelect, memMedia.maxSelect)
    assert.equal(media.maxSize, memMedia.maxSize)
    assert.deepEqual(media.mimeTypes || [], memMedia.mimeTypes || [])

    const kind = fieldByName(published, "kind")
    const memKind = fieldByName(memories, "kind")
    assert.ok(kind, "kind missing")
    assert.equal(kind.type, "select")
    assert.deepEqual(kind.values || [], memKind.values || [])

    const caption = fieldByName(published, "caption")
    assert.ok(caption, "caption missing")
    assert.equal(caption.type, "text")

    for (const name of FORBIDDEN_INGEST) {
      assert.equal(fieldByName(published, name), null, name)
    }
    assert.ok(fieldByName(published, "scope"), "scope missing")
    assert.ok(fieldByName(published, "created_by"), "created_by missing")
  })
})

describe("published_media promotion read", { skip: !hasPb }, () => {
  let admin
  let fixture
  let copy
  let orphan
  let fileRow

  before(async () => {
    admin = await authAdmin()
    fixture = await ensureReferenceFixture(admin)
    copy = await admin.collection("published_media").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id,
      source_memory: fixture.memories.kelbyPrivate,
      kind: "photo",
      caption: "promoted Gibraltar copy",
    })
    const throwaway = await admin.collection("memories").create({
      scope: fixture.scopes.D,
      created_by: fixture.users.kelby.id,
      kind: "note",
      caption: "throwaway source for null parent",
    })
    orphan = await admin.collection("published_media").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id,
      source_memory: throwaway.id,
      kind: "note",
      caption: "orphan after source delete",
    })
    await admin.collection("memories").delete(throwaway.id)
    fileRow = await admin.collection("published_media").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id,
      source_memory: fixture.memories.kelbyPrivate,
      kind: "photo",
      caption: "promoted file copy",
      media: new File([TINY_PNG], "promoted-gib.png", { type: "image/png" }),
    })
  })

  it("a second member of the target scope can list and view the copy", async () => {
    const jill = await authUser(fixture.users.jill.email, fixture.password)
    const listed = await jill.collection("published_media").getFullList()
    assert.ok(
      listed.some((r) => r.id === copy.id),
      "Jill must list the Scope B published_media row"
    )
    const viewed = await jill.collection("published_media").getOne(copy.id)
    assert.equal(viewed.id, copy.id)
    assert.equal(relationId(viewed.scope), fixture.scopes.B)
  })

  it("the original memories row stays author-only", async () => {
    const jill = await authUser(fixture.users.jill.email, fixture.password)
    await assert.rejects(
      () => jill.collection("memories").getOne(fixture.memories.kelbyPrivate),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403, "expected 404/403, got " + s)
        return true
      }
    )
  })

  it("anonymous request for the published row is 401/403/404", async () => {
    const anon = makeClient()
    await assert.rejects(
      () => anon.collection("published_media").getOne(copy.id),
      (err) => {
        const s = statusOf(err)
        assert.ok(
          s === 401 || s === 403 || s === 404,
          "expected 401/403/404, got " + s
        )
        return true
      }
    )
  })

  it("a traveler outside the target scope cannot read the row", async () => {
    const clint = await authUser(fixture.users.clint.email, fixture.password)
    await assert.rejects(
      () => clint.collection("published_media").getOne(copy.id),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403, "expected 404/403, got " + s)
        return true
      }
    )
  })

  it("readers accept a null source_memory after the original is gone", async () => {
    const leftover = await admin.collection("published_media").getOne(orphan.id)
    assert.equal(relationId(leftover.source_memory), null)
    const jill = await authUser(fixture.users.jill.email, fixture.password)
    const viewed = await jill.collection("published_media").getOne(orphan.id)
    assert.equal(viewed.id, orphan.id)
    assert.equal(relationId(viewed.source_memory), null)
  })

  it("a file token grants no access the record rules deny", async () => {
    const fresh = await admin.collection("published_media").getOne(fileRow.id)
    const filename = fileNameOf(fresh, "media")
    assert.ok(filename, "published_media row must have a media file")
    const baseFileUrl = admin.files.getURL(fresh, filename)

    const anonRes = await fetch(baseFileUrl)
    assert.ok(
      anonRes.status === 403 || anonRes.status === 404 || anonRes.status === 401,
      "anon expected deny, got HTTP " + anonRes.status
    )

    const clint = await authUser(fixture.users.clint.email, fixture.password)
    const clintToken = await clint.files.getToken()
    const clintRes = await fetch(
      baseFileUrl +
        (baseFileUrl.includes("?") ? "&" : "?") +
        "token=" +
        encodeURIComponent(clintToken)
    )
    assert.ok(
      clintRes.status === 403 ||
        clintRes.status === 404 ||
        clintRes.status === 401,
      "non-member file token expected deny, got HTTP " + clintRes.status
    )

    const jill = await authUser(fixture.users.jill.email, fixture.password)
    const jillToken = await jill.files.getToken()
    const jillRes = await fetch(
      baseFileUrl +
        (baseFileUrl.includes("?") ? "&" : "?") +
        "token=" +
        encodeURIComponent(jillToken)
    )
    assert.equal(
      jillRes.status,
      200,
      "target-scope member should read the file, got " + jillRes.status
    )
  })
})

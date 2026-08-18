/**
 * album_exclusions is T1. One row keeps one memory out of one album.
 * The row never crosses a scope. Contract amendment is a later step.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  URL as HARNESS_URL,
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  makeStamp,
  errStatus,
  client as makeClient,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const password = "TestPass-AlbumExclusions-2026!"

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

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

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

function indexList(col) {
  const raw = col && col.indexes
  if (Array.isArray(raw)) return raw
  return []
}

async function listAlbumMedia(token, albumId) {
  const res = await fetch(HARNESS_URL + "/api/tp/albums/" + albumId + "/media", {
    headers: { Authorization: token },
  })
  const text = await res.text()
  let body = null
  try {
    body = JSON.parse(text)
  } catch {
    body = text
  }
  return { status: res.status, body }
}

describe("album_exclusions migration inventory", () => {
  it("define() ships album_exclusions as T1", () => {
    assert.equal(migrationTemplates().get("album_exclusions"), "T1")
  })

  it("is absent from PARENT_OF, ARTWORK_OF, and CAPTION_OF", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "album_exclusions"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "album_exclusions"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.CAPTION_OF, "album_exclusions"),
      false
    )
  })
})

describe("album_exclusions live schema", { skip: !hasPb }, () => {
  let exclusions

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    exclusions = cols.find((c) => c.name === "album_exclusions")
  })

  it("exists and its list/view/create/update/delete rules match RULES.T1", () => {
    assert.ok(exclusions, "album_exclusions collection missing")
    assert.ok(RULES.T1, "RULES.T1 missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(exclusions[key], RULES.T1[key]),
        true,
        key +
          " live " +
          JSON.stringify(exclusions[key]) +
          " != " +
          JSON.stringify(RULES.T1[key])
      )
    }
    assert.ok(fieldByName(exclusions, "scope"), "scope missing")
    assert.ok(fieldByName(exclusions, "created_by"), "created_by missing")
  })

  it("carries album, memory, and reason", () => {
    assert.ok(exclusions, "album_exclusions collection missing")
    const album = fieldByName(exclusions, "album")
    assert.ok(album, "album missing")
    assert.equal(album.type, "relation")
    assert.equal(!!album.required, true)

    const memory = fieldByName(exclusions, "memory")
    assert.ok(memory, "memory missing")
    assert.equal(memory.type, "relation")
    assert.equal(!!memory.required, true)

    const reason = fieldByName(exclusions, "reason")
    assert.ok(reason, "reason missing")
    assert.equal(reason.type, "text")
  })

  it("ships a unique index on (album, memory)", () => {
    assert.ok(exclusions, "album_exclusions collection missing")
    const indexes = indexList(exclusions)
    const hit = indexes.find(
      (ix) =>
        /unique/i.test(String(ix)) &&
        /album/i.test(String(ix)) &&
        /memory/i.test(String(ix))
    )
    assert.ok(
      hit,
      "unique (album, memory) missing from " + JSON.stringify(indexes)
    )
  })
})

describe("album_exclusions live rows", { skip: !hasPb }, () => {
  let admin
  let owner
  let member
  let outsider
  let scope
  let albumKeep
  let albumOther
  let memory
  let mediaKeep
  let mediaOther
  let row

  before(async () => {
    admin = await authAdmin()
    const stamp = makeStamp()
    owner = await createUser(admin, {
      email: `ae-owner-${stamp}@tripplanner.test`,
      password,
      displayName: "Album Exclusion Owner",
    })
    member = await createUser(admin, {
      email: `ae-mem-${stamp}@tripplanner.test`,
      password,
      displayName: "Album Exclusion Member",
    })
    outsider = await createUser(admin, {
      email: `ae-out-${stamp}@tripplanner.test`,
      password,
      displayName: "Album Exclusion Outsider",
    })
    scope = await createScope(admin, {
      label: `ae-scope-${stamp}`,
      members: [owner.id, member.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    memory = await admin.collection("memories").create({
      scope: scope.id,
      created_by: owner.id,
      kind: "note",
      caption: "shared photo for both albums",
    })
    albumKeep = await admin.collection("albums").create({
      scope: scope.id,
      created_by: owner.id,
      audience_label: "family album " + stamp,
    })
    albumOther = await admin.collection("albums").create({
      scope: scope.id,
      created_by: owner.id,
      audience_label: "group album " + stamp,
    })
    mediaKeep = await admin.collection("album_media").create({
      scope: scope.id,
      created_by: owner.id,
      album: albumKeep.id,
      memory: memory.id,
    })
    mediaOther = await admin.collection("album_media").create({
      scope: scope.id,
      created_by: owner.id,
      album: albumOther.id,
      memory: memory.id,
    })
    row = await admin.collection("album_exclusions").create({
      scope: scope.id,
      created_by: owner.id,
      album: albumKeep.id,
      memory: memory.id,
      reason: "hold this one back from the family album",
    })
  })

  it("keeps one memory out of that album and leaves the other album unchanged (expected)", async () => {
    const pb = await authUser(member.email, password)
    const keep = await listAlbumMedia(pb.authStore.token, albumKeep.id)
    assert.equal(keep.status, 200, "member album list expected 200, got " + keep.status)
    const keepItems = Array.isArray(keep.body && keep.body.items)
      ? keep.body.items
      : []
    const keepHits = keepItems.filter(
      (r) => relationId(r.memory) === memory.id
    )
    assert.equal(
      keepHits.length,
      0,
      "member list must omit the excluded memory"
    )

    const other = await listAlbumMedia(pb.authStore.token, albumOther.id)
    assert.equal(other.status, 200, "other album list expected 200, got " + other.status)
    const otherItems = Array.isArray(other.body && other.body.items)
      ? other.body.items
      : []
    const otherHits = otherItems.filter(
      (r) => relationId(r.memory) === memory.id
    )
    assert.equal(
      otherHits.length,
      1,
      "member list must still return the other album's memory"
    )
    assert.equal(otherHits[0].id, mediaOther.id)
  })

  it("refuses a second exclusion for the same album and memory (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("album_exclusions").create({
          scope: scope.id,
          created_by: owner.id,
          album: albumKeep.id,
          memory: memory.id,
          reason: "duplicate pair",
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "duplicate expected 400, got " + s)
        return true
      }
    )
  })

  it("is readable by a member of the same scope (edge)", async () => {
    const pb = await authUser(member.email, password)
    const viewed = await pb.collection("album_exclusions").getOne(row.id)
    assert.equal(viewed.id, row.id)
    assert.equal(relationId(viewed.album), albumKeep.id)
    assert.equal(relationId(viewed.memory), memory.id)
    const listed = await pb.collection("album_exclusions").getFullList()
    assert.ok(
      listed.some((r) => r.id === row.id),
      "same-scope member must list the exclusion"
    )
    const otherAlbumHits = listed.filter(
      (r) => relationId(r.album) === albumOther.id && relationId(r.memory) === memory.id
    )
    assert.equal(otherAlbumHits.length, 0)
  })

  it("refuses an other-scope member the view and the write (error)", async () => {
    const pb = await authUser(outsider.email, password)
    await assert.rejects(
      () => pb.collection("album_exclusions").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "outsider view expected 403/404, got " + s)
        return true
      }
    )
    const listed = await pb.collection("album_exclusions").getFullList()
    assert.equal(
      listed.some((r) => r.id === row.id),
      false,
      "other-scope member must not list the exclusion"
    )
    await assert.rejects(
      () =>
        pb.collection("album_exclusions").create({
          scope: scope.id,
          created_by: outsider.id,
          album: albumKeep.id,
          memory: memory.id,
          reason: "outsider tries to reuse the row",
        }),
      (err) => {
        const s = errStatus(err)
        assert.ok(
          s === 403 || s === 400 || s === 404,
          "outsider create expected 400/403/404, got " + s
        )
        return true
      }
    )
    const used = await listAlbumMedia(pb.authStore.token, albumKeep.id)
    assert.ok(
      used.status === 403 || used.status === 404,
      "outsider album list expected 403/404, got " + used.status
    )
  })

  it("refuses an anonymous view (error)", async () => {
    const anon = makeClient()
    await assert.rejects(
      () => anon.collection("album_exclusions").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(
          s === 401 || s === 403 || s === 404,
          "anon view expected 401/403/404, got " + s
        )
        return true
      }
    )
  })
})

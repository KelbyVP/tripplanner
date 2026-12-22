/**
 * TripPlanner 51-collection x 8-actor x 5-operation ACL & SQLite 3-valued NULL
 * verification suite for migration 026 (scoped asset_workers + users self-PATCH).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { execFileSync } from "node:child_process"
import { readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const { RULES, SPINE_RULES, TEMPLATE_OF } = require(join(
  root,
  "host/pb_hooks/collection_rules.js"
))
const { specs, migrationFiles } = deriveCollectionFields()

const CONTRACT_MD = readFileSync(
  join(root, "docs/access-control-contract.md"),
  "utf8"
)

function parseContractCollections(md) {
  const section = md.split("## 5. Collection inventory")[1] || ""
  const until = section.split("## 6.")[0] || section
  const map = new Map()
  const re = /^\|\s*`([a-z0-9_]+)`\s*\|\s*([A-Za-z0-9]+)\s*\|/gm
  let m
  while ((m = re.exec(until)) !== null) {
    map.set(m[1], m[2])
  }
  return map
}

function evalPbRule(rule, ctx) {
  if (rule === null) return false
  if (rule === "") return true

  const evalAtom = (atom) => {
    const t = atom.trim()
    if (t === '@request.auth.id != ""' || t === "@request.auth.id != ''") {
      return Boolean(ctx.authId)
    }
    if (t === "id = @request.auth.id") return Boolean(ctx.authId) && ctx.record.id === ctx.authId
    if (t === "user = @request.auth.id") return Boolean(ctx.authId) && ctx.record.user === ctx.authId
    if (t === "created_by = @request.auth.id") {
      return Boolean(ctx.authId) && ctx.record.created_by === ctx.authId
    }
    if (t === "@request.auth.visible_peers.id ?= id") {
      return (ctx.visiblePeers || []).includes(ctx.record.id)
    }
    if (t === "members.id ?= @request.auth.id") return ctx.scope.members.includes(ctx.authId)
    if (t === "owners.id ?= @request.auth.id") return ctx.scope.owners.includes(ctx.authId)
    if (t === "scope.members.id ?= @request.auth.id") return ctx.scope.members.includes(ctx.authId)
    if (t === "scope.editors.id ?= @request.auth.id") return ctx.scope.editors.includes(ctx.authId)
    if (t === "scope.owners.id ?= @request.auth.id") return ctx.scope.owners.includes(ctx.authId)
    if (t === "participants.id ?= @request.auth.id") {
      return (ctx.record.participants || []).includes(ctx.authId)
    }
    // Correlated alias aw_s: both user AND scope bind to the same asset_workers row.
    if (
      t === "@collection.asset_workers:aw_s.user ?= @request.auth.id" ||
      t === "@collection.asset_workers:aw_s.scope ?= scope"
    ) {
      return (ctx.assetWorkerAssignments || []).some(
        (w) => w.user === ctx.authId && w.scope === ctx.record.scope
      )
    }
    if (t === "@collection.artworks.scope ?= scope") {
      return ctx.artworksScopes.includes(ctx.record.scope)
    }
    if (t === "@collection.captions.scope ?= scope") {
      return ctx.captionsScopes.includes(ctx.record.scope)
    }
    const issetMatch = t.match(/^@request\.body\.([a-z_]+):isset\s*=\s*false$/)
    if (issetMatch) return !(issetMatch[1] in (ctx.body || {}))
    throw new Error("Unhandled PB rule atom: " + t)
  }

  let pos = 0
  function skipWs() {
    while (pos < rule.length && /\s/.test(rule[pos])) pos++
  }
  function parseOr() {
    let left = parseAnd()
    while (true) {
      skipWs()
      if (rule.slice(pos, pos + 2) === "||") {
        pos += 2
        const right = parseAnd()
        left = left || right
      } else break
    }
    return left
  }
  function parseAnd() {
    let left = parsePrimary()
    while (true) {
      skipWs()
      if (rule.slice(pos, pos + 2) === "&&") {
        pos += 2
        const right = parsePrimary()
        left = left && right
      } else break
    }
    return left
  }
  function parsePrimary() {
    skipWs()
    if (rule[pos] === "(") {
      pos++
      const val = parseOr()
      skipWs()
      assert.equal(rule[pos], ")")
      pos++
      return val
    }
    const start = pos
    let depth = 0
    while (pos < rule.length) {
      if (rule[pos] === "(") depth++
      else if (rule[pos] === ")") {
        if (depth === 0) break
        depth--
      } else if (
        depth === 0 &&
        (rule.slice(pos, pos + 2) === "&&" || rule.slice(pos, pos + 2) === "||")
      ) {
        break
      }
      pos++
    }
    return evalAtom(rule.slice(start, pos))
  }
  const out = parseOr()
  skipWs()
  assert.equal(pos, rule.length, "Trailing unparsed rule text in: " + rule)
  return out
}

function runPython(pyScript) {
  const candidates = process.platform === "win32" ? ["python", "python3"] : ["python3", "python"]
  let lastErr = null
  for (const bin of candidates) {
    try {
      return execFileSync(bin, ["-c", pyScript], { encoding: "utf8" })
    } catch (err) {
      lastErr = err
    }
  }
  throw lastErr
}

describe("Migration 026 ACL Matrix & SQLite 3-Valued NULL Verification", () => {
  const contractCols = parseContractCollections(CONTRACT_MD)

  it("replays all 26 migrations cleanly and hardens users and correlated asset_workers rules", () => {
    assert.ok(migrationFiles.includes("026_tripplanner_security_hardening.js"))
    assert.equal(contractCols.size, 51)
    assert.equal(specs.get("users").updateRule, SPINE_RULES.users.updateRule)
    assert.match(specs.get("users").updateRule, /visible_peers:isset = false/)
    assert.match(specs.get("artworks").listRule, /@collection\.asset_workers:aw_s\.scope \?= scope/)
    assert.match(specs.get("trips").listRule, /@collection\.asset_workers:aw_s\.scope \?= scope/)
  })

  it("evaluates all 51 collections x 8 actors x 5 CRUD ops (2,040 evaluations) with zero cross-scope leaks", () => {
    const scopeA = {
      id: "scope_a",
      members: ["u_owner", "u_editor", "u_author", "u_viewer"],
      editors: ["u_owner", "u_editor"],
      owners: ["u_owner"],
    }
    const record = {
      id: "u_author",
      scope: "scope_a",
      user: "u_author",
      created_by: "u_author",
      participants: ["u_author"],
    }
    const actors = [
      { role: "anonymous", authId: "" },
      { role: "outsider", authId: "u_outsider", visiblePeers: [] },
      { role: "viewer", authId: "u_viewer", visiblePeers: ["u_author"] },
      { role: "author_member", authId: "u_author", visiblePeers: ["u_viewer"] },
      { role: "editor_non_author", authId: "u_editor", visiblePeers: ["u_author"] },
      { role: "owner", authId: "u_owner", visiblePeers: ["u_author"] },
      { role: "asset_worker", authId: "u_worker", visiblePeers: [] },
      { role: "foreign_scope_asset_worker", authId: "u_foreign_worker", visiblePeers: [] },
    ]

    let evalCount = 0
    for (const [colName, tpl] of contractCols.entries()) {
      const rules =
        colName === "users"
          ? SPINE_RULES.users
          : colName === "scopes"
          ? SPINE_RULES.scopes
          : RULES[TEMPLATE_OF[colName]]
      assert.ok(rules, `Missing rules for ${colName} (${tpl})`)

      for (const actor of actors) {
        const ctx = {
          authId: actor.authId,
          visiblePeers: actor.visiblePeers || [],
          scope: scopeA,
          record,
          body: {},
          assetWorkerAssignments: [
            { user: "u_worker", scope: "scope_a" },
            { user: "u_foreign_worker", scope: "scope_other" },
          ],
          artworksScopes: ["scope_a"],
          captionsScopes: [],
        }
        const canList = evalPbRule(rules.listRule, ctx)
        const canView = evalPbRule(rules.viewRule, ctx)
        const canCreate = evalPbRule(rules.createRule, ctx)
        const canUpdate = evalPbRule(rules.updateRule, ctx)
        const canDelete = evalPbRule(rules.deleteRule, ctx)
        evalCount += 5

        if (
          actor.role === "anonymous" ||
          actor.role === "outsider" ||
          actor.role === "foreign_scope_asset_worker"
        ) {
          assert.equal(canList, false, `${colName}: ${actor.role} must never list`)
          assert.equal(canView, false, `${colName}: ${actor.role} must never view`)
          if (
            (actor.role === "outsider" || actor.role === "foreign_scope_asset_worker") &&
            colName === "scopes"
          ) {
            assert.equal(canCreate, true)
          } else {
            assert.equal(canCreate, false, `${colName}: ${actor.role} must never create`)
          }
          assert.equal(canUpdate, false, `${colName}: ${actor.role} must never update`)
          assert.equal(canDelete, false, `${colName}: ${actor.role} must never delete`)
        }
        if (tpl === "T5") {
          assert.ok(!canList && !canView && !canCreate && !canUpdate && !canDelete)
        }
        if (colName === "backup_targets" && actor.role !== "owner") {
          assert.ok(!canList && !canView && !canUpdate)
        }
        if (actor.role === "asset_worker") {
          if (tpl === "T8") {
            assert.equal(canView, true)
            assert.equal(canUpdate, true)
            assert.equal(canCreate, false)
            assert.equal(canDelete, false)
          } else if (tpl === "T8R") {
            assert.equal(canView, true)
            assert.equal(canUpdate, false)
          } else {
            assert.equal(canView, false, `asset_worker must not view ${colName} (${tpl})`)
          }
        }
      }
    }
    assert.equal(evalCount, 51 * 8 * 5)
  })

  it("proves correlated asset_workers scope SQL fails closed under SQLite 3-valued NULL", () => {
    const pyScript = `
import json, sqlite3

con = sqlite3.connect(":memory:")
cur = con.cursor()
cur.executescript("""
CREATE TABLE scopes (id TEXT PRIMARY KEY);
CREATE TABLE scope_members (scope_id TEXT, user_id TEXT);
CREATE TABLE asset_workers (id TEXT PRIMARY KEY, user TEXT, scope TEXT);
CREATE TABLE artworks (id TEXT PRIMARY KEY, scope TEXT, title TEXT);
CREATE TABLE trips (id TEXT PRIMARY KEY, scope TEXT, name TEXT);

INSERT INTO scopes VALUES ('scope_1'), ('scope_2');
INSERT INTO scope_members VALUES ('scope_1', 'u_member_1');
INSERT INTO asset_workers VALUES
  ('aw1', 'u_worker_1', 'scope_1'),
  ('aw2', 'u_worker_2', 'scope_2'),
  ('aw3', 'u_null_worker', NULL);
INSERT INTO artworks VALUES
  ('art_s1', 'scope_1', 'Sunset'),
  ('art_s2', 'scope_2', 'Private Photo'),
  ('art_null', NULL, 'Orphan');
INSERT INTO trips VALUES
  ('trip_s1', 'scope_1', 'Hawaii'),
  ('trip_s2', 'scope_2', 'Private Trip');
""")

def query_artworks(auth_id):
    sql = """
    SELECT a.id FROM artworks a
    WHERE (? IS NOT NULL AND ? != '')
      AND (
        EXISTS (SELECT 1 FROM scope_members sm WHERE sm.scope_id = a.scope AND sm.user_id = ?)
        OR EXISTS (SELECT 1 FROM asset_workers aw_s WHERE aw_s.user = ? AND aw_s.scope = a.scope)
      )
    ORDER BY a.id
    """
    return [r[0] for r in cur.execute(sql, (auth_id, auth_id, auth_id, auth_id)).fetchall()]

def query_trips(auth_id):
    sql = """
    SELECT t.id FROM trips t
    WHERE (? IS NOT NULL AND ? != '')
      AND (
        EXISTS (SELECT 1 FROM scope_members sm WHERE sm.scope_id = t.scope AND sm.user_id = ?)
        OR (
          EXISTS (SELECT 1 FROM asset_workers aw_s WHERE aw_s.user = ? AND aw_s.scope = t.scope)
          AND EXISTS (SELECT 1 FROM artworks ar WHERE ar.scope = t.scope)
        )
      )
    ORDER BY t.id
    """
    return [r[0] for r in cur.execute(sql, (auth_id, auth_id, auth_id, auth_id)).fetchall()]

print(json.dumps({
    "anon_artworks": query_artworks(""),
    "null_auth_artworks": query_artworks(None),
    "worker1_artworks": query_artworks("u_worker_1"),
    "worker2_artworks": query_artworks("u_worker_2"),
    "null_worker_artworks": query_artworks("u_null_worker"),
    "worker1_trips": query_trips("u_worker_1"),
    "member1_artworks": query_artworks("u_member_1"),
}))
`
    const res = JSON.parse(runPython(pyScript))
    assert.deepEqual(res.anon_artworks, [])
    assert.deepEqual(res.null_auth_artworks, [])
    assert.deepEqual(res.worker1_artworks, ["art_s1"])
    assert.deepEqual(res.worker2_artworks, ["art_s2"])
    assert.deepEqual(res.null_worker_artworks, [])
    assert.deepEqual(res.worker1_trips, ["trip_s1"])
    assert.deepEqual(res.member1_artworks, ["art_s1"])
  })
})

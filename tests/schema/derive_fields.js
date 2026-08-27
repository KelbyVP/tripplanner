/**
 * Derive every collection's real field set by RUNNING the migrations.
 *
 * Support module for tests/schema/comparator_fields.test.js. Not a test file.
 *
 * `host/pb_migrations/` is the only place collections are defined (CLAUDE.md,
 * "Schema is code"). This module replays every migration's UP step, in the same
 * filename order PocketBase applies them, against an in-memory stand-in for the
 * PocketBase app. What comes out is the field set each collection actually has
 * -- not a list anyone maintains by hand, so a schema change is picked up the
 * moment the migration lands.
 *
 * This is a PURE derivation. No server, no port, no pb_data. `pb_hooks` is
 * loaded only because `define()` lives there and the migrations require it.
 *
 * The stand-in throws on anything it does not model, so an unmodelled
 * PocketBase API in a future migration fails the gate instead of silently
 * producing a short field list (which would make the comparator check pass for
 * the wrong reason).
 */

import { readFileSync, readdirSync } from "node:fs"
import { createRequire } from "node:module"
import path from "node:path"
import vm from "node:vm"
import { fileURLToPath } from "node:url"

const HERE = path.dirname(fileURLToPath(import.meta.url))
export const REPO_ROOT = path.resolve(HERE, "..", "..")
const MIGRATIONS_DIR = path.join(REPO_ROOT, "host", "pb_migrations")
const HOOKS_DIR = path.join(REPO_ROOT, "host", "pb_hooks")

/**
 * Fields PocketBase gives every base collection without anyone declaring them.
 * `id` is the only one; `created`/`updated` are NOT automatic -- they are
 * autodate fields a collection must declare, which is the whole point of this
 * gate. `define()` and `001_access_spine.js` now declare the pair, so the
 * replay reports it because the migrations write it, not because this list
 * hands it out.
 */
export const IMPLICIT_BASE_FIELDS = ["id"]

/**
 * The built-in `users` auth collection, which migration 001 finds rather than
 * creates. These are PocketBase 0.39's auth-collection defaults. Seeded, not
 * derived -- 001 cannot tell us fields it never wrote. Confirmed against a
 * throwaway `migrate up` on an empty dir: `users` carries created/updated.
 */
const SEEDED_USERS_FIELDS = [
  "id",
  "email",
  "emailVisibility",
  "verified",
  "password",
  "tokenKey",
  "created",
  "updated",
]

/**
 * Collections a migration resolves by PocketBase's generated id instead of by
 * name. tdd-01-architecture.md A.4 says no migration may do this. The one
 * offender, `1786677406_updated_artworks.js`, is retired, so this map is empty
 * and an unlisted generated id throws -- a NEW offender fails this gate loudly
 * rather than being quietly tolerated.
 */
export const GENERATED_ID_ALIASES = {}

class FieldList {
  constructor() {
    this.items = []
  }
  add(field) {
    this.items.push(field)
  }
  addAt(index, field) {
    this.items.splice(index, 0, field)
  }
  removeByName(name) {
    const at = this.items.findIndex((f) => f.name === name)
    if (at < 0) throw new Error("no field named " + name)
    this.items.splice(at, 1)
  }
  removeById(id) {
    const at = this.items.findIndex((f) => f.id === id)
    if (at < 0) throw new Error("no field with id " + id)
    this.items.splice(at, 1)
  }
  getByName(name) {
    const found = this.items.find((f) => f.name === name)
    if (!found) throw new Error("no field named " + name)
    return found
  }
  get(index) {
    return this.items[index]
  }
  get length() {
    return this.items.length
  }
  names() {
    return this.items.map((f) => String(f.name))
  }
}

class FakeCollection {
  constructor(spec, id) {
    spec = spec || {}
    this.id = id
    this.type = spec.type || "base"
    this.name = spec.name
    this.listRule = spec.listRule
    this.viewRule = spec.viewRule
    this.createRule = spec.createRule
    this.updateRule = spec.updateRule
    this.deleteRule = spec.deleteRule
    this.indexes = spec.indexes || []
    this.fields = new FieldList()
    for (const f of spec.fields || []) this.fields.add({ ...f })
  }
}

class FakeApp {
  constructor() {
    this.byName = new Map()
    this.seq = 0
    this.sql = []
    for (const name of ["users"]) {
      const col = new FakeCollection(
        { type: "auth", name, fields: SEEDED_USERS_FIELDS.map((n) => ({ name: n })) },
        "_pb_" + name + "_auth_"
      )
      this.byName.set(name, col)
    }
  }
  nextId() {
    this.seq += 1
    return "col_" + String(this.seq).padStart(4, "0")
  }
  findCollectionByNameOrId(key) {
    const name = String(key)
    if (this.byName.has(name)) return this.byName.get(name)
    if (/^pbc_/.test(name)) {
      const aliased = GENERATED_ID_ALIASES[name]
      if (aliased && this.byName.has(aliased)) return this.byName.get(aliased)
      throw new Error(
        "derive_fields: a migration resolves a collection by the generated id '" +
          name +
          "', which is not in GENERATED_ID_ALIASES. tdd-01-architecture.md A.4 " +
          "forbids this. Retire that migration, or map the id here and say why."
      )
    }
    for (const col of this.byName.values()) if (col.id === name) return col
    throw new Error("derive_fields: no collection '" + name + "'")
  }
  save(collection) {
    if (!collection || !collection.name) {
      throw new Error("derive_fields: app.save() on a nameless collection")
    }
    this.byName.set(collection.name, collection)
  }
  delete(collection) {
    if (collection && collection.name) this.byName.delete(collection.name)
  }
  // Migration 006's UP scans tasks for duplicate concern_key values. A virgin
  // dir has no rows, so an empty page is the honest answer.
  findRecordsByFilter() {
    return []
  }
  findAllRecords() {
    return []
  }
  // 012_autodate.js backfills its sentinel with SQL. A virgin dir has no rows,
  // so recording the statement and affecting nothing is the honest answer -
  // and it keeps the replay from throwing on a path a legacy dir does reach.
  db() {
    const log = this.sql
    const query = {
      bind() {
        return query
      },
      execute() {
        return { rowsAffected: 0 }
      },
      all() {
        return []
      },
      one() {
        return null
      },
    }
    return {
      newQuery(sql) {
        log.push(String(sql))
        return query
      },
    }
  }
}

function fieldCtor(defaultType) {
  return function (spec) {
    return { ...(spec || {}), type: (spec && spec.type) || defaultType }
  }
}

/**
 * Replay every migration UP, in filename order, and return
 * { collections: Map<name, string[]>, order: string[] }.
 */
export function deriveCollectionFields() {
  const app = new FakeApp()
  const files = readdirSync(MIGRATIONS_DIR)
    .filter((f) => f.endsWith(".js"))
    .sort()

  const pbGlobals = {
    Collection: function (spec) {
      return new FakeCollection(spec, app.nextId())
    },
    Field: fieldCtor("unknown"),
    TextField: fieldCtor("text"),
    NumberField: fieldCtor("number"),
    BoolField: fieldCtor("bool"),
    DateField: fieldCtor("date"),
    AutodateField: fieldCtor("autodate"),
    SelectField: fieldCtor("select"),
    JSONField: fieldCtor("json"),
    RelationField: fieldCtor("relation"),
    FileField: fieldCtor("file"),
    EmailField: fieldCtor("email"),
    URLField: fieldCtor("url"),
    EditorField: fieldCtor("editor"),
    GeoPointField: fieldCtor("geoPoint"),
    PasswordField: fieldCtor("password"),
  }

  // PocketBase hooks are CommonJS modules that run inside PocketBase's own
  // realm, where `Collection` and the *Field constructors are globals. They are
  // loaded with Node's OWN require, not into the vm context, for two reasons:
  // the replay then exercises the one real module rather than a second copy of
  // it, and a vm copy reports its own coverage under the same filename, which
  // shadows the production file's row in the gate's coverage table. The globals
  // the hooks expect are installed on globalThis for the length of the replay
  // and removed again below.
  const nodeRequire = createRequire(import.meta.url)
  const hookRequire = (spec, fromDir) => {
    const raw = String(spec)
    const target = raw.startsWith(".")
      ? path.resolve(fromDir, raw)
      : path.resolve(raw.split("/").join(path.sep))
    try {
      return nodeRequire(target)
    } catch (err) {
      throw new Error(
        "derive_fields: hook require('" + raw + "') failed at " + target + ": " + err.message
      )
    }
  }

  const sandbox = {
    console,
    __hooks: HOOKS_DIR.split(path.sep).join("/"),
    require: (spec) => hookRequire(spec, MIGRATIONS_DIR),
  }
  Object.assign(sandbox, pbGlobals)

  const applied = []
  sandbox.migrate = function (up) {
    applied.push(up)
  }

  const context = vm.createContext(sandbox)

  const savedGlobals = new Map()
  for (const key of Object.keys(pbGlobals)) {
    savedGlobals.set(key, globalThis[key])
    globalThis[key] = pbGlobals[key]
  }
  try {
    for (const file of files) {
      const src = readFileSync(path.join(MIGRATIONS_DIR, file), "utf8")
      applied.length = 0
      try {
        vm.runInContext(src, context, { filename: file })
      } catch (err) {
        throw new Error("derive_fields: could not load " + file + ": " + err.message)
      }
      if (applied.length !== 1) {
        throw new Error(
          "derive_fields: " + file + " called migrate() " + applied.length + " times"
        )
      }
      try {
        applied[0](app)
      } catch (err) {
        throw new Error("derive_fields: UP step of " + file + " threw: " + err.message)
      }
    }
  } finally {
    for (const [key, value] of savedGlobals) {
      if (value === undefined) delete globalThis[key]
      else globalThis[key] = value
    }
  }

  const collections = new Map()
  // `specs` is the same replay read at full width: rules, indexes and field
  // objects, not only field names. A suite that has to assert a rule string or
  // an index shape against the migrations would otherwise replay them a second
  // time in its own file, which is a second copy of this module.
  const specs = new Map()
  for (const [name, col] of app.byName) {
    const declared = col.fields.names()
    const all = new Set(IMPLICIT_BASE_FIELDS)
    for (const f of declared) all.add(f)
    collections.set(name, [...all].sort())
    specs.set(name, {
      name,
      type: col.type,
      listRule: col.listRule,
      viewRule: col.viewRule,
      createRule: col.createRule,
      updateRule: col.updateRule,
      deleteRule: col.deleteRule,
      indexes: (col.indexes || []).slice(),
      fields: col.fields.items.map((f) => ({ ...f })),
    })
  }
  return { collections, specs, migrationFiles: files }
}

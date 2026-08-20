/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure day_kinds pack reader. Tagged returns; never throws.
 * Libraries require this helper, not the twin.
 */

var FLAG_NAMES = ["is_moving", "has_departure_deadline", "spends_local_cash"]

function loadDayKinds(override) {
  var pack
  if (override === undefined) {
    pack = require("./day_kinds_pack.js")
  } else {
    pack = override
  }
  if (!pack || typeof pack !== "object" || !pack.kinds || typeof pack.kinds !== "object") {
    return { ok: false, pack: null, error: "missing" }
  }
  return { ok: true, pack: pack }
}

function kindIds(pack) {
  return Object.keys((pack && pack.kinds) || {})
}

function kindRow(pack, kind) {
  var k = String(kind || "").trim()
  if (!k) return { ok: false, row: null, error: "empty" }
  if (!pack || typeof pack !== "object" || !pack.kinds || typeof pack.kinds !== "object") {
    return { ok: false, row: null, error: "unknown" }
  }
  var row = pack.kinds[k]
  if (!row || typeof row !== "object") {
    return { ok: false, row: null, error: "unknown" }
  }
  return { ok: true, row: row }
}

function flag(pack, kind, name) {
  var row = kindRow(pack, kind)
  if (!row.ok) return { ok: false, value: false, error: row.error }
  if (FLAG_NAMES.indexOf(name) < 0) {
    return { ok: false, value: false, error: "flag" }
  }
  var v = row.row[name]
  if (typeof v !== "boolean") {
    return { ok: false, value: false, error: "flag" }
  }
  return { ok: true, value: v }
}

module.exports = {
  loadDayKinds: loadDayKinds,
  kindIds: kindIds,
  kindRow: kindRow,
  flag: flag,
}

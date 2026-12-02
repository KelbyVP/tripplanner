/**
 * One home for relation-id readers.
 *
 * Callers used to each declare `function asId`. The bodies disagreed on
 * primitives, and the disagreements are pinned by tests, so they stay named:
 *
 *   asId         a relation id. Falsy is "". An object without an id is "".
 *                Never String(object), which is "[object Object]".
 *   asIdList     a multi-relation. A bare id is a one-element list.
 *   asCoercedId  packing's reader. 0 is "0" and false is "false".
 *   asSeedId     the artwork seed tools. A truthy id is returned as stored.
 *   asWalkId     the walk request tool. A non-id value is String(value).
 */
function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    if (typeof val === "string") val = [val]
    else if (val.id) val = [val]
    else return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var v = val[i]
    if (!v) continue
    if (typeof v === "string") out.push(v)
    else if (v.id) out.push(String(v.id))
  }
  return out
}

function asCoercedId(v) {
  if (v == null) return ""
  if (typeof v === "string") return v
  if (typeof v === "object") {
    if (v.id != null) return String(v.id)
    return ""
  }
  return String(v)
}

function asSeedId(value) {
  if (!value) return ""
  if (typeof value === "string") return value
  return value.id || ""
}

function asWalkId(value) {
  if (value == null) return ""
  if (typeof value === "string") return value
  if (typeof value === "object" && value.id) return String(value.id)
  return String(value)
}

module.exports = {
  asId: asId,
  asIdList: asIdList,
  asCoercedId: asCoercedId,
  asSeedId: asSeedId,
  asWalkId: asWalkId,
}

/// <reference path="../pb_data/types.d.ts" />
/**
 * Scoped T5 reference read. Tokens come from the itinerary allow-list.
 */

var ALLOW_LIST = ["trips", "days", "occasions", "activities"]

function asId(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function fieldOf(row, name) {
  if (!row) return ""
  if (typeof row.get === "function") {
    try {
      return asId(row.get(name))
    } catch (err) {
      return ""
    }
  }
  return asId(row[name])
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    var one = asId(val)
    return one ? [one] : []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var id = asId(val[i])
    if (id) out.push(id)
  }
  return out
}

function recordPublicId(row) {
  if (!row) return ""
  if (row.id) return String(row.id)
  if (typeof row.get === "function") {
    try {
      return asId(row.get("id")) || asId(row.id)
    } catch (err) {
      return asId(row.id)
    }
  }
  return ""
}

// PocketBase JSON fields arrive as JSONRaw bytes, not a parsed object.
function coerceJsonRaw(value) {
  if (value == null) return value
  if (value && typeof value.string === "function") {
    try {
      return String(value.string())
    } catch (err) {
      return value
    }
  }
  if (Array.isArray(value) && value.length > 0) {
    var allBytes = true
    for (var i = 0; i < value.length; i++) {
      if (typeof value[i] !== "number") {
        allBytes = false
        break
      }
    }
    if (allBytes) {
      var text = ""
      for (var j = 0; j < value.length; j++) {
        text += String.fromCharCode(value[j])
      }
      var ch = text.charAt(0)
      if (ch === "{" || ch === "[") return text
    }
  }
  return value
}

function decodeJsonField(value) {
  var raw = coerceJsonRaw(value)
  if (raw == null || raw === "") return raw == null ? "" : raw
  if (typeof raw === "string") {
    var ch = raw.charAt(0)
    if (ch === "{" || ch === "[") {
      try {
        return JSON.parse(raw)
      } catch (err) {
        return raw
      }
    }
  }
  return raw
}

function fieldRaw(row, name) {
  if (!row) return ""
  var val
  if (typeof row.get === "function") {
    try {
      val = row.get(name)
    } catch (err) {
      return ""
    }
  } else {
    val = row[name]
  }
  if (val == null) return ""
  return decodeJsonField(val)
}

function firstQueryValue(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return val.trim()
  if (typeof val === "number" || typeof val === "boolean") return String(val).trim()
  if (Array.isArray(val)) return firstQueryValue(val[0])
  if (typeof val === "object") {
    if (val[0] != null) return firstQueryValue(val[0])
  }
  return ""
}

function normalizeQuery(raw) {
  if (!raw || typeof raw !== "object") return {}
  var scope = ""
  var subject = ""
  if (typeof raw.get === "function") {
    try {
      scope = firstQueryValue(raw.get("scope"))
    } catch (err) {}
    try {
      subject = firstQueryValue(raw.get("subject"))
    } catch (err2) {}
  }
  if (!scope) scope = firstQueryValue(raw.scope)
  if (!subject) subject = firstQueryValue(raw.subject)
  var out = {}
  if (scope) out.scope = scope
  if (subject) out.subject = subject
  return out
}

function isEmptyQuery(q) {
  if (!q || typeof q !== "object") return true
  var normalized = normalizeQuery(q)
  return !normalized.scope && !normalized.subject
}

function requestQuery(e) {
  try {
    if (e && typeof e.requestInfo === "function") {
      var info = e.requestInfo()
      if (info && info.query && !isEmptyQuery(info.query)) {
        return normalizeQuery(info.query)
      }
    }
  } catch (err) {}
  try {
    if (e && e.request && e.request.url && e.request.url.query) {
      return normalizeQuery(e.request.url.query)
    }
  } catch (err2) {}
  return {}
}

function parseReferenceQuery(query) {
  var map = normalizeQuery(query || {})
  if (!map.scope) return { ok: false, error: "scope is required" }
  var out = { ok: true, scope: map.scope }
  if (map.subject) out.subject = map.subject
  return out
}

function allowedTokensFromRows(scopeId, rows) {
  var want = String(scopeId || "")
  var set = {}
  rows = rows || {}
  for (var i = 0; i < ALLOW_LIST.length; i++) {
    var name = ALLOW_LIST[i]
    var list = Array.isArray(rows[name]) ? rows[name] : []
    for (var j = 0; j < list.length; j++) {
      if (fieldOf(list[j], "scope") !== want) continue
      var id = recordPublicId(list[j])
      if (id) set[name + "/" + id] = true
    }
  }
  var acts = Array.isArray(rows.activities) ? rows.activities : []
  for (var k = 0; k < acts.length; k++) {
    if (fieldOf(acts[k], "scope") !== want) continue
    var placeId = fieldOf(acts[k], "place")
    if (placeId) set["places/" + placeId] = true
  }
  return set
}

function mapPlace(row) {
  return {
    id: recordPublicId(row),
    name: fieldRaw(row, "name"),
    country: fieldRaw(row, "country"),
    coords: fieldRaw(row, "coords"),
    type: fieldRaw(row, "type"),
  }
}

function mapFact(row) {
  var src = []
  if (row && typeof row.get === "function") {
    try {
      src = asIdList(row.get("source"))
    } catch (err) {
      src = []
    }
  } else if (row) {
    src = asIdList(row.source)
  }
  return {
    id: recordPublicId(row),
    subject_ref: fieldRaw(row, "subject_ref"),
    key: fieldRaw(row, "key"),
    value: fieldRaw(row, "value"),
    source: src,
    observed_on: fieldRaw(row, "observed_on"),
    confidence: fieldRaw(row, "confidence"),
  }
}

function mapSource(row) {
  return {
    id: recordPublicId(row),
    name: fieldRaw(row, "name"),
    url: fieldRaw(row, "url"),
    attribution: fieldRaw(row, "attribution"),
    class: fieldRaw(row, "class"),
  }
}

function sourcesForFacts(facts, loadById) {
  var seen = {}
  var out = []
  var list = Array.isArray(facts) ? facts : []
  for (var i = 0; i < list.length; i++) {
    var ids = asIdList(list[i] && list[i].source)
    for (var j = 0; j < ids.length; j++) {
      var id = ids[j]
      if (!id || seen[id]) continue
      seen[id] = true
      var row
      try {
        row = loadById(id)
      } catch (err) {
        continue
      }
      if (!row) continue
      out.push(mapSource(row))
    }
  }
  return out
}

function filterReferencePayload(places, facts, tokens, subject) {
  var keep = tokens || {}
  if (subject) {
    if (!keep[subject]) return { places: [], facts: [] }
    keep = {}
    keep[subject] = true
  }
  var outPlaces = []
  var placeList = Array.isArray(places) ? places : []
  for (var i = 0; i < placeList.length; i++) {
    var pid = recordPublicId(placeList[i])
    if (pid && keep["places/" + pid]) outPlaces.push(mapPlace(placeList[i]))
  }
  var outFacts = []
  var factList = Array.isArray(facts) ? facts : []
  for (var j = 0; j < factList.length; j++) {
    var ref = String(fieldRaw(factList[j], "subject_ref") || "")
    if (ref && keep[ref]) outFacts.push(mapFact(factList[j]))
  }
  return { places: outPlaces, facts: outFacts }
}

function loadCollection(app, name) {
  if (!app || typeof app.findAllRecords !== "function") {
    throw new Error("reference: findAllRecords unavailable")
  }
  return app.findAllRecords(name) || []
}

function handleReference(e) {
  if (!e || !e.auth || !e.auth.id) {
    throw new UnauthorizedError("authentication required")
  }
  if (e.hasSuperuserAuth && e.hasSuperuserAuth()) {
    throw new ForbiddenError("reference read requires a user session")
  }
  var parsed = parseReferenceQuery(requestQuery(e))
  if (!parsed.ok) throw new BadRequestError(parsed.error)
  var app = e.app
  if (!app || typeof app.findRecordById !== "function") {
    throw new Error("reference: findRecordById unavailable")
  }
  var scope
  try {
    scope = app.findRecordById("scopes", parsed.scope)
  } catch (err) {
    throw new NotFoundError("not found")
  }
  if (!scope) throw new NotFoundError("not found")
  var members = asIdList(
    typeof scope.get === "function" ? scope.get("members") : scope.members
  )
  if (members.indexOf(String(e.auth.id)) < 0) {
    throw new NotFoundError("not found")
  }
  var rows = {
    trips: loadCollection(app, "trips"),
    days: loadCollection(app, "days"),
    occasions: loadCollection(app, "occasions"),
    activities: loadCollection(app, "activities"),
  }
  var tokens = allowedTokensFromRows(parsed.scope, rows)
  var payload = filterReferencePayload(
    loadCollection(app, "places"),
    loadCollection(app, "facts"),
    tokens,
    parsed.subject
  )
  payload.sources = sourcesForFacts(payload.facts, function (id) {
    return app.findRecordById("sources", id)
  })
  return e.json(200, payload)
}

module.exports = {
  asId: asId,
  fieldOf: fieldOf,
  asIdList: asIdList,
  recordPublicId: recordPublicId,
  parseReferenceQuery: parseReferenceQuery,
  requestQuery: requestQuery,
  allowedTokensFromRows: allowedTokensFromRows,
  filterReferencePayload: filterReferencePayload,
  mapSource: mapSource,
  sourcesForFacts: sourcesForFacts,
  handleReference: handleReference,
}

/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure trip timeline helpers (Brief 05).
 * No database, no network, no clock.
 * Cash geography: require cash_planner_lib only (Brief 04 K17/K18).
 */

var cash = require("./cash_planner_lib.js")
var dayKinds = require("./day_kinds_lib.js")

var OCCASION_KINDS = [
  "excursion",
  "dinner",
  "show",
  "pool",
  "transit",
  "lunch",
  "other",
]

var DAY_KINDS = dayKinds.kindIds(dayKinds.loadDayKinds().pack)

var EXPOSURE = ["indoor", "outdoor", "mixed"]
var ACTIVITY_LEVEL = ["low", "moderate", "high"]

var TIME_RE = /^(\d{2}):(\d{2})$/

/**
 * Accept only zero-padded HH:MM (00-23:00-59). Unpadded → null.
 * @returns {number|null} minutes 0..1439
 */
function parseShipTime(str) {
  if (str == null || str === "") return null
  var s = String(str).trim()
  var m = TIME_RE.exec(s)
  if (!m) return null
  var h = parseInt(m[1], 10)
  var min = parseInt(m[2], 10)
  if (h > 23 || min > 59) return null
  return h * 60 + min
}

function pad2(n) {
  return n < 10 ? "0" + n : String(n)
}

function asId(v) {
  return cash.asId(v)
}

function addDaysISO(iso, delta) {
  var p = String(iso).slice(0, 10).split("-")
  if (p.length !== 3) return ""
  var d = new Date(Date.UTC(+p[0], +p[1] - 1, +p[2]))
  d.setUTCDate(d.getUTCDate() + delta)
  return (
    d.getUTCFullYear() +
    "-" +
    pad2(d.getUTCMonth() + 1) +
    "-" +
    pad2(d.getUTCDate())
  )
}

function daysBetweenInclusive(start, end) {
  var out = []
  var cur = String(start).slice(0, 10)
  var last = String(end).slice(0, 10)
  if (!cur || !last || cur > last) return out
  var guard = 0
  while (cur <= last && guard < 400) {
    out.push(cur)
    cur = addDaysISO(cur, 1)
    guard++
  }
  return out
}

/**
 * Templates by day.kind. Each draft has stable template_id (not Escape-specific).
 * Natural uniqueness per day: kind + start (or template_id in seed maps).
 */
var TEMPLATES = {
  port: [
    {
      template_id: "port.transit.ashore",
      kind: "transit",
      label: "Ashore / tender",
      start: "08:00",
      end: "09:00",
      dress_code: "casual",
      exposure: "mixed",
      activity_level: "moderate",
    },
    {
      template_id: "port.excursion",
      kind: "excursion",
      label: "Port time / excursion",
      start: "09:00",
      end: "14:00",
      dress_code: "active / sportswear",
      exposure: "outdoor",
      activity_level: "high",
    },
    {
      template_id: "port.lunch",
      kind: "lunch",
      label: "Lunch ashore",
      start: "13:00",
      end: "14:30",
      dress_code: "casual",
      exposure: "mixed",
      activity_level: "low",
    },
    {
      template_id: "port.transit.return",
      kind: "transit",
      label: "Return to ship",
      start: "15:00",
      end: "16:30",
      dress_code: "casual",
      exposure: "mixed",
      activity_level: "moderate",
    },
    {
      template_id: "port.dinner",
      kind: "dinner",
      label: "Dinner onboard",
      start: "18:30",
      end: "21:00",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
    {
      template_id: "port.show",
      kind: "show",
      label: "Evening entertainment",
      start: "20:30",
      end: "22:00",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
  ],
  sea: [
    {
      template_id: "sea.pool",
      kind: "pool",
      label: "Pool / open deck",
      start: "10:00",
      end: "16:00",
      dress_code: "casual",
      exposure: "outdoor",
      activity_level: "low",
    },
    {
      template_id: "sea.dinner",
      kind: "dinner",
      label: "Dinner onboard",
      start: "18:30",
      end: "21:00",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
    {
      template_id: "sea.show",
      kind: "show",
      label: "Show / theater",
      start: "20:00",
      end: "21:30",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
  ],
  embark: [
    {
      template_id: "embark.transit",
      kind: "transit",
      label: "Embark / muster",
      start: "14:00",
      end: "17:00",
      dress_code: "casual",
      exposure: "mixed",
      activity_level: "moderate",
    },
    {
      template_id: "embark.dinner",
      kind: "dinner",
      label: "First night dinner",
      start: "18:30",
      end: "21:00",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
  ],
  disembark: [
    {
      template_id: "disembark.transit",
      kind: "transit",
      label: "Disembark / transfer",
      start: "06:30",
      end: "10:00",
      dress_code: "casual",
      exposure: "mixed",
      activity_level: "moderate",
    },
  ],
}

function flagDerivedDraft(kind, pack) {
  var moving = dayKinds.flag(pack, kind, "is_moving")
  if (moving.ok && moving.value) {
    return [
      {
        template_id: kind + ".transit",
        kind: "transit",
        label: "Travel",
        start: "08:00",
        end: "18:00",
        dress_code: "casual",
        exposure: "mixed",
        activity_level: "moderate",
      },
    ]
  }
  var spend = dayKinds.flag(pack, kind, "spends_local_cash")
  if (spend.ok && spend.value) {
    return [
      {
        template_id: kind + ".other",
        kind: "other",
        label: "Local day",
        start: "09:00",
        end: "17:00",
        dress_code: "casual",
        exposure: "outdoor",
        activity_level: "moderate",
      },
    ]
  }
  return [
    {
      template_id: kind + ".other",
      kind: "other",
      label: "At rest",
      start: "10:00",
      end: "18:00",
      dress_code: "casual",
      exposure: "indoor",
      activity_level: "low",
    },
  ]
}

function defaultOccasionsForDayKind(kind, packOverride) {
  var k = String(kind || "")
  if (Object.prototype.hasOwnProperty.call(TEMPLATES, k)) {
    return TEMPLATES[k].slice()
  }
  var loaded = dayKinds.loadDayKinds(packOverride)
  var row = loaded.ok ? dayKinds.kindRow(loaded.pack, k) : { ok: false }
  if (!row.ok) return []
  return flagDerivedDraft(k, loaded.pack)
}

/**
 * Optional evening dress for sea dinner/show on selected dates (caller supplies dates).
 * Pure lib does not hardcode Escape calendar dates.
 *
 * @param {object} day
 * @param {object[]} drafts
 * @param {object} [opts]
 * @param {Set|object|string[]} [opts.eveningDates] ISO dates that get evening dress
 */
function applyEveningSeaNights(day, drafts, opts) {
  opts = opts || {}
  var date = String(day.date || "").slice(0, 10)
  var evening = opts.eveningDates
  var hit = false
  if (!evening) return drafts
  if (typeof evening.has === "function") {
    hit = evening.has(date)
  } else if (Array.isArray(evening)) {
    hit = evening.indexOf(date) >= 0
  } else {
    hit = !!evening[date]
  }
  if (!hit) return drafts
  var out = []
  for (var i = 0; i < drafts.length; i++) {
    var d = Object.assign({}, drafts[i])
    if (d.kind === "show" || d.kind === "dinner") {
      d.dress_code = "evening"
    }
    out.push(d)
  }
  return out
}

function sortOccasions(occasions) {
  var list = Array.isArray(occasions) ? occasions.slice() : []
  list.sort(function (a, b) {
    var ma = parseShipTime(a && a.start)
    var mb = parseShipTime(b && b.start)
    if (ma == null && mb == null) {
      var la = String((a && a.label) || "")
      var lb = String((b && b.label) || "")
      if (la !== lb) return la < lb ? -1 : 1
      return String((a && a.id) || "").localeCompare(String((b && b.id) || ""))
    }
    if (ma == null) return 1
    if (mb == null) return -1
    if (ma !== mb) return ma - mb
    var la2 = String((a && a.label) || "")
    var lb2 = String((b && b.label) || "")
    if (la2 !== lb2) return la2 < lb2 ? -1 : 1
    return String((a && a.id) || "").localeCompare(String((b && b.id) || ""))
  })
  return list
}

function occasionsForDay(dayId, occasions) {
  var id = asId(dayId)
  var list = Array.isArray(occasions) ? occasions : []
  var out = []
  for (var i = 0; i < list.length; i++) {
    var o = list[i]
    if (asId(o.day_id || o.day) === id) out.push(o)
  }
  return sortOccasions(out)
}

function buildDayTimeline(day, occasions, activities) {
  var dayId = asId(day && (day.id || day.date))
  var occs = occasionsForDay(day && day.id ? day.id : dayId, occasions)
  var acts = Array.isArray(activities) ? activities : []
  var nested = []
  for (var i = 0; i < occs.length; i++) {
    var o = occs[i]
    var oid = asId(o.id)
    var aFor = []
    for (var j = 0; j < acts.length; j++) {
      if (asId(acts[j].occasion_id || acts[j].occasion) === oid) {
        aFor.push(acts[j])
      }
    }
    nested.push(Object.assign({}, o, { activities: aFor }))
  }
  return { day: day, occasions: nested }
}

function buildTripTimeline(days, occasions, activities) {
  var list = Array.isArray(days) ? days.slice() : []
  list.sort(function (a, b) {
    return String(a.date || "").localeCompare(String(b.date || ""))
  })
  var out = []
  for (var i = 0; i < list.length; i++) {
    out.push(buildDayTimeline(list[i], occasions, activities))
  }
  return out
}

function resolveActivityCountry(activity, occasionsById, daysById) {
  if (!activity) return ""
  var oid = asId(activity.occasion_id || activity.occasion)
  var occ = occasionsById && occasionsById[oid]
  if (!occ) return ""
  var did = asId(occ.day_id || occ.day)
  var day = daysById && daysById[did]
  if (!day) return ""
  return cash.normalizeCashCountry(day.country || "")
}

function activitiesForCash(activities, occasions, days) {
  var occBy = {}
  var dayBy = {}
  var olist = Array.isArray(occasions) ? occasions : []
  var dlist = Array.isArray(days) ? days : []
  for (var i = 0; i < olist.length; i++) {
    var o = olist[i]
    if (o && o.id) occBy[asId(o.id)] = o
  }
  for (var j = 0; j < dlist.length; j++) {
    var d = dlist[j]
    if (d && d.id) dayBy[asId(d.id)] = d
  }
  var alist = Array.isArray(activities) ? activities : []
  var out = []
  for (var k = 0; k < alist.length; k++) {
    var a = alist[k]
    if (!a || !a.cash_required) continue
    out.push({
      id: asId(a.id),
      name: a.name || a.label || "",
      cost: a.cost,
      cash_required: true,
      country: resolveActivityCountry(a, occBy, dayBy),
    })
  }
  return out
}

function validateOccasion(occ) {
  var errors = []
  if (!occ || typeof occ !== "object") {
    return { ok: false, errors: ["occasion required"] }
  }
  var kind = String(occ.kind || "")
  if (!kind || OCCASION_KINDS.indexOf(kind) < 0) {
    errors.push("kind invalid")
  }
  var start = occ.start
  var end = occ.end
  var sm = null
  var em = null
  if (start != null && String(start).trim() !== "") {
    sm = parseShipTime(start)
    if (sm == null) errors.push("start must be zero-padded HH:MM")
  }
  if (end != null && String(end).trim() !== "") {
    em = parseShipTime(end)
    if (em == null) errors.push("end must be zero-padded HH:MM")
  }
  if (sm != null && em != null && sm >= em) {
    errors.push("start must be before end")
  }
  if (occ.exposure != null && String(occ.exposure) !== "") {
    if (EXPOSURE.indexOf(String(occ.exposure)) < 0) {
      errors.push("exposure invalid")
    }
  }
  if (occ.activity_level != null && String(occ.activity_level) !== "") {
    if (ACTIVITY_LEVEL.indexOf(String(occ.activity_level)) < 0) {
      errors.push("activity_level invalid")
    }
  }
  return { ok: errors.length === 0, errors: errors }
}

function validateDay(day, packOverride) {
  var errors = []
  if (!day || typeof day !== "object") {
    return { ok: false, errors: ["day required"] }
  }
  if (!day.date || !/^\d{4}-\d{2}-\d{2}$/.test(String(day.date).slice(0, 10))) {
    errors.push("date required YYYY-MM-DD")
  }
  var loaded = dayKinds.loadDayKinds(packOverride)
  var kind = String(day.kind || "")
  var row = loaded.ok ? dayKinds.kindRow(loaded.pack, kind) : { ok: false }
  if (!row.ok) {
    errors.push("kind invalid")
  }
  var spend = loaded.ok
    ? dayKinds.flag(loaded.pack, kind, "spends_local_cash")
    : { ok: false, value: false }
  if (
    spend.value === true &&
    (day.country == null || String(day.country).trim() === "")
  ) {
    errors.push("country required")
  }
  return { ok: errors.length === 0, errors: errors }
}

function assertParentScope(childScope, parentScope) {
  var c = asId(childScope)
  var p = asId(parentScope)
  if (!c || !p) return false
  return c === p
}

/**
 * Expand [start..end] inclusive. Existing days (by date) preserved.
 * Gaps filled as sea with empty country/currency. Does not invent ports.
 */
function expandCalendar(start, end, existingDays) {
  var known = {}
  var list = Array.isArray(existingDays) ? existingDays : []
  for (var i = 0; i < list.length; i++) {
    var d = list[i]
    var key = String(d.date || "").slice(0, 10)
    if (key) known[key] = d
  }
  var dates = daysBetweenInclusive(start, end)
  var out = []
  for (var j = 0; j < dates.length; j++) {
    var dt = dates[j]
    if (known[dt]) {
      out.push(Object.assign({}, known[dt], { date: dt }))
    } else {
      out.push({
        date: dt,
        kind: "sea",
        place_name: "",
        country: "",
        currency: "",
      })
    }
  }
  return out
}

/**
 * Materialize occasion drafts for a day plain.
 * @param {object} day
 * @param {object} [opts] eveningDates for sea packing pressure (Escape seed supplies)
 */
function materializeOccasionsForDay(day, opts) {
  var drafts = defaultOccasionsForDayKind(day.kind)
  if (String(day.kind) === "sea") {
    drafts = applyEveningSeaNights(day, drafts, opts)
  }
  return drafts
}

/** Natural key for template drafts on a day: kind + start (unique in templates). */
function occasionDraftKey(dayId, draft) {
  return (
    asId(dayId) +
    "|" +
    String((draft && draft.kind) || "") +
    "|" +
    String((draft && draft.start) || "")
  )
}

module.exports = {
  OCCASION_KINDS: OCCASION_KINDS,
  DAY_KINDS: DAY_KINDS,
  parseShipTime: parseShipTime,
  defaultOccasionsForDayKind: defaultOccasionsForDayKind,
  materializeOccasionsForDay: materializeOccasionsForDay,
  applyEveningSeaNights: applyEveningSeaNights,
  occasionDraftKey: occasionDraftKey,
  sortOccasions: sortOccasions,
  occasionsForDay: occasionsForDay,
  buildDayTimeline: buildDayTimeline,
  buildTripTimeline: buildTripTimeline,
  resolveActivityCountry: resolveActivityCountry,
  activitiesForCash: activitiesForCash,
  validateOccasion: validateOccasion,
  validateDay: validateDay,
  assertParentScope: assertParentScope,
  expandCalendar: expandCalendar,
  daysBetweenInclusive: daysBetweenInclusive,
  asId: asId,
}

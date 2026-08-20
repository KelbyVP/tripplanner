/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure cash planner (Brief 04).
 * No database, no network, no clock.
 * Loaded by Node tests via createRequire.
 */

var packModule = require("./cash_defaults_pack.js")
var reminders = require("./reminders_lib.js")
var dayKinds = require("./day_kinds_lib.js")

var ACTIVE_CASH_PACK_VERSION = "2026.08.1"
var asId = reminders.asId

var KNOWN_COUNTRY_KEYS = [
  "Canada",
  "Portugal",
  "Spain",
  "USA",
  "UK territory",
]

var COUNTRY_ALIASES = {
  gibraltar: "UK territory",
  "uk territory": "UK territory",
  canada: "Canada",
  portugal: "Portugal",
  spain: "Spain",
  usa: "USA",
  "united states": "USA",
  "united states of america": "USA",
}

function loadCashPack(override) {
  var pack = override || packModule
  if (!pack || typeof pack !== "object") {
    throw new Error("loadCashPack: pack object required")
  }
  if (!pack.pack_version) {
    throw new Error("loadCashPack: pack_version required")
  }
  if (!pack.countries || typeof pack.countries !== "object") {
    throw new Error("loadCashPack: countries object required")
  }
  if (
    pack.default_cash_operator == null ||
    typeof pack.default_cash_operator !== "number" ||
    !isFinite(pack.default_cash_operator)
  ) {
    throw new Error("loadCashPack: default_cash_operator number required")
  }
  return pack
}

/**
 * Canonical pack / DAY_DEFS country key. NOT entry regime ids.
 */
function normalizeCashCountry(countryStr, knownKeys) {
  if (countryStr == null) return ""
  var s = String(countryStr).trim()
  if (!s) return ""
  var keys = Array.isArray(knownKeys) && knownKeys.length ? knownKeys : KNOWN_COUNTRY_KEYS
  for (var i = 0; i < keys.length; i++) {
    if (keys[i] === s) return keys[i]
  }
  var lower = s.toLowerCase()
  if (Object.prototype.hasOwnProperty.call(COUNTRY_ALIASES, lower)) {
    return COUNTRY_ALIASES[lower]
  }
  for (var j = 0; j < keys.length; j++) {
    if (String(keys[j]).toLowerCase() === lower) return keys[j]
  }
  return ""
}

/**
 * Port-day count map (K18): spends_local_cash days, country non-empty.
 * Pass pack country keys so a new pack country is counted (C19).
 * day_kinds pack is arg 3; arg 2 stays C19 knownKeys.
 */
function portDaysByCountry(days, knownKeys, dayKindsOverride) {
  var packLoaded = dayKinds.loadDayKinds(dayKindsOverride)
  if (!packLoaded.ok) throw new Error("day_kinds: pack required")
  var pack = packLoaded.pack
  var out = {}
  var list = Array.isArray(days) ? days : []
  for (var i = 0; i < list.length; i++) {
    var d = list[i] || {}
    var kind = String(d.kind || "")
    var f = dayKinds.flag(pack, kind, "spends_local_cash")
    if (!f.ok && f.error === "empty") continue
    if (!f.ok) throw new Error("portDaysByCountry: unknown day kind: " + kind)
    if (!f.value) continue
    var c = normalizeCashCountry(d.country, knownKeys)
    if (!c) continue
    out[c] = (out[c] || 0) + 1
  }
  return out
}

/** Assert KNOWN_COUNTRY_KEYS, COUNTRY_ALIASES, and pack.countries agree. */
function assertCountryMapsConsistent(pack) {
  pack = loadCashPack(pack)
  var issues = []
  var packKeys = Object.keys(pack.countries || {})
  var packSet = {}
  for (var p = 0; p < packKeys.length; p++) {
    packSet[packKeys[p]] = true
    var got = normalizeCashCountry(packKeys[p])
    if (got !== packKeys[p]) {
      issues.push(
        "pack country " + JSON.stringify(packKeys[p]) +
        " normalizes to " + JSON.stringify(got)
      )
    }
  }
  for (var i = 0; i < KNOWN_COUNTRY_KEYS.length; i++) {
    var k = KNOWN_COUNTRY_KEYS[i]
    if (!packSet[k]) {
      issues.push(
        "KNOWN_COUNTRY_KEYS " + JSON.stringify(k) + " missing from pack.countries"
      )
    }
  }
  var aliasKeys = Object.keys(COUNTRY_ALIASES)
  for (var a = 0; a < aliasKeys.length; a++) {
    var alias = aliasKeys[a]
    var target = COUNTRY_ALIASES[alias]
    if (!packSet[target]) {
      issues.push(
        "COUNTRY_ALIASES " + JSON.stringify(alias) + " -> " +
        JSON.stringify(target) + " missing from pack.countries"
      )
    }
  }
  return { ok: issues.length === 0, issues: issues }
}

/**
 * Greedy denomination allocation (K20).
 * prefs: largest→smallest note values as strings.
 * Sum of (count * note) always equals amount. Leftover after preferred notes
 * lands on key "1" (unit remainder) so totals stay exact.
 */
function allocateDenominations(amount, prefs) {
  var n = Math.round(Number(amount) || 0)
  if (n < 0) n = 0
  var prefList = Array.isArray(prefs) && prefs.length ? prefs.slice() : ["20", "10", "5"]
  var notes = []
  for (var i = 0; i < prefList.length; i++) {
    var v = parseInt(String(prefList[i]), 10)
    if (!isFinite(v) || v <= 0) continue
    notes.push(v)
  }
  if (!notes.length) notes = [1]
  notes.sort(function (a, b) {
    return b - a
  })
  var counts = {}
  var remaining = n
  for (var j = 0; j < notes.length; j++) {
    var note = notes[j]
    var c = Math.floor(remaining / note)
    counts[String(note)] = c
    remaining -= c * note
  }
  if (remaining > 0) {
    counts["1"] = (counts["1"] || 0) + remaining
  }
  return counts
}

function lineAmount(line, partySize, portDayCount) {
  var unit = String(line.unit || "flat")
  var ua = Number(line.unit_amount)
  if (!isFinite(ua)) return null
  var ps = partySize > 0 ? partySize : 1
  var pd = portDayCount > 0 ? portDayCount : 0
  if (unit === "flat") return ua
  if (unit === "per_person") return ua * ps
  if (unit === "per_port_day") return ua * pd
  if (unit === "per_person_per_port_day") return ua * ps * pd
  return ua
}

function mergePlan(existing, builtFromPack, opts) {
  opts = opts || {}
  if (opts.forcePack === true) {
    var forced = Object.assign({}, builtFromPack)
    forced.user_edited = false
    return forced
  }
  if (!existing) {
    var fresh = Object.assign({}, builtFromPack)
    fresh.user_edited = false
    return fresh
  }
  if (existing.user_edited === true) {
    return {
      trip_id: existing.trip_id || builtFromPack.trip_id,
      scope_id: existing.scope_id || builtFromPack.scope_id,
      country: existing.country || builtFromPack.country,
      currency: existing.currency || builtFromPack.currency,
      party_size: existing.party_size,
      amount: existing.amount,
      denominations: existing.denominations,
      lines: existing.lines,
      reasons: existing.reasons,
      guidance: existing.guidance,
      pack_version: existing.pack_version,
      status: existing.status || "draft",
      user_edited: true,
      actual_amount: existing.actual_amount,
      notes: existing.notes || "",
    }
  }
  var rebuilt = Object.assign({}, builtFromPack)
  rebuilt.user_edited = false
  return rebuilt
}

function buildCashPlans(input) {
  if (!input || typeof input !== "object") {
    throw new Error("buildCashPlans: input object required")
  }
  var trip = input.trip || {}
  var days = Array.isArray(input.days) ? input.days : []
  var pack = loadCashPack(input.pack)
  var opts = input.opts || {}
  var scopeId = asId(opts.scope_id)
  if (!scopeId) {
    throw new Error("buildCashPlans: opts.scope_id required")
  }
  var partySize =
    typeof opts.party_size === "number" && opts.party_size > 0
      ? Math.trunc(opts.party_size)
      : pack.default_party_size || 2
  var known = Object.keys(pack.countries || {})
  var portMap = portDaysByCountry(days, known, input.dayKinds)
  var existingList = Array.isArray(opts.existingPlans) ? opts.existingPlans : []
  var existingByCountry = {}
  for (var e = 0; e < existingList.length; e++) {
    var ep = existingList[e]
    var ec = normalizeCashCountry(ep.country, known)
    if (!ec) continue
    if (asId(ep.scope_id || ep.scope) && asId(ep.scope_id || ep.scope) !== scopeId) {
      continue
    }
    existingByCountry[ec] = ep
  }

  // Countries that appear on spends_local_cash days with a pack entry
  var countrySet = {}
  var portKeys = Object.keys(portMap)
  for (var pk = 0; pk < portKeys.length; pk++) {
    var nc = portKeys[pk]
    if (!pack.countries[nc]) continue
    countrySet[nc] = true
  }

  // Optional activity lines
  var activityLinesByCountry = {}
  var activities = Array.isArray(opts.activities) ? opts.activities : []
  for (var a = 0; a < activities.length; a++) {
    var act = activities[a]
    if (!act || !act.cash_required) continue
    var ac = normalizeCashCountry(act.country, known)
    if (!ac) continue
    var unitAmount = act.cost
    if (unitAmount == null || !isFinite(Number(unitAmount))) {
      unitAmount = pack.default_cash_operator
    }
    if (unitAmount == null || !isFinite(Number(unitAmount))) continue
    if (!activityLinesByCountry[ac]) activityLinesByCountry[ac] = []
    activityLinesByCountry[ac].push({
      id: "activity:" + asId(act.id || a),
      category: "operator",
      label: act.name || "Cash operator",
      unit: "flat",
      unit_amount: Number(unitAmount),
      amount: Number(unitAmount),
      source: "activity",
      note: "",
    })
  }

  var countries = Object.keys(countrySet).sort()
  var out = []
  for (var c = 0; c < countries.length; c++) {
    var country = countries[c]
    var cfg = pack.countries[country]
    if (!cfg) continue
    var portDays = portMap[country] || 0
    var lines = []
    var packLines = Array.isArray(cfg.lines) ? cfg.lines : []
    for (var li = 0; li < packLines.length; li++) {
      var pl = packLines[li]
      var amt = lineAmount(pl, partySize, portDays)
      if (amt == null) continue
      lines.push({
        id: pl.id || "line" + li,
        category: pl.category || "",
        label: pl.label || pl.id || "",
        unit: pl.unit || "flat",
        unit_amount: Number(pl.unit_amount),
        amount: amt,
        source: "pack",
        note: pl.note || "",
      })
    }
    var extra = activityLinesByCountry[country] || []
    for (var xi = 0; xi < extra.length; xi++) lines.push(extra[xi])

    var total = 0
    var reasons = []
    for (var t = 0; t < lines.length; t++) {
      total += Number(lines[t].amount) || 0
      if (lines[t].category) reasons.push(lines[t].category)
    }
    total = Math.round(total)

    var prefs = cfg.denominations_pref || ["20", "10", "5"]
    var built = {
      trip_id: asId(trip.id),
      scope_id: scopeId,
      country: country,
      currency: cfg.currency || "",
      party_size: partySize,
      amount: total,
      denominations: allocateDenominations(total, prefs),
      lines: lines,
      reasons: reasons,
      guidance: cfg.guidance || {},
      pack_version: pack.pack_version,
      status: "draft",
      user_edited: false,
      actual_amount: null,
      notes: "",
      include_in_bank_order: cfg.include_in_bank_order !== false,
    }
    var merged = mergePlan(existingByCountry[country], built, opts)
    out.push(merged)
  }
  return out
}

function filterPlansForBankOrder(allTripPlans, bankOrderScopeIds) {
  var set = {}
  var ids = Array.isArray(bankOrderScopeIds) ? bankOrderScopeIds : []
  for (var i = 0; i < ids.length; i++) {
    var id = asId(ids[i])
    if (id) set[id] = true
  }
  var plans = Array.isArray(allTripPlans) ? allTripPlans : []
  var out = []
  for (var p = 0; p < plans.length; p++) {
    var sid = asId(plans[p].scope_id || plans[p].scope)
    if (sid && set[sid]) out.push(plans[p])
  }
  return out
}

/**
 * Roll plans into bank-order summary (local currencies).
 */
function summarizeForCashOrder(plans, opts) {
  opts = opts || {}
  var list = Array.isArray(plans) ? plans : []
  if (opts.bank_order_scope_ids) {
    list = filterPlansForBankOrder(list, opts.bank_order_scope_ids)
  }
  var includeHome = opts.includeHomeCurrency === true
  var home = String(opts.home_currency || "USD").toUpperCase()
  var byCurrency = {}
  var byCountry = []
  for (var i = 0; i < list.length; i++) {
    var pl = list[i]
    if (pl.include_in_bank_order === false) continue
    var cur = String(pl.currency || "").toUpperCase()
    if (!cur) continue
    if (!includeHome && cur === home) continue
    var amt = Number(pl.amount) || 0
    if (!byCurrency[cur]) byCurrency[cur] = 0
    byCurrency[cur] += amt
    byCountry.push({
      country: pl.country,
      currency: cur,
      amount: amt,
      scope_id: asId(pl.scope_id || pl.scope),
    })
  }
  var currencies = Object.keys(byCurrency).sort()
  var totals = []
  for (var c = 0; c < currencies.length; c++) {
    totals.push({
      currency: currencies[c],
      amount: Math.round(byCurrency[currencies[c]]),
    })
  }
  return { totals: totals, by_country: byCountry, pack_version: opts.pack_version || "" }
}

/** Test helper / defensive scan only — policy uses amount_bearing flag. */
function isAmountBearingDetail(detail) {
  if (!detail) return false
  return /(?:CAD|EUR|GBP|USD)\s*\d+/i.test(String(detail))
}

function genericCashOrderDetail() {
  return "Order foreign cash before sailing. Open cash plans for amounts. Estimates only."
}

/** Unique non-empty plan scope ids, first-seen order. */
function uniquePlanScopes(planScopeIds) {
  var scopes = []
  var seen = {}
  var list = Array.isArray(planScopeIds) ? planScopeIds : []
  for (var i = 0; i < list.length; i++) {
    var s = asId(list[i])
    if (!s || seen[s]) continue
    seen[s] = true
    scopes.push(s)
  }
  return scopes
}

function ambiguousBankDetail(scopes) {
  return (
    "Ambiguous bank scope: " +
    scopes.join(", ") +
    ". Name one bank scope. Open cash plans after that pick."
  )
}

/**
 * Build 0–1 cash_order prompt for evaluate.
 * Requires opts.bank_order_scope_id — if missing, return [].
 * Two or more plan scopes is the exception: name the ambiguity, never drop
 * the prompt (C33).
 * Sets amount_bearing: true only when detail carries currency amounts and
 * bank scope is not trip primary.
 */
function buildCashOrderPrompt(tripPlain, summary, opts) {
  opts = opts || {}
  var trip = tripPlain || {}
  var start = trip.start ? String(trip.start).slice(0, 10) : ""
  if (!start) return []
  var tripId = asId(trip.id || "t")
  var tripPrimary = asId(trip.scope_id || trip.scope)
  var bankScope = asId(opts.bank_order_scope_id)
  var planScopes = uniquePlanScopes(opts.plan_scope_ids)
  if (!bankScope && planScopes.length > 1) {
    return [
      {
        concern_key: "trip:" + tripId + ":cash_order",
        deadline: start,
        remediation_days: 14,
        buffer_days: 3,
        title: "Order foreign cash",
        module: "budget",
        source: "trip",
        scope_id: tripPrimary,
        detail: ambiguousBankDetail(planScopes),
        amount_bearing: false,
        pack_version: (summary && summary.pack_version) || "",
        trip_id: tripId,
      },
    ]
  }
  if (!bankScope) return []
  var sum = summary || { totals: [], by_country: [] }
  var totals = Array.isArray(sum.totals) ? sum.totals : []

  // Hard rule: never amount-bearing detail on trip primary scope
  var allowAmounts = Boolean(bankScope && tripPrimary && bankScope !== tripPrimary)
  var detail = ""
  var amountBearing = false

  if (!allowAmounts) {
    detail = genericCashOrderDetail()
    amountBearing = false
  } else if (totals.length) {
    var parts = []
    for (var i = 0; i < totals.length; i++) {
      var t = totals[i]
      var countries = []
      var bc = sum.by_country || []
      for (var j = 0; j < bc.length; j++) {
        if (String(bc[j].currency).toUpperCase() === String(t.currency).toUpperCase()) {
          countries.push(bc[j].country)
        }
      }
      var label = countries.length ? countries.join("+") : t.currency
      parts.push(t.currency + " " + t.amount + " (" + label + ")")
    }
    detail =
      "Order before sailing. Estimate:\n" +
      parts.join(" · ") +
      ".\nPrefer small notes. Port ATMs charge fees. Estimates only — edit cash plans if needed."
    if (sum.pack_version) detail += "\npack " + sum.pack_version
    amountBearing = true
  } else {
    detail =
      "Order foreign cash before sailing. Lead time applies even when plan lines are empty."
    amountBearing = false
  }
  if (detail.length > 1000) detail = detail.slice(0, 997) + "..."

  return [
    {
      concern_key: "trip:" + tripId + ":cash_order",
      deadline: start,
      remediation_days: 14,
      buffer_days: 3,
      title: "Order foreign cash",
      module: "budget",
      source: "trip",
      scope_id: bankScope,
      detail: detail,
      amount_bearing: amountBearing,
      pack_version: sum.pack_version || "",
      trip_id: tripId,
    },
  ]
}

/**
 * Resolve bank-order scope (single algorithm).
 * 1) explicit bank_order_scope_id
 * 2) opts.escape_bank_order_scope_id (caller decides Escape; no reservation hardcode here)
 * 3) unique plan scope ids if length === 1
 * 4) null
 */
function resolveBankOrderScope(opts, planScopeIds, tripPlain) {
  opts = opts || {}
  if (opts.bank_order_scope_id) return asId(opts.bank_order_scope_id) || null
  if (opts.escape_bank_order_scope_id) {
    return asId(opts.escape_bank_order_scope_id) || null
  }
  var scopes = uniquePlanScopes(planScopeIds)
  if (scopes.length === 1) return scopes[0]
  return null
}

/** Resolve include_in_bank_order from pack for a country key. */
function includeInBankOrder(pack, country) {
  pack = pack || loadCashPack()
  var key = normalizeCashCountry(country, Object.keys(pack.countries || {}))
  if (!key || !pack.countries[key]) return true
  return pack.countries[key].include_in_bank_order !== false
}

function reconcileCashPlans(plans, expenses, opts) {
  opts = opts || {}
  var planList = Array.isArray(plans) ? plans : []
  var expList = Array.isArray(expenses) ? expenses : []
  var dayCountry = opts.dayCountryMap || {}
  var rows = []
  var unallocated = []

  var planIndex = {}
  for (var i = 0; i < planList.length; i++) {
    var p = planList[i]
    var key =
      asId(p.scope_id || p.scope) +
      "|" +
      normalizeCashCountry(p.country) +
      "|" +
      String(p.currency || "").toUpperCase()
    planIndex[key] = {
      plan: p,
      actual: 0,
      expense_ids: [],
    }
  }

  for (var e = 0; e < expList.length; e++) {
    var ex = expList[e]
    var method = ex.payment_method
    if (method == null || method === "") {
      unallocated.push({ expense: ex, reason: "unknown_payment_method" })
      continue
    }
    if (String(method) !== "cash") continue

    var scope = asId(ex.scope_id || ex.scope)
    var country = normalizeCashCountry(ex.country)
    if (!country && ex.day_id && dayCountry[asId(ex.day_id)]) {
      country = normalizeCashCountry(dayCountry[asId(ex.day_id)])
    }
    if (!country && ex.day && dayCountry[asId(ex.day)]) {
      country = normalizeCashCountry(dayCountry[asId(ex.day)])
    }
    if (!country) {
      unallocated.push({ expense: ex, reason: "no_country" })
      continue
    }
    var cur = String(ex.currency || "").toUpperCase()
    var pkey = scope + "|" + country + "|" + cur
    if (!planIndex[pkey]) {
      unallocated.push({ expense: ex, reason: "no_matching_plan" })
      continue
    }
    planIndex[pkey].actual += Number(ex.amount) || 0
    planIndex[pkey].expense_ids.push(asId(ex.id))
  }

  var keys = Object.keys(planIndex)
  for (var k = 0; k < keys.length; k++) {
    var row = planIndex[keys[k]]
    var planned = Number(row.plan.amount) || 0
    var actual = Math.round(row.actual)
    rows.push({
      country: row.plan.country,
      currency: row.plan.currency,
      planned: planned,
      actual: actual,
      delta: actual - planned,
      expense_ids: row.expense_ids,
      scope_id: asId(row.plan.scope_id || row.plan.scope),
    })
  }

  return { rows: rows, unallocated: unallocated }
}

module.exports = {
  ACTIVE_CASH_PACK_VERSION: ACTIVE_CASH_PACK_VERSION,
  loadCashPack: loadCashPack,
  normalizeCashCountry: normalizeCashCountry,
  portDaysByCountry: portDaysByCountry,
  assertCountryMapsConsistent: assertCountryMapsConsistent,
  allocateDenominations: allocateDenominations,
  buildCashPlans: buildCashPlans,
  filterPlansForBankOrder: filterPlansForBankOrder,
  summarizeForCashOrder: summarizeForCashOrder,
  buildCashOrderPrompt: buildCashOrderPrompt,
  uniquePlanScopes: uniquePlanScopes,
  resolveBankOrderScope: resolveBankOrderScope,
  reconcileCashPlans: reconcileCashPlans,
  isAmountBearingDetail: isAmountBearingDetail,
  genericCashOrderDetail: genericCashOrderDetail,
  includeInBankOrder: includeInBankOrder,
  mergePlan: mergePlan,
  asId: asId,
}

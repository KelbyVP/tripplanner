/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure cash planner (Brief 04).
 * No database, no network, no clock.
 * Loaded by Node tests via createRequire.
 */

var packModule = require("../cash_defaults_pack.js")
var reminders = require("../reminders/reminders_lib.js")
var packLib = require("../shared/pack_lib.js")
var dayKindLib = require("../shared/day_kind_lib.js")

var ACTIVE_CASH_PACK_VERSION = packModule.pack_version

/** `tasks.detail` column width. One number, three libraries (gap S18). */
var DETAIL_LIMIT = require("../shared/text_lib.js").DETAIL_LIMIT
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
  // TDD step 2b.3 (gap S18): the validator body is pack_lib.requirePack; the
  // NAME stays this function's, so a caller still reads
  // "loadCashPack: countries object required".
  return packLib.requirePack(override || packModule, {
    name: "loadCashPack",
    objects: ["countries"],
    numbers: ["default_cash_operator"],
  })
}

/**
 * Canonical pack / DAY_DEFS country key. NOT entry regime ids.
 */
function aliasTable(pack) {
  var source = pack && pack.country_aliases
  if (source && typeof source === "object" && !Array.isArray(source) && Object.keys(source).length)
    return source
  return COUNTRY_ALIASES
}

function normalizeCashCountry(countryStr, knownKeys, packForAliases) {
  var s = countryStr == null ? "" : String(countryStr).trim()
  if (!s) return ""
  var keys = Array.isArray(knownKeys) && knownKeys.length ? knownKeys : KNOWN_COUNTRY_KEYS
  // TDD step 2b.3 (gap S18): the map, its case-fold index and the two-pass
  // lookup were a copy of entry_rules_lib's. The map here is the identity over
  // the known keys, with the aliases layered under it, and pack_lib.lookupFolded
  // is the one lookup: exact, then folded, then a miss. The alias table lives
  // on the cash pack; COUNTRY_ALIASES remains the fallback for a pack that
  // has not grown the field yet.
  var map = {}
  var i
  for (i = 0; i < keys.length; i++) map[keys[i]] = keys[i]
  var aliases = aliasTable(packForAliases || packModule)
  var aliasKeys = Object.keys(aliases)
  for (i = 0; i < aliasKeys.length; i++) {
    if (!Object.prototype.hasOwnProperty.call(map, aliasKeys[i])) {
      map[aliasKeys[i]] = aliases[aliasKeys[i]]
    }
  }
  return packLib.lookupFolded(s, map, "")
}

/** Assert KNOWN_COUNTRY_KEYS, COUNTRY_ALIASES, and pack.countries agree. */
function assertCountryMapsConsistent(pack) {
  pack = loadCashPack(pack)
  var issues = []
  var packKeys = Object.keys(pack.countries || {})
  var i
  for (i = 0; i < packKeys.length; i++) {
    var key = packKeys[i]
    var got = normalizeCashCountry(key)
    if (got !== key) {
      issues.push(
        "pack country " + JSON.stringify(key) +
        " normalizes to " + JSON.stringify(got) +
        " without knownKeys"
      )
    }
  }
  for (i = 0; i < KNOWN_COUNTRY_KEYS.length; i++) {
    var known = KNOWN_COUNTRY_KEYS[i]
    if (!Object.prototype.hasOwnProperty.call(pack.countries, known)) {
      issues.push(
        "KNOWN_COUNTRY_KEYS " + JSON.stringify(known) + " missing from pack.countries"
      )
    }
  }
  var aliases = aliasTable(pack)
  var aliasKeys = Object.keys(aliases)
  for (i = 0; i < aliasKeys.length; i++) {
    var alias = aliasKeys[i]
    var mapped = aliases[alias]
    if (!Object.prototype.hasOwnProperty.call(pack.countries, mapped)) {
      issues.push(
        "COUNTRY_ALIASES " + JSON.stringify(alias) + " -> " + JSON.stringify(mapped) +
        " missing from pack.countries"
      )
    }
  }
  return { ok: issues.length === 0, issues: issues }
}

/**
 * Cash-day count map (K18): the day kind's `spends_local_cash` flag is set and
 * the country is non-empty.
 *
 * The flag replaces `kind in {port, disembark}` (C43). It reads the same on the
 * cruise vocabulary and it also reads true on a road trip's `drive` and `rest`
 * days, which the two spelled names skipped in silence - a road trip got no
 * cash plan at all and nothing said so.
 */
function cashDaysByCountry(days, knownKeys, packForAliases) {
  var out = {}
  var list = Array.isArray(days) ? days : []
  for (var i = 0; i < list.length; i++) {
    var d = list[i] || {}
    var kind = String(d.kind || "")
    if (!dayKindLib.spendsLocalCash(kind)) continue
    var c = normalizeCashCountry(d.country, knownKeys, packForAliases)
    if (!c) continue
    out[c] = (out[c] || 0) + 1
  }
  return out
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

function indexExisting(existingList, known, pack, scopeId) {
  var existingByCountry = {}
  var list = Array.isArray(existingList) ? existingList : []
  for (var e = 0; e < list.length; e++) {
    var ep = list[e]
    var ec = normalizeCashCountry(ep.country, known, pack)
    if (!ec) continue
    if (asId(ep.scope_id || ep.scope) && asId(ep.scope_id || ep.scope) !== scopeId) continue
    existingByCountry[ec] = ep
  }
  return existingByCountry
}

function countriesForDays(days, known, pack) {
  var countrySet = {}
  var list = Array.isArray(days) ? days : []
  for (var d = 0; d < list.length; d++) {
    var day = list[d] || {}
    if (!dayKindLib.spendsLocalCash(String(day.kind || ""))) continue
    var nc = normalizeCashCountry(day.country, known, pack)
    if (!nc || !pack.countries[nc]) continue
    countrySet[nc] = true
  }
  return countrySet
}

function activityLinesByCountry(activities, known, pack) {
  var byCountry = {}
  var list = Array.isArray(activities) ? activities : []
  for (var a = 0; a < list.length; a++) {
    var act = list[a]
    if (!act || !act.cash_required) continue
    var ac = normalizeCashCountry(act.country, known, pack)
    if (!ac) continue
    var unitAmount = act.cost
    if (unitAmount == null || !isFinite(Number(unitAmount))) unitAmount = pack.default_cash_operator
    if (unitAmount == null || !isFinite(Number(unitAmount))) continue
    if (!byCountry[ac]) byCountry[ac] = []
    byCountry[ac].push({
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
  return byCountry
}

function planForCountry(country, cfg, portDays, partySize, extra, trip, scopeId, pack, existing, opts) {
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
  var added = extra || []
  for (var xi = 0; xi < added.length; xi++) lines.push(added[xi])
  var total = 0
  var reasons = []
  for (var t = 0; t < lines.length; t++) {
    total += Number(lines[t].amount) || 0
    if (lines[t].category) reasons.push(lines[t].category)
  }
  var prefs = cfg.denominations_pref || ["20", "10", "5"]
  var built = {
    trip_id: asId(trip.id),
    scope_id: scopeId,
    country: country,
    currency: cfg.currency || "",
    party_size: partySize,
    amount: Math.round(total),
    denominations: allocateDenominations(Math.round(total), prefs),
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
  return mergePlan(existing, built, opts)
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
  if (!scopeId) throw new Error("buildCashPlans: opts.scope_id required")
  var partySize =
    typeof opts.party_size === "number" && opts.party_size > 0
      ? Math.trunc(opts.party_size)
      : pack.default_party_size || 2
  var known = Object.keys(pack.countries || {})
  var portMap = cashDaysByCountry(days, known, pack)
  var existingByCountry = indexExisting(opts.existingPlans, known, pack, scopeId)
  var countrySet = countriesForDays(days, known, pack)
  var activityByCountry = activityLinesByCountry(opts.activities, known, pack)
  var countries = Object.keys(countrySet).sort()
  var out = []
  for (var c = 0; c < countries.length; c++) {
    var country = countries[c]
    var cfg = pack.countries[country]
    if (!cfg) continue
    out.push(
      planForCountry(
        country,
        cfg,
        portMap[country] || 0,
        partySize,
        activityByCountry[country],
        trip,
        scopeId,
        pack,
        existingByCountry[country],
        opts
      )
    )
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

/**
 * Build 0–1 cash_order prompt for evaluate.
 * Requires opts.bank_order_scope_id — if missing, return [].
 * Sets amount_bearing: true only when detail carries currency amounts and
 * bank scope is not trip primary.
 */
function cashOrderDetail(sum, allowAmounts) {
  var totals = Array.isArray(sum.totals) ? sum.totals : []
  if (!allowAmounts) return { detail: genericCashOrderDetail(), amountBearing: false }
  if (!totals.length) {
    return {
      detail: "Order foreign cash before sailing. Lead time applies even when plan lines are empty.",
      amountBearing: false,
    }
  }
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
  var detail =
    "Order before sailing. Estimate:\n" +
    parts.join(" · ") +
    ".\nPrefer small notes. Port ATMs charge fees. Estimates only — edit cash plans if needed."
  if (sum.pack_version) detail += "\npack " + sum.pack_version
  return { detail: detail, amountBearing: true }
}

function buildCashOrderPrompt(tripPlain, summary, opts) {
  opts = opts || {}
  var bankScope = asId(opts.bank_order_scope_id)
  if (!bankScope) return []
  var trip = tripPlain || {}
  var start = trip.start ? String(trip.start).slice(0, 10) : ""
  if (!start) return []
  var tripId = asId(trip.id || "t")
  var tripPrimary = asId(trip.scope_id || trip.scope)
  var sum = summary || { totals: [], by_country: [] }
  var allowAmounts = Boolean(bankScope && tripPrimary && bankScope !== tripPrimary)
  var written = cashOrderDetail(sum, allowAmounts)
  var detail = written.detail
  var amountBearing = written.amountBearing
  detail = packLib.truncate(detail, DETAIL_LIMIT, "...")

  return [
    packLib.makeNotice({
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
    }),
  ]
}

/**
 * Cash-order prompt when more than one unique plan scope exists.
 * No amounts: the bank is not unique, so no couple's figures belong here.
 */
function namedAmbiguousBankPrompt(tripPlain, scopes) {
  var trip = tripPlain || {}
  var tripId = asId(trip.id) || "t"
  var start = trip.start ? String(trip.start).slice(0, 10) : ""
  var named = []
  var i
  for (i = 0; i < scopes.length; i++) named.push(String(scopes[i]))
  named.sort()
  var tripPrimary = asId(trip.scope_id || trip.scope) || named[0] || ""
  var detail =
    "Bank-order scope is ambiguous: " +
    named.join(", ") +
    ". Set bank_order_scope_id to order cash. No amounts until the bank is unique."
  return packLib.makeNotice({
    concern_key: "trip:" + tripId + ":cash_order",
    deadline: start,
    remediation_days: 14,
    buffer_days: 3,
    title: "Order foreign cash",
    module: "budget",
    source: "trip",
    scope_id: tripPrimary,
    detail: detail,
    amount_bearing: false,
    pack_version: "",
    trip_id: tripId,
  })
}

/**
 * Resolve bank-order scope (single algorithm).
 * 1) explicit bank_order_scope_id
 * 2) opts.escape_bank_order_scope_id (caller decides Escape; no reservation hardcode here)
 * 3) unique plan scope ids if length === 1
 * 4) more than one unique plan scope: a cash_order prompt that names those scopes
 * 5) none: null
 */
function resolveBankOrderScope(opts, planScopeIds, tripPlain) {
  opts = opts || {}
  if (opts.bank_order_scope_id) return asId(opts.bank_order_scope_id) || null
  if (opts.escape_bank_order_scope_id) {
    return asId(opts.escape_bank_order_scope_id) || null
  }
  var scopes = []
  var seen = {}
  var list = Array.isArray(planScopeIds) ? planScopeIds : []
  for (var i = 0; i < list.length; i++) {
    var s = asId(list[i])
    if (!s || seen[s]) continue
    seen[s] = true
    scopes.push(s)
  }
  if (scopes.length === 1) return scopes[0]
  if (scopes.length > 1) return namedAmbiguousBankPrompt(tripPlain, scopes)
  return null
}

/** Resolve include_in_bank_order from pack for a country key. */
function includeInBankOrder(pack, country) {
  pack = pack || loadCashPack()
  var key = normalizeCashCountry(country, Object.keys(pack.countries || {}), pack)
  if (!key || !pack.countries[key]) return true
  return pack.countries[key].include_in_bank_order !== false
}

function indexCashPlans(plans) {
  var planIndex = {}
  var planList = Array.isArray(plans) ? plans : []
  for (var i = 0; i < planList.length; i++) {
    var p = planList[i]
    var key =
      asId(p.scope_id || p.scope) +
      "|" +
      normalizeCashCountry(p.country) +
      "|" +
      String(p.currency || "").toUpperCase()
    planIndex[key] = { plan: p, actual: 0, expense_ids: [] }
  }
  return planIndex
}

function reconcileCashPlans(plans, expenses, opts) {
  opts = opts || {}
  var expList = Array.isArray(expenses) ? expenses : []
  var dayCountry = opts.dayCountryMap || {}
  var rows = []
  var unallocated = []
  var planIndex = indexCashPlans(plans)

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
  assertCountryMapsConsistent: assertCountryMapsConsistent,
  cashDaysByCountry: cashDaysByCountry,
  allocateDenominations: allocateDenominations,
  buildCashPlans: buildCashPlans,
  filterPlansForBankOrder: filterPlansForBankOrder,
  summarizeForCashOrder: summarizeForCashOrder,
  buildCashOrderPrompt: buildCashOrderPrompt,
  resolveBankOrderScope: resolveBankOrderScope,
  reconcileCashPlans: reconcileCashPlans,
  isAmountBearingDetail: isAmountBearingDetail,
  genericCashOrderDetail: genericCashOrderDetail,
  includeInBankOrder: includeInBankOrder,
  mergePlan: mergePlan,
  asId: asId,
}

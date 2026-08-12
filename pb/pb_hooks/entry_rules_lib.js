/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure entry-requirements library (Brief 03 PR1).
 * No database, no network, no clock.
 * Loaded by Node tests via createRequire.
 */

var reminders = require("./reminders_lib.js")
var packModule = require("./entry_rules_pack.js")

var addDays = reminders.addDays
var asId = reminders.asId
var parseUTC = reminders.parseUTC
var formatUTC = reminders.formatUTC
var buildRelativeTripPrompts = reminders.buildRelativeTripPrompts
var buildPassportTripPrompts = reminders.buildPassportTripPrompts

var ACTIVE_PACK_VERSION = "2026.08.1"

/** Fixture / seed country string -> regime id (static Escape map). */
var COUNTRY_TO_REGIME = {
  Canada: "canada",
  Portugal: "schengen",
  Spain: "schengen",
  "UK territory": "gibraltar",
  Gibraltar: "gibraltar",
}

/** Case-insensitive index of COUNTRY_TO_REGIME keys. */
var COUNTRY_TO_REGIME_CI = {}
;(function buildCountryCi() {
  var keys = Object.keys(COUNTRY_TO_REGIME)
  for (var i = 0; i < keys.length; i++) {
    COUNTRY_TO_REGIME_CI[keys[i].toLowerCase()] = COUNTRY_TO_REGIME[keys[i]]
  }
})()

/** Common non-alpha-2 inputs -> ISO 3166-1 alpha-2 (uppercase). */
var NATIONALITY_ALIASES = {
  USA: "US",
  UK: "GB",
  GBR: "GB",
}

function loadPack(override) {
  var pack = override || packModule
  if (!pack || typeof pack !== "object") {
    throw new Error("loadPack: pack object required")
  }
  if (!pack.pack_version) {
    throw new Error("loadPack: pack_version required")
  }
  if (!Array.isArray(pack.regimes)) {
    throw new Error("loadPack: regimes array required")
  }
  return pack
}

function normalizeCountry(str) {
  if (str == null) return ""
  var s = String(str).trim()
  if (!s) return ""
  if (Object.prototype.hasOwnProperty.call(COUNTRY_TO_REGIME, s)) {
    return COUNTRY_TO_REGIME[s]
  }
  var lower = s.toLowerCase()
  if (Object.prototype.hasOwnProperty.call(COUNTRY_TO_REGIME_CI, lower)) {
    return COUNTRY_TO_REGIME_CI[lower]
  }
  return ""
}

/**
 * Normalize traveler nationality to ISO 3166-1 alpha-2 uppercase when possible.
 * Maps common aliases (USA->US). Empty/missing stays "".
 */
function normalizeNationality(raw) {
  if (raw == null) return ""
  var s = String(raw).trim().toUpperCase()
  if (!s) return ""
  if (Object.prototype.hasOwnProperty.call(NATIONALITY_ALIASES, s)) {
    return NATIONALITY_ALIASES[s]
  }
  return s
}

function addYears(iso, years) {
  var dt = parseUTC(iso)
  if (!dt) return null
  if (typeof years !== "number" || !isFinite(years)) return null
  var y = dt.getUTCFullYear() + Math.trunc(years)
  var m = dt.getUTCMonth()
  var d = dt.getUTCDate()
  var out = new Date(Date.UTC(y, m, d))
  if (out.getUTCMonth() !== m) {
    out = new Date(Date.UTC(y, m + 1, 0))
  }
  return formatUTC(out)
}

function cmpDate(a, b) {
  if (a < b) return -1
  if (a > b) return 1
  return 0
}

/**
 * @returns {object[]} { regimeId, firstEntryDate, lastExitDate, countries[] }
 */
function resolveRegimeVisits(days, pack) {
  pack = loadPack(pack)
  var list = Array.isArray(days) ? days.slice() : []
  list.sort(function (a, b) {
    return cmpDate(String(a.date || ""), String(b.date || ""))
  })

  var byRegime = {}
  for (var i = 0; i < list.length; i++) {
    var day = list[i]
    var country = day && day.country != null ? String(day.country).trim() : ""
    if (!country) continue
    var date = day.date ? String(day.date).slice(0, 10) : ""
    if (!date || !parseUTC(date)) continue

    var regimeHint = normalizeCountry(country)
    var countryLower = country.toLowerCase()
    for (var r = 0; r < pack.regimes.length; r++) {
      var regime = pack.regimes[r]
      var matches = Array.isArray(regime.match_countries) ? regime.match_countries : []
      var hit = false
      if (regimeHint && regimeHint === regime.id) {
        hit = true
      } else {
        for (var m = 0; m < matches.length; m++) {
          if (String(matches[m]).toLowerCase() === countryLower) {
            hit = true
            break
          }
        }
      }
      if (!hit) continue
      var id = regime.id
      var visit = byRegime[id]
      if (!visit) {
        byRegime[id] = {
          regimeId: id,
          firstEntryDate: date,
          lastExitDate: date,
          countries: [country],
        }
      } else {
        if (cmpDate(date, visit.firstEntryDate) < 0) visit.firstEntryDate = date
        if (cmpDate(date, visit.lastExitDate) > 0) visit.lastExitDate = date
        if (visit.countries.indexOf(country) < 0) visit.countries.push(country)
      }
    }
  }

  var out = []
  var keys = Object.keys(byRegime)
  for (var k = 0; k < keys.length; k++) out.push(byRegime[keys[k]])
  out.sort(function (a, b) {
    return cmpDate(a.firstEntryDate, b.firstEntryDate) ||
      String(a.regimeId).localeCompare(String(b.regimeId))
  })
  return out
}

/**
 * Pinned party filter (design Brief 03).
 */
function selectTripParty(trip, travelers, scopes, opts) {
  trip = trip || {}
  travelers = Array.isArray(travelers) ? travelers : []
  scopes = Array.isArray(scopes) ? scopes : []
  opts = opts || {}

  var tripScopeId = asId(trip.scope || trip.scope_id)
  var tripScope = null
  for (var i = 0; i < scopes.length; i++) {
    if (asId(scopes[i].id) === tripScopeId) {
      tripScope = scopes[i]
      break
    }
  }

  var memberUserIds = {}
  if (tripScope && Array.isArray(tripScope.members)) {
    for (var m = 0; m < tripScope.members.length; m++) {
      var mid = asId(tripScope.members[m])
      if (mid) memberUserIds[mid] = true
    }
  }

  var allow = opts.allowlistTravelerIds
  if (Array.isArray(allow) && allow.length > 0) {
    var allowSet = {}
    for (var a = 0; a < allow.length; a++) {
      var aid = asId(allow[a])
      if (aid) allowSet[aid] = true
    }
    var partyAllow = []
    for (var t = 0; t < travelers.length; t++) {
      var trav = travelers[t]
      var tid = asId(trav.id)
      if (!tid || !allowSet[tid]) continue
      if (tripScope) {
        var uid = asId(trav.user || trav.user_id)
        if (!uid || !memberUserIds[uid]) continue
      }
      partyAllow.push(trav)
    }
    return partyAllow
  }

  var tripId = asId(trip.id)
  var personalTripScopeIds = {}
  for (var s = 0; s < scopes.length; s++) {
    var sc = scopes[s]
    if (tripId && asId(sc.trip) === tripId) {
      personalTripScopeIds[asId(sc.id)] = true
    }
  }

  var party = []
  for (var j = 0; j < travelers.length; j++) {
    var T = travelers[j]
    var userId = asId(T.user || T.user_id)
    if (!userId || !memberUserIds[userId]) continue
    var travelerScopeId = asId(T.scope || T.scope_id)
    var inTripScope = tripScopeId && travelerScopeId === tripScopeId
    var inTripLinked = travelerScopeId && personalTripScopeIds[travelerScopeId]
    if (inTripScope || inTripLinked) party.push(T)
  }
  return party
}

function entryConcernKey(tripId, regimeId, checkId, travelerId) {
  return (
    "entry:" +
    asId(tripId) +
    ":" +
    String(regimeId) +
    ":" +
    String(checkId) +
    ":" +
    asId(travelerId)
  )
}

function entryMetaConcernKey(tripId, metaCheckId, subject) {
  return (
    "entry:" +
    asId(tripId) +
    ":meta:" +
    String(metaCheckId) +
    ":" +
    String(subject)
  )
}

/**
 * Fitness helper. Missing dates do not throw; missing => ok true
 * (separate check emits passport_issue_date_needed).
 */
function passportMeetsRule(doc, ruleParams, visit) {
  var reasons = []
  var ok = true
  doc = doc || {}
  ruleParams = ruleParams || {}
  visit = visit || {}

  var exit = visit.lastExitDate ? String(visit.lastExitDate).slice(0, 10) : ""
  var beyond =
    typeof ruleParams.beyond_days === "number" && isFinite(ruleParams.beyond_days)
      ? Math.trunc(ruleParams.beyond_days)
      : 0

  var expires = doc.expires_on ? String(doc.expires_on).slice(0, 10) : ""
  if (expires && parseUTC(expires) && exit && parseUTC(exit)) {
    var needUntil = addDays(exit, beyond)
    if (needUntil && cmpDate(expires, needUntil) < 0) {
      ok = false
      reasons.push("expires_before_required")
    }
  }

  var years = ruleParams.issued_within_years
  var issued = doc.issued_on ? String(doc.issued_on).slice(0, 10) : ""
  var first = visit.firstEntryDate
    ? String(visit.firstEntryDate).slice(0, 10)
    : ""
  if (
    typeof years === "number" &&
    isFinite(years) &&
    issued &&
    parseUTC(issued) &&
    first &&
    parseUTC(first)
  ) {
    var earliest = addYears(first, -Math.trunc(years))
    if (earliest && cmpDate(issued, earliest) < 0) {
      ok = false
      reasons.push("issued_too_old")
    }
  }

  return { ok: ok, reasons: reasons }
}

function sourceById(pack, id) {
  var sources = Array.isArray(pack.sources) ? pack.sources : []
  for (var i = 0; i < sources.length; i++) {
    if (sources[i] && sources[i].id === id) return sources[i]
  }
  return null
}

function firstSourceUrl(pack, sourceIds) {
  var ids = Array.isArray(sourceIds) ? sourceIds : []
  for (var i = 0; i < ids.length; i++) {
    var src = sourceById(pack, ids[i])
    if (src && typeof src.url === "string") return src.url
  }
  return ""
}

function fillDetail(template, pack, check) {
  var url = firstSourceUrl(pack, check.source_ids)
  var tpl =
    template ||
    check.detail_template ||
    (check.title || "Verify entry requirements") +
      ". Checklist only; not legal advice. Official: {source_url}"
  var detail = String(tpl).split("{source_url}").join(url)
  if (detail.length > 1000) detail = detail.slice(0, 1000)
  return detail
}

function findPassport(documents, travelerId) {
  var docs = Array.isArray(documents) ? documents : []
  var tid = asId(travelerId)
  for (var i = 0; i < docs.length; i++) {
    var d = docs[i]
    if ((d.kind || "") !== "passport") continue
    if (asId(d.traveler_id || d.traveler) === tid) return d
  }
  return null
}

function nationalityAllowed(check, nationality) {
  var list = check.for_nationalities
  if (!Array.isArray(list) || list.length === 0) return true
  var nat = normalizeNationality(nationality)
  if (!nat) return false
  for (var i = 0; i < list.length; i++) {
    if (normalizeNationality(list[i]) === nat) return true
  }
  return false
}

function regimeNeedsIssueDate(regime) {
  var checks = Array.isArray(regime.checks) ? regime.checks : []
  for (var i = 0; i < checks.length; i++) {
    var p = checks[i].params || {}
    if (typeof p.issued_within_years === "number" && isFinite(p.issued_within_years)) {
      return true
    }
  }
  return false
}

function resolveDeadline(mode, tripPlain, visit, check) {
  var start = tripPlain.start ? String(tripPlain.start).slice(0, 10) : ""
  var end = tripPlain.end ? String(tripPlain.end).slice(0, 10) : ""
  if (mode === "first_regime_entry") return visit.firstEntryDate
  if (mode === "trip_start") return start
  if (mode === "trip_end") return end
  if (mode === "area_exit") return visit.lastExitDate
  if (mode === "trip_start_minus_days") {
    var off =
      typeof check.deadline_offset_days === "number" &&
      isFinite(check.deadline_offset_days)
        ? Math.trunc(check.deadline_offset_days)
        : 0
    return addDays(start, -off)
  }
  return visit.firstEntryDate
}

function resolveScopeId(tripPlain, traveler, passport) {
  if (passport) {
    var ds = asId(passport.scope_id || passport.scope)
    if (ds) return ds
  }
  var ts = asId(traveler.scope_id || traveler.scope)
  if (ts) return ts
  return asId(tripPlain.scope_id || tripPlain.scope) || null
}

function isPassportKind(kind) {
  return (
    kind === "passport_valid_on_entry" ||
    kind === "passport_validity_rule" ||
    kind === "passport_issue_date_needed"
  )
}

/**
 * Pure. No today. Always sets source:"entry".
 */
function buildEntryPrompts(tripPlain, days, partyTravelers, documents, pack) {
  pack = loadPack(pack)
  tripPlain = tripPlain || {}
  var tripId = asId(tripPlain.id)
  if (!tripId) {
    throw new Error("buildEntryPrompts: trip id required")
  }

  var party = Array.isArray(partyTravelers) ? partyTravelers : []
  if (!party.length) return []

  var visits = resolveRegimeVisits(days, pack)
  var regimeById = {}
  for (var r = 0; r < pack.regimes.length; r++) {
    regimeById[pack.regimes[r].id] = pack.regimes[r]
  }

  var prompts = []

  for (var t = 0; t < party.length; t++) {
    var traveler = party[t]
    var travelerId = asId(traveler.id)
    if (!travelerId) continue
    var nationality = normalizeNationality(traveler.nationality)
    var passport = findPassport(documents, travelerId)

    if (!nationality) {
      // Fail-closed: nationality_needed only; skip regime checks until set.
      prompts.push({
        concern_key: entryMetaConcernKey(tripId, "nationality_needed", travelerId),
        deadline: tripPlain.start
          ? String(tripPlain.start).slice(0, 10)
          : visits[0]
            ? visits[0].firstEntryDate
            : null,
        remediation_days: 3,
        buffer_days: 7,
        title: "Record traveler nationality for entry checks",
        module: "entry",
        source: "entry",
        traveler_id: travelerId,
        document_id: null,
        scope_id: resolveScopeId(tripPlain, traveler, passport),
        authority: "check",
        pack_version: pack.pack_version,
        detail:
          "Nationality is required to select entry checklist items. Checklist only; not legal advice.",
        offset_days: 0,
      })
      continue
    }

    for (var v = 0; v < visits.length; v++) {
      var visit = visits[v]
      var regime = regimeById[visit.regimeId]
      if (!regime) continue
      var checks = Array.isArray(regime.checks) ? regime.checks : []

      for (var c = 0; c < checks.length; c++) {
        var check = checks[c]
        if (!nationalityAllowed(check, nationality)) continue

        if (check.kind === "passport_issue_date_needed") {
          var needs = regimeNeedsIssueDate(regime)
          var issuedMissing = !(passport && passport.issued_on)
          if (!(needs && issuedMissing)) continue
        }

        // always_until_confirmed: ignore passportMeetsRule.ok (v1)
        // Other passport validity kinds also always emit as checklist in v1.

        var deadline = resolveDeadline(
          check.deadline_mode || "first_regime_entry",
          tripPlain,
          visit,
          check
        )
        if (!deadline || !parseUTC(deadline)) continue

        var prompt = {
          concern_key: entryConcernKey(
            tripId,
            regime.id,
            check.id,
            travelerId
          ),
          deadline: deadline,
          remediation_days:
            typeof check.remediation_days === "number"
              ? Math.trunc(check.remediation_days)
              : 0,
          buffer_days:
            typeof check.buffer_days === "number"
              ? Math.trunc(check.buffer_days)
              : 0,
          title: check.title || "Verify entry requirements",
          module: "entry",
          source: "entry",
          traveler_id: travelerId,
          document_id:
            isPassportKind(check.kind) && passport ? asId(passport.id) : null,
          scope_id: resolveScopeId(tripPlain, traveler, passport),
          authority: check.authority || "check",
          pack_version: pack.pack_version,
          detail: fillDetail(check.detail_template, pack, check),
          offset_days: 0,
        }
        prompts.push(prompt)
      }
    }
  }

  // Meta trip checks (e.g. pre_departure_verify) use trip scope. Ops: keep
  // non-Kelby push_tokens disabled on :8091 before real FCM to avoid fan-out spam.
  var metaChecks = Array.isArray(pack.trip_meta_checks)
    ? pack.trip_meta_checks
    : []
  for (var mc = 0; mc < metaChecks.length; mc++) {
    var meta = metaChecks[mc]
    var metaDeadline = resolveDeadline(
      meta.deadline_mode || "trip_start",
      tripPlain,
      { firstEntryDate: null, lastExitDate: null },
      meta
    )
    if (!metaDeadline || !parseUTC(metaDeadline)) continue
    var subject =
      meta.traveler_slot === "system" ? "system" : meta.traveler_slot || "system"
    prompts.push({
      concern_key: entryMetaConcernKey(tripId, meta.id, subject),
      deadline: metaDeadline,
      remediation_days:
        typeof meta.remediation_days === "number"
          ? Math.trunc(meta.remediation_days)
          : 0,
      buffer_days:
        typeof meta.buffer_days === "number" ? Math.trunc(meta.buffer_days) : 0,
      title: meta.title || "Re-check entry requirements",
      module: "entry",
      source: "entry",
      traveler_id: subject === "system" ? null : subject,
      document_id: null,
      scope_id: asId(tripPlain.scope_id || tripPlain.scope) || null,
      authority: meta.authority || "check",
      pack_version: pack.pack_version,
      detail:
        (meta.detail_template ||
          "Re-check official entry pages before departure; bump pack if needed. Checklist only; not legal advice.") +
        "",
      offset_days: 0,
    })
  }

  return prompts
}

function buildTripPromptBundle(
  tripPlain,
  days,
  partyTravelers,
  partyDocuments,
  pack
) {
  var relative = buildRelativeTripPrompts(tripPlain)
  var passport = buildPassportTripPrompts(tripPlain, partyDocuments)
  var entry = buildEntryPrompts(
    tripPlain,
    days,
    partyTravelers,
    partyDocuments,
    pack
  )
  return relative.concat(passport).concat(entry)
}

module.exports = {
  loadPack: loadPack,
  normalizeCountry: normalizeCountry,
  normalizeNationality: normalizeNationality,
  resolveRegimeVisits: resolveRegimeVisits,
  selectTripParty: selectTripParty,
  buildEntryPrompts: buildEntryPrompts,
  buildTripPromptBundle: buildTripPromptBundle,
  entryConcernKey: entryConcernKey,
  entryMetaConcernKey: entryMetaConcernKey,
  passportMeetsRule: passportMeetsRule,
  ACTIVE_PACK_VERSION: ACTIVE_PACK_VERSION,
  addYears: addYears,
}

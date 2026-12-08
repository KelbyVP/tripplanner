/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure entry-requirements library (Brief 03 PR1).
 * No database, no network, no clock.
 * Loaded by Node tests via createRequire.
 */

var reminders = require("../reminders/reminders_lib.js")
var packModule = require("../entry_rules_pack.js")
var packLib = require("../shared/pack_lib.js")

var addDays = reminders.addDays
var asId = reminders.asId
var parseUTC = reminders.parseUTC
var formatUTC = reminders.formatUTC

var ACTIVE_PACK_VERSION = packModule.pack_version

/** `tasks.detail` column width. One number, three libraries (gap S18). */
var DETAIL_LIMIT = require("../shared/text_lib.js").DETAIL_LIMIT

/**
 * Fixture / seed country string -> regime id.
 *
 * TDD step 2b.5 (gap S34): this was a static table the pack had to agree with,
 * and `assertCountryMapsConsistent` existed to check that agreement - a gate
 * over a duplication rather than an end to it. It is DERIVED from the pack's
 * own `regimes[].match_countries` now, so the two cannot disagree. It stays a
 * plain mutable object because tests plant a country in it to drive the
 * consistency check's failure paths.
 */
function countryMapFrom(pack) {
  var map = {}
  var regimes = (pack && pack.regimes) || []
  for (var i = 0; i < regimes.length; i++) {
    var matches = regimes[i].match_countries || []
    for (var m = 0; m < matches.length; m++) {
      map[matches[m]] = regimes[i].id
    }
  }
  return map
}

var COUNTRY_TO_REGIME = countryMapFrom(packModule)

/** Common non-alpha-2 inputs -> ISO 3166-1 alpha-2 (uppercase). */
var NATIONALITY_ALIASES = {
  USA: "US",
  UK: "GB",
  GBR: "GB",
}

function loadPack(override) {
  // TDD step 2b.3 (gap S18): the validator body is pack_lib.requirePack; the
  // NAME stays this function's, so the message a caller sees is still
  // "loadPack: regimes array required" rather than one naming a shared file.
  return packLib.requirePack(override || packModule, {
    name: "loadPack",
    arrays: ["regimes"],
  })
}

/**
 * Country string -> regime id, case-folded.
 *
 * `pack` is optional and defaults to the module's own. Passing one matters:
 * before step 2b.5 this read a static map whatever pack the caller handed in,
 * so an override pack's countries normalized to "" and `resolveRegimeVisits`
 * found no visit at all for them.
 */
/** True when the pack declares this country as carrying no entry regime. */
function isNonRegimeCountry(country, pack) {
  var list = (pack && pack.non_regime_countries) || packModule.non_regime_countries || []
  var lower = String(country || "").trim().toLowerCase()
  if (!lower) return false
  for (var i = 0; i < list.length; i++) {
    if (String(list[i]).toLowerCase() === lower) return true
  }
  return false
}

function normalizeCountry(str, pack) {
  if (str == null) return ""
  var s = String(str).trim()
  if (!s) return ""
  var map = pack ? countryMapFrom(pack) : COUNTRY_TO_REGIME
  return packLib.lookupFolded(s, map, "")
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

// TDD step 2b.3 (gap S18): this was byte-identical to reminders_lib's copy.
var cmpDate = packLib.cmpDate

/**
 * Country->regime via normalizeCountry (case-fold static map) then pack
 * match_countries (case-fold). Tests enforce COUNTRY_TO_REGIME <-> pack consistency.
 *
 * first_entry_only:
 *   true  -> one visit spanning all matching days (Schengen/Gibraltar), gaps ok
 *   false -> one visit per contiguous day-run (Canada). Contiguous means the next
 *            matched day is exactly +1 calendar day (86400000 ms); any larger gap
 *            starts a new visit split.
 *
 * @returns {object[]} { regimeId, firstEntryDate, lastExitDate, countries[] }
 */
function uniqueCountries(matched, from, to) {
  var countries = []
  var end = to == null ? matched.length - 1 : to
  for (var c = from || 0; c <= end; c++) {
    if (countries.indexOf(matched[c].country) < 0) countries.push(matched[c].country)
  }
  return countries
}

function visitsForRegime(id, regime, matched) {
  var out = []
  var firstOnly = regime.first_entry_only !== false
  if (firstOnly) {
    out.push({
      regimeId: id,
      firstEntryDate: matched[0].date,
      lastExitDate: matched[matched.length - 1].date,
      countries: uniqueCountries(matched),
    })
    return out
  }
  var runStart = 0
  while (runStart < matched.length) {
    var runEnd = runStart
    while (runEnd + 1 < matched.length) {
      var prev = parseUTC(matched[runEnd].date)
      var next = parseUTC(matched[runEnd + 1].date)
      if (!prev || !next) break
      if (next.getTime() - prev.getTime() !== 24 * 60 * 60 * 1000) break
      runEnd++
    }
    out.push({
      regimeId: id,
      firstEntryDate: matched[runStart].date,
      lastExitDate: matched[runEnd].date,
      countries: uniqueCountries(matched, runStart, runEnd),
    })
    runStart = runEnd + 1
  }
  return out
}

function resolveRegimeVisits(days, pack, opts) {
  pack = loadPack(pack)
  opts = opts || {}
  var onUnmapped = typeof opts.onUnmapped === "function" ? opts.onUnmapped : null
  var allowUnmapped = opts.allowUnmapped === true || !!onUnmapped
  var list = Array.isArray(days) ? days.slice() : []
  list.sort(function (a, b) {
    return (
      cmpDate(String(a.date || ""), String(b.date || "")) ||
      // Final tiebreak (defect C46). The calendar walk below splits visits on
      // a gap of more than one day, so the order of two same-date rows must
      // not depend on the order the caller happened to build.
      String(a.id || "").localeCompare(String(b.id || ""))
    )
  })

  var regimeById = {}
  for (var ri = 0; ri < pack.regimes.length; ri++) {
    regimeById[pack.regimes[ri].id] = pack.regimes[ri]
  }

  var daysByRegime = {}
  for (var i = 0; i < list.length; i++) {
    var day = list[i]
    var country = day && day.country != null ? String(day.country).trim() : ""
    if (!country) continue
    var date = day.date ? String(day.date).slice(0, 10) : ""
    if (!date || !parseUTC(date)) continue

    // Reading THIS pack, not the module's. The second, case-folding loop that
    // used to sit here existed only because normalizeCountry ignored the pack
    // it was handed; step 2b.5 removed that, so the loop was a copy of it.
    var regimeId = normalizeCountry(country, pack)
    if (!regimeId || !regimeById[regimeId]) {
      // A country the pack declares as no entry regime at all - the embark
      // origin - is skipped rather than thrown on. Pack data, not a literal.
      if (isNonRegimeCountry(country, pack)) continue
      if (allowUnmapped) {
        if (onUnmapped) onUnmapped(country, date)
        continue
      }
      throw new Error("unmapped country: " + JSON.stringify(country))
    }
    if (!daysByRegime[regimeId]) daysByRegime[regimeId] = []
    daysByRegime[regimeId].push({ date: date, country: country })
  }

  var out = []
  var ids = Object.keys(daysByRegime)
  for (var k = 0; k < ids.length; k++) {
    var id = ids[k]
    var visits = visitsForRegime(id, regimeById[id], daysByRegime[id])
    for (var vi = 0; vi < visits.length; vi++) out.push(visits[vi])
  }

  out.sort(function (a, b) {
    return (
      cmpDate(a.firstEntryDate, b.firstEntryDate) ||
      String(a.regimeId).localeCompare(String(b.regimeId))
    )
  })
  return out
}

/** Assert COUNTRY_TO_REGIME and pack.match_countries agree (case-fold). */
function assertCountryMapsConsistent(pack) {
  pack = loadPack(pack)
  var issues = []
  for (var r = 0; r < pack.regimes.length; r++) {
    var regime = pack.regimes[r]
    var matches = Array.isArray(regime.match_countries) ? regime.match_countries : []
    for (var m = 0; m < matches.length; m++) {
      var c = matches[m]
      var got = normalizeCountry(c)
      if (got !== regime.id) {
        issues.push(
          "match_countries " + JSON.stringify(c) + " for regime " + regime.id +
          " normalizes to " + JSON.stringify(got)
        )
      }
    }
  }
  var keys = Object.keys(COUNTRY_TO_REGIME)
  for (var i = 0; i < keys.length; i++) {
    var country = keys[i]
    var rid = COUNTRY_TO_REGIME[country]
    var found = false
    for (var rr = 0; rr < pack.regimes.length; rr++) {
      if (pack.regimes[rr].id !== rid) continue
      var mc = Array.isArray(pack.regimes[rr].match_countries)
        ? pack.regimes[rr].match_countries
        : []
      for (var mm = 0; mm < mc.length; mm++) {
        if (String(mc[mm]).toLowerCase() === String(country).toLowerCase()) {
          found = true
          break
        }
      }
    }
    if (!found) {
      issues.push(
        "COUNTRY_TO_REGIME " + JSON.stringify(country) + " -> " + rid +
        " missing from pack.match_countries"
      )
    }
  }
  return { ok: issues.length === 0, issues: issues }
}

/**
 * Pinned party filter (design Brief 03).
 */
function scopeById(scopes, scopeId) {
  for (var i = 0; i < scopes.length; i++) {
    if (asId(scopes[i].id) === scopeId) return scopes[i]
  }
  return null
}

function memberUserIdsOf(tripScope) {
  var memberUserIds = {}
  if (tripScope && Array.isArray(tripScope.members)) {
    for (var m = 0; m < tripScope.members.length; m++) {
      var mid = asId(tripScope.members[m])
      if (mid) memberUserIds[mid] = true
    }
  }
  return memberUserIds
}

function partyFromAllowlist(travelers, allow, tripScope, memberUserIds) {
  var allowSet = {}
  for (var a = 0; a < allow.length; a++) {
    var aid = asId(allow[a])
    if (aid) allowSet[aid] = true
  }
  var party = []
  for (var t = 0; t < travelers.length; t++) {
    var trav = travelers[t]
    var tid = asId(trav.id)
    if (!tid || !allowSet[tid]) continue
    if (tripScope) {
      var uid = asId(trav.user || trav.user_id)
      if (!uid || !memberUserIds[uid]) continue
    }
    party.push(trav)
  }
  return party
}

function partyFromMembership(trip, travelers, scopes, tripScopeId, memberUserIds) {
  var tripId = asId(trip.id)
  var personalTripScopeIds = {}
  for (var s = 0; s < scopes.length; s++) {
    var sc = scopes[s]
    if (tripId && asId(sc.trip) === tripId) personalTripScopeIds[asId(sc.id)] = true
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

function selectTripParty(trip, travelers, scopes, opts) {
  trip = trip || {}
  travelers = Array.isArray(travelers) ? travelers : []
  scopes = Array.isArray(scopes) ? scopes : []
  opts = opts || {}
  var tripScopeId = asId(trip.scope || trip.scope_id)
  var tripScope = scopeById(scopes, tripScopeId)
  var memberUserIds = memberUserIdsOf(tripScope)
  var allow = opts.allowlistTravelerIds
  if (Array.isArray(allow)) return partyFromAllowlist(travelers, allow, tripScope, memberUserIds)
  return partyFromMembership(trip, travelers, scopes, tripScopeId, memberUserIds)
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
  return packLib.truncate(detail, DETAIL_LIMIT)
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

/**
 * One resolver per deadline mode.
 *
 * TDD step 2b.5 (gap S34): this was an if-chain of five mode names the pack was
 * free to disagree with. The mode NAMES are pack data (`deadline_modes`) and
 * the arithmetic stays code, because arithmetic is not data. sync-entry-pack
 * refuses a pack that declares a mode with no resolver, a resolver with no
 * declared mode, or a check naming a mode the pack does not declare - so the
 * table and the pack cannot drift in either direction.
 */
var DEADLINE_RESOLVERS = {
  first_regime_entry: function (trip, visit) {
    return visit.firstEntryDate
  },
  trip_start: function (trip) {
    return trip.start
  },
  trip_end: function (trip) {
    return trip.end
  },
  area_exit: function (trip, visit) {
    return visit.lastExitDate
  },
  trip_start_minus_days: function (trip, visit, check) {
    var off =
      typeof check.deadline_offset_days === "number" &&
      isFinite(check.deadline_offset_days)
        ? Math.trunc(check.deadline_offset_days)
        : 0
    return addDays(trip.start, -off)
  },
}

function resolveDeadline(mode, tripPlain, visit, check) {
  var resolver = Object.prototype.hasOwnProperty.call(DEADLINE_RESOLVERS, mode)
    ? DEADLINE_RESOLVERS[mode]
    : null
  if (!resolver) {
    throw new Error("unknown deadline_mode: " + JSON.stringify(mode))
  }
  return resolver(
    {
      start: tripPlain.start ? String(tripPlain.start).slice(0, 10) : "",
      end: tripPlain.end ? String(tripPlain.end).slice(0, 10) : "",
    },
    visit,
    check
  )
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

/**
 * TDD step 2b.5 (gap S34): three check kinds spelled here, and the same three
 * spelled in the pack, with nothing comparing them. The pack declares them.
 */
/**
 * One predicate per emit condition. The pack names which checks use which; the
 * arithmetic stays here, because arithmetic is not data.
 */
var EMIT_CONDITIONS = {
  issue_date_missing: function (ctx) {
    var needs = regimeNeedsIssueDate(ctx.regime)
    var issuedMissing = !(ctx.passport && ctx.passport.issued_on)
    return needs && issuedMissing
  },
}

/** A check with no `emit_when` always emits; an unknown one is a boot defect. */
function emitConditionMet(check, ctx) {
  var name = check && check.emit_when
  if (!name) return true
  var predicate = Object.prototype.hasOwnProperty.call(EMIT_CONDITIONS, name)
    ? EMIT_CONDITIONS[name]
    : null
  if (!predicate) {
    throw new Error("unknown emit_when: " + JSON.stringify(name))
  }
  return predicate(ctx)
}

function isPassportKind(kind) {
  return (packModule.passport_check_kinds || []).indexOf(kind) >= 0
}

/**
 * Pure. No today. Always sets source:"entry".
 */
function regimeIndex(pack) {
  var regimeById = {}
  for (var r = 0; r < pack.regimes.length; r++) regimeById[pack.regimes[r].id] = pack.regimes[r]
  return regimeById
}

function nationalityNeeded(tripPlain, tripId, traveler, passport, visits, pack) {
  var travelerId = asId(traveler.id)
  return packLib.makeNotice({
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
}

function promptForCheck(tripPlain, tripId, traveler, nationality, passport, visit, regime, check, pack) {
  if (!nationalityAllowed(check, nationality)) return null
  if (!emitConditionMet(check, { regime: regime, passport: passport })) return null
  var deadline = resolveDeadline(check.deadline_mode || "first_regime_entry", tripPlain, visit, check)
  if (!deadline || !parseUTC(deadline)) {
    throw new Error("unparsable deadline: " + JSON.stringify(deadline))
  }
  var travelerId = asId(traveler.id)
  return packLib.makeNotice({
    concern_key: entryConcernKey(tripId, regime.id, check.id, travelerId),
    deadline: deadline,
    remediation_days: typeof check.remediation_days === "number" ? Math.trunc(check.remediation_days) : 0,
    buffer_days: typeof check.buffer_days === "number" ? Math.trunc(check.buffer_days) : 0,
    title: check.title || "Verify entry requirements",
    module: "entry",
    source: "entry",
    traveler_id: travelerId,
    document_id: isPassportKind(check.kind) && passport ? asId(passport.id) : null,
    scope_id: resolveScopeId(tripPlain, traveler, passport),
    authority: check.authority || "check",
    pack_version: pack.pack_version,
    detail: fillDetail(check.detail_template, pack, check),
    offset_days: 0,
  })
}

function unmappedCountrySlug(country, usedSlugs) {
  var base =
    packLib.truncate(
      String(country || "")
        .toLowerCase()
        .replace(/[^a-z0-9]+/g, "_")
        .replace(/^_+|_+$/g, ""),
      40
    ) || "country"
  var slug = base
  var n = 2
  while (Object.prototype.hasOwnProperty.call(usedSlugs, slug)) {
    slug = base + "_" + n
    n++
  }
  usedSlugs[slug] = true
  return slug
}

function promptForUnmappedCountry(tripPlain, tripId, traveler, passport, unmappedVisit, pack) {
  var travelerId = asId(traveler.id)
  var label = unmappedVisit.country
  return packLib.makeNotice({
    concern_key: entryConcernKey(
      tripId,
      "unmapped_" + unmappedVisit.slug,
      "manual_verify",
      travelerId
    ),
    deadline: unmappedVisit.firstEntryDate,
    remediation_days: 7,
    buffer_days: 7,
    title: packLib.truncate("Verify " + label + " entry requirements", 120),
    module: "entry",
    source: "entry",
    traveler_id: travelerId,
    document_id: null,
    scope_id: resolveScopeId(tripPlain, traveler, passport),
    authority: "check",
    pack_version: pack.pack_version,
    detail: packLib.truncate(
      "No automated entry pack rules for " +
        label +
        ". Verify official entry requirements before travel. Checklist only; not legal advice.",
      DETAIL_LIMIT
    ),
    offset_days: 0,
  })
}

function metaPrompts(tripPlain, tripId, pack) {
  var prompts = []
  var metaChecks = Array.isArray(pack.trip_meta_checks) ? pack.trip_meta_checks : []
  for (var mc = 0; mc < metaChecks.length; mc++) {
    var meta = metaChecks[mc]
    var metaDeadline = resolveDeadline(
      meta.deadline_mode || "trip_start",
      tripPlain,
      { firstEntryDate: null, lastExitDate: null },
      meta
    )
    if (!metaDeadline || !parseUTC(metaDeadline)) {
      throw new Error("unparsable deadline: " + JSON.stringify(metaDeadline))
    }
    var subject = meta.traveler_slot === "system" ? "system" : meta.traveler_slot || "system"
    prompts.push(packLib.makeNotice({
      concern_key: entryMetaConcernKey(tripId, meta.id, subject),
      deadline: metaDeadline,
      remediation_days: typeof meta.remediation_days === "number" ? Math.trunc(meta.remediation_days) : 0,
      buffer_days: typeof meta.buffer_days === "number" ? Math.trunc(meta.buffer_days) : 0,
      title: meta.title || "Re-check entry requirements",
      module: "entry",
      source: "entry",
      traveler_id: subject === "system" ? null : subject,
      document_id: null,
      scope_id: asId(tripPlain.scope_id || tripPlain.scope) || null,
      authority: meta.authority || "check",
      pack_version: pack.pack_version,
      detail: fillDetail(
        meta.detail_template ||
          "Re-check official entry pages before departure; bump pack if needed. Checklist only; not legal advice. Official: {source_url}",
        pack,
        meta
      ),
      offset_days: 0,
    }))
  }
  return prompts
}

function buildEntryPrompts(tripPlain, days, partyTravelers, documents, pack, opts) {
  pack = loadPack(pack)
  opts = opts || {}
  tripPlain = tripPlain || {}
  var tripId = asId(tripPlain.id)
  if (!tripId) throw new Error("buildEntryPrompts: trip id required")
  var party = Array.isArray(partyTravelers) ? partyTravelers : []
  if (!party.length) return []

  var unmappedVisits = []
  var seenUnmapped = {}
  var usedSlugs = {}
  var visitOpts =
    opts.allowUnmapped === true
      ? {
          allowUnmapped: true,
          onUnmapped: function (country, date) {
            var folded = country.toLowerCase()
            if (Object.prototype.hasOwnProperty.call(seenUnmapped, folded)) return
            seenUnmapped[folded] = true
            unmappedVisits.push({
              country: country,
              slug: unmappedCountrySlug(country, usedSlugs),
              firstEntryDate: date,
            })
          },
        }
      : undefined

  var visits = resolveRegimeVisits(days, pack, visitOpts)
  var fallbackVisits = visits.length ? visits : unmappedVisits
  var regimes = regimeIndex(pack)
  var prompts = []
  for (var t = 0; t < party.length; t++) {
    var traveler = party[t]
    var travelerId = asId(traveler.id)
    if (!travelerId) continue
    var nationality = normalizeNationality(traveler.nationality)
    var passport = findPassport(documents, travelerId)
    if (!nationality) {
      prompts.push(nationalityNeeded(tripPlain, tripId, traveler, passport, fallbackVisits, pack))
      continue
    }
    for (var v = 0; v < visits.length; v++) {
      var visit = visits[v]
      var regime = regimes[visit.regimeId]
      if (!regime) continue
      var checks = Array.isArray(regime.checks) ? regime.checks : []
      for (var c = 0; c < checks.length; c++) {
        var prompt = promptForCheck(
          tripPlain,
          tripId,
          traveler,
          nationality,
          passport,
          visit,
          regime,
          checks[c],
          pack
        )
        if (prompt) prompts.push(prompt)
      }
    }
    for (var u = 0; u < unmappedVisits.length; u++) {
      prompts.push(
        promptForUnmappedCountry(tripPlain, tripId, traveler, passport, unmappedVisits[u], pack)
      )
    }
  }
  var meta = metaPrompts(tripPlain, tripId, pack)
  for (var m = 0; m < meta.length; m++) prompts.push(meta[m])
  return prompts
}

module.exports = {
  loadPack: loadPack,
  normalizeCountry: normalizeCountry,
  normalizeNationality: normalizeNationality,
  resolveRegimeVisits: resolveRegimeVisits,
  selectTripParty: selectTripParty,
  buildEntryPrompts: buildEntryPrompts,
  entryConcernKey: entryConcernKey,
  entryMetaConcernKey: entryMetaConcernKey,
  passportMeetsRule: passportMeetsRule,
  ACTIVE_PACK_VERSION: ACTIVE_PACK_VERSION,
  addYears: addYears,
  assertCountryMapsConsistent: assertCountryMapsConsistent,
  COUNTRY_TO_REGIME: COUNTRY_TO_REGIME,
  DEADLINE_RESOLVERS: DEADLINE_RESOLVERS,
  isNonRegimeCountry: isNonRegimeCountry,
  cmpDate: cmpDate,
  resolveDeadline: resolveDeadline,
  isPassportKind: isPassportKind,
  EMIT_CONDITIONS: EMIT_CONDITIONS,
  emitConditionMet: emitConditionMet,
}

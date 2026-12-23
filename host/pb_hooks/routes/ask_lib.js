/// <reference path="../../pb_data/types.d.ts" />
/**
 * Bounded text-compute policy, public context sanitizer, Gemini monthly
 * subscription-quota gate (allowPaidOverage hard-locked false), and
 * deterministic Simplified-Technical-English offline fallbacks.
 *
 * Enforces docs/LOCKED_DECISIONS.md `gemini_subscription_quota_only_zero_overage`.
 */

var intownPack = require("../intown_pack.js")
var portClimatePack = require("../port_climate_pack.js")
var cashDefaultsPack = require("../cash_defaults_pack.js")
var portPhrasesPack = require("../port_phrases_pack.js")
var dayKindLib = require("../shared/day_kind_lib.js")

var DEFAULT_MONTHLY_REQUEST_CAP = 1500
var DEFAULT_MONTHLY_TOKEN_CAP = 2000000

var FORBIDDEN_KEY_SET = {
  media: true,
  photos: true,
  photo: true,
  image: true,
  images: true,
  audio: true,
  video: true,
  base64: true,
  enrollment_photos: true,
  face_signature: true,
  source_media: true,
  med_plans: true,
  med_plan: true,
  medication: true,
  medications: true,
  dosage: true,
  prescription: true,
  wardrobe: true,
  neckline: true,
  attribute_packs: true,
  quota_targets: true,
  outfits: true,
  private_module: true,
  token: true,
  auth_token: true,
  access_token: true,
  refresh_token: true,
  api_key: true,
  password: true,
  authorization: true,
  token_ref: true,
  key_ref: true,
}

var DATA_URI_RE = /data:(?:image|audio|video|application)\/[a-z0-9.+-]+;base64,/i
var INLINE_TOKEN_RE =
  /Bearer\s+[A-Za-z0-9._~+/=-]+|AIza[0-9A-Za-z_-]{16,}|eyJ[A-Za-z0-9_-]{3,}\.eyJ[A-Za-z0-9_-]{3,}\.[A-Za-z0-9_-]{3,}/g

function redactInlineTokens(value) {
  return String(value == null ? "" : value)
    .replace(INLINE_TOKEN_RE, "")
    .replace(/\s+/g, " ")
    .trim()
}

function cleanText(value, maxLen) {
  return redactInlineTokens(value).slice(0, maxLen)
}

function findForbiddenFields(input) {
  if (!input || typeof input !== "object" || Array.isArray(input)) return []
  var found = []
  var keys = Object.keys(input)
  for (var i = 0; i < keys.length; i++) {
    var rawKey = keys[i]
    var lower = String(rawKey).trim().toLowerCase()
    if (FORBIDDEN_KEY_SET[lower]) {
      found.push(lower)
      continue
    }
    var val = input[rawKey]
    if (typeof val === "string" && DATA_URI_RE.test(val) && found.indexOf("base64_payload") < 0) {
      found.push("base64_payload")
    }
  }
  return found
}

function cleanCount(value) {
  var n = Number(value)
  return isFinite(n) && n >= 0 ? Math.floor(n) : 0
}

function cleanOccasions(list) {
  if (!Array.isArray(list)) return []
  var out = []
  var limit = list.length < 24 ? list.length : 24
  for (var i = 0; i < limit; i++) {
    var item = list[i]
    if (!item || typeof item !== "object") continue
    var label = cleanText(item.label, 120)
    var start = cleanText(item.start, 16)
    var end = cleanText(item.end, 16)
    var kind = cleanText(item.kind, 32)
    if (!label && !kind) continue
    out.push({ label: label, start: start, end: end, kind: kind })
  }
  return out
}

function sanitizePublicContext(input) {
  var src = input && typeof input === "object" && !Array.isArray(input) ? input : {}
  var ashoreRaw = src.ashore_minutes
  var ashoreNum = ashoreRaw == null || ashoreRaw === "" ? NaN : Number(ashoreRaw)
  var ashoreMin = isFinite(ashoreNum) && ashoreNum >= 0 ? Math.floor(ashoreNum) : null
  return {
    place_name: cleanText(src.place_name, 120),
    country: cleanText(src.country, 120),
    date: cleanText(src.date, 32).slice(0, 10),
    kind: cleanText(src.kind, 32),
    ashore_minutes: ashoreMin,
    weather_summary: cleanText(src.weather_summary, 240),
    question: cleanText(src.question, 500),
    occasions: cleanOccasions(src.occasions),
    photo_count: cleanCount(src.photo_count),
    voice_count: cleanCount(src.voice_count),
    spend_summary: cleanText(src.spend_summary, 200),
  }
}

function utcMonthKey(nowValue) {
  var d = nowValue instanceof Date ? nowValue : nowValue ? new Date(nowValue) : new Date()
  var y = d.getUTCFullYear()
  var m = d.getUTCMonth() + 1
  return String(y) + "-" + (m < 10 ? "0" + m : String(m))
}

function positiveCap(value, fallback) {
  var n = Number(value)
  return isFinite(n) && n >= 1 ? Math.floor(n) : fallback
}

function evaluateGeminiBudget(ledger, opts) {
  var o = opts && typeof opts === "object" ? opts : {}
  var l = ledger && typeof ledger === "object" ? ledger : {}
  var month = utcMonthKey(o.now)
  var reqCap = positiveCap(o.monthlyRequestCap, DEFAULT_MONTHLY_REQUEST_CAP)
  var tokCap = positiveCap(o.monthlyTokenCap, DEFAULT_MONTHLY_TOKEN_CAP)
  var sameMonth = l.month === month
  var reqUsed = sameMonth ? cleanCount(l.requests) : 0
  var tokUsed = sameMonth ? cleanCount(l.tokens) : 0

  function verdict(ok, reason) {
    return {
      ok: ok,
      reason: reason,
      allowPaidOverage: false,
      month: month,
      requestsUsed: reqUsed,
      tokensUsed: tokUsed,
      monthlyRequestCap: reqCap,
      monthlyTokenCap: tokCap,
    }
  }

  if (o.allowPaidOverage === true || l.allowPaidOverage === true) {
    return verdict(false, "paid_overage_forbidden")
  }
  if ((sameMonth && l.rateLimited429 === true) || o.lastStatus === 429) {
    return verdict(false, "quota_429_exhausted")
  }
  if (reqUsed + 1 > reqCap) {
    return verdict(false, "monthly_request_cap_reached")
  }
  var estTokens = positiveCap(o.estimatedTokens, 500)
  if (tokUsed + estTokens > tokCap) {
    return verdict(false, "monthly_token_cap_reached")
  }
  return verdict(true, "within_subscription_quota")
}

function recordGeminiUsage(ledger, update) {
  var u = update && typeof update === "object" ? update : {}
  var l = ledger && typeof ledger === "object" ? ledger : {}
  var month = utcMonthKey(u.now)
  var sameMonth = l.month === month
  var requests = (sameMonth ? cleanCount(l.requests) : 0) + 1
  var tokens = (sameMonth ? cleanCount(l.tokens) : 0) + cleanCount(u.tokens)
  var hit429 = (sameMonth && l.rateLimited429 === true) || u.status === 429
  return {
    month: month,
    requests: requests,
    tokens: tokens,
    rateLimited429: hit429,
    allowPaidOverage: false,
  }
}

function lookupClimate(placeName) {
  var target = String(placeName).trim().toLowerCase()
  if (!target) return null
  var ports = portClimatePack.ports
  for (var i = 0; i < ports.length; i++) {
    var p = ports[i]
    if (p.port_name.toLowerCase() === target) return p
    for (var a = 0; a < p.aliases.length; a++) {
      if (p.aliases[a].toLowerCase() === target) return p
    }
  }
  return portClimatePack.default
}

function lookupCash(country) {
  var key = String(country).trim().toLowerCase()
  if (!key) return null
  var canonical = cashDefaultsPack.country_aliases[key] || String(country).trim()
  return cashDefaultsPack.countries[canonical] || null
}

function lookupPhrases(placeName, country) {
  var langs = portPhrasesPack.languages
  var pLower = String(placeName).trim().toLowerCase()
  var cLower = String(country).trim().toLowerCase()
  for (var i = 0; i < langs.length; i++) {
    var lang = langs[i]
    for (var m = 0; m < lang.match.length; m++) {
      var tok = lang.match[m].toLowerCase()
      if (tok === pLower || tok === cLower) return lang
    }
  }
  return null
}

function summarizeFacts(facts) {
  if (!Array.isArray(facts) || !facts.length) return ""
  var parts = []
  var limit = facts.length < 3 ? facts.length : 3
  for (var i = 0; i < limit; i++) {
    var f = facts[i]
    if (!f || !f.key || f.value == null) continue
    var rawVal = typeof f.value === "object" ? JSON.stringify(f.value) : String(f.value)
    if (rawVal) parts.push(cleanText(f.key, 40) + ": " + cleanText(rawVal, 80))
  }
  return parts.length ? "Recorded facts: " + parts.join("; ") + "." : ""
}

function answerPortQuestionOffline(ctx, facts) {
  var clean = sanitizePublicContext(ctx)
  var lines = []
  var moving = dayKindLib.isMoving(clean.kind)
  var kindLabel = dayKindLib.labelOf(clean.kind) || "itinerary"
  var placeLabel = clean.place_name || clean.country || "this stop"

  if (moving && !clean.place_name) {
    lines.push("Today is a " + kindLabel.toLowerCase() + " transit day on the conveyance.")
  } else {
    var intro = "Stop: " + placeLabel
    if (clean.country && clean.place_name) intro += ", " + clean.country
    if (clean.ashore_minutes != null) intro += " (" + clean.ashore_minutes + " minutes ashore)"
    lines.push(intro + ".")
  }

  var climate = lookupClimate(clean.place_name)
  if (clean.weather_summary) {
    lines.push("Weather: " + clean.weather_summary + ".")
  } else if (climate) {
    lines.push(
      "Climate: " + climate.temp_min_c + " to " + climate.temp_max_c + " C. " + climate.advisory_text
    )
  }

  var cash = lookupCash(clean.country)
  if (cash) {
    lines.push("Local currency: " + cash.currency + ". " + cash.guidance.card_vs_cash)
  }

  var lang = lookupPhrases(clean.place_name, clean.country)
  if (lang && /language|phrase|say|thank|taxi|hello|speak/.test(clean.question.toLowerCase())) {
    var thanks = lang.phrases[lang.phrases.length - 1]
    lines.push(
      "Local language (" + lang.code + '): "' + thanks.translated + '" means "' + thanks.english + '".'
    )
  }

  var options = intownPack.getOptionsForPlace(clean.country, clean.place_name)
  if (options.length > 0) {
    var titles = []
    for (var i = 0; i < options.length && i < 2; i++) titles.push(options[i].title)
    lines.push("Curated options: " + titles.join("; ") + ".")
  } else if (clean.occasions.length > 0) {
    var occs = []
    for (var j = 0; j < clean.occasions.length && j < 2; j++) {
      occs.push(clean.occasions[j].label || clean.occasions[j].kind)
    }
    lines.push("Scheduled occasions: " + occs.join("; ") + ".")
  }

  var factLine = summarizeFacts(facts)
  if (factLine) lines.push(factLine)
  return lines.join(" ")
}

function countLabel(n, singular, plural) {
  return n + " " + (n === 1 ? singular : plural)
}

function draftJournalOffline(ctx, facts) {
  var clean = sanitizePublicContext(ctx)
  var moving = dayKindLib.isMoving(clean.kind)
  var datePart = clean.date ? "On " + clean.date + ", " : ""
  var lines = []

  if (moving && !clean.place_name) {
    var moveLabel = (dayKindLib.labelOf(clean.kind) || "transit").toLowerCase()
    lines.push(datePart + "we spent a " + moveLabel + " day in transit.")
  } else {
    var where = clean.place_name || clean.country || "our destination"
    if (clean.place_name && clean.country) where = clean.place_name + ", " + clean.country
    lines.push(datePart + "we visited " + where + ".")
  }

  if (clean.occasions.length > 0) {
    var stops = []
    for (var i = 0; i < clean.occasions.length && i < 4; i++) {
      var occ = clean.occasions[i]
      var item = occ.label || occ.kind
      if (occ.start) item += " (" + occ.start + ")"
      stops.push(item)
    }
    lines.push("Highlights included " + stops.join(", ") + ".")
  }

  var climate = lookupClimate(clean.place_name)
  if (clean.weather_summary) {
    lines.push("Conditions: " + clean.weather_summary + ".")
  } else if (climate) {
    lines.push("Conditions stayed near " + climate.temp_min_c + " to " + climate.temp_max_c + " C.")
  }

  var mediaBits = []
  if (clean.photo_count > 0) mediaBits.push(countLabel(clean.photo_count, "photo", "photos"))
  if (clean.voice_count > 0) mediaBits.push(countLabel(clean.voice_count, "voice note", "voice notes"))
  if (mediaBits.length > 0) {
    lines.push("We captured " + mediaBits.join(" and ") + ".")
  }

  if (clean.spend_summary) {
    lines.push("Recorded spend: " + clean.spend_summary + ".")
  }

  var factLine = summarizeFacts(facts)
  if (factLine) lines.push(factLine)
  return lines.join(" ")
}

module.exports = {
  DEFAULT_MONTHLY_REQUEST_CAP: DEFAULT_MONTHLY_REQUEST_CAP,
  DEFAULT_MONTHLY_TOKEN_CAP: DEFAULT_MONTHLY_TOKEN_CAP,
  redactInlineTokens: redactInlineTokens,
  findForbiddenFields: findForbiddenFields,
  sanitizePublicContext: sanitizePublicContext,
  utcMonthKey: utcMonthKey,
  evaluateGeminiBudget: evaluateGeminiBudget,
  recordGeminiUsage: recordGeminiUsage,
  answerPortQuestionOffline: answerPortQuestionOffline,
  draftJournalOffline: draftJournalOffline,
}

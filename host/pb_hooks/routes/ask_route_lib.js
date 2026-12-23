/// <reference path="../../pb_data/types.d.ts" />
/**
 * Bounded text-compute PocketBase routes:
 *   POST /api/tp/ask
 *   POST /api/tp/journal/draft
 *
 * Strictly authenticated, active-device gated, private-media/medical/wardrobe
 * free, and backed by deterministic Simplified-Technical-English local packs
 * and scoped `facts` so offline/server fallback always answers cleanly.
 */

var askLib = require("./ask_lib.js")
var scopeLib = require("../shared/scope_lib.js")
var packLib = require("../shared/pack_lib.js")
var common = require("./route_common.js")

var callerId = common.callerId
var bodyOf = common.bodyOf
var badRequest = common.badRequest
var deviceHeaderOf = common.deviceHeaderOf
var assertActiveDevice = common.assertActiveDevice

function loadDayContextAndFacts(app, userId, body) {
  var dayId = String(body.day || body.day_id || "").trim()
  if (!dayId) return { merged: body, facts: [] }

  var dayRec
  try {
    dayRec = app.findRecordById("days", dayId)
  } catch (err) {
    throw new ForbiddenError("ask: no such day in a scope you read")
  }
  var scopeId = scopeLib.asId(dayRec.get("scope"))
  if (!scopeLib.userInMembers(app, scopeId, userId)) {
    throw new ForbiddenError("ask: no such day in a scope you read")
  }

  var occasions = Array.isArray(body.occasions) ? body.occasions : null
  if (!occasions) {
    var occRows = app.findRecordsByFilter(
      "occasions",
      "day = {:d}",
      "start",
      50,
      0,
      { d: dayId }
    )
    occasions = []
    for (var i = 0; i < occRows.length; i++) {
      var r = occRows[i]
      occasions.push({
        label: r.get("label"),
        start: r.get("start"),
        end: r.get("end"),
        kind: r.get("kind"),
      })
    }
  }

  var factRows = app.findRecordsByFilter(
    "facts",
    "subject_ref = {:r}",
    "key",
    50,
    0,
    { r: "days/" + dayId }
  )
  var facts = []
  for (var f = 0; f < factRows.length; f++) {
    facts.push({
      key: factRows[f].get("key"),
      value: packLib.recordValue(factRows[f], "value"),
    })
  }

  var merged = {
    place_name: body.place_name || dayRec.get("place_name"),
    country: body.country || dayRec.get("country"),
    date: body.date || dayRec.get("date"),
    kind: body.kind || dayRec.get("kind"),
    ashore_minutes: body.ashore_minutes,
    weather_summary: body.weather_summary,
    question: body.question,
    occasions: occasions,
    photo_count: body.photo_count,
    voice_count: body.voice_count,
    spend_summary: body.spend_summary,
  }
  return { merged: merged, facts: facts }
}

function validateAndLoad(e, prefix) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  assertActiveDevice(e.app, userId, deviceHeaderOf(e))
  var body = bodyOf(e)
  var forbidden = askLib.findForbiddenFields(body)
  if (forbidden.length > 0) {
    badRequest([prefix + ": forbidden private or media fields: " + forbidden.join(", ")])
  }
  var loaded = loadDayContextAndFacts(e.app, userId, body)
  return {
    clean: askLib.sanitizePublicContext(loaded.merged),
    facts: loaded.facts,
  }
}

function postAsk(e) {
  var data = validateAndLoad(e, "ask")
  if (!data.clean.question) {
    badRequest(["ask: question is required"])
  }
  var answer = askLib.answerPortQuestionOffline(data.clean, data.facts)
  return e.json(200, {
    answer: answer,
    source: "cached_facts",
    context: data.clean,
  })
}

function postJournalDraft(e) {
  var data = validateAndLoad(e, "journal")
  if (!data.clean.date && !data.clean.place_name && !data.clean.kind && !data.clean.occasions.length) {
    badRequest(["journal: day, date, or place_name is required"])
  }
  var draft = askLib.draftJournalOffline(data.clean, data.facts)
  return e.json(200, {
    draft: draft,
    source: "cached_facts",
    context: data.clean,
  })
}

module.exports = {
  postAsk: postAsk,
  postJournalDraft: postJournalDraft,
}
